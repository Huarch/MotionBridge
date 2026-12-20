#pragma once

#include "realtime_pipeline.hpp"

#include <QObject>
#include <QNetworkAccessManager>
#include <QThread>
#include <QTimer>
#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

class MotionBridgeController final : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool streamConnected READ stream_connected NOTIFY statusChanged)
    Q_PROPERTY(QString outputStatus READ output_status NOTIFY statusChanged)
    Q_PROPERTY(QString motionState READ motion_state NOTIFY snapshotChanged)
    Q_PROPERTY(QString actionName READ action_name NOTIFY snapshotChanged)
    Q_PROPERTY(QVariantMap runtimeDiagnostics READ runtime_diagnostics NOTIFY runtimeDiagnosticsChanged)
    Q_PROPERTY(QVariantList rawAxes READ raw_axes NOTIFY snapshotChanged)
    Q_PROPERTY(QVariantList deviceAxes READ device_axes NOTIFY snapshotChanged)
    Q_PROPERTY(bool armed READ armed NOTIFY statusChanged)
    Q_PROPERTY(bool outputConnecting READ output_connecting NOTIFY statusChanged)
    Q_PROPERTY(QString outputMode READ output_mode NOTIFY statusChanged)
    Q_PROPERTY(bool developmentCaptureEnabled READ development_capture_enabled NOTIFY settingsChanged)
    Q_PROPERTY(QString developmentExperimentName READ development_experiment_name NOTIFY settingsChanged)
    Q_PROPERTY(QString developmentCaptureStatus READ development_capture_status NOTIFY settingsChanged)
    Q_PROPERTY(QString usbPort READ usb_port NOTIFY settingsChanged)
    Q_PROPERTY(QString wifiHost READ wifi_host NOTIFY settingsChanged)
    Q_PROPERTY(int wifiPort READ wifi_port NOTIFY settingsChanged)
    Q_PROPERTY(QString intifaceUrl READ intiface_url NOTIFY settingsChanged)
    Q_PROPERTY(bool autoReconnect READ auto_reconnect NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList axisGains READ axis_gains NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList axisMinimums READ axis_minimums NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList axisMaximums READ axis_maximums NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList axisTravelPreferences READ axis_travel_preferences NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList axisTravelStatuses READ axis_travel_statuses NOTIFY snapshotChanged)
    Q_PROPERTY(bool safetyDistanceEnabled READ safety_distance_enabled NOTIFY settingsChanged)
    Q_PROPERTY(double safetyDistanceCm READ safety_distance_cm NOTIFY settingsChanged)
    Q_PROPERTY(bool rotationFlipGuardEnabled READ rotation_flip_guard_enabled NOTIFY settingsChanged)
    Q_PROPERTY(double rotationFlipGuardThresholdDeg READ rotation_flip_guard_threshold_deg NOTIFY settingsChanged)
    Q_PROPERTY(bool axialSpanOverrideEnabled READ axial_span_override_enabled NOTIFY settingsChanged)
    Q_PROPERTY(double axialSpanOverrideCm READ axial_span_override_cm NOTIFY settingsChanged)
    Q_PROPERTY(int outputRateHz READ output_rate_hz NOTIFY settingsChanged)
    Q_PROPERTY(bool intifaceTargetTimeAutomatic READ intiface_target_time_automatic NOTIFY settingsChanged)
    Q_PROPERTY(int intifaceTargetTimeMs READ intiface_target_time_ms NOTIFY settingsChanged)
    Q_PROPERTY(bool softStartEnabled READ soft_start_enabled NOTIFY settingsChanged)
    Q_PROPERTY(int softStartDurationMs READ soft_start_duration_ms NOTIFY settingsChanged)
    Q_PROPERTY(double outputSmoothing READ output_smoothing NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList axisOutputSettings READ axis_output_settings NOTIFY settingsChanged)
    Q_PROPERTY(QVariantList referenceParticipants READ reference_participants NOTIFY participantChoicesChanged)
    Q_PROPERTY(QString referenceParticipant READ reference_participant NOTIFY settingsChanged)
    Q_PROPERTY(QVariantMap contactRouting READ contact_routing NOTIFY settingsChanged)
    Q_PROPERTY(QVariantMap contactRoutingStatus READ contact_routing_status NOTIFY snapshotChanged)
    Q_PROPERTY(QStringList usbPorts READ usb_ports NOTIFY usbPortsChanged)
    Q_PROPERTY(QString theme READ theme NOTIFY themeChanged)
    Q_PROPERTY(QString windowMaterial READ window_material NOTIFY windowMaterialChanged)
    Q_PROPERTY(int displayScalePercent READ display_scale_percent NOTIFY settingsChanged)
    Q_PROPERTY(QString applicationVersion READ application_version CONSTANT)
    Q_PROPERTY(bool autoCheckUpdates READ auto_check_updates NOTIFY settingsChanged)
    Q_PROPERTY(bool updateCheckInProgress READ update_check_in_progress NOTIFY updateStatusChanged)
    Q_PROPERTY(bool updateAvailable READ update_available NOTIFY updateStatusChanged)
    Q_PROPERTY(QString updateStatus READ update_status NOTIFY updateStatusChanged)
    Q_PROPERTY(QString updateUrl READ update_url NOTIFY updateStatusChanged)

public:
    bool development_capture_enabled() const { return development_capture_enabled_; }
    QString development_experiment_name() const { return development_experiment_name_; }
    QString development_capture_status() const { return development_capture_status_; }
    Q_INVOKABLE void set_development_capture(bool enabled, const QString& name);
    explicit MotionBridgeController(QObject* parent = nullptr);
    ~MotionBridgeController() override;

    [[nodiscard]] bool stream_connected() const;
    [[nodiscard]] QString output_status() const;
    [[nodiscard]] QString motion_state() const;
    [[nodiscard]] QString action_name() const;
    [[nodiscard]] QVariantMap runtime_diagnostics() const { return runtime_diagnostics_; }
    [[nodiscard]] QVariantList raw_axes() const;
    [[nodiscard]] QVariantList device_axes() const;
    [[nodiscard]] bool armed() const;
    [[nodiscard]] bool output_connecting() const;
    [[nodiscard]] QString output_mode() const;
    [[nodiscard]] QString usb_port() const;
    [[nodiscard]] QString wifi_host() const;
    [[nodiscard]] int wifi_port() const;
    [[nodiscard]] QString intiface_url() const;
    [[nodiscard]] bool auto_reconnect() const;
    [[nodiscard]] QVariantList axis_gains() const;
    [[nodiscard]] QVariantList axis_minimums() const;
    [[nodiscard]] QVariantList axis_maximums() const;
    [[nodiscard]] QVariantList axis_travel_preferences() const;
    [[nodiscard]] QVariantList axis_travel_statuses() const;
    [[nodiscard]] bool safety_distance_enabled() const;
    [[nodiscard]] double safety_distance_cm() const;
    [[nodiscard]] bool rotation_flip_guard_enabled() const { return rotation_flip_guard_enabled_; }
    [[nodiscard]] double rotation_flip_guard_threshold_deg() const { return rotation_flip_guard_threshold_deg_; }
    [[nodiscard]] bool axial_span_override_enabled() const { return axial_span_override_enabled_; }
    [[nodiscard]] double axial_span_override_cm() const { return axial_span_override_cm_; }
    [[nodiscard]] int output_rate_hz() const;
    [[nodiscard]] bool intiface_target_time_automatic() const;
    [[nodiscard]] int intiface_target_time_ms() const;
    [[nodiscard]] bool soft_start_enabled() const;
    [[nodiscard]] int soft_start_duration_ms() const;
    [[nodiscard]] double output_smoothing() const { return output_smoothing_; }
    [[nodiscard]] QVariantList axis_output_settings() const;
    [[nodiscard]] QVariantList reference_participants() const;
    [[nodiscard]] QString reference_participant() const;
    [[nodiscard]] QVariantMap contact_routing() const {return contact_routing_;}
    [[nodiscard]] QVariantMap contact_routing_status() const {return contact_routing_status_;}
    [[nodiscard]] QStringList usb_ports() const;
    [[nodiscard]] QString theme() const;
    [[nodiscard]] QString window_material() const { return window_material_; }
    [[nodiscard]] int display_scale_percent() const;
    [[nodiscard]] QString application_version() const;
    [[nodiscard]] bool auto_check_updates() const { return auto_check_updates_; }
    [[nodiscard]] bool update_check_in_progress() const;
    [[nodiscard]] bool update_available() const;
    [[nodiscard]] QString update_status() const;
    [[nodiscard]] QString update_url() const;

    Q_INVOKABLE void set_runtime_diagnostics_enabled(bool enabled);
    Q_INVOKABLE void set_armed(bool armed);
    Q_INVOKABLE void emergency_stop();
    Q_INVOKABLE void set_output_mode(const QString& mode);
    Q_INVOKABLE void set_usb_port(const QString& port);
    Q_INVOKABLE void set_wifi_endpoint(const QString& host, int port);
    Q_INVOKABLE void set_intiface_url(const QString& url);
    Q_INVOKABLE void set_auto_reconnect(bool enabled);
    Q_INVOKABLE void set_intiface_target_time_automatic(bool automatic);
    Q_INVOKABLE void set_intiface_target_time_ms(int duration_ms);
    Q_INVOKABLE void set_axis_gain(int axis, double value);
    Q_INVOKABLE void set_axis_offset(int axis, double offset);
    Q_INVOKABLE void set_axis_inverted(int axis, bool inverted);
    Q_INVOKABLE void set_axis_range(int axis, double minimum, double maximum);
    Q_INVOKABLE void set_axis_preferred_travel_enabled(int axis, bool enabled);
    Q_INVOKABLE void set_axis_preferred_travel_range(int axis, double minimum_percent, double maximum_percent);
    Q_INVOKABLE void set_l0_dynamic_travel_enabled(bool enabled);
    Q_INVOKABLE void set_l0_dynamic_travel_strength(double percent);
    Q_INVOKABLE void reset_axis_travel_learning(int axis);
    Q_INVOKABLE void set_safety_distance_enabled(bool enabled);
    Q_INVOKABLE void set_safety_distance_cm(double centimeters);
    Q_INVOKABLE void set_rotation_flip_guard_enabled(bool enabled);
    Q_INVOKABLE void set_rotation_flip_guard_threshold_deg(double degrees);
    Q_INVOKABLE void set_axial_span_override_enabled(bool enabled);
    Q_INVOKABLE void set_axial_span_override_cm(double centimeters);
    Q_INVOKABLE void set_output_rate_hz(int value);
    Q_INVOKABLE void set_soft_start_enabled(bool enabled);
    Q_INVOKABLE void set_soft_start_duration_ms(int value);
    Q_INVOKABLE void set_output_smoothing(double smoothing);
    Q_INVOKABLE void apply_feel_preset(const QString& preset);
    Q_INVOKABLE void set_axis_output_enabled(int axis, bool enabled);
    Q_INVOKABLE void set_axis_return_position(int axis, double value);
    Q_INVOKABLE void set_axis_speed_limit_enabled(int axis, bool enabled);
    Q_INVOKABLE void set_axis_speed_limit(int axis, double value);
    Q_INVOKABLE void set_axis_smart_limit_enabled(int axis, bool enabled);
    Q_INVOKABLE void set_axis_smart_limit_input(int axis, int input_axis);
    Q_INVOKABLE void set_axis_smart_limit_mode(int axis, const QString& mode);
    Q_INVOKABLE void set_axis_smart_limit_target(int axis, double value);
    Q_INVOKABLE void set_axis_smart_limit_curve(int axis, double lower_input, double lower_factor,
                                                double upper_input, double upper_factor);
    Q_INVOKABLE void refresh_usb_ports();
    Q_INVOKABLE void set_theme(const QString& theme);
    Q_INVOKABLE void set_window_material(const QString& material);
    Q_INVOKABLE void set_reference_participant(const QString& reference);
    Q_INVOKABLE void set_contact_routing(const QVariantMap& changes);
    Q_INVOKABLE void set_display_scale_percent(int percent);
    Q_INVOKABLE void set_auto_check_updates(bool enabled);
    Q_INVOKABLE void check_for_updates();
    void refresh_translations();
    void shutdown();
    Q_INVOKABLE QVariantMap primary_screen_available_geometry() const;

signals:
    void runtimeDiagnosticsChanged();
    void snapshotChanged();
    void statusChanged();
    void settingsChanged();
    void usbPortsChanged();
    void themeChanged();
    void windowMaterialChanged();
    void participantChoicesChanged();
    void updateStatusChanged();

private:
    QThread realtime_thread_;
    RealtimePipeline* pipeline_{};
    bool stream_connected_{};
    QString output_status_{tr("Output disarmed")};
    QString motion_state_{"idle"};
    QString action_name_;
    QVariantList raw_axes_{0.5, 0.5, 0.5, 0.5, 0.5, 0.5};
    QVariantList device_axes_{0.5, 0.5, 0.5, 0.5, 0.5, 0.5};
    QString output_mode_{"none"};
    bool armed_{};
    bool output_connecting_{};
    QString usb_port_;
    QString wifi_host_{"tcode.local"};
    int wifi_port_{8000};
    QString intiface_url_{"ws://127.0.0.1:12345"};
    bool auto_reconnect_{true};
    QVariantList axis_gains_{1.0, 1.0, 1.0, 1.0, 1.0, 1.0};
    QVariantList axis_minimums_{0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
    QVariantList axis_maximums_{1.0, 1.0, 1.0, 1.0, 1.0, 1.0};
    QVariantList axis_travel_preferences_;
    QVariantList axis_travel_statuses_;
    bool safety_distance_enabled_{};
    double safety_distance_cm_{10.0};
    bool rotation_flip_guard_enabled_{true};
    double rotation_flip_guard_threshold_deg_{60.0};
    bool axial_span_override_enabled_{};
    double axial_span_override_cm_{18.0};
    int output_rate_hz_{50};
    bool intiface_target_time_automatic_{true};
    int intiface_target_time_ms_{50};
    bool soft_start_enabled_{true};
    int soft_start_duration_ms_{600};
    double output_smoothing_{};
    QVariantList axis_output_settings_;
    QVariantList reference_participants_;
    QString reference_participant_;
    QVariantMap runtime_diagnostics_;
    QVariantMap contact_routing_, contact_routing_status_;
    QStringList usb_ports_;
    QTimer usb_scan_timer_;
    QString theme_{"dark"};
    bool development_capture_enabled_{};
    QString development_experiment_name_, development_capture_status_;
    QString window_material_{"acrylic"};
    int display_scale_percent_{};
    enum class UpdateCheckState {
        Idle,
        Checking,
        UpToDate,
        Available,
        NoRelease,
        Timeout,
        RateLimited,
        NetworkError,
        InvalidData,
    };
    void check_updates_via_api();
    void apply_release_tag(const QString& tag, const QString& release_url);
    void finish_update_check(UpdateCheckState state);

    QNetworkAccessManager update_network_;
    bool auto_check_updates_{true};
    bool update_check_in_progress_{};
    bool update_available_{};
    UpdateCheckState update_state_{UpdateCheckState::Idle};
    QString latest_version_;
    QString update_url_{"https://github.com/Huarch/MotionBridge/releases/latest"};
};
