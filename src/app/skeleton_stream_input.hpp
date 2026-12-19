#pragma once

#include "motion_bridge/functional_target_selector.hpp"
#include "motion_bridge/types.hpp"
#include "development_capture.hpp"

#include <QFileSystemWatcher>
#include <QFile>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QObject>
#include <QTimer>

#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <optional>

class SkeletonStreamInput final : public QObject {
    Q_OBJECT

public:
    explicit SkeletonStreamInput(QObject* parent = nullptr);

    void set_pipe_name(const QString& name);
    void set_spool_path(const QString& path);
    void set_discovery_root(const QString& path);
    void set_auto_discovery(bool enabled);
    void set_reference_participant(const QString& reference);
    [[nodiscard]] QString spool_path() const;
    void start();
    void stop();
    void set_development_capture(bool enabled, const QString& name, const QString& root, const QString& settings) {
        capture_.configure(enabled, name, root, settings); emit development_capture_status(capture_.status());
    }
    void finish_development_capture() { capture_.finish(); }

signals:
    void development_capture_status(const QString& status);
    void frame_ready(motion_bridge::MotionFrame frame);
    void connection_changed(bool connected, const QString& detail);
    void active_spool_path_changed(const QString& path);

private slots:
    void read_appended();
    void emit_pending_frame();
    void discover_streams();
    void accept_pipe_client();
    void read_pipe_data();
    void handle_pipe_disconnected();

private:
    DevelopmentCapture capture_;
    void start_pipe_server();
    void watch_current_path();
    void consume_line(const QByteArray& line);
    void consume_motion_frame(const QJsonObject& packet);
    void consume_frame_end(const QJsonObject& packet);
    void reset_pending_frame();
    void record_valid_frame(const motion_bridge::MotionFrame& frame);
    void publish_freshness();
    void publish_connection(bool connected, const QString& detail);

    QFileSystemWatcher* watcher_{};
    QFile* stream_file_{};
    QLocalServer* pipe_server_{};
    QLocalSocket* pipe_client_{};
    QString pipe_name_{QStringLiteral("MotionBridge.SkeletonStream.v1")};
    QByteArray pipe_partial_line_;
    bool pipe_discarding_oversized_line_{};
    // QFileSystemWatcher is a prompt wake-up hint. The low-cost polling timer is
    // the reliable path because UE4SS can keep an append-only file open and some
    // Windows file-system notifications are coalesced during scene transitions.
    QTimer* poll_timer_{};
    QTimer* coalesce_timer_{};
    QTimer* discovery_timer_{};
    QString spool_path_;
    QString discovery_root_;
    bool auto_discovery_{};
    qint64 offset_{};
    QByteArray partial_line_;
    QByteArray spool_head_fingerprint_;
    bool discarding_oversized_line_{};
    bool initial_sync_pending_{true};
    QElapsedTimer valid_frame_timer_;
    bool valid_frame_seen_{};
    bool connection_known_{};
    bool connected_{};
    QString connection_detail_;
    QString last_frame_detail_;
    QString validation_error_;
    qint64 pending_timestamp_{-1};
    motion_bridge::MotionFrame pending_frame_;
    QStringList pending_confirmed_target_bones_;
    std::vector<QJsonObject> pending_contact_pairs_;
    std::unordered_map<std::string, QJsonObject> pending_geometry_by_participant_;
    std::unordered_set<std::string> pending_seen_keys_;
    std::unordered_set<int> pending_seen_indexes_;
    std::unordered_map<std::string, std::string> pending_participant_slots_;
    std::unordered_map<std::string, std::vector<std::string>> pending_target_bones_by_slot_;
    motion_bridge::FunctionalTargetSelector target_selector_;
    std::string preferred_reference_participant_;
    quint64 sequence_{};
    QString pending_session_id_;
    qint64 pending_frame_sequence_{-1};
    int pending_participant_count_{-1};
    bool pending_explicit_boundary_{};
    QString current_session_id_;
    std::optional<quint64> last_published_sequence_;
};
