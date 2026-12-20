#include "motion_bridge_controller.hpp"
#include "motion_bridge_settings.hpp"
#include "motion_bridge/release_version.hpp"

#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QScreen>
#include <QSerialPortInfo>

#include <algorithm>

namespace {

#ifndef MOTION_BRIDGE_VERSION
#define MOTION_BRIDGE_VERSION "0.0.0"
#endif

const QUrl kLatestReleaseApi{QStringLiteral("https://api.github.com/repos/Huarch/MotionBridge/releases/latest")};
const QString kLatestReleasePage{QStringLiteral("https://github.com/Huarch/MotionBridge/releases/latest")};

} // namespace

MotionBridgeController::MotionBridgeController(QObject* parent) : QObject(parent), pipeline_(new RealtimePipeline) {
    auto ui_settings = motion_bridge_settings();
    const auto saved_theme = ui_settings.value("ui/theme", "dark").toString();
    if (saved_theme == "dark" || saved_theme == "light") theme_ = saved_theme;
    const auto material = ui_settings.value("ui/windowMaterial", "acrylic").toString();
    if (material == "acrylic" || material == "mica" || material == "none") window_material_ = material;
    display_scale_percent_ = normalize_ui_scale_percent(ui_settings.value("ui/displayScalePercent", 0).toInt());
    auto_check_updates_ = ui_settings.value("ui/autoCheckUpdates", true).toBool();
    pipeline_->moveToThread(&realtime_thread_);
    connect(pipeline_, &RealtimePipeline::development_capture_changed, this,
        [this](bool enabled, const QString& name, const QString& status) {
            development_capture_enabled_ = enabled; development_experiment_name_ = name;
            development_capture_status_ = status; emit settingsChanged();
        });
    connect(&realtime_thread_, &QThread::finished, pipeline_, &QObject::deleteLater);
    connect(pipeline_, &RealtimePipeline::runtime_diagnostics_changed, this, [this](const QVariantMap& values) {
        runtime_diagnostics_ = values;
        emit runtimeDiagnosticsChanged();
    });
    connect(pipeline_, &RealtimePipeline::snapshot_ready, this, [this](const QString& state, const QString& action, const QVariantList& raw, const QVariantList& device, const QVariantList& preferred_travel_statuses) {
        motion_state_ = state; action_name_ = action; raw_axes_ = raw; device_axes_ = device;
        axis_travel_statuses_ = preferred_travel_statuses;
        emit snapshotChanged();
    });
    connect(pipeline_, &RealtimePipeline::stream_status_changed, this, [this](const bool connected) {
        stream_connected_ = connected; emit statusChanged();
    });
    connect(pipeline_, &RealtimePipeline::output_status_changed, this, [this](const QString& status, const bool armed, const bool connecting, const QString& mode) {
        output_status_ = status; armed_ = armed; output_connecting_ = connecting; output_mode_ = mode; emit statusChanged();
    });
    connect(pipeline_, &RealtimePipeline::connection_settings_changed, this, [this](const QString& usb_port, const QString& wifi_host, const int wifi_port, const QString& intiface_url, const bool auto_reconnect) {
        usb_port_ = usb_port; wifi_host_ = wifi_host; wifi_port_ = wifi_port; intiface_url_ = intiface_url; auto_reconnect_ = auto_reconnect; emit settingsChanged();
    });
    connect(pipeline_, &RealtimePipeline::axis_gains_changed, this, [this](const QVariantList& gains) { axis_gains_ = gains; emit settingsChanged(); });
    connect(pipeline_, &RealtimePipeline::axis_ranges_changed, this, [this](const QVariantList& minimums, const QVariantList& maximums) {
        axis_minimums_ = minimums;
        axis_maximums_ = maximums;
        emit settingsChanged();
    });
    connect(pipeline_, &RealtimePipeline::axis_travel_preferences_changed, this, [this](const QVariantList& preferences) {
        axis_travel_preferences_ = preferences;
        emit settingsChanged();
    });
    connect(pipeline_, &RealtimePipeline::contact_settings_changed, this,
        [this](const bool safety_distance_enabled, const double safety_distance_cm,
               const bool rotation_flip_guard_enabled, const double rotation_flip_guard_threshold_deg,
               const bool axial_span_override_enabled, const double axial_span_override_cm) {
        safety_distance_enabled_ = safety_distance_enabled;
        safety_distance_cm_ = safety_distance_cm;
        rotation_flip_guard_enabled_ = rotation_flip_guard_enabled;
        rotation_flip_guard_threshold_deg_ = rotation_flip_guard_threshold_deg;
        axial_span_override_enabled_ = axial_span_override_enabled;
        axial_span_override_cm_ = axial_span_override_cm;
        emit settingsChanged();
    });
    connect(pipeline_, &RealtimePipeline::contact_routing_changed,this,[this](const QVariantMap& values) {
        contact_routing_=values;emit settingsChanged();
    });
    connect(pipeline_, &RealtimePipeline::contact_routing_status_changed,this,[this](const QVariantMap& values) {
        contact_routing_status_=values;emit snapshotChanged();
    });
    connect(pipeline_, &RealtimePipeline::output_processing_settings_changed, this,
        [this](const int rate_hz, const bool intiface_target_time_automatic,
               const int intiface_target_time_ms, const bool soft_start_enabled,
               const int soft_start_duration_ms, const double output_smoothing,
               const QVariantList& axis_output_settings) {
            output_rate_hz_ = rate_hz;
            intiface_target_time_automatic_ = intiface_target_time_automatic;
            intiface_target_time_ms_ = intiface_target_time_ms;
            soft_start_enabled_ = soft_start_enabled;
            soft_start_duration_ms_ = soft_start_duration_ms;
            output_smoothing_ = output_smoothing;
            axis_output_settings_ = axis_output_settings;
            emit settingsChanged();
        });
    connect(pipeline_, &RealtimePipeline::reference_participants_changed, this, [this](const QVariantList& references) {
        reference_participants_ = references;
        emit participantChoicesChanged();
    });
    connect(pipeline_, &RealtimePipeline::reference_participant_changed, this, [this](const QString& reference) {
        reference_participant_ = reference;
        emit settingsChanged();
    });
    connect(pipeline_, &RealtimePipeline::theme_changed, this, [this](const QString& theme) { theme_ = theme; emit themeChanged(); });
    usb_scan_timer_.setInterval(1500);
    connect(&usb_scan_timer_, &QTimer::timeout, this, &MotionBridgeController::refresh_usb_ports);
    refresh_usb_ports();
    usb_scan_timer_.start();
    realtime_thread_.start(QThread::HighPriority);
    QMetaObject::invokeMethod(pipeline_, "start", Qt::QueuedConnection);
    if (auto_check_updates_) {
        QTimer::singleShot(1200, this, &MotionBridgeController::check_for_updates);
    }
}

MotionBridgeController::~MotionBridgeController() {
    shutdown();
}

void MotionBridgeController::shutdown() {
    usb_scan_timer_.stop();
    if (pipeline_ != nullptr && realtime_thread_.isRunning()) {
        QMetaObject::invokeMethod(pipeline_, "stop", Qt::QueuedConnection);
        realtime_thread_.quit();
        if (!realtime_thread_.wait(1500)) {
            realtime_thread_.terminate();
            realtime_thread_.wait(300);
        }
    }
    pipeline_ = nullptr;
}

bool MotionBridgeController::stream_connected() const { return stream_connected_; }
QString MotionBridgeController::output_status() const { return output_status_; }
QString MotionBridgeController::motion_state() const { return motion_state_; }
QString MotionBridgeController::action_name() const { return action_name_; }
QVariantList MotionBridgeController::raw_axes() const { return raw_axes_; }
QVariantList MotionBridgeController::device_axes() const { return device_axes_; }
bool MotionBridgeController::armed() const { return armed_; }
bool MotionBridgeController::output_connecting() const { return output_connecting_; }
QString MotionBridgeController::output_mode() const { return output_mode_; }
QString MotionBridgeController::usb_port() const { return usb_port_; }
QString MotionBridgeController::wifi_host() const { return wifi_host_; }
int MotionBridgeController::wifi_port() const { return wifi_port_; }
QString MotionBridgeController::intiface_url() const { return intiface_url_; }
bool MotionBridgeController::auto_reconnect() const { return auto_reconnect_; }
QVariantList MotionBridgeController::axis_gains() const { return axis_gains_; }
QVariantList MotionBridgeController::axis_minimums() const { return axis_minimums_; }
QVariantList MotionBridgeController::axis_maximums() const { return axis_maximums_; }
QVariantList MotionBridgeController::axis_travel_preferences() const { return axis_travel_preferences_; }
QVariantList MotionBridgeController::axis_travel_statuses() const { return axis_travel_statuses_; }
bool MotionBridgeController::safety_distance_enabled() const { return safety_distance_enabled_; }
double MotionBridgeController::safety_distance_cm() const { return safety_distance_cm_; }
int MotionBridgeController::output_rate_hz() const { return output_rate_hz_; }
bool MotionBridgeController::intiface_target_time_automatic() const { return intiface_target_time_automatic_; }
int MotionBridgeController::intiface_target_time_ms() const { return intiface_target_time_ms_; }
bool MotionBridgeController::soft_start_enabled() const { return soft_start_enabled_; }
int MotionBridgeController::soft_start_duration_ms() const { return soft_start_duration_ms_; }
QVariantList MotionBridgeController::axis_output_settings() const { return axis_output_settings_; }
QVariantList MotionBridgeController::reference_participants() const { return reference_participants_; }
QString MotionBridgeController::reference_participant() const { return reference_participant_; }
QStringList MotionBridgeController::usb_ports() const { return usb_ports_; }
QString MotionBridgeController::theme() const { return theme_; }
int MotionBridgeController::display_scale_percent() const { return display_scale_percent_; }
QString MotionBridgeController::application_version() const { return QStringLiteral("v") + QStringLiteral(MOTION_BRIDGE_VERSION); }
bool MotionBridgeController::update_check_in_progress() const { return update_check_in_progress_; }
bool MotionBridgeController::update_available() const { return update_available_; }
QString MotionBridgeController::update_status() const {
    switch (update_state_) {
    case UpdateCheckState::Idle:
        return tr("Not checked yet");
    case UpdateCheckState::Checking:
        return tr("Checking for updates");
    case UpdateCheckState::Available:
        return tr("Update available: %1").arg(latest_version_);
    case UpdateCheckState::UpToDate:
        return tr("Up to date: %1").arg(application_version());
    case UpdateCheckState::NoRelease:
        return tr("No published releases yet");
    case UpdateCheckState::Timeout:
        return tr("Update check timed out");
    case UpdateCheckState::RateLimited:
        return tr("GitHub rate limit reached. Try again later.");
    case UpdateCheckState::NetworkError:
        return tr("Could not reach GitHub");
    case UpdateCheckState::InvalidData:
        return tr("Update information is invalid");
    }
    return {};
}
QString MotionBridgeController::update_url() const { return update_url_; }

void MotionBridgeController::set_runtime_diagnostics_enabled(bool enabled) {
    QMetaObject::invokeMethod(pipeline_, "set_runtime_diagnostics_enabled", Qt::QueuedConnection, Q_ARG(bool, enabled));
}
void MotionBridgeController::set_armed(const bool armed) { QMetaObject::invokeMethod(pipeline_, "set_armed", Qt::QueuedConnection, Q_ARG(bool, armed)); }
void MotionBridgeController::set_contact_routing(const QVariantMap& changes) {
    QMetaObject::invokeMethod(pipeline_,"set_contact_routing",Qt::QueuedConnection,Q_ARG(QVariantMap,changes));
}
void MotionBridgeController::emergency_stop() { QMetaObject::invokeMethod(pipeline_, "emergency_stop", Qt::QueuedConnection); }
void MotionBridgeController::set_output_mode(const QString& mode) { QMetaObject::invokeMethod(pipeline_, "set_output_mode", Qt::QueuedConnection, Q_ARG(QString, mode)); }
void MotionBridgeController::set_usb_port(const QString& port) { QMetaObject::invokeMethod(pipeline_, "set_usb_port", Qt::QueuedConnection, Q_ARG(QString, port)); }
void MotionBridgeController::set_wifi_endpoint(const QString& host, const int port) { QMetaObject::invokeMethod(pipeline_, "set_wifi_endpoint", Qt::QueuedConnection, Q_ARG(QString, host), Q_ARG(int, port)); }
void MotionBridgeController::set_intiface_url(const QString& url) { QMetaObject::invokeMethod(pipeline_, "set_intiface_url", Qt::QueuedConnection, Q_ARG(QString, url)); }
void MotionBridgeController::set_auto_reconnect(const bool enabled) { QMetaObject::invokeMethod(pipeline_, "set_auto_reconnect", Qt::QueuedConnection, Q_ARG(bool, enabled)); }
void MotionBridgeController::set_intiface_target_time_automatic(const bool automatic) { QMetaObject::invokeMethod(pipeline_, "set_intiface_target_time_automatic", Qt::QueuedConnection, Q_ARG(bool, automatic)); }
void MotionBridgeController::set_intiface_target_time_ms(const int duration_ms) { QMetaObject::invokeMethod(pipeline_, "set_intiface_target_time_ms", Qt::QueuedConnection, Q_ARG(int, duration_ms)); }
void MotionBridgeController::set_axis_gain(const int axis, const double value) { QMetaObject::invokeMethod(pipeline_, "set_axis_gain", Qt::QueuedConnection, Q_ARG(int, axis), Q_ARG(double, value)); }
void MotionBridgeController::set_axis_offset(const int axis, const double offset) { QMetaObject::invokeMethod(pipeline_, "set_axis_offset", Qt::QueuedConnection, Q_ARG(int, axis), Q_ARG(double, offset)); }
void MotionBridgeController::set_axis_inverted(const int axis, const bool inverted) { QMetaObject::invokeMethod(pipeline_, "set_axis_inverted", Qt::QueuedConnection, Q_ARG(int, axis), Q_ARG(bool, inverted)); }
void MotionBridgeController::set_axis_range(const int axis, const double minimum, const double maximum) { QMetaObject::invokeMethod(pipeline_, "set_axis_range", Qt::QueuedConnection, Q_ARG(int, axis), Q_ARG(double, minimum), Q_ARG(double, maximum)); }
void MotionBridgeController::set_axis_preferred_travel_enabled(const int axis, const bool enabled) { QMetaObject::invokeMethod(pipeline_, "set_axis_preferred_travel_enabled", Qt::QueuedConnection, Q_ARG(int, axis), Q_ARG(bool, enabled)); }
void MotionBridgeController::set_axis_preferred_travel_range(const int axis, const double minimum_percent, const double maximum_percent) { QMetaObject::invokeMethod(pipeline_, "set_axis_preferred_travel_range", Qt::QueuedConnection, Q_ARG(int, axis), Q_ARG(double, minimum_percent), Q_ARG(double, maximum_percent)); }
void MotionBridgeController::set_l0_dynamic_travel_enabled(const bool enabled) { QMetaObject::invokeMethod(pipeline_, "set_l0_dynamic_travel_enabled", Qt::QueuedConnection, Q_ARG(bool, enabled)); }
void MotionBridgeController::set_l0_dynamic_travel_strength(const double percent) { QMetaObject::invokeMethod(pipeline_, "set_l0_dynamic_travel_strength", Qt::QueuedConnection, Q_ARG(double, percent)); }
void MotionBridgeController::reset_axis_travel_learning(const int axis) { QMetaObject::invokeMethod(pipeline_, "reset_axis_travel_learning", Qt::QueuedConnection, Q_ARG(int, axis)); }
void MotionBridgeController::set_safety_distance_enabled(const bool enabled) { QMetaObject::invokeMethod(pipeline_, "set_safety_distance_enabled", Qt::QueuedConnection, Q_ARG(bool, enabled)); }
void MotionBridgeController::set_safety_distance_cm(const double centimeters) { QMetaObject::invokeMethod(pipeline_, "set_safety_distance_cm", Qt::QueuedConnection, Q_ARG(double, centimeters)); }
void MotionBridgeController::set_rotation_flip_guard_enabled(const bool enabled) { QMetaObject::invokeMethod(pipeline_, "set_rotation_flip_guard_enabled", Qt::QueuedConnection, Q_ARG(bool, enabled)); }
void MotionBridgeController::set_rotation_flip_guard_threshold_deg(const double degrees) { QMetaObject::invokeMethod(pipeline_, "set_rotation_flip_guard_threshold_deg", Qt::QueuedConnection, Q_ARG(double, degrees)); }
void MotionBridgeController::set_axial_span_override_enabled(const bool enabled) { QMetaObject::invokeMethod(pipeline_, "set_axial_span_override_enabled", Qt::QueuedConnection, Q_ARG(bool, enabled)); }
void MotionBridgeController::set_axial_span_override_cm(const double centimeters) { QMetaObject::invokeMethod(pipeline_, "set_axial_span_override_cm", Qt::QueuedConnection, Q_ARG(double, centimeters)); }
void MotionBridgeController::set_output_rate_hz(const int value) { QMetaObject::invokeMethod(pipeline_, "set_output_rate_hz", Qt::QueuedConnection, Q_ARG(int, value)); }
void MotionBridgeController::set_soft_start_enabled(const bool enabled) { QMetaObject::invokeMethod(pipeline_, "set_soft_start_enabled", Qt::QueuedConnection, Q_ARG(bool, enabled)); }
void MotionBridgeController::set_soft_start_duration_ms(const int value) { QMetaObject::invokeMethod(pipeline_, "set_soft_start_duration_ms", Qt::QueuedConnection, Q_ARG(int, value)); }
void MotionBridgeController::set_output_smoothing(const double smoothing) { QMetaObject::invokeMethod(pipeline_, "set_output_smoothing", Qt::QueuedConnection, Q_ARG(double, smoothing)); }
void MotionBridgeController::apply_feel_preset(const QString& preset) { QMetaObject::invokeMethod(pipeline_, "apply_feel_preset", Qt::QueuedConnection, Q_ARG(QString, preset)); }
void MotionBridgeController::set_axis_output_enabled(const int axis, const bool enabled) { QMetaObject::invokeMethod(pipeline_, "set_axis_output_enabled", Qt::QueuedConnection, Q_ARG(int, axis), Q_ARG(bool, enabled)); }
void MotionBridgeController::set_axis_return_position(const int axis, const double value) { QMetaObject::invokeMethod(pipeline_, "set_axis_return_position", Qt::QueuedConnection, Q_ARG(int, axis), Q_ARG(double, value)); }
void MotionBridgeController::set_axis_speed_limit_enabled(const int axis, const bool enabled) { QMetaObject::invokeMethod(pipeline_, "set_axis_speed_limit_enabled", Qt::QueuedConnection, Q_ARG(int, axis), Q_ARG(bool, enabled)); }
void MotionBridgeController::set_axis_speed_limit(const int axis, const double value) { QMetaObject::invokeMethod(pipeline_, "set_axis_speed_limit", Qt::QueuedConnection, Q_ARG(int, axis), Q_ARG(double, value)); }
void MotionBridgeController::set_axis_smart_limit_enabled(const int axis, const bool enabled) { QMetaObject::invokeMethod(pipeline_, "set_axis_smart_limit_enabled", Qt::QueuedConnection, Q_ARG(int, axis), Q_ARG(bool, enabled)); }
void MotionBridgeController::set_axis_smart_limit_input(const int axis, const int input_axis) { QMetaObject::invokeMethod(pipeline_, "set_axis_smart_limit_input", Qt::QueuedConnection, Q_ARG(int, axis), Q_ARG(int, input_axis)); }
void MotionBridgeController::set_axis_smart_limit_mode(const int axis, const QString& mode) { QMetaObject::invokeMethod(pipeline_, "set_axis_smart_limit_mode", Qt::QueuedConnection, Q_ARG(int, axis), Q_ARG(QString, mode)); }
void MotionBridgeController::set_axis_smart_limit_target(const int axis, const double value) { QMetaObject::invokeMethod(pipeline_, "set_axis_smart_limit_target", Qt::QueuedConnection, Q_ARG(int, axis), Q_ARG(double, value)); }
void MotionBridgeController::set_axis_smart_limit_curve(const int axis, const double lower_input, const double lower_factor,
                                                         const double upper_input, const double upper_factor) {
    QMetaObject::invokeMethod(pipeline_, "set_axis_smart_limit_curve", Qt::QueuedConnection,
                              Q_ARG(int, axis), Q_ARG(double, lower_input), Q_ARG(double, lower_factor),
                              Q_ARG(double, upper_input), Q_ARG(double, upper_factor));
}
void MotionBridgeController::set_development_capture(bool enabled, const QString& name) {
    QMetaObject::invokeMethod(pipeline_, "set_development_capture", Qt::QueuedConnection,
        Q_ARG(bool, enabled), Q_ARG(QString, name));
}
void MotionBridgeController::set_reference_participant(const QString& reference) { QMetaObject::invokeMethod(pipeline_, "set_reference_participant", Qt::QueuedConnection, Q_ARG(QString, reference)); }

QVariantMap MotionBridgeController::primary_screen_available_geometry() const {
    const auto* screen = QGuiApplication::primaryScreen();
    const auto area = screen ? screen->availableGeometry() : QRect{};
    return {{"x", area.x()}, {"y", area.y()}, {"width", area.width()}, {"height", area.height()}};
}

void MotionBridgeController::refresh_usb_ports() {
    QStringList ports;
    for (const auto& info : QSerialPortInfo::availablePorts()) {
        const auto name = info.portName().trimmed();
        if (!name.isEmpty() && !ports.contains(name, Qt::CaseInsensitive)) ports.push_back(name);
    }
    std::sort(ports.begin(), ports.end(), [](const QString& left, const QString& right) {
        return QString::localeAwareCompare(left, right) < 0;
    });
    if (ports == usb_ports_) return;
    usb_ports_ = ports;
    emit usbPortsChanged();
}

void MotionBridgeController::set_theme(const QString& theme) {
    QMetaObject::invokeMethod(pipeline_, "set_theme", Qt::QueuedConnection, Q_ARG(QString, theme));
}

void MotionBridgeController::set_window_material(const QString& material) {
    if (material != "acrylic" && material != "mica" && material != "none") return;
    if (material == window_material_) return;
    window_material_ = material;
    auto settings = motion_bridge_settings();
    settings.setValue("ui/windowMaterial", material);
    emit windowMaterialChanged();
}

void MotionBridgeController::set_display_scale_percent(const int percent) {
    const auto normalized = normalize_ui_scale_percent(percent);
    if (display_scale_percent_ == normalized) return;
    display_scale_percent_ = normalized;
    auto settings = motion_bridge_settings();
    settings.setValue("ui/displayScalePercent", display_scale_percent_);
    settings.sync();
    emit settingsChanged();
}

void MotionBridgeController::set_auto_check_updates(const bool enabled) {
    if (auto_check_updates_ == enabled) return;
    auto_check_updates_ = enabled;
    auto ui_settings = motion_bridge_settings();
    ui_settings.setValue("ui/autoCheckUpdates", auto_check_updates_);
    ui_settings.sync();
    emit settingsChanged();
}

void MotionBridgeController::refresh_translations() {
    QMetaObject::invokeMethod(pipeline_, "refresh_translations", Qt::QueuedConnection);
    emit updateStatusChanged();
}

void MotionBridgeController::finish_update_check(const UpdateCheckState state) {
    update_check_in_progress_ = false;
    update_state_ = state;
    emit updateStatusChanged();
}

void MotionBridgeController::apply_release_tag(const QString& tag, const QString& release_url) {
    const auto trimmed_tag = tag.trimmed();
    const auto current = motion_bridge::parse_release_version(application_version().toStdString());
    const auto latest = motion_bridge::parse_release_version(trimmed_tag.toStdString());
    if (!current || !latest) {
        finish_update_check(UpdateCheckState::InvalidData);
        return;
    }

    latest_version_ = trimmed_tag.startsWith(u'v', Qt::CaseInsensitive) ? trimmed_tag : QStringLiteral("v") + trimmed_tag;
    if (release_url.startsWith(QStringLiteral("https://github.com/Huarch/MotionBridge/releases/"))) {
        update_url_ = release_url;
    } else {
        update_url_ = QStringLiteral("https://github.com/Huarch/MotionBridge/releases/tag/") + trimmed_tag;
    }
    update_available_ = *latest > *current;
    finish_update_check(update_available_ ? UpdateCheckState::Available : UpdateCheckState::UpToDate);
}

void MotionBridgeController::check_for_updates() {
    if (update_check_in_progress_) return;

    update_check_in_progress_ = true;
    update_available_ = false;
    latest_version_.clear();
    update_state_ = UpdateCheckState::Checking;
    update_url_ = kLatestReleasePage;
    emit updateStatusChanged();

    // Prefer HEAD on /releases/latest with manual redirect to avoid the
    // 60 req/hr unauthenticated GitHub REST API rate limit.
    QNetworkRequest request(QUrl{kLatestReleasePage});
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("MotionBridge/") + QStringLiteral(MOTION_BRIDGE_VERSION));
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    request.setTransferTimeout(5000);
    auto* reply = update_network_.head(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        const auto error = reply->error();
        const int http_status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto redirect = reply->attribute(QNetworkRequest::RedirectionTargetAttribute).toUrl();
        const auto raw_location = QString::fromUtf8(reply->rawHeader("Location")).trimmed();
        reply->deleteLater();

        const QString location = redirect.isValid() ? redirect.toString() : raw_location;
        if (http_status >= 300 && http_status < 400 && !location.isEmpty()) {
            if (const auto tag = motion_bridge::extract_release_tag_from_redirect_url(location.toStdString())) {
                const QString resolved_url = location.startsWith(u'/')
                    ? QStringLiteral("https://github.com") + location
                    : location;
                apply_release_tag(QString::fromStdString(*tag), resolved_url);
                return;
            }
            if (location.endsWith(QStringLiteral("/releases")) || location.contains(QStringLiteral("/releases?"))) {
                finish_update_check(UpdateCheckState::NoRelease);
                return;
            }
        }
        if (http_status == 404) {
            finish_update_check(UpdateCheckState::NoRelease);
            return;
        }
        if (error == QNetworkReply::OperationCanceledError || error == QNetworkReply::TimeoutError) {
            finish_update_check(UpdateCheckState::Timeout);
            return;
        }
        check_updates_via_api();
    });
}

void MotionBridgeController::check_updates_via_api() {
    QNetworkRequest request(kLatestReleaseApi);
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("MotionBridge/") + QStringLiteral(MOTION_BRIDGE_VERSION));
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setTransferTimeout(5000);
    auto* reply = update_network_.get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        const auto error = reply->error();
        const int http_status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const auto payload = reply->readAll();
        reply->deleteLater();

        if (http_status == 404) {
            finish_update_check(UpdateCheckState::NoRelease);
            return;
        }
        if (http_status == 403 || http_status == 429) {
            finish_update_check(UpdateCheckState::RateLimited);
            return;
        }
        if (error == QNetworkReply::OperationCanceledError || error == QNetworkReply::TimeoutError) {
            finish_update_check(UpdateCheckState::Timeout);
            return;
        }
        if (error != QNetworkReply::NoError) {
            finish_update_check(UpdateCheckState::NetworkError);
            return;
        }

        const auto document = QJsonDocument::fromJson(payload);
        const auto release = document.object();
        apply_release_tag(release.value("tag_name").toString(), release.value("html_url").toString());
    });
}
