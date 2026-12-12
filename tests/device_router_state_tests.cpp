#include "device_router.hpp"

#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QTimer>
#include <QThread>
#include <QWebSocketServer>

#include <cstdlib>
#include <iostream>
#include <functional>
#include <vector>

namespace {

bool deliver_intiface_message(DeviceRouter& router, const QJsonObject& message) {
    const auto payload = QString::fromUtf8(
        QJsonDocument(QJsonArray{message}).toJson(QJsonDocument::Compact));
    return QMetaObject::invokeMethod(
        &router, "on_intiface_message", Qt::DirectConnection, Q_ARG(QString, payload));
}

QJsonObject position_device(const int device_index) {
    return QJsonObject{
        {"DeviceIndex", device_index},
        {"DeviceName", "Test Position Device"},
        {"DeviceFeatures", QJsonObject{{"0", QJsonObject{
            {"FeatureIndex", 0},
            {"Output", QJsonObject{{"HwPositionWithDuration", QJsonObject{
                {"Value", QJsonArray{0, 100}},
                {"Duration", QJsonArray{0, 100000}}
            }}}}
        }}}}
    };
}

QJsonObject device_list(std::initializer_list<QJsonObject> devices) {
    QJsonObject entries;
    for (const auto& device : devices)
        entries.insert(QString::number(device["DeviceIndex"].toInt()), device);
    return {{"DeviceList", QJsonObject{{"Id", 0}, {"Devices", entries}}}};
}

QJsonObject server_info(int id, int max_ping) {
    return {{"ServerInfo", QJsonObject{{"Id", id}, {"ProtocolVersionMajor", 4},
        {"ProtocolVersionMinor", 0}, {"ServerName", "test"}, {"MaxPingTime", max_ping}}}};
}

QTimer* timed_position_timer(DeviceRouter& router) {
    const auto timers = router.findChildren<QTimer*>(QString(), Qt::FindDirectChildrenOnly);
    for (auto* timer : timers) {
        if (!timer->isSingleShot() &&
            timer->interval() == intiface_protocol::kTimedPositionIntervalMs) {
            return timer;
        }
    }
    return nullptr;
}

bool wait_for(const std::function<bool()>& ready, int maximum_ms=1500) {
    QElapsedTimer elapsed;elapsed.start();
    while(!ready()&&elapsed.elapsed()<maximum_ms){QCoreApplication::processEvents();QThread::msleep(2);}
    return ready();
}

bool slow_timed_transport_test() {
    QWebSocketServer server("MotionBridge local test",QWebSocketServer::NonSecureMode);
    if(!server.listen(QHostAddress::LocalHost,0))return false;
    QWebSocket* peer=nullptr;bool handshake_seen=false;std::vector<int> durations;
    QObject::connect(&server,&QWebSocketServer::newConnection,&server,[&]{
        peer=server.nextPendingConnection();
        QObject::connect(peer,&QWebSocket::textMessageReceived,&server,[&](const QString& payload){
            for(const auto& value:QJsonDocument::fromJson(payload.toUtf8()).array()){
                const auto packet=value.toObject();handshake_seen=true;
                const auto command=packet["OutputCmd"].toObject()["Command"].toObject()["HwPositionWithDuration"].toObject();
                if(!command.isEmpty())durations.push_back(command["Duration"].toInt());
            }
        });
    });
    DeviceRouter router;router.set_mode(DeviceRouter::Mode::Intiface);
    router.set_intiface_url(QUrl(QString("ws://127.0.0.1:%1").arg(server.serverPort())));router.set_armed(true);
    if(!wait_for([&]{return peer&&handshake_seen;}))return false;
    if (!deliver_intiface_message(router, server_info(1, 0)) ||
        !deliver_intiface_message(router, device_list({position_device(11)})) || !router.armed()) return false;
    QElapsedTimer clock;clock.start();
    while(clock.elapsed()<700){
        motion_bridge::Axes axes;axes[0]=.2+.04*clock.elapsed()/1000.0;
        router.send(axes,std::chrono::milliseconds{20});QCoreApplication::processEvents();QThread::msleep(5);
    }
    if(durations.size()<3||durations[1]<150||durations[1]>350||durations[2]<150||durations[2]>350)return false;
    router.set_intiface_target_time(false,65);
    motion_bridge::Axes jump;jump[0]=.9;router.send(jump,std::chrono::milliseconds{20});
    const auto count=durations.size();
    if(!wait_for([&]{return durations.size()>count;})||durations.back()!=65)return false;
    router.emergency_stop();if(peer)peer->deleteLater();
    return true;
}

bool slow_udp_refresh_test() {
    QUdpSocket receiver;if(!receiver.bind(QHostAddress::LocalHost,quint16{0}))return false;
    DeviceRouter router;router.set_mode(DeviceRouter::Mode::Wifi);
    router.set_wifi_endpoint("127.0.0.1",receiver.localPort());router.set_armed(true);
    int previous_position=-1,previous_duration=0;bool slow_segment=false,remaining_segment=false;
    QElapsedTimer clock;clock.start();
    while(clock.elapsed()<450){
        motion_bridge::Axes axes;axes[0]=.2+.001*clock.elapsed()/1000.0;
        router.send(axes,std::chrono::milliseconds{20});QCoreApplication::processEvents();
        while(receiver.hasPendingDatagrams()){
            QByteArray data;data.resize(static_cast<int>(receiver.pendingDatagramSize()));receiver.readDatagram(data.data(),data.size());
            const auto command=QString::fromLatin1(data).section(' ',0,0);
            const int position=command.mid(2,4).toInt(),duration=command.mid(7).toInt();
            if(previous_position>=0&&position!=previous_position){if(duration<70||duration>140)return false;slow_segment=true;}
            if(position==previous_position&&previous_duration>40){if(duration>=previous_duration||duration<20)return false;remaining_segment=true;}
            previous_position=position;previous_duration=duration;
        }
        QThread::msleep(15);
    }
    router.emergency_stop();return slow_segment&&remaining_segment;
}

} // namespace

int main(int argc, char** argv) {
    QCoreApplication application(argc, argv);
    QUdpSocket state_sink;
    QWebSocketServer state_server("MotionBridge isolated state test",QWebSocketServer::NonSecureMode);
    if(!state_sink.bind(QHostAddress::LocalHost,quint16{0})||!state_server.listen(QHostAddress::LocalHost,0))return EXIT_FAILURE;
    DeviceRouter router;
    router.set_wifi_endpoint("127.0.0.1",state_sink.localPort());
    router.set_intiface_url(QUrl(QString("ws://127.0.0.1:%1").arg(state_server.serverPort())));

    router.set_mode(DeviceRouter::Mode::Usb);
    router.set_armed(true);
    if (router.armed() || router.arming()) {
        std::cerr << "USB without a selected port was not reported as failed\n";
        return EXIT_FAILURE;
    }

    router.set_usb_port(QStringLiteral("MOTIONBRIDGE_TEST_MISSING_PORT"));
    router.set_armed(true);
    if (router.armed() || !router.arming()) {
        std::cerr << "Unavailable USB port did not enter automatic reconnect\n";
        return EXIT_FAILURE;
    }
    router.set_auto_reconnect(false);
    if (router.armed() || router.arming()) {
        std::cerr << "Disabling USB automatic reconnect did not disarm output\n";
        return EXIT_FAILURE;
    }
    router.set_auto_reconnect(true);

    router.set_mode(DeviceRouter::Mode::Wifi);
    router.set_armed(true);
    if (!router.armed() || router.arming()) {
        std::cerr << "Connectionless Wi-Fi UDP output was not reported as locally armed\n";
        return EXIT_FAILURE;
    }
    if (!QMetaObject::invokeMethod(
            &router, "on_wifi_error", Qt::DirectConnection,
            Q_ARG(QAbstractSocket::SocketError, QAbstractSocket::NetworkError)) ||
        router.armed() || !router.arming()) {
        std::cerr << "Wi-Fi socket error did not enter automatic reconnect\n";
        return EXIT_FAILURE;
    }
    router.emergency_stop();

    QWebSocket* peer = nullptr;
    int handshakes = 0, lists_requested = 0, pings = 0, stops = 0, outputs = 0;
    int scan_id = -1;
    QJsonObject last_output, last_stop;
    QObject::connect(&state_server, &QWebSocketServer::newConnection, &state_server, [&] {
        peer = state_server.nextPendingConnection();
        QObject::connect(peer, &QWebSocket::textMessageReceived, &state_server, [&](const QString& payload) {
            for (const auto& value : QJsonDocument::fromJson(payload.toUtf8()).array()) {
                const auto packet = value.toObject();
                if (packet.contains("RequestServerInfo")) {
                    ++handshakes;
                    const auto id = packet["RequestServerInfo"].toObject()["Id"].toInt();
                    peer->sendTextMessage(QString::fromUtf8(QJsonDocument(
                        QJsonArray{server_info(id, handshakes == 1 ? 160 : 0)}).toJson(QJsonDocument::Compact)));
                }
                if (packet.contains("StartScanning")) scan_id = packet["StartScanning"].toObject()["Id"].toInt();
                if (packet.contains("RequestDeviceList")) ++lists_requested;
                if (packet["Ping"].toObject()["Id"].toInt() > 0) ++pings;
                if (packet.contains("StopCmd")) { ++stops; last_stop = packet["StopCmd"].toObject(); }
                if (packet.contains("OutputCmd")) { ++outputs; last_output = packet["OutputCmd"].toObject(); }
            }
        });
    });
    router.set_mode(DeviceRouter::Mode::Intiface);
    router.set_armed(true);
    if (!wait_for([&] { return lists_requested == 1 && pings >= 2; }) || router.armed() || !router.arming()) {
        std::cerr << "Intiface did not maintain the v4 heartbeat during discovery\n";
        return EXIT_FAILURE;
    }
    const auto list = [&](std::initializer_list<QJsonObject> devices) {
        return deliver_intiface_message(router, device_list(devices));
    };
    auto supported = position_device(7);
    supported.insert("DeviceDisplayName", "A");
    auto other = position_device(2);
    other.insert("DeviceDisplayName", "B");
    auto unsupported = supported;
    unsupported.insert("DeviceFeatures", QJsonObject{});
    if (!deliver_intiface_message(router, {{"Error", QJsonObject{{"Id", scan_id}, {"ErrorMessage", "Already scanning"}}}}) ||
        !list({unsupported}) || router.armed() || !router.arming() || !list({supported}) || !router.armed()) {
        std::cerr << "Intiface v4 initial discovery failed\n";
        return EXIT_FAILURE;
    }
    const auto* timer = timed_position_timer(router);
    motion_bridge::Axes axes;
    axes[0] = 0.75;
    router.send(axes, std::chrono::milliseconds{20});
    if (!router.last_sent_command().isEmpty() || !timer || !timer->isActive() || timer->timerType() != Qt::PreciseTimer ||
        !list({other, supported}) || !wait_for([&] { return outputs == 1; }) ||
        last_output["DeviceIndex"].toInt() != 7 || stops != 0) {
        std::cerr << "Unrelated list update interrupted or redirected pending timed output\n";
        return EXIT_FAILURE;
    }
    const auto timed = last_output["Command"].toObject()["HwPositionWithDuration"].toObject();
    if (router.last_sent_command() != QString("Intiface L0=75 / %1 ms").arg(timed["Duration"].toInt())) return EXIT_FAILURE;
    auto plain = supported;
    plain.insert("DeviceFeatures", QJsonObject{{"0", QJsonObject{{"FeatureIndex", 0},
        {"Output", QJsonObject{{"Position", QJsonObject{{"Value", QJsonArray{10, 90}}}}}}}}});
    if (!list({plain}) || !router.armed() || timer->isActive()) {
        std::cerr << "Timed to plain position change retained the output clock\n";
        return EXIT_FAILURE;
    }
    router.send(axes, std::chrono::milliseconds{20});
    if (!wait_for([&] { return outputs == 2 && stops == 1; }) ||
        router.last_sent_command() != "Intiface L0=70" ||
        last_output["Command"].toObject()["Position"].toObject()["Value"].toInt() != 70 ||
        !list({unsupported, other}) || router.armed() || !router.arming() ||
        !wait_for([&] { return stops == 2; }) || !list({supported}) || !timer->isActive()) {
        std::cerr << "Updated feature range or feature loss was not honored\n";
        return EXIT_FAILURE;
    }
    auto reused = other;
    reused.insert("DeviceIndex", 7);
    if (!list({reused}) || router.armed() || !router.arming() || timer->isActive() ||
        !list({other}) || router.armed()) {
        std::cerr << "Reused index or another device silently inherited output\n";
        return EXIT_FAILURE;
    }
    supported.insert("DeviceIndex", 9);
    if (!list({other, supported}) || !router.armed() || !timer->isActive() ||
        !list({}) || router.armed() || !router.arming() || timer->isActive()) {
        std::cerr << "DeviceList reappearance or removal failed\n";
        return EXIT_FAILURE;
    }
    peer->close();
    if (!wait_for([&] { return lists_requested == 2; }) || stops != 2 || !list({other}) ||
        router.armed() || !list({other, supported}) || !router.armed()) {
        std::cerr << "Reconnect lost the original binding or stopped a reused index\n";
        return EXIT_FAILURE;
    }
    const int previous_pings = pings;
    router.send(axes, std::chrono::milliseconds{20});
    if (!wait_for([&] { return outputs == 3; }) || last_output["DeviceIndex"].toInt() != 9) {
        std::cerr << "Reconnected output did not use the new index\n";
        return EXIT_FAILURE;
    }
    axes[0] = 0.9;
    router.send(axes, std::chrono::milliseconds{20});
    router.emergency_stop();
    if (!wait_for([&] { return stops == 3 && peer->state() == QAbstractSocket::UnconnectedState; }) ||
        last_stop["DeviceIndex"].toInt() != 9 || !last_stop["Outputs"].toBool() || last_stop["Inputs"].toBool() ||
        !router.last_sent_command().isEmpty() || outputs != 3 || timer->isActive() || !list({supported}) || router.armed() || router.arming()) {
        std::cerr << "Emergency stop must issue only StopCmd and discard pending output\n";
        return EXIT_FAILURE;
    }
    router.set_armed(true);
    if (!wait_for([&] { return lists_requested == 3; }) || !list({other}) || !router.armed()) return EXIT_FAILURE;
    router.send(axes, std::chrono::milliseconds{20});
    if (!wait_for([&] { return outputs == 4; }) || previous_pings != pings ||
        !deliver_intiface_message(router, {{"Error", QJsonObject{{"Id", last_output["Id"]},
            {"ErrorCode", 4}, {"ErrorMessage", "Output rejected"}}}}) || router.armed() || router.arming() ||
        timer->isActive() || !wait_for([&] { return stops == 4; })) {
        std::cerr << "Output error failed to disarm or zero MaxPingTime kept sending pings\n";
        return EXIT_FAILURE;
    }
    router.set_auto_reconnect(false);
    router.set_armed(true);
    if (!wait_for([&] { return lists_requested == 4; }) || !list({supported}) || !router.armed() ||
        !list({other}) || router.armed() || router.arming()) {
        std::cerr << "Disabled automatic reconnect did not disarm after removal\n";
        return EXIT_FAILURE;
    }
    router.set_auto_reconnect(true);
    router.set_armed(true);
    auto duplicate = supported;
    duplicate.insert("DeviceIndex", 10);
    if (!wait_for([&] { return lists_requested == 5; }) || !list({supported}) || !router.armed() ||
        !list({supported, duplicate}) || router.armed() || router.arming() ||
        !wait_for([&] { return stops == 5; }) || last_stop["DeviceIndex"].toInt() != 9) {
        std::cerr << "Indistinguishable devices must require explicit intervention\n";
        return EXIT_FAILURE;
    }

    std::cout << "Device router state tests passed\n";
    if(!slow_timed_transport_test()||!slow_udp_refresh_test()){
        std::cerr<<"Slow transport duration or repeated-target deadline test failed\n";return EXIT_FAILURE;
    }
    std::cout << "Slow transport timing and manual duration checks passed\n";
    return EXIT_SUCCESS;
}
