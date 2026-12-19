// Feed archived wire packets through the production parser/router/engine.
// This executable intentionally has no GUI, implicit settings or device transport.
#include "skeleton_stream_input.hpp"
#include "pipeline_settings.hpp"
#include "motion_bridge/tcode.hpp"
#include <QCoreApplication>
#include <QCommandLineParser>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMetaObject>
#include <QTemporaryDir>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <optional>

using namespace motion_bridge;
namespace {
QJsonArray axes_json(const Axes& axes) {
    QJsonArray values;
    for (double value : axes.values) values.append(value);
    return values;
}

struct Summary {
    qint64 frames{}, active{}, holding{}, returning{}, idle{}, fault{}, transitions{}, rotation_invalid{};
    std::string previous_mode;
    std::string action_id;
    Axes previous_axes;
    std::array<double, 6> max_step{};

    void observe(const EngineSnapshot& snapshot, const std::string& mode) {
        if (!snapshot.action_id.empty()) action_id = snapshot.action_id;
        if (frames > 0) {
            if (mode != previous_mode) ++transitions;
            for (std::size_t i = 0; i < max_step.size(); ++i) {
                max_step[i] = std::max(max_step[i], std::abs(snapshot.device_axes[i] - previous_axes[i]));
            }
        }
        ++frames;
        previous_mode = mode;
        previous_axes = snapshot.device_axes;
        switch (snapshot.state) {
        case MotionState::Active:
            ++active;
            if (!snapshot.contact.rotation_valid) ++rotation_invalid;
            break;
        case MotionState::Holding: ++holding; break;
        case MotionState::Returning: ++returning; break;
        case MotionState::Idle: ++idle; break;
        case MotionState::Fault: ++fault; break;
        }
    }

    void print() const {
        std::cerr << "actionId=" << (action_id.empty() ? "-" : action_id)
                  << " frames=" << frames << " active=" << active << " holding=" << holding
                  << " returning=" << returning << " idle=" << idle << " fault=" << fault
                  << " routeTransitions=" << transitions << " rotationInvalid=" << rotation_invalid
                  << " maxStepL0=" << max_step[0] << " maxStepR1=" << max_step[4]
                  << " maxStepR2=" << max_step[5] << '\n';
    }
};
} // namespace

int main(int argc, char** argv) {
    QCoreApplication app(argc, argv);
    QCommandLineParser options;
    options.setApplicationDescription("Offline motion analysis; no hardware output. JSON lines are written to stdout.");
    options.addHelpOption(); options.addPositionalArgument("stream", "Recorded motion.ndjson");
    options.addOption({"reference", "Reference actor slot or stable key (default: automatic lock)", "actor"});
    options.addOption({"mode", "Contact drive mode (default: standard)", "standard|driven|auto"});
    options.addOption({"settings", "Read algorithm settings from this INI snapshot only", "path"});
    options.addOption({"full-pipeline", "Apply output shaping and include simulated TCode"});
    options.addOption({"archive-root", "Also preserve this raw recording and a manifest in this directory", "directory"});
    options.addOption({"name", "Experiment name when archiving", "name"});
    options.process(app);
    if (options.positionalArguments().size() != 1) options.showHelp(2);
    MotionEngine engine;
    ContactRouter router;
    OutputSignalProcessor processor;
    const bool full_pipeline = options.isSet("full-pipeline");
    int rate_hz = 50;
    QVariantMap routing;
    if (options.isSet("settings")) {
        const QFileInfo file(options.value("settings"));
        if (!file.isFile() || !file.isReadable()) {
            std::cerr << "Cannot read --settings file\n";
            return 2;
        }
        QSettings settings(file.absoluteFilePath(), QSettings::IniFormat);
        settings.setFallbacksEnabled(false);
        routing = settings.value("contactRouting/config").toMap();
        rate_hz = pipeline_settings::output_rate_hz(settings);
        const auto output = pipeline_settings::read_output(settings, processor.config());
        processor.set_config(output);
        pipeline_settings::apply_engine(settings, engine, output);
        if (settings.status() != QSettings::NoError) {
            std::cerr << "Invalid --settings file\n";
            return 2;
        }
    }
    if (options.isSet("mode")) {
        const auto mode = options.value("mode");
        if (mode != "standard" && mode != "driven" && mode != "auto") {
            std::cerr << "Expected --mode standard, driven or auto\n";
            return 2;
        }
        routing.insert("mode", mode);
    }
    pipeline_settings::apply_routing(router, routing);
    auto config = engine.contact_config();
    const auto requested = options.isSet("reference") ? options.value("reference").toStdString()
                                                       : config.reference_participant;
    QFile source(options.positionalArguments().front());
    if (!source.open(QIODevice::ReadOnly)) return 2;
    QTemporaryDir temporary;
    if (!temporary.isValid()) return 2;
    QFile wire(temporary.filePath("replay.ndjson"));
    if (!wire.open(QIODevice::WriteOnly)) return 2;
    wire.close();
    SkeletonStreamInput input;
    input.set_auto_discovery(false);
    input.set_spool_path(wire.fileName());
    if (options.isSet("archive-root")) input.set_development_capture(true, options.value("name"), options.value("archive-root"), {});
    Summary summary;
    std::optional<std::chrono::microseconds> previous_time;
    QObject::connect(&input, &SkeletonStreamInput::frame_ready, [&](MotionFrame frame) {
        // An empty waiting frame must not undo a slot resolution: changing the
        // reference clears the engine's hold/return history.
        if (frame.action_active) {
            auto reference = requested;
            if (requested.starts_with("actor:")) {
                for (const auto& actor : frame.participants) {
                    if (actor.participant_slot == requested) { reference = actor.stable_key; break; }
                }
            }
            if (reference != config.reference_participant) {
                config.reference_participant = reference;
                engine.set_contact_config(config);
            }
        }
        if (frame.capture_monotonic_us) frame.monotonic_time = std::chrono::microseconds{*frame.capture_monotonic_us};
        auto routed = router.route(frame, config);
        auto snapshot = routed ? engine.process(*routed) : engine.process_missing(frame.monotonic_time);
        const auto& status = router.status();
        const auto& contact = snapshot.contact;
        QJsonObject result{{"sequence", static_cast<qint64>(frame.sequence)},
            {"actionId", QString::fromStdString(frame.action_id)},
            {"captureMonotonicUs", frame.capture_monotonic_us ? static_cast<qint64>(*frame.capture_monotonic_us) : -1},
            {"state", QString::fromLatin1(to_string(snapshot.state))}, {"reason", QString::fromStdString(status.reason)},
            {"reference", QString::fromStdString(status.reference)}, {"target", QString::fromStdString(status.target)},
            {"part", QString::fromStdString(status.part)}, {"distanceMeters", status.distance_meters},
            {"rawAxes", axes_json(snapshot.raw_axes)}, {"routeMode", QString::fromStdString(status.mode)},
            {"contactValid", contact.valid && contact.contact_valid}, {"rotationValid", contact.rotation_valid},
            {"axialMeters", contact.axial_meters}, {"radialMeters", contact.radial_meters},
            {"twistDegrees", contact.twist_degrees}, {"rollDegrees", contact.roll_degrees},
            {"pitchDegrees", contact.pitch_degrees}};
        if (full_pipeline) {
            const auto now = frame.monotonic_time;
            if (!previous_time) processor.arm(now);
            const bool live = snapshot.state == MotionState::Active || snapshot.state == MotionState::Holding;
            snapshot.device_axes = processor.process(snapshot.device_axes, now, live,
                frame.session_id + "|" + snapshot.motion_binding_key + "|stage:" + snapshot.action_phase,
                snapshot.safety_return_progress);
            const auto interval_ms = previous_time && now > *previous_time
                ? std::clamp(std::lround((now - *previous_time).count() / 1000.0), 1L, 999L)
                : std::lround(1000.0 / rate_hz);
            previous_time = now;
            result["tcode"] = QString::fromStdString(encode_tcode(snapshot.device_axes, std::chrono::milliseconds{interval_ms}));
        }
        result["deviceAxes"] = axes_json(snapshot.device_axes);
        summary.observe(snapshot, status.mode);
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
    summary.print();
    return summary.frames ? 0 : 3;
}
