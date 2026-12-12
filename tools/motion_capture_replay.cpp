// Feed archived wire packets through the production parser/router/engine.
// This executable intentionally has no GUI, user settings or device transport.
#include "fallen_doll_input.hpp"
#include "motion_bridge/contact_router.hpp"
#include "motion_bridge/motion_engine.hpp"
#include <QCoreApplication>
#include <QCommandLineParser>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QTemporaryDir>
#include <iostream>

using namespace motion_bridge;
int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QCommandLineParser options;
    options.setApplicationDescription("Offline motion analysis; no hardware output. JSON lines are written to stdout.");
    options.addHelpOption(); options.addPositionalArgument("stream", "Recorded motion.ndjson");
    options.addOption({"reference", "Reference actor slot or stable key (default: automatic lock)", "actor"});
    options.addOption({"archive-root", "Also preserve this raw recording and a manifest in this directory", "directory"});
    options.addOption({"name", "Experiment name when archiving", "name"});
    options.process(app);
    if (options.positionalArguments().size() != 1) options.showHelp(2);
    QFile source(options.positionalArguments().front());
    if (!source.open(QIODevice::ReadOnly)) return 2;
    QTemporaryDir temporary;
    if (!temporary.isValid()) return 2;
    QFile wire(temporary.filePath("replay.ndjson"));
    if (!wire.open(QIODevice::WriteOnly)) return 2;
    wire.close();
    FallenDollInput input;
    input.set_auto_discovery(false);
    input.set_spool_path(wire.fileName());
    if (options.isSet("archive-root")) input.set_development_capture(true, options.value("name"), options.value("archive-root"), {});
    ContactRouter router;
    MotionEngine engine;
    ContactConfig config;
    const auto requested = options.value("reference").toStdString();
    int frames = 0, active = 0;
    QObject::connect(&input, &FallenDollInput::frame_ready, [&](MotionFrame frame) {
        ++frames;
        const auto previous_reference = config.reference_participant;
        config.reference_participant = requested;
        if (requested.starts_with("actor:")) {
            for (const auto& actor : frame.participants) {
                if (actor.participant_slot == requested) { config.reference_participant = actor.stable_key; break; }
            }
        }
        if (frames == 1 || config.reference_participant != previous_reference) engine.set_contact_config(config);
        if (frame.capture_monotonic_us) frame.monotonic_time = std::chrono::microseconds{*frame.capture_monotonic_us};
        auto routed = router.route(frame, config);
        auto snapshot = routed ? engine.process(*routed) : engine.process_missing(frame.monotonic_time);
        if (snapshot.state == MotionState::Active) ++active;
        const auto& status = router.status();
        QJsonArray raw;
        for (auto value : snapshot.raw_axes.values) raw.append(value);
        const QJsonObject result{{"sequence", static_cast<qint64>(frame.sequence)},
            {"captureMonotonicUs", frame.capture_monotonic_us ? static_cast<qint64>(*frame.capture_monotonic_us) : -1},
            {"state", QString::fromLatin1(to_string(snapshot.state))}, {"reason", QString::fromStdString(status.reason)},
            {"reference", QString::fromStdString(status.reference)}, {"target", QString::fromStdString(status.target)},
            {"part", QString::fromStdString(status.part)}, {"distanceMeters", status.distance_meters}, {"rawAxes", raw}};
        std::cout << QJsonDocument(result).toJson(QJsonDocument::Compact).constData() << '\n';
    });
    input.start();
    while (!source.atEnd()) {
        if (!wire.open(QIODevice::WriteOnly | QIODevice::Append)) return 2;
        const auto line = source.readLine();
        if (wire.write(line) != line.size()) return 2;
        wire.close();
        QMetaObject::invokeMethod(&input, "read_appended", Qt::DirectConnection);
    }
    input.finish_development_capture();
    std::cerr << "frames=" << frames << " active=" << active << '\n';
    return frames ? 0 : 3;
}
