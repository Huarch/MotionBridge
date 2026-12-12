#pragma once

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUuid>
#include <utility>

// Developer evidence only: archive original complete wire frames, without
// modifying the live stream or selecting a different participant.
class DevelopmentCapture final {
public:
    void configure(bool enabled, QString name, QString root, QString settings) {
        finish(); pending_.clear(); actors_ = {}; pending_token_.clear();
        enabled_ = enabled; name_ = name.trimmed(); root_ = root; settings_ = settings;
        status_ = enabled ? QStringLiteral("Waiting for experiment frames") : QStringLiteral("Disabled");
    }
    ~DevelopmentCapture() { finish(); }
    QString status() const { return status_; }
    void consume(const QByteArray& line, const QJsonObject& packet) {
        if (!enabled_) return;
        const auto type = packet.value("type").toString();
        const bool public_frame = packet.value("schema").toString() == "motion-frame/v1";
        if (type != "skeleton_binary" && type != "skeleton_frame_end" && !public_frame) return;
        const auto session = packet.value("sessionId").toString();
        if (file_.isOpen() && session != metadata_.value("sessionId").toString()) finish();
        const auto sequence = packet.value(public_frame ? "sequence" : "frameSequence");
        const auto token = session + ":" + QString::number(sequence.toInteger());
        if (token != pending_token_) { pending_.clear(); actors_ = {}; pending_token_ = token; }
        if (pending_.size() + line.size() > 8 * 1024 * 1024) { pending_.clear(); actors_ = {}; return; }
        pending_ += line; pending_ += '\n';
        if (type == "skeleton_binary") {
            const auto trailer = packet.value("trailer").toObject();
            actors_.append(QJsonObject{{"stableKey",packet.value("stableKey")},
                {"slot",trailer.value("participantSlot")},{"catalogId",trailer.value("catalogId")}});
            pending_action_ = trailer.value("hanimeId").toString();
            pending_asset_ = trailer.value("hanimeAsset").toString();
            pending_experiment_ = trailer.value("experiment").toObject();
            pending_binding_ = trailer.value("bindingGeneration").toInteger();
            return;
        }
        const auto frame = std::exchange(pending_, {});
        auto actors = std::exchange(actors_, {});
        const auto state = packet.value("state").toString();
        // Older public frames can omit state and only declare action.active.
        const bool active = public_frame
            ? (!packet.contains("state") || state == "active") && packet.value("action").toObject().value("active").toBool()
            : state == "active";
        if (!active && state != "waiting" && state != "error") {
            finish(); return;
        }
        const auto count = packet.value("participantCount").toInt(-1);
        if (!public_frame && (count < 0 || count != actors.size())) return;
        if (!active) {
            // A boundary can have no actors. Keep the last active scope for recovery.
            if (!file_.isOpen() || file_.size() >= max_file_bytes) {
                finish(); return;
            }
            if (!append_frame(frame)) return;
            ++waiting_frames_;
            if (++consecutive_waiting_ >= max_waiting_frames) finish();
            return;
        }
        if (public_frame) {
            // Pose samples vary every frame; only identity belongs in the scope.
            for (const auto& participant : packet.value("participants").toArray()) {
                const auto actor = participant.toObject();
                actors.append(QJsonObject{{"stableKey", actor.value("stableKey")},
                    {"slot", actor.value("participantSlot")}, {"catalogId", actor.value("catalogId")}});
            }
            pending_action_ = packet.value("action").toObject().value("id").toString();
            pending_asset_.clear();
            pending_experiment_ = {};
            pending_binding_ = 0;
        }
        consecutive_waiting_ = 0;
        const auto scope = session + ":" + pending_action_ + ":" + QString::number(pending_binding_)
            + ":" + QString::fromUtf8(QJsonDocument(pending_experiment_).toJson(QJsonDocument::Compact))
            + ":" + QString::fromUtf8(QJsonDocument(actors).toJson(QJsonDocument::Compact));
        if (scope != scope_ || (file_.isOpen() && file_.size() >= max_file_bytes)) {
            finish(); scope_ = scope;
            const auto experiment_name = pending_experiment_.value("AnimName").toString();
            const auto stream_label = !experiment_name.isEmpty() ? experiment_name : pending_asset_.isEmpty() ? pending_action_ : pending_asset_;
            auto label = name_.isEmpty() ? stream_label : name_;
            if (label.isEmpty()) label = "experiment";
            auto slug = label.left(64); slug.replace(QRegularExpression("[\\x00-\\x1f\\\\/:*?\"<>|]"), "_");
            directory_ = QDir(root_).filePath(QDateTime::currentDateTimeUtc().toString("yyyyMMdd-HHmmss-zzz")
                + "-" + slug + "-" + QUuid::createUuid().toString(QUuid::Id128).left(8));
            if (!QDir().mkpath(directory_)) { fail("Cannot create capture directory"); return; }
            file_.setFileName(QDir(directory_).filePath("motion.ndjson"));
            if (!file_.open(QIODevice::WriteOnly | QIODevice::NewOnly)) { fail(file_.errorString()); return; }
            metadata_ = QJsonObject{{"schema","motionbridge-dev-capture/v1"},{"experimentName",label},
                {"nameSource",name_.isEmpty()?(!experiment_name.isEmpty()?"AnimName":pending_asset_.isEmpty()?"hanimeId":"hanimeAsset"):"user"},
                {"actionId",pending_action_},{"actionAsset",pending_asset_},
                {"experiment",pending_experiment_},
                {"sessionId",session},{"bindingGeneration",pending_binding_},{"participants",public_frame ? packet.value("participants") : QJsonValue(actors)},
                {"edition",packet.value("edition")},{"runtimeVariant",packet.value("runtimeVariant")},
                {"exporterVersion",packet.value("exporterVersion")},{"stream","motion.ndjson"},
                {"createdUtc",QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs)}};
            if (!settings_.isEmpty()) QFile::copy(settings_, QDir(directory_).filePath("settings.ini"));
            frames_ = waiting_frames_ = 0;
            if (!write_metadata(false)) { fail("Cannot save capture manifest"); return; }
            status_ = directory_;
        }
        if (append_frame(frame)) ++frames_;
    }
    void finish() {
        if (file_.isOpen()) { file_.flush(); file_.close(); write_metadata(true); }
        scope_.clear();
    }
private:
    static constexpr qint64 max_file_bytes = 16 * 1024 * 1024;
    static constexpr int max_waiting_frames = 250;
    bool append_frame(const QByteArray& frame) {
        if (file_.write(frame) != frame.size() || !file_.flush()) { fail(file_.errorString()); return false; }
        return true;
    }
    bool write_metadata(bool complete) {
        metadata_["frames"] = frames_;
        metadata_["waitingFrames"] = waiting_frames_;
        metadata_["closed"] = complete;
        QSaveFile manifest(QDir(directory_).filePath("manifest.json"));
        if (manifest.open(QIODevice::WriteOnly)) {
            const auto data = QJsonDocument(metadata_).toJson(QJsonDocument::Indented);
            return manifest.write(data) == data.size() && manifest.commit();
        }
        return false;
    }
    void fail(const QString& reason) { finish(); enabled_ = false; pending_.clear(); status_ = "Capture error: " + reason; }
    bool enabled_{};
    QString name_, root_, settings_, status_, directory_, scope_, pending_token_, pending_action_, pending_asset_;
    qint64 pending_binding_{}, frames_{}, waiting_frames_{};
    int consecutive_waiting_{};
    QByteArray pending_;
    QJsonArray actors_;
    QJsonObject metadata_;
    QJsonObject pending_experiment_;
    QFile file_;
};
