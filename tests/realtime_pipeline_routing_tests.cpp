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

} // namespace

int main(int argc, char** argv) {
    QCoreApplication application(argc, argv);
    ReferenceParticipantSettingRestore restore_setting;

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
