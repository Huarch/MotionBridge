#include "device_router.hpp"
#include "fallen_doll_input.hpp"
#include "motion_bridge_settings.hpp"
#include "realtime_pipeline.hpp"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>

#include <cstdlib>
#include <iostream>
#include <array>
#include <limits>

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
    const std::array<QString,7> keys_{"contact/referenceParticipant","motion/dynamicEnabled","motion/dynamicStrength","motion/dynamicTemplates",
        "motion/dynamicMode","motion/dynamicRestCycles","motion/dynamicActiveCycles"};
    std::array<bool,7> existed_{};
    std::array<QVariant,7> values_;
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
    bool dynamic_enabled=false;double dynamic_strength=0;int dynamic_templates=0;
    QObject::connect(&pipeline,&RealtimePipeline::dynamic_motion_settings_changed,[&](bool enabled,double strength,int templates){dynamic_enabled=enabled;dynamic_strength=strength;dynamic_templates=templates;});
    pipeline.set_dynamic_motion_enabled(true);pipeline.set_dynamic_motion_strength(85);
    auto dynamic_settings=motion_bridge_settings();
    if(!dynamic_enabled||dynamic_strength!=85||!dynamic_settings.value("motion/dynamicEnabled").toBool()
        ||dynamic_settings.value("motion/dynamicStrength").toDouble()!=.85){
        std::cerr<<"Dynamic enhancement settings did not persist\n";return EXIT_FAILURE;
    }
    pipeline.set_dynamic_motion_strength(200);
    if(dynamic_strength!=100)return EXIT_FAILURE;
    pipeline.set_dynamic_motion_strength(std::numeric_limits<double>::quiet_NaN());
    if(dynamic_strength!=100)return EXIT_FAILURE;
    for(int index=0;index<static_cast<int>(motion_bridge::kDynamicMotionTemplateCount);++index)pipeline.set_dynamic_motion_template(index,false);
    pipeline.set_dynamic_motion_template(2,true);pipeline.set_dynamic_motion_template(4,true);
    if(dynamic_templates!=20||dynamic_settings.value("motion/dynamicTemplates").toUInt()!=20)return EXIT_FAILURE;
    pipeline.set_dynamic_motion_template(6,true);pipeline.set_dynamic_motion_template(11,true);
    if(dynamic_templates!=(20|64|2048)||dynamic_settings.value("motion/dynamicTemplates").toUInt()!=(20|64|2048))return EXIT_FAILURE;
    pipeline.set_dynamic_motion_template(0,true);pipeline.set_dynamic_motion_template(5,true);
    pipeline.set_dynamic_motion_template(-1,true);pipeline.set_dynamic_motion_template(static_cast<int>(motion_bridge::kDynamicMotionTemplateCount),true);
    if(dynamic_templates!=(20|64|2048))return EXIT_FAILURE;
    pipeline.set_dynamic_motion_template(12,true);
    if(!(dynamic_templates & (1<<12))||!(dynamic_settings.value("motion/dynamicTemplates").toUInt() & (1U<<12)))return EXIT_FAILURE;
    pipeline.set_dynamic_motion_template(12,false);
    int schedule_mode=-1,rest_cycles=0,active_cycles=0;
    QObject::connect(&pipeline,&RealtimePipeline::dynamic_motion_settings_changed,
        [&](bool,double,int,int mode,int rest,int active){schedule_mode=mode;rest_cycles=rest;active_cycles=active;});
    pipeline.set_dynamic_motion_schedule(2,5,3);
    if(schedule_mode!=1||rest_cycles!=5||active_cycles!=3
        ||dynamic_settings.value("motion/dynamicMode").toInt()!=1
        ||dynamic_settings.value("motion/dynamicRestCycles").toInt()!=5
        ||dynamic_settings.value("motion/dynamicActiveCycles").toInt()!=3)return EXIT_FAILURE;
    pipeline.set_dynamic_motion_schedule(99,-1,99);
    if(schedule_mode!=1||rest_cycles!=1||active_cycles!=8)return EXIT_FAILURE;
    pipeline.set_dynamic_motion_schedule(0,4,2);
    pipeline.set_dynamic_motion_enabled(false);
    if(dynamic_enabled)return EXIT_FAILURE;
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

    std::cout << "Realtime participant-routing tests passed\n";
    return EXIT_SUCCESS;
}
