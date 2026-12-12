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
    std::cout << "Development capture lifecycle and original-packet preservation passed\n";
}
