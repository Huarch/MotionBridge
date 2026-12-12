#include "device_router.hpp"

#include "motion_bridge/tcode.hpp"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

#include <algorithm>
#include <cmath>

using namespace motion_bridge;

namespace {
constexpr int kInitialReconnectDelayMs = 500;
constexpr int kMaximumReconnectDelayMs = 5000;
}

DeviceRouter::DeviceRouter(QObject* parent) : QObject(parent) {
    serial_ = new QSerialPort(this);
    udp_ = new QUdpSocket(this);
    intiface_ = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    intiface_output_timer_ = new QTimer(this);
    intiface_ping_timer_ = new QTimer(this);
    intiface_ping_timer_->setTimerType(Qt::PreciseTimer);
    connect(intiface_ping_timer_, &QTimer::timeout, this, [this] {
        if (intiface_session_ready_ && intiface_->state() == QAbstractSocket::ConnectedState)
            send_intiface_message({{"Ping", QJsonObject{{"Id", intiface_request_id_++}}}});
    });
    reconnect_timer_ = new QTimer(this);
    intiface_output_timer_->setTimerType(Qt::PreciseTimer);
    intiface_output_timer_->setInterval(intiface_protocol::kTimedPositionIntervalMs);
    reconnect_timer_->setSingleShot(true);
    serial_->setBaudRate(115200);
    serial_->setDataBits(QSerialPort::Data8);
    serial_->setParity(QSerialPort::NoParity);
    serial_->setStopBits(QSerialPort::OneStop);
    serial_->setFlowControl(QSerialPort::NoFlowControl);
    connect(serial_, &QSerialPort::errorOccurred, this, &DeviceRouter::on_serial_error);
    connect(udp_, &QUdpSocket::connected, this, &DeviceRouter::on_wifi_connected);
    connect(udp_, &QUdpSocket::errorOccurred, this, &DeviceRouter::on_wifi_error);
    connect(intiface_, &QWebSocket::textMessageReceived, this, &DeviceRouter::on_intiface_message);
    connect(intiface_, &QWebSocket::errorOccurred, this, &DeviceRouter::on_intiface_error);
    connect(intiface_, &QWebSocket::disconnected, this, &DeviceRouter::on_intiface_disconnected);
    connect(intiface_, &QWebSocket::connected, this, &DeviceRouter::on_intiface_connected);
    connect(intiface_output_timer_, &QTimer::timeout,
            this, &DeviceRouter::on_intiface_output_tick);
    connect(reconnect_timer_, &QTimer::timeout, this, &DeviceRouter::retry_connection);
}

void DeviceRouter::set_mode(const Mode mode) {
    if (mode_ == mode) return;
    emergency_stop();
    mode_ = mode;
    reset_output_tracking();
    ensure_transport();
}

void DeviceRouter::set_usb_port(const QString& port) {
    if (usb_port_ == port) return;
    emergency_stop();
    usb_port_ = port;
    reset_output_tracking();
    ensure_transport();
}

void DeviceRouter::set_wifi_endpoint(const QString& host, const quint16 port) {
    wifi_host_ = host;
    wifi_port_ = port;
}

void DeviceRouter::set_intiface_url(const QUrl& url) {
    if (intiface_url_ == url) return;
    if (mode_ == Mode::Intiface && (armed_ || arming_)) emergency_stop();
    intiface_url_ = url;
}

void DeviceRouter::set_auto_reconnect(const bool enabled) {
    if (auto_reconnect_ == enabled) return;
    auto_reconnect_ = enabled;
    if (enabled || !reconnecting_) return;

    if (mode_ == Mode::Wifi) udp_->abort();
    disarm(tr("Automatic reconnect disabled; output disarmed"));
}

void DeviceRouter::set_intiface_target_time(const bool automatic,
                                            const int duration_ms) {
    intiface_target_time_automatic_ = automatic;
    intiface_target_time_ms_ = std::clamp(duration_ms, 50, 100);
}

void DeviceRouter::set_axis_return_position(const std::size_t axis, const double position) {
    if (axis >= return_positions_.values.size()) return;
    return_positions_[axis] = std::clamp(position, 0.0, 1.0);
}

void DeviceRouter::set_armed(const bool armed) {
    if (!armed) {
        emergency_stop();
        return;
    }
    if (armed_ || arming_) return;
    reset_output_tracking();
    cancel_reconnect();
    arming_ = true;
    ensure_transport();
}

DeviceRouter::Mode DeviceRouter::mode() const noexcept { return mode_; }
bool DeviceRouter::armed() const noexcept { return armed_; }
bool DeviceRouter::arming() const noexcept { return arming_; }

void DeviceRouter::ensure_transport() {
    if (mode_ != Mode::Usb && serial_->isOpen()) serial_->close();
    if (mode_ != Mode::Intiface) {
        if (intiface_->state() != QAbstractSocket::UnconnectedState) intiface_->close();
    }
    if (!armed_ && !arming_) {
        emit status_changed(tr("Output disarmed"), false);
        return;
    }
    if (mode_ == Mode::Usb) {
        if (usb_port_.isEmpty()) {
            arming_ = false;
            emit status_changed(tr("Select a USB port"), false);
            return;
        }
        if (!serial_->isOpen()) {
            serial_->setPortName(usb_port_);
            if (!serial_->open(QIODevice::WriteOnly)) {
                if (auto_reconnect_) {
                    begin_reconnect(serial_->errorString());
                } else {
                    arming_ = false;
                    emit status_changed(serial_->errorString(), false);
                }
                return;
            }
            serial_->setDataTerminalReady(true);
            serial_->setRequestToSend(true);
        }
        armed_ = true;
        arming_ = false;
        cancel_reconnect();
        emit status_changed(tr("USB armed: %1").arg(usb_port_), true);
    } else if (mode_ == Mode::Wifi) {
        if (udp_->peerName() != wifi_host_ || udp_->peerPort() != wifi_port_) {
            udp_->abort();
            udp_->connectToHost(wifi_host_, wifi_port_);
        }
        armed_ = true;
        arming_ = false;
        cancel_reconnect();
        emit status_changed(tr("Wi-Fi UDP armed: %1:%2 (device connection cannot be verified)").arg(wifi_host_).arg(wifi_port_), true);
    } else if (mode_ == Mode::Intiface) {
        if (intiface_->state() == QAbstractSocket::UnconnectedState) {
            intiface_->open(intiface_url_);
        } else if (intiface_->state() == QAbstractSocket::ClosingState) {
            intiface_reopen_ = true;
        }
        emit status_changed(tr("Connecting to Intiface Desktop"), false);
    } else {
        armed_ = false;
        arming_ = false;
        emit status_changed(tr("Select an output method"), false);
    }
}

QString DeviceRouter::last_sent_command() const {
    if (!armed_) return {};
    if (mode_ != Mode::Intiface) return QString::fromLatin1(last_tcode_).trimmed();
    if (last_intiface_output_.isEmpty()) return {};
    const auto command = last_intiface_output_.value("OutputCmd").toObject().value("Command").toObject();
    const auto timed = command.value("HwPositionWithDuration").toObject();
    if (!timed.isEmpty()) {
        return QStringLiteral("Intiface L0=%1 / %2 ms").arg(timed.value("Value").toInt()).arg(timed.value("Duration").toInt());
    }
    return QStringLiteral("Intiface L0=%1").arg(command.value("Position").toObject().value("Value").toInt());
}

void DeviceRouter::send(const Axes& axes, const std::chrono::milliseconds interval) {
    if (!armed_) return;
    send_output(axes, interval);
}

bool DeviceRouter::send_output(const Axes& axes, const std::chrono::milliseconds interval, const bool force_full) {
    if (mode_ == Mode::Usb || mode_ == Mode::Wifi) {
        if (mode_ == Mode::Usb && !serial_->isOpen()) return false;
        const auto current_time = std::chrono::microseconds{output_clock_.nsecsElapsed() / 1000};
        AxisMask dirty_axes{};
        AxisMask included_axes{};
        Axes targets;
        std::array<int, 6> positions;
        std::array<std::chrono::milliseconds, 6> intervals;
        for (std::size_t index = 0; index < dirty_axes.size(); ++index) {
            position_timing_[index].observe(axes[index], current_time);
            positions[index] = quantize_position(axes[index], 0, 9999,
                !force_full && last_sent_valid_[index] ? std::optional<int>{last_sent_positions_[index]} : std::nullopt);
            targets[index] = positions[index] / 9999.0;
            dirty_axes[index] = force_full || !last_sent_valid_[index] || positions[index] != last_sent_positions_[index];
            included_axes[index] = mode_ == Mode::Wifi || dirty_axes[index];
            intervals[index] = !force_full && last_sent_valid_[index] && dirty_axes[index]
                ? position_timing_[index].duration(last_sent_positions_[index] / 9999.0, targets[index], interval, kMaximumTCodeIntervalMs)
                : interval;
            // UDP refreshes all axes. Repeating a target must retain its
            // remaining arrival time rather than restart a short catch-up.
            if (!dirty_axes[index] && mode_ == Mode::Wifi)
                intervals[index] = std::max(interval, std::chrono::ceil<std::chrono::milliseconds>(target_deadlines_[index] - current_time));
        }
        const auto payload = QByteArray::fromStdString(encode_tcode(targets, intervals, included_axes));
        const auto written = payload.isEmpty() ? qint64{-1} : mode_ == Mode::Usb ? serial_->write(payload) : udp_->write(payload);
        if (written == payload.size()) {
            last_tcode_ = payload;
            for (std::size_t index = 0; index < dirty_axes.size(); ++index) {
                if (!dirty_axes[index]) continue;
                last_sent_axes_[index] = axes[index];
                last_sent_positions_[index] = positions[index];
                target_deadlines_[index] = current_time + intervals[index];
                last_sent_valid_[index] = true;
            }
        }
        return written == payload.size();
    }
    if (mode_ == Mode::Intiface && intiface_->state() == QAbstractSocket::ConnectedState &&
        intiface_device_index_ >= 0 && intiface_position_feature_) {
        if (intiface_position_feature_->command_type ==
            intiface_protocol::PositionCommandType::HwPositionWithDuration) {
            pending_intiface_axes_ = axes;
            pending_intiface_axes_valid_ = true;
            return true;
        }
        if (last_sent_valid_[0] && std::abs(last_sent_axes_[0] - axes[0]) < 0.005) return true;
        const auto message = intiface_protocol::output_command(
            intiface_request_id_++, intiface_device_index_, *intiface_position_feature_,
            axes[0], 0);
        if (!send_intiface_message(message)) return false;
        last_intiface_output_ = message;
        last_sent_axes_[0] = axes[0];
        last_sent_valid_[0] = true;
        return true;
    }
    return false;
}

void DeviceRouter::emergency_stop() {
    disarm(tr("Output disarmed safely"));
}

void DeviceRouter::disarm(const QString& reason) {
    cancel_reconnect();
    const bool was_armed = armed_;
    armed_ = false;
    arming_ = false;
    // StopCmd clears queued Intiface output. A return command would race it.
    bool drained = true;
    if (was_armed && mode_ == Mode::Intiface) stop_intiface_output();
    else if (was_armed) drained = send_output(return_positions_, std::chrono::milliseconds{20}, true);
    reset_output_tracking();
    reset_intiface_session();
    intiface_identity_.reset();
    intiface_reopen_ = false;
    if (intiface_->state() != QAbstractSocket::UnconnectedState) intiface_->close();
    if (serial_->isOpen()) {
        QElapsedTimer deadline;
        deadline.start();
        while (serial_->bytesToWrite() > 0) {
            const auto remaining = 75 - deadline.elapsed();
            if (remaining <= 0 || !serial_->waitForBytesWritten(static_cast<int>(remaining))) break;
        }
        drained = drained && serial_->bytesToWrite() == 0;
        serial_->close();
    }
    emit status_changed(drained ? reason : tr("Output disarmed; return write incomplete"), false);
}

void DeviceRouter::reset_intiface_session() {
    intiface_ping_timer_->stop();
    intiface_session_ready_ = false;
    intiface_scan_id_ = -1;
    intiface_device_index_ = -1;
    intiface_position_feature_.reset();
}

void DeviceRouter::request_intiface_devices() {
    intiface_scan_id_ = intiface_request_id_++;
    const auto start_scanning = QJsonObject{{"StartScanning", QJsonObject{{"Id", intiface_scan_id_}}}};
    const auto request_device_list = QJsonObject{{"RequestDeviceList", QJsonObject{{"Id", intiface_request_id_++}}}};
    intiface_->sendTextMessage(QString::fromUtf8(
        QJsonDocument(QJsonArray{start_scanning, request_device_list}).toJson(QJsonDocument::Compact)));
}

bool DeviceRouter::send_intiface_message(const QJsonObject& message) {
    const auto payload = QJsonDocument(QJsonArray{message}).toJson(QJsonDocument::Compact);
    return intiface_->sendTextMessage(QString::fromUtf8(payload)) == payload.size();
}

void DeviceRouter::stop_intiface_output() {
    if (intiface_->state() != QAbstractSocket::ConnectedState || intiface_device_index_ < 0) return;
    const auto message = QJsonObject{{"StopCmd", QJsonObject{
        {"Id", intiface_request_id_++}, {"DeviceIndex", intiface_device_index_}, {"Inputs", false}, {"Outputs", true}
    }}};
    send_intiface_message(message);
    intiface_->flush();
}

void DeviceRouter::on_serial_error(const QSerialPort::SerialPortError error) {
    if (error == QSerialPort::NoError || mode_ != Mode::Usb ||
        (!armed_ && !arming_ && !reconnecting_)) return;
    const auto reason = serial_->errorString();
    if (auto_reconnect_) {
        begin_reconnect(reason);
        return;
    }

    armed_ = false;
    arming_ = false;
    reconnecting_ = false;
    reset_output_tracking();
    if (serial_->isOpen()) serial_->close();
    emit status_changed(reason, false);
}

void DeviceRouter::on_wifi_error(const QAbstractSocket::SocketError error) {
    Q_UNUSED(error)
    if (mode_ != Mode::Wifi ||
        (!armed_ && !arming_ && !reconnecting_)) return;
    const auto reason = udp_->errorString();
    if (auto_reconnect_) {
        begin_reconnect(reason);
        return;
    }

    armed_ = false;
    arming_ = false;
    reconnecting_ = false;
    reset_output_tracking();
    udp_->abort();
    emit status_changed(reason, false);
}

void DeviceRouter::on_wifi_connected() {
    if (mode_ != Mode::Wifi || !reconnecting_) return;
    armed_ = true;
    arming_ = false;
    cancel_reconnect();
    emit status_changed(
        tr("Wi-Fi UDP armed: %1:%2 (device connection cannot be verified)")
            .arg(wifi_host_).arg(wifi_port_), true);
}

void DeviceRouter::on_intiface_connected() {
    if (mode_ != Mode::Intiface || (!arming_ && !armed_ && !reconnecting_)) {
        intiface_->close();
        return;
    }
    reconnect_timer_->stop();
    const auto request = QJsonObject{{"RequestServerInfo", QJsonObject{
        {"Id", intiface_request_id_++}, {"ClientName", "Motion Bridge"},
        {"ProtocolVersionMajor", 4}, {"ProtocolVersionMinor", 0}
    }}};
    send_intiface_message(request);
    emit status_changed(tr("Connected to Intiface Desktop; checking devices"), false);
}

void DeviceRouter::on_intiface_disconnected() {
    reset_intiface_session();
    if (mode_ != Mode::Intiface || (!armed_ && !arming_)) return;
    if (intiface_reopen_) {
        intiface_reopen_ = false;
        intiface_->open(intiface_url_);
    } else if (auto_reconnect_) {
        begin_reconnect(tr("Intiface disconnected"));
    } else {
        disarm(tr("Intiface disconnected"));
    }
}

void DeviceRouter::on_intiface_message(const QString& message) {
    if (mode_ != Mode::Intiface || intiface_->state() != QAbstractSocket::ConnectedState) return;
    const auto document = QJsonDocument::fromJson(message.toUtf8());
    const auto messages = document.isArray() ? document.array() : QJsonArray{document.object()};
    for (const auto& value : messages) {
        if (!arming_ && !armed_) return;
        const auto object = value.toObject();
        if (object.contains("Error")) {
            const auto error = object.value("Error").toObject();
            // Discovery may already be running. Never retry rejected output blindly.
            if (intiface_scan_id_ > 0 && error.value("Id").toInt() == intiface_scan_id_) continue;
            disarm(tr("Intiface error; output disarmed: %1").arg(error.value("ErrorMessage").toString()));
            return;
        }
        if (object.contains("ServerInfo") && !intiface_session_ready_) {
            const auto info = object.value("ServerInfo").toObject();
            const auto max_ping = info.value("MaxPingTime").toInt(-1);
            if (info.value("ProtocolVersionMajor").toInt() != 4 || max_ping < 0) {
                disarm(tr("Invalid Intiface v4 handshake"));
                return;
            }
            intiface_session_ready_ = true;
            if (max_ping > 0) intiface_ping_timer_->start(std::max(1, max_ping / 2));
            request_intiface_devices();
        }
        if (object.contains("DeviceList") && intiface_session_ready_) {
            update_intiface_devices(object.value("DeviceList").toObject().value("Devices").toObject());
        }
    }
}

void DeviceRouter::update_intiface_devices(const QJsonObject& devices) {
    // An index is valid only for this list. Keep the identity across reconnects,
    // never the old feature or index. v4 has no guaranteed physical device UUID.
    const auto previous = devices.value(QString::number(intiface_device_index_)).toObject();
    const bool previous_present = armed_ && previous.value("DeviceIndex").toInt(-1) == intiface_device_index_ &&
        intiface_protocol::device_identity(previous) == intiface_identity_;
    int device_index = -1;
    std::optional<intiface_protocol::PositionFeature> position_feature;
    for (auto it = devices.begin(); it != devices.end(); ++it) {
        const auto device = it.value().toObject();
        const auto index = device.value("DeviceIndex").toInt(-1);
        const auto identity = intiface_protocol::device_identity(device);
        if (index < 0 || QString::number(index) != it.key() || !identity ||
            (intiface_identity_ && identity != intiface_identity_)) continue;
        const auto feature = intiface_protocol::find_position_feature(device);
        if (!feature) continue;
        intiface_identity_ = identity;
        device_index = index;
        position_feature = feature;
        break;
    }
    if (position_feature && std::count_if(devices.constBegin(), devices.constEnd(), [this](const QJsonValue& value) {
            return intiface_protocol::device_identity(value.toObject()) == intiface_identity_;
        }) > 1) {
        // Stop only the verified previous index, never a replacement at that index.
        if (!previous_present) intiface_device_index_ = -1;
        disarm(tr("Ambiguous Intiface identity; assign distinct display names and rearm"));
        return;
    }
    if (armed_) {
        if (device_index == intiface_device_index_ && position_feature == intiface_position_feature_) return;
        if (previous_present) stop_intiface_output();
        intiface_device_index_ = -1;
        intiface_position_feature_.reset();
        reset_output_tracking();
        armed_ = false;
        if (!auto_reconnect_) {
            disarm(tr("Intiface device disconnected or changed"));
            return;
        }
        arming_ = reconnecting_ = true;
        emit status_changed(tr("Intiface device changed; waiting for automatic reconnect"), false);
    }
    if (!arming_) return;
    if (!position_feature) {
        if (!reconnecting_) emit status_changed(tr("Waiting for an Intiface device with position output"), false);
        return;
    }
    intiface_device_index_ = device_index;
    intiface_position_feature_ = *position_feature;
    const auto device_name = intiface_identity_->name;
    armed_ = true;
    arming_ = false;
    cancel_reconnect();
    reset_output_tracking();
    if (position_feature->command_type ==
        intiface_protocol::PositionCommandType::HwPositionWithDuration) {
        intiface_output_clock_.start();
        intiface_output_timer_->start();
    }
    const auto feature_name = position_feature->command_type ==
            intiface_protocol::PositionCommandType::HwPositionWithDuration
        ? tr("Position-with-duration") : tr("Position");
    emit status_changed(
        tr("Intiface armed: %1 (L0 → %2)").arg(device_name, feature_name), true);
}

void DeviceRouter::reset_output_tracking() {
    last_tcode_.clear();
    last_intiface_output_ = {};
    last_sent_valid_.fill(false);
    pending_intiface_axes_valid_ = false;
    intiface_output_timer_->stop();
    intiface_output_clock_.invalidate();
    output_clock_.start();
    for (auto& timing : position_timing_) timing.reset();
    target_deadlines_.fill({});
}

void DeviceRouter::on_intiface_output_tick() {
    const auto elapsed = intiface_output_clock_.isValid()
        ? std::chrono::milliseconds{intiface_output_clock_.restart()}
        : std::chrono::milliseconds{intiface_protocol::kTimedPositionIntervalMs};
    if (!armed_ || mode_ != Mode::Intiface ||
        intiface_->state() != QAbstractSocket::ConnectedState ||
        intiface_device_index_ < 0 || !intiface_position_feature_ ||
        intiface_position_feature_->command_type !=
            intiface_protocol::PositionCommandType::HwPositionWithDuration ||
        !pending_intiface_axes_valid_) {
        return;
    }
    const auto current_time = std::chrono::microseconds{output_clock_.nsecsElapsed() / 1000};
    position_timing_[0].observe(pending_intiface_axes_[0], current_time);
    const auto& feature = *intiface_position_feature_;
    const auto next_position = quantize_position(pending_intiface_axes_[0], feature.value_minimum, feature.value_maximum,
        last_sent_valid_[0] ? std::optional<int>{last_sent_positions_[0]} : std::nullopt);
    if (last_sent_valid_[0] && next_position == last_sent_positions_[0]) {
        return;
    }
    const auto span = static_cast<double>(feature.value_maximum) - feature.value_minimum;
    const auto target = span > 0 ? (static_cast<double>(next_position) - feature.value_minimum) / span : 0.0;
    const auto duration = last_sent_valid_[0]
        ? position_timing_[0].duration(span > 0 ? (static_cast<double>(last_sent_positions_[0]) - feature.value_minimum) / span : 0.0, target,
            elapsed, feature.duration_maximum) : elapsed;
    const auto message = intiface_protocol::output_command(
        intiface_request_id_++, intiface_device_index_, *intiface_position_feature_,
        target, intiface_protocol::timed_position_duration_ms(
            duration,
            intiface_target_time_automatic_
                ? std::optional<int>{}
                : std::optional<int>{intiface_target_time_ms_}));
    if (!send_intiface_message(message)) return;
    last_intiface_output_ = message;
    last_sent_axes_[0] = pending_intiface_axes_[0];
    last_sent_positions_[0] = next_position;
    last_sent_valid_[0] = true;
}

void DeviceRouter::on_intiface_error(const QAbstractSocket::SocketError) {
    if (mode_ != Mode::Intiface || (!armed_ && !arming_) || intiface_reopen_) return;
    const auto reason = intiface_->errorString();
    reset_intiface_session();
    if (auto_reconnect_) begin_reconnect(reason);
    else disarm(reason);
}

void DeviceRouter::begin_reconnect(const QString& reason) {
    if (mode_ == Mode::None || !auto_reconnect_ ||
        (!armed_ && !arming_ && !reconnecting_)) return;

    armed_ = false;
    arming_ = true;
    reconnecting_ = true;
    reset_output_tracking();
    if (reconnect_timer_->isActive()) return;

    const auto exponent = std::min(reconnect_attempt_, 4);
    const auto delay_ms = std::min(kInitialReconnectDelayMs * (1 << exponent),
                                   kMaximumReconnectDelayMs);
    ++reconnect_attempt_;
    reconnect_timer_->start(delay_ms);
    emit status_changed(
        tr("%1; reconnecting in %2 ms").arg(reason).arg(delay_ms), false);
}

void DeviceRouter::retry_connection() {
    if (mode_ == Mode::None || !auto_reconnect_ || !reconnecting_) return;
    emit status_changed(tr("Reconnecting output (attempt %1)").arg(reconnect_attempt_), false);
    if (mode_ == Mode::Usb) {
        if (serial_->isOpen()) serial_->close();
        ensure_transport();
    } else if (mode_ == Mode::Wifi) {
        udp_->abort();
        udp_->connectToHost(wifi_host_, wifi_port_);
    } else if (mode_ == Mode::Intiface) {
        if (intiface_->state() != QAbstractSocket::UnconnectedState) intiface_->abort();
        intiface_->open(intiface_url_);
    }
}

void DeviceRouter::cancel_reconnect() {
    reconnect_timer_->stop();
    reconnect_attempt_ = 0;
    reconnecting_ = false;
}
