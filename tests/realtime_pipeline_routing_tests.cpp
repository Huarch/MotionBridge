#include "device_router.hpp"
#include "fallen_doll_input.hpp"
#include "motion_bridge_settings.hpp"
#include "realtime_pipeline.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QMetaObject>
#include <QTemporaryDir>
#include <QThread>

#include <cstdlib>
#include <iostream>
#include <array>
#include <cmath>

namespace {

class ReferenceParticipantSettingRestore final {
public:
    ReferenceParticipantSettingRestore() {
        const auto settings = motion_bridge_settings();
        for(std::size_t index=0;index<keys_.size();++index){
            existed_[index] = settings.contains(keys_[index]);
            if (existed_[index]) values_[index] = settings.value(keys_[index]);
        }
    }

    ~ReferenceParticipantSettingRestore() {
        auto settings = motion_bridge_settings();
        for(std::size_t index=0;index<keys_.size();++index){
            if (existed_[index]) settings.setValue(keys_[index], values_[index]);
            else settings.remove(keys_[index]);
        }
        settings.sync();
    }

private:
    const std::array<QString,2> keys_{"contact/referenceParticipant","contactRouting/config"};
    std::array<bool,2> existed_{};
    std::array<QVariant,2> values_;
};

bool automatic_lock_gap_test() {
    using namespace motion_bridge;
    RealtimePipeline pipeline;
    QVariantMap status;
    QObject::connect(&pipeline,&RealtimePipeline::contact_routing_status_changed,
        [&](const QVariantMap& value){status=value;});
    const auto send=[&](const MotionFrame& frame) {
        status.clear();
        return QMetaObject::invokeMethod(&pipeline,"on_frame",Qt::DirectConnection,Q_ARG(motion_bridge::MotionFrame,frame))
            && !status.isEmpty();
    };
    MotionFrame frame;frame.session_id="gap-test";frame.action_id="action";
    frame.state="active";frame.action_active=true;frame.all_contacts=true;
    Participant ref;ref.stable_key="a";ref.reference_frames.push_back({});
    ref.bones["Penis01"]={"Penis01",{0,0,0},{}};
    ref.bones["Penis02"]={"Penis02",{0,.1,0},{}};
    ref.bones["Penis09"]={"Penis09",{0,.2,0},{}};
    ref.bones["M_Hips"]={"M_Hips",{0,0,0},{}};
    Participant target;target.stable_key="target";target.bones["hand"]={"hand",{0,.1,0},{}};
    TargetContactFrame point;point.mode="point";point.source_bone=point.origin_bone="hand";point.contact_semantic="right_hand";
    target.target_frames.push_back(point);
    QString state;
    QObject::connect(&pipeline,&RealtimePipeline::snapshot_ready,[&](const QString& value){state=value;});
    const auto tick=[&](int delay) {
        QThread::msleep(delay);
        return QMetaObject::invokeMethod(&pipeline,"on_output_tick",Qt::DirectConnection);
    };
    frame.participants={ref,ref,target};frame.participants[1].stable_key="b";
    for(auto& [_,bone]:frame.participants[1].bones) bone.position.x=1;
    if(!send(frame)||!status["contact"].toBool()||status["reference"].toString()!=u"a") return false;
    if(!tick(65)||state!=u"holding") return false; // undeclared: 50 ms
    frame.nominal_interval_us=40'000;
    if(!send(frame)||!tick(40)||state!=u"active"||!tick(25)||state!=u"active") return false;
    if(!tick(50)||state!=u"holding") return false; // declared: 100 ms
    if(!tick(155)||state!=u"returning"||status["reason"].toString()!=u"missing_input") return false;
    std::swap(frame.participants[0].bones,frame.participants[1].bones);
    if(!send(frame)||status["contact"].toBool()||status["reference"].toString()!=u"a") return false;
    MotionFrame waiting;waiting.session_id=frame.session_id;waiting.state="waiting";
    // Some empty frame boundaries omit contactSelection as well as actionId.
    for(bool all:{true,false}) {
        waiting.all_contacts=all;
        if(!send(waiting)||!send(frame)||status["contact"].toBool()||status["reference"].toString()!=u"a") return false;
    }
    frame.action_id="new-action";
    return send(frame)&&status["contact"].toBool()&&status["reference"].toString()==u"b";
}

motion_bridge::MotionFrame test_pose() {
    using namespace motion_bridge;
    Participant reference{"male", "male", "fallen-doll"};
    reference.bones["Penis01"] = {"Penis01", {0, 0, 0}, {}};
    reference.bones["Penis02"] = {"Penis02", {0, 1, 0}, {}};
    reference.bones["Penis09"] = {"Penis09", {0, 1, 0}, {}};
    reference.bones["M_Hips"] = {"M_Hips", {0, 0, 0}, {}};
    Participant target{"female", "female", "fallen-doll"};
    target.bones["M_Gen"] = {"M_Gen", {0, 0.8, 0}, {0, 0.70710678, 0, -0.70710678}};
    MotionFrame frame{"motion-frame/v1", "fallen-doll", 1, {}, true, "Test", "vaginal", {reference, target}};
    frame.l0_reference_length = true;
    return frame;
}

bool runtime_diagnostics_test() {
    using namespace motion_bridge;
    RealtimePipeline pipeline;
    auto* router = pipeline.findChild<DeviceRouter*>();
    QUdpSocket receiver;
    if (!router || !receiver.bind(QHostAddress::LocalHost, quint16{0})) return false;
    QVariantMap diag;
    int reports = 0;
    QObject::connect(&pipeline, &RealtimePipeline::runtime_diagnostics_changed,
        [&](const QVariantMap& values) { diag = values; ++reports; });
    auto frame = test_pose();
    frame.nominal_interval_us = 30'000;
    MotionEngine expected;
    const auto feed = [&] {
        frame.capture_monotonic_us = ++frame.sequence * 30'000;
        frame.monotonic_time = std::chrono::microseconds{*frame.capture_monotonic_us};
        return QMetaObject::invokeMethod(&pipeline, "on_frame", Qt::DirectConnection, Q_ARG(motion_bridge::MotionFrame, frame));
    };
    const auto tick = [&] { return QMetaObject::invokeMethod(&pipeline, "on_output_tick", Qt::DirectConnection); };
    if (!tick() || reports) return false; // No subscription, no diagnostics work.
    pipeline.set_runtime_diagnostics_enabled(true);
    if (!feed() || !tick() || reports != 1 || !diag["lastCommand"].toString().isEmpty()) return false;
    (void)expected.process(frame);
    if (!tick() || reports != 1) return false;
    router->set_wifi_endpoint("127.0.0.1", receiver.localPort());
    router->set_mode(DeviceRouter::Mode::Wifi);
    router->set_armed(true);
    QThread::msleep(115);
    auto& bone = frame.participants[1].bones.at("M_Gen");
    bone.position.x = 0.01;
    bone.rotation = {0.05, 0.68, 0.08, -0.727};
    if (!feed() || !tick() || reports != 2) return false;
    const auto contact = expected.process(frame).contact;
    const auto matches = [&](const char* key, double number) {
        return diag.contains(key) && std::abs(diag.value(key).toDouble() - number) < 1e-5;
    };
    if (!diag["contactValid"].toBool() || !diag["rotationValid"].toBool() ||
        diag["contactReason"].toString() != QString::fromStdString(contact.reason) ||
        !matches("axialCm", contact.axial_meters * 100) || !matches("radialCm", contact.radial_meters * 100) ||
        !matches("twistDeg", contact.twist_degrees) || !matches("rollDeg", contact.roll_degrees) ||
        !matches("pitchDeg", contact.pitch_degrees) || !matches("timelineDelayMs", 15) ||
        !diag.contains("inputGapMs") || diag["inputRateHz"].toDouble() <= 0) return false;
    if (!receiver.hasPendingDatagrams() && !receiver.waitForReadyRead(500)) return false;
    QByteArray packet(receiver.pendingDatagramSize(), '\0');
    if (receiver.readDatagram(packet.data(), packet.size()) <= 0 || !packet.startsWith("L0") ||
        diag["lastCommand"].toString() != QString::fromLatin1(packet.trimmed())) return false;
    pipeline.emergency_stop();
    if (!diag["lastCommand"].toString().isEmpty() || !router->last_sent_command().isEmpty()) return false;
    QThread::msleep(270);
    if (!tick() || !matches("inputRateHz", 0) || diag["inputGapMs"].toInt() < 250 ||
        diag["contactValid"].toBool() || diag["rotationValid"].toBool()) return false;
    pipeline.set_runtime_diagnostics_enabled(false);
    return diag.isEmpty();
}

bool reconnect_soft_start_test() {
    using namespace motion_bridge;
    QUdpSocket receiver;
    if (!receiver.bind(QHostAddress::LocalHost, quint16{0})) return false;
    RealtimePipeline pipeline;
    auto* router = pipeline.findChild<DeviceRouter*>();
    if (!router) return false;
    router->set_wifi_endpoint("127.0.0.1", receiver.localPort());
    router->set_mode(DeviceRouter::Mode::Wifi);
    router->set_armed(true);

    auto frame = test_pose();
    double preview = 0;
    QObject::connect(&pipeline, &RealtimePipeline::snapshot_ready,
        [&](const QString&, const QString&, const QString&, const QVariantList&, const QVariantList&,
            const QVariantList& device, const QVariantList&) { preview = device.at(0).toDouble(); });
    const auto tick = [&] {
        ++frame.sequence;
        return QMetaObject::invokeMethod(&pipeline, "on_frame", Qt::DirectConnection, Q_ARG(motion_bridge::MotionFrame, frame)) &&
               QMetaObject::invokeMethod(&pipeline, "on_output_tick", Qt::DirectConnection);
    };
    const auto read_l0 = [&]() {
        if (!receiver.hasPendingDatagrams() && !receiver.waitForReadyRead(500)) return -1;
        QByteArray data(256, '\0');
        if (receiver.readDatagram(data.data(), data.size()) < 6 || !data.startsWith("L0")) return -1;
        return data.mid(2, 4).toInt();
    };
    if (!tick() || read_l0() != 5000 || !QMetaObject::invokeMethod(router, "on_wifi_error", Qt::DirectConnection,
            Q_ARG(QAbstractSocket::SocketError, QAbstractSocket::NetworkError)) || router->armed() || !router->arming()) return false;
    // Same live binding throughout: preview must diverge while hardware is unavailable.
    QThread::msleep(160);
    if (!tick() || preview < 0.53 || receiver.hasPendingDatagrams()) return false;
    if (!QMetaObject::invokeMethod(router, "on_wifi_connected", Qt::DirectConnection) || !router->armed() ||
        !tick() || read_l0() != 5000) return false;
    QThread::msleep(100);
    return tick() && read_l0() > 5000;
}

} // namespace

int main(int argc, char** argv) {
    QCoreApplication application(argc, argv);
    ReferenceParticipantSettingRestore restore_setting;
    if (!runtime_diagnostics_test()) {
        std::cerr << "Runtime diagnostics disagreed with input, engine or UDP output\n";
        return EXIT_FAILURE;
    }
    if (!automatic_lock_gap_test()) {
        std::cerr << "Automatic participant lock did not survive a stream gap or waiting frame\n";
        return EXIT_FAILURE;
    }
    if (!reconnect_soft_start_test()) {
        std::cerr << "Hardware did not restart from the return position after automatic reconnect\n";
        return EXIT_FAILURE;
    }

    QTemporaryDir discovery_root;
    if (!discovery_root.isValid()) {
        std::cerr << "Could not create stream-discovery test directory\n";
        return EXIT_FAILURE;
    }
    const auto older_dir = QDir(discovery_root.path()).filePath("older/runtime");
    const auto newer_dir = QDir(discovery_root.path()).filePath("newer/runtime");
    QDir().mkpath(older_dir);
    QDir().mkpath(newer_dir);
    const auto older_path = QDir(older_dir).filePath("older.ndjson");
    const auto newer_path = QDir(newer_dir).filePath("newer.ndjson");
    QFile older(older_path);
    QFile newer(newer_path);
    if (!older.open(QIODevice::WriteOnly) || !newer.open(QIODevice::WriteOnly)) {
        std::cerr << "Could not create stream-discovery test files\n";
        return EXIT_FAILURE;
    }
    older.close();
    newer.write("{\"schema\":\"motion-frame/v1\",\"gameId\":\"newer\",\"sequence\":0,\"monotonicUs\":0,\"action\":{\"active\":false},\"participants\":[]}\n");
    newer.close();
    if (!older.open(QIODevice::ReadWrite)
        || !older.setFileTime(QDateTime::currentDateTimeUtc().addSecs(-2), QFileDevice::FileModificationTime)) {
        std::cerr << "Could not age stream-discovery test file\n";
        return EXIT_FAILURE;
    }
    older.close();
    FallenDollInput discovery_input;
    discovery_input.set_spool_path(older_path);
    discovery_input.set_discovery_root(discovery_root.path());
    discovery_input.set_auto_discovery(true);
    if (discovery_input.spool_path() != QDir::cleanPath(newer_path)) {
        std::cerr << "Auto-discovery did not select the newest stream\n";
        return EXIT_FAILURE;
    }

    RealtimePipeline pipeline;
    QString selected_reference;
    QVariantList reference_choices;
    QObject::connect(&pipeline,&RealtimePipeline::reference_participant_changed,
        [&](const QString& reference){selected_reference=reference;});
    QObject::connect(&pipeline,&RealtimePipeline::reference_participants_changed,
        [&](const QVariantList& references){reference_choices=references;});
    const auto sample=[&](const std::string& session,const std::vector<std::string>& references,
                           bool active=true,const std::string& state="active") {
        motion_bridge::MotionFrame frame;frame.game_id="fallen-doll";frame.session_id=session;
        frame.action_id="local-experiment";frame.action_active=active;frame.state=state;frame.all_contacts=true;
        for(const auto& key:references) {
            motion_bridge::Participant participant;participant.stable_key=key;participant.participant_tag=key;
            participant.reference_frames.push_back({});frame.participants.push_back(participant);
        }
        return QMetaObject::invokeMethod(&pipeline,"on_frame",Qt::DirectConnection,Q_ARG(motion_bridge::MotionFrame,frame));
    };
    pipeline.set_reference_participant("old-playtest-vr-instance");
    if(!sample("demo-vr",{"demo-reference"}) || !selected_reference.isEmpty()) {
        std::cerr<<"Stale saved reference blocked a new complete source group\n";return EXIT_FAILURE;
    }
    pipeline.set_reference_participant("demo-reference");
    sample("demo-vr",{},false,"waiting");sample("demo-vr",{});
    if(selected_reference!=u"demo-reference") {
        std::cerr<<"Incomplete input cleared a valid manual reference\n";return EXIT_FAILURE;
    }
    sample("demo-vr",{"demo-reference","second-reference"});sample("demo-vr",{"second-reference"});
    if(selected_reference!=u"demo-reference") {
        std::cerr<<"A missing participant triggered an unsafe automatic fallback\n";return EXIT_FAILURE;
    }
    sample("demo-vr",{"replacement-reference","second-reference"});
    if(selected_reference!=u"demo-reference" || reference_choices.size()!=3) {
        std::cerr<<"Changing actors silently released a manual reference lock\n";return EXIT_FAILURE;
    }
    pipeline.set_reference_participant("second-reference");sample("new-session",{"second-reference"});
    if(selected_reference!=u"second-reference") {
        std::cerr<<"Session refresh discarded a reference still in the current group\n";return EXIT_FAILURE;
    }
    sample("new-session",{},false,"inactive");sample("new-session",{"replacement-reference"});
    if(!selected_reference.isEmpty()) {
        std::cerr<<"A new experiment retained an absent reference\n";return EXIT_FAILURE;
    }
    // Real Playtest frames may contain multiple instances of the same rig.
    // Display their adapter slots while preserving the unique selection keys.
    motion_bridge::MotionFrame same_rig;
    same_rig.session_id="same-rig";same_rig.action_id="local-experiment";
    same_rig.action_active=true;same_rig.all_contacts=true;same_rig.state="active";
    for(const auto& slot:{"actor:2","actor:3"}) {
        motion_bridge::Participant p;p.stable_key=slot;p.participant_tag="male-b-humanoid";
        p.participant_slot=slot;p.reference_frames.push_back({});same_rig.participants.push_back(p);
    }
    QVariantMap actor_status;
    QObject::connect(&pipeline,&RealtimePipeline::contact_routing_status_changed,
        [&](const QVariantMap& value){actor_status=value;});
    QMetaObject::invokeMethod(&pipeline,"on_frame",Qt::DirectConnection,Q_ARG(motion_bridge::MotionFrame,same_rig));
    const auto first_choice=reference_choices.value(1).toMap(),second_choice=reference_choices.value(2).toMap();
    if(first_choice.value("key").toString()!=u"actor:2"||second_choice.value("key").toString()!=u"actor:3"
        ||first_choice.value("label").toString()!=u"male-b-humanoid [actor:2]"
        ||second_choice.value("label").toString()!=u"male-b-humanoid [actor:3]"
        ||actor_status.value("participants").toList().size()!=2) {
        std::cerr<<"Same-rig actor identities were lost in participant labels\n";return EXIT_FAILURE;
    }
    auto* router = pipeline.findChild<DeviceRouter*>();
    if (router == nullptr) {
        std::cerr << "Realtime pipeline did not create a device router\n";
        return EXIT_FAILURE;
    }

    router->set_mode(DeviceRouter::Mode::Wifi);
    router->set_armed(true);
    if (!router->armed()) {
        std::cerr << "Wi-Fi router did not arm for participant-routing test\n";
        return EXIT_FAILURE;
    }

    bool emergency_stop_seen = false;
    QObject::connect(router, &DeviceRouter::status_changed, [&emergency_stop_seen](const QString& status, const bool) {
        if (status == QStringLiteral("Output disarmed safely")) emergency_stop_seen = true;
    });

    pipeline.set_reference_participant(QStringLiteral("male:1"));
    if (!router->armed() || emergency_stop_seen) {
        std::cerr << "Selecting a reference participant disarmed the output transport\n";
        return EXIT_FAILURE;
    }

    QVariantMap routing;
    QObject::connect(&pipeline,&RealtimePipeline::contact_routing_changed,[&](const QVariantMap& values){routing=values;});
    QVariantList parts{true,true,true,true,true,false,true,true,true};
    pipeline.set_contact_routing({{"mode","auto"},{"enabledParts",parts},{"maximumDistanceCm",999},{"lostSeconds",.5}});
    if(routing.value("mode").toString()!=u"auto"||routing.value("enabledParts").toList()!=parts
        ||routing.value("maximumDistanceCm").toDouble()!=50||routing.value("lostSeconds").toDouble()!=.5
        ||motion_bridge_settings().value("contactRouting/config").toMap()!=routing) {
        std::cerr<<"Contact routing configuration was not validated and persisted\n";return EXIT_FAILURE;
    }
    if(!router->armed()||emergency_stop_seen) {
        std::cerr<<"Contact settings unexpectedly changed transport arming\n";return EXIT_FAILURE;
    }

    const auto body_sample=[&](const std::string& session,const std::vector<std::string>& keys,bool active=true) {
        motion_bridge::MotionFrame frame;frame.game_id="test";frame.session_id=session;frame.all_contacts=true;
        frame.action_active=active;frame.state=active?"active":"waiting";
        for(const auto& key:keys) {
            motion_bridge::Participant p;p.stable_key=key;
            p.driven_pose=motion_bridge::DrivenPoseFrame{"root","body","+local_y","-local_x"};frame.participants.push_back(p);
        }
        return QMetaObject::invokeMethod(&pipeline,"on_frame",Qt::DirectConnection,Q_ARG(motion_bridge::MotionFrame,frame));
    };
    pipeline.set_contact_routing({{"drivenTargetParticipant","old-instance"},{"virtualReferenceLengthCm",14}});
    body_sample("body-session",{"woman-a","woman-b"});
    if(!routing["drivenTargetParticipant"].toString().isEmpty()||std::abs(routing["virtualReferenceLengthCm"].toDouble()-14)>1e-9) {
        std::cerr<<"Stale virtual target blocked the new source group\n";return EXIT_FAILURE;
    }
    pipeline.set_contact_routing({{"drivenTargetParticipant","woman-a"}});
    body_sample("body-session",{},false);body_sample("body-session",{});body_sample("body-session",{"woman-b"});
    if(routing["drivenTargetParticipant"].toString()!=u"woman-a") {
        std::cerr<<"Incomplete or removed body silently transferred manual selection\n";return EXIT_FAILURE;
    }
    body_sample("body-session",{"woman-b","woman-c"});
    if(routing["drivenTargetParticipant"].toString()!=u"woman-a") {
        std::cerr<<"Changing actors silently released a manual body lock\n";return EXIT_FAILURE;
    }

    std::cout << "Realtime participant-routing tests passed\n";
    return EXIT_SUCCESS;
}
