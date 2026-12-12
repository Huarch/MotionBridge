#include "development_capture.hpp"
#include <QCoreApplication>
#include <QTemporaryDir>
#include <QDirIterator>
#include <cstdlib>
#include <iostream>

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir temp;
    if (!temp.isValid()) return EXIT_FAILURE;
    DevelopmentCapture capture;
    const auto bone = QByteArray(R"({"type":"skeleton_binary","sessionId":"s","frameSequence":1,"stableKey":"actor-one","trailer":{"participantSlot":"actor:2","catalogId":"ghast","hanimeId":"local-experiment","bindingGeneration":3}})");
    const auto end = QByteArray(R"({"type":"skeleton_frame_end","sessionId":"s","frameSequence":1,"participantCount":1,"state":"active","edition":"playtest-ue5"})");
    const auto feed = [&](const QByteArray& line) { capture.consume(line, QJsonDocument::fromJson(line).object()); };
    feed(bone); feed(end);
    if (!QDir(temp.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).empty()) return EXIT_FAILURE;
    capture.configure(true, "Anya/Ghast:dev", temp.path(), {});
    feed(bone); // A partial frame must not create a recording.
    if (!QDir(temp.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).empty()) return EXIT_FAILURE;
    feed(end); feed(bone); feed(end); capture.finish();
    auto dirs = QDir(temp.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    if (dirs.size() != 1) return EXIT_FAILURE;
    QFile manifest(QDir(temp.path()).filePath(dirs[0] + "/manifest.json"));
    if (!manifest.open(QIODevice::ReadOnly)) return EXIT_FAILURE;
    auto info = QJsonDocument::fromJson(manifest.readAll()).object();
    QFile stream(QDir(temp.path()).filePath(dirs[0] + "/motion.ndjson"));
    if (!stream.open(QIODevice::ReadOnly) || stream.readAll() != (bone + '\n' + end + '\n').repeated(2)
        || info["experimentName"] != "Anya/Ghast:dev" || info["frames"].toInt() != 2
        || !info["closed"].toBool() || info["participants"].toArray().size() != 1) return EXIT_FAILURE;
    capture.configure(true, "second", temp.path(), {});
    // An incomplete boundary is discarded, and disabling never writes it.
    feed(end); capture.configure(false, "second", temp.path(), {}); feed(bone); feed(end);
    if (QDir(temp.path()).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size() != 1) return EXIT_FAILURE;
    capture.configure(true, "", temp.path(), {});
    auto named = QJsonDocument::fromJson(bone).object();
    auto trailer = named["trailer"].toObject();
    trailer["experiment"] = QJsonObject{{"AnimID",1234},{"AnimName","Exact game experiment"}};
    named["trailer"] = trailer;
    feed(QJsonDocument(named).toJson(QJsonDocument::Compact)); feed(end); capture.finish();
    QDirIterator manifests(temp.path(), {"manifest.json"}, QDir::Files, QDirIterator::Subdirectories);
    bool found_name = false;
    while (manifests.hasNext()) {
        QFile file(manifests.next()); file.open(QIODevice::ReadOnly);
        const auto metadata = QJsonDocument::fromJson(file.readAll()).object();
        if (metadata["nameSource"] == "AnimName") found_name = metadata["experimentName"] == "Exact game experiment"
            && metadata["experiment"].toObject()["AnimID"].toInt() == 1234;
    }
    if (!found_name) return EXIT_FAILURE;
    const auto boundary = [](int sequence, const QString& state, const QString& session = "s") {
        return QJsonDocument(QJsonObject{{"type", "skeleton_frame_end"}, {"sessionId", session},
            {"frameSequence", sequence}, {"participantCount", 0}, {"state", state}}).toJson(QJsonDocument::Compact);
    };
    const auto waiting = boundary(2, "waiting");
    const auto read = [](const QString& path) {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
    };
    const auto closed_with = [&](const QString& dir, int active, int boundaries) {
        const auto data = QJsonDocument::fromJson(read(dir + "/manifest.json")).object();
        return data["closed"].toBool() && data["frames"].toInt(-1) == active
            && data["waitingFrames"].toInt(-1) == boundaries;
    };
    const auto root = temp.filePath("boundaries");
    capture.configure(true, {}, root, {});
    feed(waiting);
    if (QDir(root).exists()) return EXIT_FAILURE;
    const auto at = [](QByteArray line, int sequence) {
        return line.replace("\"frameSequence\":1", "\"frameSequence\":" + QByteArray::number(sequence));
    };
    feed(bone); feed(end); feed(waiting); feed(at(bone, 3)); feed(at(end, 3));
    const auto first = capture.status();
    feed(boundary(4, "inactive"));
    if (QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size() != 1
        || !closed_with(first, 2, 1) || read(first + "/motion.ndjson") != bone + '\n' + end + '\n'
            + waiting + '\n' + at(bone, 3) + '\n' + at(end, 3) + '\n') return EXIT_FAILURE;

    feed(bone); feed(end);
    const auto second = capture.status();
    const auto error = QByteArray(end).replace("active", "error");
    feed(at(bone, 2)); feed(at(error, 2));
    feed(boundary(3, "stopped"));
    if (!closed_with(second, 1, 1) || read(second + "/motion.ndjson") != bone + '\n' + end + '\n'
        + at(bone, 2) + '\n' + at(error, 2) + '\n') return EXIT_FAILURE;

    feed(bone); feed(end);
    const auto third = capture.status();
    feed(boundary(2, "waiting", "other"));
    if (!closed_with(third, 1, 0) || read(third + "/motion.ndjson") != bone + '\n' + end + '\n') return EXIT_FAILURE;

    feed(bone); feed(end); feed(waiting); feed(at(bone, 3)); feed(at(end, 3));
    const auto last = capture.status();
    // The earlier isolated wait counts in the manifest, not against the new 250-frame limit.
    for (int i = 0; i < 260; ++i) feed(boundary(i + 4, "waiting"));
    if (!closed_with(last, 2, 251) || read(last + "/motion.ndjson").count('\n') != 255
        || QDir(root).entryList(QDir::Dirs | QDir::NoDotAndDotDot).size() != 4) return EXIT_FAILURE;

    // Public packets carry moving bones inside participants, not in separate packets.
    const auto public_frame = [](int seq, const QString& state) {
        const auto active = state == "active";
        const auto actor = QJsonObject{{"stableKey", "actor-one"}, {"bones", QJsonArray{seq}}};
        return QJsonDocument(QJsonObject{{"schema", "motion-frame/v1"}, {"sessionId", "s"}, {"sequence", seq},
            {"state", state}, {"action", QJsonObject{{"active", active}, {"id", "example"}}},
            {"participants", active ? QJsonArray{actor} : QJsonArray{}}}).toJson(QJsonDocument::Compact);
    };
    feed(public_frame(1, "active")); feed(public_frame(2, "waiting")); feed(public_frame(3, "active"));
    const auto public_dir = capture.status();
    feed(public_frame(4, ""));
    if (!closed_with(public_dir, 2, 1)) return EXIT_FAILURE;
    std::cout << "Development capture lifecycle and original-packet preservation passed\n";
}
