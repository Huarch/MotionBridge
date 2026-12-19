#include "motion_bridge/functional_target_selector.hpp"
#include "motion_bridge/motion_engine.hpp"
#include "motion_bridge/output_signal_processor.hpp"
#include "motion_bridge/tcode.hpp"
#include "motion_bridge/position_command_timing.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <numbers>

using namespace motion_bridge;

namespace {

BonePose pose(std::string name, Vec3 position, Quaternion rotation = {}) { return {std::move(name), position, rotation}; }

MotionFrame orthogonal_frame(std::chrono::microseconds time = std::chrono::microseconds{0}) {
    Participant reference{"male", "male", "fallen-doll"};
    reference.bones.emplace("Penis01", pose("Penis01", {0, 0, 0}));
    reference.bones.emplace("Penis02", pose("Penis02", {0, 1, 0}));
    reference.bones.emplace("Penis09", pose("Penis09", {0, 1, 0}));
    reference.bones.emplace("M_Hips", pose("M_Hips", {0, 0, 0}));
    Participant target{"female", "female", "fallen-doll"};
    // Maps the Fallen Doll default target basis (-local_y/+local_z) onto the
    // synthetic reference axis (+Y) and right axis (-X).
    target.bones.emplace("M_Gen", pose("M_Gen", {0, 0.5, 0}, {0, 0.7071067811865476, 0, -0.7071067811865476}));
    return {"motion-frame/v1", "fallen-doll", 1, time, true, "Test", "vaginal", {reference, target}};
}

void require_close(const double actual, const double expected) {
    if (std::abs(actual - expected) >= 1e-6) {
        std::cerr << "require_close failed: actual=" << actual << " expected=" << expected << '\n';
        assert(false);
    }
}

void test_contact_and_tcode() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    auto snapshot = engine.process(frame);
    assert(snapshot.state == MotionState::Active);
    require_close(snapshot.raw_axes[0], 1.0);
    require_close(snapshot.raw_axes[1], 0.5);
    require_close(snapshot.raw_axes[2], 0.5);
    assert(encode_tcode(snapshot.device_axes, std::chrono::milliseconds{20}) == "L09999I020 L15000I020 L25000I020 R05000I020 R15000I020 R25000I020\n");
}

void test_gain_scales_output_travel() {
    MotionEngine engine;
    auto tuning = engine.axis_tuning();
    tuning[0] = {.gain = 2.0};
    engine.set_axis_tuning(tuning);
    auto frame = orthogonal_frame();
    frame.l0_reference_length = true;
    // An action may occupy only one side of the global 0..1 L0 coordinate.
    // Gain must expand its observed travel about that action's neutral point,
    // not clamp both samples against a fixed 0.5 midpoint.
    frame.participants[1].bones["M_Gen"].position.y = 0.2;
    require_close(engine.process(frame).device_axes[0], 0.2);
    frame.participants[1].bones["M_Gen"].position.y = 0.4;
    const auto snapshot = engine.process(frame);
    require_close(snapshot.raw_axes[0], 0.4);
    require_close(snapshot.device_axes[0], 0.5);
}

void test_hold_and_return() {
    MotionEngine engine;
    const auto initial = engine.process(orthogonal_frame(std::chrono::milliseconds{1000}));
    assert(initial.state == MotionState::Active);
    assert(engine.process_missing(std::chrono::milliseconds{1200}).state == MotionState::Holding);
    const auto returning = engine.process_missing(std::chrono::milliseconds{1550});
    assert(returning.state == MotionState::Returning);
    require_close(returning.device_axes[0], 0.75);
    const auto idle = engine.process_missing(std::chrono::milliseconds{1900});
    assert(idle.state == MotionState::Idle);
    require_close(idle.device_axes[0], 0.5);
}

void test_custom_axis_return_position() {
    MotionEngine engine;
    engine.set_axis_return_position(0, 0.2);
    const auto initial = engine.process(orthogonal_frame(std::chrono::milliseconds{1000}));
    require_close(initial.device_axes[0], 1.0);

    const auto returning = engine.process_missing(std::chrono::milliseconds{1550});
    assert(returning.state == MotionState::Returning);
    require_close(returning.device_axes[0], 0.6);
    require_close(returning.raw_axes[0], 0.75);

    const auto idle = engine.process_missing(std::chrono::milliseconds{1900});
    assert(idle.state == MotionState::Idle);
    require_close(idle.device_axes[0], 0.2);
    require_close(idle.raw_axes[0], 0.5);
}

void test_bilateral_contact_uses_reference_depth() {
    MotionEngine engine;
    auto config = engine.contact_config();
    config.target_bone = "R_Foot";
    config.target_secondary_bone = "L_Foot";
    engine.set_contact_config(config);
    auto frame = orthogonal_frame();
    frame.participants[1].bones.erase("M_Gen");
    frame.participants[1].bones.emplace("R_Foot", pose("R_Foot", {0.08, 0.4, 0}));
    frame.participants[1].bones.emplace("L_Foot", pose("L_Foot", {-0.08, 0.4, 0}));
    const auto snapshot = engine.process(frame);
    assert(snapshot.contact.target_mode == "bilateral_reference_axis");
    require_close(snapshot.raw_axes[0], 0.4);
    require_close(snapshot.raw_axes[4], 0.5);
    require_close(snapshot.raw_axes[5], 0.5);
}

void test_axis_inversion_is_independent() {
    MotionEngine engine;
    auto tuning = engine.axis_tuning();
    tuning[1].inverted = true;
    engine.set_axis_tuning(tuning);
    auto frame = orthogonal_frame();
    frame.participants[1].bones["M_Gen"].position.z = 0.075;
    const auto snapshot = engine.process(frame);
    require_close(snapshot.raw_axes[1], 0.25);
    require_close(snapshot.device_axes[1], 0.75);
    require_close(snapshot.device_axes[2], 0.5);
}

void test_tcode_can_send_only_changed_axes_with_real_interval() {
    Axes axes;
    axes[0] = 1.0;
    axes[3] = 0.25;
    AxisMask included{};
    included[0] = true;
    included[3] = true;
    assert(encode_tcode(axes, std::chrono::milliseconds{17}, included) == "L09999I017 R02500I017\n");
    included.fill(false);
    assert(encode_tcode(axes, std::chrono::milliseconds{17}, included).empty());
}

void test_slow_quantized_commands_preserve_the_observed_speed() {
    struct Case { double rate; int resolution; int tick_ms; int max_ms; };
    for(const auto& c : {Case{.001,9999,20,999},Case{.04,100,50,100000}}){
        PositionCommandTiming timing;std::optional<int> previous;int changes=0;
        for(int i=0;i<=100;++i){
            const auto us=i*c.tick_ms*1000LL;const auto value=.2+c.rate*us/1000000.0;
            timing.observe(value,std::chrono::microseconds{us});
            const auto position=quantize_position(value,0,c.resolution,previous);
            if(previous&&position!=*previous){
                const auto duration=timing.duration(*previous/(double)c.resolution,position/(double)c.resolution,
                    std::chrono::milliseconds{c.tick_ms},c.max_ms);
                const auto speed=(position-*previous)/(double)c.resolution/(duration.count()/1000.0);
                assert(speed<=c.rate*1.02&&speed>=c.rate*.97);++changes;
            }
            previous=position;
        }
        assert(changes>=5);
    }
    PositionCommandTiming timing;
    timing.observe(.2,std::chrono::milliseconds{0});timing.observe(.20002,std::chrono::milliseconds{20});
    timing.observe(.20002,std::chrono::milliseconds{3000});
    timing.observe(.4,std::chrono::milliseconds{3020});
    const auto resumed=timing.duration(.2,.4,std::chrono::milliseconds{20},999);
    assert(resumed>=std::chrono::milliseconds{20}&&resumed<=std::chrono::milliseconds{21});
    timing.observe(.38,std::chrono::milliseconds{3040});
    assert(timing.duration(.4,.38,std::chrono::milliseconds{20},999)==std::chrono::milliseconds{20});
    timing.observe(.37998,std::chrono::milliseconds{3060});
    assert(timing.duration(.38,.3799,std::chrono::milliseconds{20},999)==std::chrono::milliseconds{100});
    assert(quantize_position(.49999,0,9999,5000)==5000);
    assert(quantize_position(.50001,0,9999,5000)==5000);
    assert(quantize_position(.50013,0,9999,5000)==5001);
    Axes axes;AxisMask mask{};mask[0]=mask[5]=true;
    std::array<std::chrono::milliseconds,6> intervals;intervals.fill(std::chrono::milliseconds{20});intervals[0]=std::chrono::milliseconds{101};
    assert(encode_tcode(axes,intervals,mask)=="L05000I101 R25000I020\n");
    timing.reset();timing.observe(.2,std::chrono::milliseconds{0});timing.observe(.2000002,std::chrono::milliseconds{20});
    intervals[0]=timing.duration(.2,.2+1.0/9999,std::chrono::milliseconds{20},kMaximumTCodeIntervalMs);
    assert(intervals[0].count()>=10000&&intervals[0].count()<=10002);
    const auto slow_command=encode_tcode(axes,intervals,mask);
    assert(slow_command.find("I1000")!=std::string::npos);
    timing.reset();timing.observe(.2,std::chrono::milliseconds{0});timing.observe(.200000001,std::chrono::milliseconds{20});
    assert(timing.duration(.2,.2+1.0/9999,std::chrono::milliseconds{20},kMaximumTCodeIntervalMs)==std::chrono::seconds{60});
    intervals[0]=std::chrono::hours{2};
    assert(encode_tcode(axes,intervals,mask)=="L05000I60000 R25000I020\n");
}

void test_output_soft_start_tracks_actual_command() {
    OutputSignalConfig config;
    config.soft_start_enabled = true;
    config.soft_start_for = std::chrono::milliseconds{600};
    OutputSignalProcessor processor(config);
    Axes target;
    target[0] = 1.0;
    processor.arm(std::chrono::milliseconds{0});

    require_close(processor.process(target, std::chrono::milliseconds{0}, true)[0], 0.5);
    require_close(processor.process(target, std::chrono::milliseconds{300}, true)[0], 0.75);
    require_close(processor.process(target, std::chrono::milliseconds{600}, true)[0], 1.0);
}
void test_output_reacquisition_and_target_handoff() {
    OutputSignalConfig config;config.soft_start_for=std::chrono::milliseconds{600};
    OutputSignalProcessor processor(config);Axes target;target.values.fill(.9);
    processor.arm(std::chrono::milliseconds{0});
    (void)processor.process(target,std::chrono::milliseconds{0},true,"opening-a");
    const auto settled=processor.process(target,std::chrono::milliseconds{600},true,"opening-a");
    target.values.fill(.1);
    const auto handoff=processor.process(target,std::chrono::milliseconds{620},true,"opening-b");
    const auto midpoint=processor.process(target,std::chrono::milliseconds{920},true,"opening-b");
    for(std::size_t axis=0;axis<6;++axis) {
        require_close(settled[axis],.9);require_close(handoff[axis],.9);require_close(midpoint[axis],.5);
    }
    Axes returning;returning.values.fill(.4);
    require_close(processor.process(returning,std::chrono::milliseconds{940},false,"opening-b")[0],.4);
    returning.values.fill(.45);
    require_close(processor.process(returning,std::chrono::milliseconds{960},false,"opening-b")[0],.45);
    require_close(processor.process(target,std::chrono::milliseconds{980},true,"opening-b")[0],.45);
    require_close(processor.process(target,std::chrono::milliseconds{1280},true,"opening-b")[0],.275);
    require_close(processor.process(target,std::chrono::milliseconds{1580},true,"opening-b")[0],.1);
    // Ordinary updates, including Holding supplied as live by the pipeline,
    // must not restart the transition on every sample.
    target.values.fill(.2);
    require_close(processor.process(target,std::chrono::milliseconds{1600},true,"opening-b")[0],.2);
    config.soft_start_enabled=false;processor.set_config(config);target.values.fill(.8);
    require_close(processor.process(target,std::chrono::milliseconds{1620},true,"opening-c")[0],.8);
}
void test_output_handoff_does_not_apply_smart_limit_twice() {
    OutputSignalConfig config;config.soft_start_for=std::chrono::milliseconds{600};
    config.smart_limit[0].enabled=true;
    config.smart_limit[0].lower_factor=.5;config.smart_limit[0].upper_factor=.5;
    OutputSignalProcessor processor(config);Axes target;target[0]=1;
    processor.arm(std::chrono::milliseconds{0});
    (void)processor.process(target,std::chrono::milliseconds{0},true,"a");
    require_close(processor.process(target,std::chrono::milliseconds{600},true,"a")[0],.75);
    target[0]=0;
    require_close(processor.process(target,std::chrono::milliseconds{620},true,"b")[0],.75);
    require_close(processor.process(target,std::chrono::milliseconds{920},true,"b")[0],.5);
    require_close(processor.process(target,std::chrono::milliseconds{1220},true,"b")[0],.25);
}
void test_interrupted_soft_start_returns_from_actual_command() {
    MotionEngine engine;
    OutputSignalConfig config;config.soft_start_for=std::chrono::milliseconds{800};
    config.speed_limit_enabled.fill(true);config.max_speed_per_second.fill(.25);
    OutputSignalProcessor output(config);output.arm({});
    const auto active=engine.process(orthogonal_frame());
    require_close(output.process(active.device_axes,{},true,"stage:1")[0],.5);
    double last=.5;double return_start=0;
    for(int ms=20;ms<=860;ms+=20) {
        const auto snapshot=engine.process_missing(std::chrono::milliseconds{ms});
        const bool live=snapshot.state==MotionState::Active||snapshot.state==MotionState::Holding;
        const auto value=output.process(snapshot.device_axes,std::chrono::milliseconds{ms},live,"stage:1",snapshot.safety_return_progress);
        if(ms==240) return_start=value[0];
        if(ms>=260) {
            assert(snapshot.safety_return_progress.has_value());
            assert(value[0]<=last+1e-9&&value[0]>=.5);
        }
        if(ms==260) require_close(value[0],return_start);
        if(ms==860) {assert(snapshot.state==MotionState::Idle);require_close(value[0],.5);}
        last=value[0];
    }
    // The engine's original return clock remains authoritative.
    const auto middle=engine.process_missing(std::chrono::milliseconds{550});
    require_close(*middle.safety_return_progress,.5);
    require_close(middle.device_axes[0],.75);
}
void test_safety_return_handoff_all_axes_and_reacquisition() {
    OutputSignalConfig config;config.soft_start_for=std::chrono::milliseconds{800};
    config.axis_return_position={.2,.3,.4,.6,.7,.8};
    config.speed_limit_enabled.fill(true);config.max_speed_per_second.fill(.25);
    OutputSignalProcessor output(config);output.arm({});Axes target;target.values.fill(.9);
    (void)output.process(target,{},true,"stage:1");
    const auto actual=output.process(target,std::chrono::milliseconds{200},true,"stage:1");
    // Start a new stage and lose contact before that transition completes.
    target.values.fill(.1);(void)output.process(target,std::chrono::milliseconds{220},true,"stage:2");
    const auto returned=output.process(target,std::chrono::milliseconds{240},false,"stage:2",.25);
    const auto halfway=output.process(target,std::chrono::milliseconds{300},false,"stage:2",.625);
    for(std::size_t axis=0;axis<6;++axis) {
        require_close(returned[axis],actual[axis]);
        require_close(halfway[axis],(actual[axis]+config.axis_return_position[axis])*.5);
    }
    // A delayed return sample may not move the command away from its rest.
    const auto regressed=output.process(target,std::chrono::milliseconds{320},false,"stage:2",.5);
    for(std::size_t axis=0;axis<6;++axis) require_close(regressed[axis],halfway[axis]);
    const auto reacquired=output.process(target,std::chrono::milliseconds{340},true,"stage:2");
    for(std::size_t axis=0;axis<6;++axis) require_close(reacquired[axis],halfway[axis]);
    (void)output.process(target,std::chrono::milliseconds{540},true,"stage:2");
    (void)output.process(target,std::chrono::milliseconds{560},false,"stage:2",.8);
    const auto finished=output.process(target,std::chrono::milliseconds{580},false,"stage:2",1.0);
    for(std::size_t axis=0;axis<6;++axis) require_close(finished[axis],config.axis_return_position[axis]);
    // An event-loop stall can skip directly to the safety deadline. It must
    // still return immediately rather than begin a new full return period.
    (void)output.process(target,std::chrono::milliseconds{600},true,"stage:3");
    const auto overdue=output.process(target,std::chrono::milliseconds{1500},false,"stage:3",1.0);
    for(std::size_t axis=0;axis<6;++axis) require_close(overdue[axis],config.axis_return_position[axis]);
}
void test_experiment_exit_keeps_held_snapshot_identity() {
    MotionEngine engine;OutputSignalConfig config;config.soft_start_for=std::chrono::milliseconds{800};
    OutputSignalProcessor output(config);output.arm({});
    const auto initial=engine.process(orthogonal_frame());
    assert(!initial.motion_binding_key.empty()&&initial.motion_binding_key==engine.motion_binding_key());
    (void)output.process(initial.device_axes,{},true,initial.motion_binding_key);
    const auto refreshed=engine.process(orthogonal_frame(std::chrono::milliseconds{600}));
    const auto moving=output.process(refreshed.device_axes,std::chrono::milliseconds{600},true,refreshed.motion_binding_key);
    assert(moving[0]<1);
    auto exited=orthogonal_frame(std::chrono::milliseconds{620});exited.action_active=false;exited.state="inactive";
    const auto held=engine.process(exited);
    assert(engine.motion_binding_key().empty()&&held.state==MotionState::Holding);
    assert(held.motion_binding_key==initial.motion_binding_key);
    (void)output.process(held.device_axes,std::chrono::milliseconds{620},true,held.motion_binding_key);
    const auto still_held=engine.process_missing(std::chrono::milliseconds{800});
    assert(still_held.state==MotionState::Holding);
    require_close(output.process(still_held.device_axes,std::chrono::milliseconds{800},true,still_held.motion_binding_key)[0],1);
    const auto returning=engine.process_missing(std::chrono::milliseconds{900});
    assert(returning.state==MotionState::Returning&&returning.motion_binding_key==initial.motion_binding_key);
    const auto new_contact=engine.process(orthogonal_frame(std::chrono::milliseconds{1000}));
    assert(!new_contact.safety_return_progress&&new_contact.state==MotionState::Active);
}

void test_output_speed_limit_is_per_axis_and_time_based() {
    OutputSignalConfig config;
    config.soft_start_enabled = false;
    config.speed_limit_enabled[0] = true;
    config.speed_limit_enabled[1] = true;
    config.max_speed_per_second[0] = 1.0;
    config.max_speed_per_second[1] = 2.0;
    OutputSignalProcessor processor(config);
    Axes target;
    target[0] = 1.0;
    target[1] = 1.0;
    processor.arm(std::chrono::milliseconds{0});

    const auto first = processor.process(target, std::chrono::milliseconds{0}, true);
    require_close(first[0], 0.5);
    require_close(first[1], 0.5);
    const auto second = processor.process(target, std::chrono::milliseconds{100}, true);
    require_close(second[0], 0.6);
    require_close(second[1], 0.7);
}

void test_output_waits_for_live_motion_and_does_not_delay_safety_return() {
    OutputSignalConfig config;
    config.soft_start_enabled = false;
    config.speed_limit_enabled.fill(true);
    config.max_speed_per_second.fill(0.25);
    OutputSignalProcessor processor(config);
    Axes target;
    target[0] = 1.0;
    processor.arm(std::chrono::milliseconds{0});

    require_close(processor.process(target, std::chrono::milliseconds{200}, false)[0], 0.5);
    (void)processor.process(target, std::chrono::milliseconds{200}, true);
    Axes safety_target;
    safety_target[0] = 0.25;
    require_close(processor.process(safety_target, std::chrono::milliseconds{220}, false)[0], 0.25);
}

void test_output_speed_limit_only_affects_enabled_axes() {
    OutputSignalConfig config;
    config.soft_start_enabled = false;
    config.speed_limit_enabled[0] = true;
    config.max_speed_per_second[0] = 1.0;
    OutputSignalProcessor processor(config);
    Axes target;
    target[0] = 1.0;
    target[1] = 1.0;
    processor.arm(std::chrono::milliseconds{0});

    const auto output = processor.process(target, std::chrono::milliseconds{0}, true);
    require_close(output[0], 0.5);
    require_close(output[1], 1.0);
}

void test_output_axis_disable_moves_only_selected_axis_to_return_position() {
    OutputSignalConfig config;
    config.soft_start_enabled = false;
    config.axis_output_enabled[0] = false;
    config.axis_return_position[0] = 0.2;
    OutputSignalProcessor processor(config);
    Axes target;
    target[0] = 1.0;
    target[1] = 0.2;
    processor.arm(std::chrono::milliseconds{0});

    const auto output = processor.process(target, std::chrono::milliseconds{0}, true);
    require_close(output[0], 0.2);
    require_close(output[1], 0.2);
}

void test_output_waits_at_custom_return_positions_before_live_motion() {
    OutputSignalConfig config;
    config.axis_return_position[0] = 0.3;
    config.axis_return_position[1] = 0.7;
    OutputSignalProcessor processor(config);
    Axes target;
    target[0] = 1.0;
    target[1] = 0.0;
    processor.arm(std::chrono::milliseconds{0});

    const auto output = processor.process(target, std::chrono::milliseconds{100}, false);
    require_close(output[0], 0.3);
    require_close(output[1], 0.7);
    const auto first_live = processor.process(target, std::chrono::milliseconds{100}, true);
    require_close(first_live[0], 0.3);
    require_close(first_live[1], 0.7);
}

void test_output_axis_disable_obeys_its_speed_limit() {
    OutputSignalConfig config;
    config.soft_start_enabled = false;
    config.speed_limit_enabled[0] = true;
    config.max_speed_per_second[0] = 1.0;
    OutputSignalProcessor processor(config);
    Axes target;
    target[0] = 1.0;
    processor.arm(std::chrono::milliseconds{0});
    for (int tick = 0; tick <= 5; ++tick) {
        (void)processor.process(target, std::chrono::milliseconds{tick * 100}, true);
    }
    require_close(processor.current()[0], 1.0);

    config.axis_output_enabled[0] = false;
    processor.set_config(config);
    require_close(processor.process(target, std::chrono::milliseconds{600}, true)[0], 0.9);
}

void test_output_disabled_axis_stays_at_return_position_during_stream_return() {
    OutputSignalConfig config;
    config.soft_start_enabled = false;
    config.axis_output_enabled[0] = false;
    config.axis_return_position[0] = 0.2;
    OutputSignalProcessor processor(config);
    Axes target;
    target[0] = 1.0;
    processor.arm(std::chrono::milliseconds{0});
    require_close(processor.process(target, std::chrono::milliseconds{0}, true)[0], 0.2);

    Axes returning;
    returning[0] = 0.8;
    require_close(processor.process(returning, std::chrono::milliseconds{100}, false)[0], 0.2);
}

void test_smart_limit_value_mode_supports_zero_and_one_factors() {
    OutputSignalConfig config;
    config.soft_start_enabled = false;
    auto& smart_limit = config.smart_limit[0];
    smart_limit.enabled = true;
    smart_limit.target_value = 0.25;
    smart_limit.lower_factor = 0.0;
    smart_limit.upper_factor = 0.0;
    OutputSignalProcessor processor(config);
    Axes target;
    target[0] = 0.9;
    processor.arm(std::chrono::milliseconds{0});
    require_close(processor.process(target, std::chrono::milliseconds{0}, true)[0], 0.25);

    smart_limit.lower_factor = 1.0;
    smart_limit.upper_factor = 1.0;
    processor.set_config(config);
    require_close(processor.process(target, std::chrono::milliseconds{20}, true)[0], 0.9);
}

void test_smart_limit_speed_mode_blends_from_current_output() {
    OutputSignalConfig config;
    config.soft_start_enabled = false;
    auto& smart_limit = config.smart_limit[0];
    smart_limit.enabled = true;
    smart_limit.mode = SmartLimitMode::Speed;
    smart_limit.lower_factor = 0.5;
    smart_limit.upper_factor = 0.5;
    OutputSignalProcessor processor(config);
    Axes target;
    target[0] = 1.0;

    for (const int hz : {20, 50, 100}) {
        processor.arm(std::chrono::milliseconds{0});
        require_close(processor.process(target, std::chrono::milliseconds{0}, true)[0], 0.53125);
        require_close(processor.process(target, std::chrono::milliseconds{0}, true)[0], 0.53125);
        for (int i = 1; i <= hz / 2; ++i)
            (void)processor.process(target, std::chrono::milliseconds{i * 1000 / hz}, true);
        require_close(processor.current()[0], 1.0 - .5 * std::pow(.9375, 26));
    }
}

void test_smart_limit_holds_endpoints_and_interpolates_between_them() {
    OutputSignalConfig config;
    config.soft_start_enabled = false;
    for (std::size_t index = 0; index < 3; ++index) {
        auto& smart_limit = config.smart_limit[index];
        smart_limit.enabled = true;
        smart_limit.input_axis = index;
        smart_limit.target_value = 0.0;
        smart_limit.lower_input = 0.25;
        smart_limit.lower_factor = 0.8;
        smart_limit.upper_input = 0.75;
        smart_limit.upper_factor = 0.2;
    }
    OutputSignalProcessor processor(config);
    Axes target;
    target[0] = 0.1;
    target[1] = 0.5;
    target[2] = 0.9;
    processor.arm(std::chrono::milliseconds{0});

    const auto output = processor.process(target, std::chrono::milliseconds{0}, true);
    require_close(output[0], 0.08);
    require_close(output[1], 0.25);
    require_close(output[2], 0.18);
}

void test_smart_limit_x_coordinates_change_transition_location() {
    OutputSignalConfig config;
    config.soft_start_enabled = false;
    auto& smart_limit = config.smart_limit[0];
    smart_limit.enabled = true;
    smart_limit.target_value = 0.0;
    smart_limit.lower_input = 0.2;
    smart_limit.lower_factor = 1.0;
    smart_limit.upper_input = 0.4;
    smart_limit.upper_factor = 0.0;
    OutputSignalProcessor processor(config);
    Axes target;
    target[0] = 0.25;
    processor.arm(std::chrono::milliseconds{0});
    require_close(processor.process(target, std::chrono::milliseconds{0}, true)[0], 0.1875);

    smart_limit.lower_input = 0.0;
    smart_limit.upper_input = 0.1;
    processor.set_config(config);
    require_close(processor.process(target, std::chrono::milliseconds{20}, true)[0], 0.0);
}

void test_smart_limit_uses_selected_driver_axes_from_one_snapshot() {
    OutputSignalConfig config;
    config.soft_start_enabled = false;
    auto& first = config.smart_limit[1];
    first.enabled = true;
    first.input_axis = 0;
    first.target_value = 0.0;
    first.lower_input = 0.0;
    first.lower_factor = 0.0;
    first.upper_input = 1.0;
    first.upper_factor = 1.0;
    auto& second = config.smart_limit[2];
    second.enabled = true;
    second.input_axis = 1;
    second.target_value = 0.0;
    second.lower_input = 0.0;
    second.lower_factor = 0.0;
    second.upper_input = 1.0;
    second.upper_factor = 1.0;
    OutputSignalProcessor processor(config);
    Axes target;
    target[0] = 0.25;
    target[1] = 0.8;
    target[2] = 0.6;
    processor.arm(std::chrono::milliseconds{0});

    const auto output = processor.process(target, std::chrono::milliseconds{0}, true);
    require_close(output[0], 0.25);
    require_close(output[1], 0.2);
    require_close(output[2], 0.48);
}

void test_smart_limit_reads_disabled_driver_return_position() {
    OutputSignalConfig config;
    config.soft_start_enabled = false;
    config.axis_output_enabled[0] = false;
    config.axis_return_position[0] = 0.2;
    auto& smart_limit = config.smart_limit[1];
    smart_limit.enabled = true;
    smart_limit.input_axis = 0;
    smart_limit.target_value = 0.0;
    smart_limit.lower_input = 0.0;
    smart_limit.lower_factor = 0.0;
    smart_limit.upper_input = 1.0;
    smart_limit.upper_factor = 1.0;
    OutputSignalProcessor processor(config);
    Axes target;
    target[0] = 1.0;
    target[1] = 0.8;
    processor.arm(std::chrono::milliseconds{0});

    const auto output = processor.process(target, std::chrono::milliseconds{0}, true);
    require_close(output[0], 0.2);
    require_close(output[1], 0.16);
    require_close(processor.smart_limit_inputs()[0], 0.2);
}

void test_smart_limit_normalizes_control_points_and_driver_axis() {
    OutputSignalConfig config;
    auto& reversed = config.smart_limit[0];
    reversed.input_axis = 99;
    reversed.lower_input = 1.2;
    reversed.lower_factor = -1.0;
    reversed.upper_input = -0.2;
    reversed.upper_factor = 2.0;
    config.smart_limit[1].lower_input = 0.5;
    config.smart_limit[1].upper_input = 0.5;
    OutputSignalProcessor processor(config);

    const auto& normalized = processor.config();
    assert(normalized.smart_limit[0].input_axis == 5);
    require_close(normalized.smart_limit[0].lower_input, 0.0);
    require_close(normalized.smart_limit[0].lower_factor, 1.0);
    require_close(normalized.smart_limit[0].upper_input, 1.0);
    require_close(normalized.smart_limit[0].upper_factor, 0.0);
    assert(normalized.smart_limit[1].upper_input - normalized.smart_limit[1].lower_input >= 0.01 - 1e-9);
}

void test_direct_profile_uses_reference_length_and_axis_mask() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    frame.l0_reference_length = true;
    frame.active_axes = {true, false, false, false, false, false};
    frame.participants[0].bones["Penis09"].position.y = 2.0;
    frame.participants[1].bones["M_Gen"].position.y = 0.5;
    const auto snapshot = engine.process(frame);
    require_close(snapshot.raw_axes[0], 0.25);
    for (std::size_t index = 1; index < 6; ++index) require_close(snapshot.raw_axes[index], 0.5);
}

void test_direct_profile_can_calibrate_signed_l0_range() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    frame.l0_reference_length = true;
    frame.direct_l0_min_meters = -0.20;
    frame.direct_l0_max_meters = 0.80;
    frame.participants[1].bones["M_Gen"].position.y = 0.30;
    const auto snapshot = engine.process(frame);
    require_close(snapshot.raw_axes[0], 0.5);
}

void test_direct_profile_can_invert_l0_without_flipping_global_setting() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    frame.l0_reference_length = true;
    frame.direct_l0_min_meters = 0.0;
    frame.direct_l0_max_meters = 1.0;
    frame.direct_l0_inverted = true;
    frame.participants[1].bones["M_Gen"].position.y = 0.25;
    require_close(engine.process(frame).raw_axes[0], 0.75);
}

EngineSnapshot process_l0(MotionEngine& engine, MotionFrame& frame, const double value, const int milliseconds) {
    frame.participants[1].bones["M_Gen"].position.y = value;
    frame.monotonic_time = std::chrono::milliseconds{milliseconds};
    ++frame.sequence;
    return engine.process(frame);
}

void learn_l0_loop(MotionEngine& engine, MotionFrame& frame, const double low, const double high) {
    (void)process_l0(engine, frame, low, 0);
    for (int step = 1; step <= 8; ++step) {
        (void)process_l0(engine, frame, step % 2 == 0 ? low : high, step * 100);
    }
}

void test_l0_direction_precedes_asymmetric_travel() {
    for (bool global : {false, true}) for (bool direct : {false, true}) {
        const bool inverted = global != direct;
        ContactConfig contact; contact.invert_l0 = global;
        for (bool all : {false, true}) for (bool activity : {false, true}) {
            MotionEngine engine(contact);
            engine.set_axis_travel_preference(0, {true, 0, .6, 4});
            auto tuning = engine.axis_tuning(); tuning[0].gain = .5; engine.set_axis_tuning(tuning);
            auto frame = orthogonal_frame();
            frame.direct_l0_inverted = direct; frame.l0_reference_length = true;
            frame.all_contacts = all; frame.l0_activity_window = activity;
            // Explicit windows must learn even outside the physical segment.
            // All-contact preference also uses a window without an explicit request.
            const double low = activity ? 1.2 : .2, high = low + .2;
            learn_l0_loop(engine, frame, low, high);
            frame.capture_monotonic_us = 1'400'000;
            const auto a = process_l0(engine, frame, low, 1400);
            frame.capture_monotonic_us = 1'480'000;
            const auto b = process_l0(engine, frame, high, 1480);
            require_close(a.raw_axes[0], inverted ? .6 : 0);
            require_close(b.raw_axes[0], inverted ? 0 : .6);
            require_close(a.device_axes[0], inverted ? .45 : .15);
            require_close(b.device_axes[0], inverted ? .15 : .45);
            require_close(b.contact.axial_meters, high);
            assert(b.stroke_phase.direction == (inverted ? StrokeDirection::Decreasing : StrokeDirection::Increasing));
            frame.direct_l0_inverted = !direct;
            frame.capture_monotonic_us = 1'500'000;
            const auto changed = process_l0(engine, frame, high, 1500);
            assert(changed.stroke_phase.direction == StrokeDirection::Unknown);
            assert(changed.preferred_travel[0].state == PreferredTravelState::Learning);
        }
    }
}

void test_inverted_dynamic_travel_follows_calibrated_stroke() {
    MotionEngine normal, inverted, fixed;
    for (auto* engine : {&normal, &inverted, &fixed}) engine->set_axis_travel_preference(0, {true, 0, .6, 4});
    normal.set_l0_dynamic_travel({true,.25}); inverted.set_l0_dynamic_travel({true,.25});
    auto f = orthogonal_frame(); f.all_contacts = true;
    auto mirrored = f; mirrored.direct_l0_inverted = true;
    double variation = 0;
    for (int i=0; i<500; ++i) {
        const double y = .3 + .1*std::cos(i*2*std::numbers::pi/50);
        const auto a = process_l0(normal, f, y, i*20);
        const auto b = process_l0(inverted, mirrored, 1-y, i*20);
        const auto base = process_l0(fixed, f, y, i*20);
        require_close(a.raw_axes[0], b.raw_axes[0]);
        variation = std::max(variation, std::abs(a.raw_axes[0]-base.raw_axes[0]));
    }
    assert(variation>.05);
}

void test_activity_window_preserves_offset_strokes_and_resets_binding() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    frame.l0_activity_window = true;
    frame.participants[0].bones["Penis09"].position.y = 0.32;
    // Both points exceed the full shaft length, but their motion is real.
    require_close(process_l0(engine, frame, 0.50, 0).raw_axes[0], 0.5);
    require_close(process_l0(engine, frame, 0.54, 100).raw_axes[0], 0.625);
    require_close(process_l0(engine, frame, 0.50, 200).raw_axes[0], 0.5);
    frame.action_phase = "other";
    require_close(process_l0(engine, frame, -0.50, 300).raw_axes[0], 0.5);
    require_close(process_l0(engine, frame, -0.46, 400).raw_axes[0], 0.625);
    frame.session_id = "new-session";
    require_close(process_l0(engine, frame, 1.50, 500).raw_axes[0], 0.5);
    frame.direct_l0_min_meters = 1.0; frame.direct_l0_max_meters = 2.0;
    require_close(process_l0(engine, frame, 1.25, 600).raw_axes[0], 0.25);
}

void test_activity_window_learns_physical_travel_without_double_expansion() {
    MotionEngine engine;
    engine.set_axis_travel_preference(0, {true, 0.15, 0.85, 4.0});
    auto frame = orthogonal_frame();
    frame.l0_activity_window = true;
    frame.participants[0].bones["Penis09"].position.y = 0.32;
    learn_l0_loop(engine, frame, 0.50, 0.60);
    const auto high = process_l0(engine, frame, 0.60, 1400);
    require_close(high.raw_axes[0], 0.85);
    require_close(process_l0(engine, frame, 0.50, 1500).raw_axes[0], 0.15);
    assert(high.preferred_travel[0].state == PreferredTravelState::Locked);
    // No artificial changes while the game holds a pose.
    require_close(process_l0(engine, frame, 0.50, 2500).raw_axes[0], 0.15);
}

void test_activity_window_passes_continuous_slow_motion() {
    MotionEngine engine;
    auto frame = orthogonal_frame(); frame.l0_activity_window = true;
    frame.participants[0].bones["Penis09"].position.y = 0.32;
    auto previous = process_l0(engine, frame, 0.5, 0).raw_axes[0];
    for (int sample = 1; sample <= 250; ++sample) {
        const auto current = process_l0(engine, frame, 0.5 + sample * 0.00001, sample * 20).raw_axes[0];
        require_close(current - previous, 0.00001 / 0.32);
        previous = current;
    }
}

void test_activity_window_freezes_during_rotation() {
    const PreferredTravelConfig config{true, .15, .85, 4.0};
    for (bool learned : {false, true}) {
        ActivityWindow window;
        int tick = 0;
        const auto sample = [&](double value, double weight = 1.0) {
            return window.update(value, .2, "rotation", std::chrono::milliseconds{20 * tick++}, config, weight, true);
        };
        sample(.1); sample(.12); sample(.08); // one pending turn
        if (learned) sample(.1);
        for (int i = 0; i < 700; ++i) sample(i % 2 ? .101 : .099, .94);
        require_close(sample(.11, 0), .55);
        require_close(sample(.11, .5), learned ? .6125 : .55);
        require_close(sample(.11), learned ? .675 : .55);
        sample(.12); sample(.11); // no half-stroke spanning the suppressed samples
        const auto status = window.status(config);
        assert(status.state == (learned ? PreferredTravelState::Locked : PreferredTravelState::Learning));
        require_close(status.observed_travel, learned ? .2 : 0);
    }
}

void test_activity_window_retains_compound_loops() {
    ActivityWindow window;
    const PreferredTravelConfig config{true, 0.15, 0.85, 4.0};
    // Several different excursions occur inside the same eight-second loop.
    const std::array<double, 8> points{0.392, 0.507, 0.487, 0.537, 0.480, 0.535, 0.515, 0.523};
    double low = 1.0, high = 0.0;
    for (int sample = 0; sample <= 1200; ++sample) {
        const auto second = sample / 50;
        const auto fraction = (sample % 50) / 50.0;
        const auto value = points[second % 8] + (points[(second + 1) % 8] - points[second % 8]) * fraction;
        const auto output = window.update(value, 0.32, "compound", std::chrono::milliseconds{sample * 20}, config);
        if (sample >= 800) { low = std::min(low, output); high = std::max(high, output); }
    }
    require_close(low, 0.15); require_close(high, 0.85);
}

void test_all_contact_activity_normalizes_measured_travel() {
    for (const double length : {0.08, 0.40, 0.80}) {
        for (const bool preferred : {false, true}) {
            ActivityWindow window;
            const PreferredTravelConfig config{preferred, .15, .85, 4.0};
            double low=1,high=0;
            for(int i=0;i<1200;++i) {
                // Identical 2 cm travel on different rigs must use the same
                // learned source scale, independently of device preference.
                const double axial=.1+.01*std::sin(i*.02*2*std::numbers::pi);
                const auto value=window.update(axial,length,"rig",std::chrono::milliseconds{i*20},config,1.0,true);
                if(i>=1000) {low=std::min(low,value);high=std::max(high,value);}
            }
            assert(std::abs(high-low-(preferred?.7:.8))<.01);
            // A new binding starts unlearned at its own live offset.
            require_close(window.update(.4,length,"replacement",std::chrono::seconds{30},config,1.0,true),.5);
        }
    }
    ActivityWindow physical;
    double low=1,high=0;
    for(int i=0;i<1200;++i) {
        const double axial=.1+.01*std::sin(i*.02*2*std::numbers::pi);
        const auto value=physical.update(axial,.8,"rotation-dominant",std::chrono::milliseconds{i*20},{},0.0,true);
        if(i>=1000) {low=std::min(low,value);high=std::max(high,value);}
    }
    assert(high-low<.026); // Rotation protection still removes expansion.

    ActivityWindow noise,drift;
    for(int i=0;i<1200;++i) {
        const auto now=std::chrono::milliseconds{i*20};
        const double axial=.1+.0005*std::sin(i*.02*2*std::numbers::pi);
        const auto value=noise.update(axial,.8,"tiny-jitter",now,{},1.0,true);
        require_close(value,.5+(axial-.1)/.8);
        const double moving=.1+i*.00001;
        require_close(drift.update(moving,.8,"one-way",now,{},1.0,true),.5+(moving-.1)/.8);
    }
    MotionEngine engine;
    auto frame=orthogonal_frame();frame.all_contacts=true;frame.l0_activity_window=true;
    frame.participants[0].bones["Penis09"].position.y=.8;
    low=1;high=0;
    for(int i=0;i<1200;++i) {
        const double axial=.1+.01*std::sin(i*.02*2*std::numbers::pi);
        const auto result=process_l0(engine,frame,axial,i*20);
        require_close(result.contact.axial_meters,axial);
        if(i>=1000) {low=std::min(low,result.raw_axes[0]);high=std::max(high,result.raw_axes[0]);}
    }
    assert(high-low>.79); // The production all-contact path opts in.
}

void test_l0_preference_follows_dominant_motion_including_cached_profiles() {
    for (const bool activity : {false, true}) {
      for (const bool cached : {false, true}) {
       for (const bool rotating : {false, true}) {
        MotionEngine engine, original;
        engine.set_axis_travel_preference(0, {true, 0.15, 0.85, 4.0});
        auto frame = orthogonal_frame();
        frame.l0_reference_length = true; frame.l0_activity_window = activity;
        // First learn a genuine short axial stroke. Keep the same action and
        // phase when it changes to an orbit, exercising an already locked gain.
        double orbit_error = 0.0, orbit_low = 1.0, orbit_high = 0.0;
        double axial_travel_low = 1.0, axial_travel_high = 0.0;
        for (int sample = 0; sample <= 1500; ++sample) {
            const auto t = sample * .02;
            const auto phase = t * 2.0 * std::numbers::pi;
            const bool orbit = t >= (cached ? 8.0 : 0.0) && t < 20.0;
            auto& pos = frame.participants[1].bones["M_Gen"].position;
            pos = {orbit ? .08 * std::cos(phase) : 0.0,
                   .5 + .015 * std::sin(phase), orbit ? .08 * std::sin(phase) : 0.0};
            // Apply a world-Y twist to the fixture's target orientation. The
            // same lateral orbit without rotation must retain L0 preference.
            const auto half_twist = orbit && rotating ? std::numbers::pi / 12 * std::sin(phase) : 0.0;
            const auto k = std::sqrt(.5);
            frame.participants[1].bones["M_Gen"].rotation = {0,
                k * (std::cos(half_twist) - std::sin(half_twist)), 0,
                -k * (std::cos(half_twist) + std::sin(half_twist))};
            frame.monotonic_time = std::chrono::milliseconds{sample * 20};
            const auto enhanced = engine.process(frame);
            const auto plain = original.process(frame);
            if (t >= 14.0 && t < 20.0) {
                orbit_error = std::max(orbit_error, std::abs(enhanced.raw_axes[0] - plain.raw_axes[0]));
                orbit_low = std::min(orbit_low, enhanced.raw_axes[0]);
                orbit_high = std::max(orbit_high, enhanced.raw_axes[0]);
                for (std::size_t axis = 1; axis < 6; ++axis)
                    require_close(enhanced.raw_axes[axis], plain.raw_axes[axis]);
            }
            if (t >= 26.0) {
                axial_travel_low = std::min(axial_travel_low, enhanced.raw_axes[0]);
                axial_travel_high = std::max(axial_travel_high, enhanced.raw_axes[0]);
            }
        }
        if (rotating) assert(orbit_error < 0.0001);
        else assert(orbit_high - orbit_low > 0.10);
        assert(axial_travel_high - axial_travel_low > 0.10);
       }
      }
    }
}

void test_l0_preference_gate_observes_rotation_and_active_axis_mask() {
    for (const bool rotation_enabled : {false, true}) {
        L0PreferenceGate gate;
        std::array<bool, 6> active{true, false, false, false, rotation_enabled, rotation_enabled};
        double weight = 1.0;
        for (int sample = 0; sample < 500; ++sample) {
            const auto phase = sample * .02 * 2.0 * std::numbers::pi;
            weight = gate.update({.1 + .001 * std::sin(phase), 0, 0, 0,
                15 * std::cos(phase), 15 * std::sin(phase)}, .2, active, true,
                "rotation", std::chrono::milliseconds{sample * 20});
        }
        if (rotation_enabled) assert(weight < 0.0001);
        else require_close(weight, 1.0);
    }
}

void test_l0_dynamic_travel_is_regular_and_keeps_source_reversals() {
    L0DynamicTravel dynamic;
    const L0DynamicTravelConfig config{true, 0.25};
    std::vector<double> cycle_lows, cycle_highs;
    double previous_input = 0.15, previous_output = 0.15;
    int input_turns = 0, output_turns = 0, input_direction = 0, output_direction = 0;
    for (int cycle = 0; cycle < 18; ++cycle) {
        double low = 1.0, high = 0.0;
        for (int sample = 0; sample <= 200; ++sample) {
            const auto fraction = sample <= 100 ? sample / 100.0 : (200 - sample) / 100.0;
            const auto input = 0.15 + 0.70 * fraction;
            const auto output = dynamic.update(input, config, 1.0, "regular");
            assert(output >= 0.1499 && output <= 0.8501);
            assert(std::abs(output - previous_output) < 0.025);
            if (cycle >= 2) {
                low = std::min(low, output); high = std::max(high, output);
                const auto next_input_direction = input > previous_input ? 1 : input < previous_input ? -1 : input_direction;
                const auto next_output_direction = output > previous_output ? 1 : output < previous_output ? -1 : output_direction;
                if (input_direction && next_input_direction != input_direction) ++input_turns;
                if (output_direction && next_output_direction != output_direction) ++output_turns;
                input_direction = next_input_direction; output_direction = next_output_direction;
            }
            previous_input = input; previous_output = output;
        }
        if (cycle >= 2) { cycle_lows.push_back(low); cycle_highs.push_back(high); }
    }
    const auto [lowest_low, highest_low] = std::minmax_element(cycle_lows.begin(), cycle_lows.end());
    const auto [lowest_high, highest_high] = std::minmax_element(cycle_highs.begin(), cycle_highs.end());
    assert(*highest_low - *lowest_low > 0.12);
    assert(*highest_high - *lowest_high > 0.12);
    assert(std::abs(input_turns - output_turns) <= 1);

    const auto held = dynamic.update(previous_input, config, 1.0, "regular");
    require_close(dynamic.update(previous_input, config, 1.0, "regular"), held);
    require_close(dynamic.update(previous_input, config, 0.0, "regular"), previous_input);
}

void test_l0_dynamic_travel_runs_after_preferred_mapping() {
    MotionEngine fixed, dynamic;
    fixed.set_axis_travel_preference(0, {true, 0.15, 0.85, 4.0});
    dynamic.set_axis_travel_preference(0, {true, 0.15, 0.85, 4.0});
    dynamic.set_l0_dynamic_travel({true, 0.25});
    auto fixed_frame = orthogonal_frame(), dynamic_frame = fixed_frame;
    fixed_frame.l0_reference_length = dynamic_frame.l0_reference_length = true;
    double maximum_difference = 0.0;
    for (int sample = 0; sample <= 1800; ++sample) {
        const auto source = 0.5 + 0.05 * std::sin(sample * .02 * 2 * std::numbers::pi);
        const auto fixed_output = process_l0(fixed, fixed_frame, source, sample * 20);
        const auto dynamic_output = process_l0(dynamic, dynamic_frame, source, sample * 20);
        if (sample >= 600) {
            maximum_difference = std::max(maximum_difference,
                std::abs(dynamic_output.raw_axes[0] - fixed_output.raw_axes[0]));
            assert(dynamic_output.raw_axes[0] >= 0.149 && dynamic_output.raw_axes[0] <= 0.851);
        }
    }
    assert(maximum_difference > 0.06);
}

void test_activity_preference_switch_changes_held_pose_smoothly() {
    ActivityWindow window;
    PreferredTravelConfig config{true, .15, .85, 4};
    double previous = .5;
    for (int i = 0; i <= 1250; ++i)
        previous = window.update(.55 + .05 * std::cos(i * .02 * 2 * std::numbers::pi),
            .32, "held", std::chrono::milliseconds{i * 20}, config);
    require_close(previous, .85);
    config.enabled = false;
    for (int i = 1251; i <= 2500; ++i) {
        const auto current = window.update(.6, .32, "held", std::chrono::milliseconds{i * 20}, config);
        assert(std::abs(current - previous) < .015);
        previous = current;
    }
    require_close(previous, .5 + .05 / .32);
    assert(window.status(config).state == PreferredTravelState::Disabled);
    config.enabled = true;
    for (int i = 2501; i <= 2550; ++i) {
        const auto current = window.update(.6, .32, "held", std::chrono::milliseconds{i * 20}, config);
        assert(std::abs(current - previous) < .015);
        previous = current;
    }
    require_close(previous, .85);
}

void test_orbit_suppression_survives_delivery_pause() {
    for (const bool activity : {false, true}) {
        MotionEngine engine;
        engine.set_axis_travel_preference(0, {true, .15, .85, 4});
        auto f = orthogonal_frame(); f.l0_reference_length = true; f.l0_activity_window = activity;
        EngineSnapshot output;
        for (int i = 0; i < 1000; ++i) {
            const auto t = i * .02, angle = t * 2 * std::numbers::pi;
            const bool orbit = t >= 8;
            f.participants[1].bones["M_Gen"].position = {orbit ? .08 * std::cos(angle) : 0,
                .5 + .015 * std::sin(angle), orbit ? .08 * std::sin(angle) : 0};
            const auto half_twist = orbit ? std::numbers::pi / 12 * std::sin(angle) : 0.0;
            const auto k = std::sqrt(.5);
            f.participants[1].bones["M_Gen"].rotation = {0,
                k * (std::cos(half_twist) - std::sin(half_twist)), 0,
                -k * (std::cos(half_twist) + std::sin(half_twist))};
            f.monotonic_time = std::chrono::milliseconds{i * 20};
            output = engine.process(f);
        }
        const auto before = output.device_axes[0];
        require_close(output.raw_axes[0], .5 + .015 * std::sin(19.98 * 2 * std::numbers::pi));
        f.monotonic_time += std::chrono::milliseconds{300};
        require_close(engine.process(f).device_axes[0], before);
        // A duplicated source timestamp must not reactivate a cached gain.
        require_close(engine.process(f).device_axes[0], before);
    }
}

void test_preferred_travel_relearns_sustained_motion_change() {
    MotionEngine engine;
    engine.set_axis_travel_preference(0, {true, .15, .85, 4});
    auto f = orthogonal_frame(); f.l0_reference_length = true;
    double low = 1, high = 0, previous = .5;
    for (int i = 0; i <= 2000; ++i) {
        const auto t = i * .02;
        const auto value = (t < 10 ? .2 : .7) + .02 * std::sin(t * 2 * std::numbers::pi);
        const auto output = process_l0(engine, f, value, i * 20);
        if (t >= 12) assert(std::abs(output.device_axes[0] - previous) < .1);
        if (t >= 30) { low = std::min(low, output.device_axes[0]); high = std::max(high, output.device_axes[0]); }
        previous = output.device_axes[0];
    }
    assert(high - low > .15);
    assert(high < .4 && low > .1);
}

EngineSnapshot process_l1(MotionEngine& engine, MotionFrame& frame, const double value, const int milliseconds) {
    // The synthetic frame's reference-forward direction is -Z and the
    // default lateral range is +/-0.15 m.
    frame.participants[1].bones["M_Gen"].position.z = -(value - 0.5) * 0.30;
    frame.monotonic_time = std::chrono::milliseconds{milliseconds};
    ++frame.sequence;
    return engine.process(frame);
}

void learn_l1_loop(MotionEngine& engine, MotionFrame& frame, const double low, const double high) {
    (void)process_l1(engine, frame, low, 0);
    for (int step = 1; step <= 8; ++step) {
        (void)process_l1(engine, frame, step % 2 == 0 ? low : high, step * 100);
    }
}

void test_l0_preferred_travel_is_disabled_by_default() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    frame.l0_reference_length = true;
    learn_l0_loop(engine, frame, 0.0, 0.2);
    const auto snapshot = process_l0(engine, frame, 0.2, 1400);
    require_close(snapshot.raw_axes[0], 0.2);
    assert(snapshot.preferred_travel[0].state == PreferredTravelState::Disabled);
}

void test_l0_preferred_travel_expands_only_after_stable_loop() {
    MotionEngine engine;
    engine.set_axis_travel_preference(0, {true, 0.0, 0.6, 4.0});
    auto frame = orthogonal_frame();
    frame.action_id = "ShortLoop";
    frame.l0_reference_length = true;

    // Before six stable half-strokes the original geometric L0 is preserved.
    for (int step = 0; step < 6; ++step) {
        const auto snapshot = process_l0(engine, frame, step % 2 == 0 ? 0.0 : 0.2, step * 100);
        assert(snapshot.preferred_travel[0].state == PreferredTravelState::Learning);
        require_close(snapshot.raw_axes[0], step % 2 == 0 ? 0.0 : 0.2);
    }
    learn_l0_loop(engine, frame, 0.0, 0.2);
    const auto high = process_l0(engine, frame, 0.2, 1400);
    assert(high.preferred_travel[0].state == PreferredTravelState::Locked);
    require_close(high.preferred_travel[0].observed_travel, 0.2);
    require_close(high.preferred_travel[0].applied_gain, 3.0);
    require_close(high.raw_axes[0], 0.6);
    require_close(process_l0(engine, frame, 0.0, 1500).raw_axes[0], 0.0);
}

void test_l0_preferred_travel_never_shrinks_large_motion() {
    MotionEngine engine;
    engine.set_axis_travel_preference(0, {true, 0.0, 0.6, 4.0});
    auto frame = orthogonal_frame();
    frame.action_id = "LargeLoop";
    frame.l0_reference_length = true;
    learn_l0_loop(engine, frame, 0.1, 0.8);
    const auto high = process_l0(engine, frame, 0.8, 1400);
    require_close(high.preferred_travel[0].applied_gain, 1.0);
    require_close(high.raw_axes[0], 0.8);
}

void test_l0_preferred_travel_ignores_trigger_after_lock() {
    MotionEngine engine;
    engine.set_axis_travel_preference(0, {true, 0.0, 0.6, 4.0});
    auto frame = orthogonal_frame();
    frame.action_id = "TriggerLoop";
    frame.l0_reference_length = true;
    learn_l0_loop(engine, frame, 0.0, 0.2);
    (void)process_l0(engine, frame, 0.2, 1400);
    const auto trigger = process_l0(engine, frame, 0.3, 1500);
    require_close(trigger.raw_axes[0], 0.9);
    require_close(trigger.preferred_travel[0].observed_travel, 0.2);
    require_close(trigger.preferred_travel[0].applied_gain, 3.0);
}

void test_l0_preferred_travel_caps_gain_and_caches_by_action() {
    MotionEngine engine;
    engine.set_axis_travel_preference(0, {true, 0.0, 0.6, 4.0});
    auto frame = orthogonal_frame();
    frame.action_id = "TinyLoop";
    frame.l0_reference_length = true;
    learn_l0_loop(engine, frame, 0.0, 0.1);
    const auto limited = process_l0(engine, frame, 0.1, 1400);
    assert(limited.preferred_travel[0].state == PreferredTravelState::Limited);
    require_close(limited.preferred_travel[0].applied_gain, 4.0);
    require_close(limited.raw_axes[0], 0.4);

    frame.action_id = "OtherLoop";
    assert(process_l0(engine, frame, 0.1, 1500).preferred_travel[0].state == PreferredTravelState::Learning);
    frame.action_id = "TinyLoop";
    const auto cached = process_l0(engine, frame, 0.1, 1600);
    assert(cached.preferred_travel[0].state == PreferredTravelState::Limited);
    require_close(cached.raw_axes[0], 0.4);

    engine.reset_axis_travel_learning(0);
    const auto reset = process_l0(engine, frame, 0.1, 1700);
    assert(reset.preferred_travel[0].state == PreferredTravelState::Learning);
    require_close(reset.raw_axes[0], 0.1);
}

void test_l0_preferred_travel_does_not_learn_noise_or_one_way_motion() {
    MotionEngine engine;
    engine.set_axis_travel_preference(0, {true, 0.0, 0.6, 4.0});
    auto frame = orthogonal_frame();
    frame.action_id = "OneWay";
    frame.l0_reference_length = true;
    for (int step = 0; step <= 10; ++step) {
        const auto value = static_cast<double>(step) * 0.05;
        const auto snapshot = process_l0(engine, frame, value, step * 100);
        assert(snapshot.preferred_travel[0].state == PreferredTravelState::Learning);
        require_close(snapshot.raw_axes[0], value);
    }
    for (int step = 11; step <= 30; ++step) {
        const auto value = 0.5 + (step % 2 == 0 ? 0.003 : -0.003);
        const auto snapshot = process_l0(engine, frame, value, step * 100);
        assert(snapshot.preferred_travel[0].state == PreferredTravelState::Learning);
        require_close(snapshot.raw_axes[0], value);
    }
}

void test_l0_preferred_travel_runs_before_manual_gain() {
    MotionEngine engine;
    auto tuning = engine.axis_tuning();
    tuning[0].gain = 1.5;
    engine.set_axis_tuning(tuning);
    engine.set_axis_travel_preference(0, {true, 0.0, 0.6, 4.0});
    auto frame = orthogonal_frame();
    frame.action_id = "GainLoop";
    frame.l0_reference_length = true;
    learn_l0_loop(engine, frame, 0.0, 0.2);
    const auto high = process_l0(engine, frame, 0.2, 1400);
    require_close(high.raw_axes[0], 0.6);
    require_close(high.device_axes[0], 0.75);
}

void test_preferred_travel_is_independent_for_other_axes() {
    MotionEngine engine;
    engine.set_axis_travel_preference(1, {true, 0.2, 0.8, 4.0});
    auto frame = orthogonal_frame();
    frame.action_id = "L1ShortLoop";
    frame.l0_reference_length = true;
    learn_l1_loop(engine, frame, 0.4, 0.6);

    const auto high = process_l1(engine, frame, 0.6, 1400);
    assert(high.preferred_travel[0].state == PreferredTravelState::Disabled);
    assert(high.preferred_travel[1].state == PreferredTravelState::Locked);
    require_close(high.preferred_travel[1].observed_travel, 0.2);
    require_close(high.preferred_travel[1].applied_gain, 3.0);
    require_close(high.raw_axes[1], 0.8);
    require_close(high.raw_axes[0], 0.5);
}

void test_preferred_travel_maps_stable_endpoints_to_configured_interval() {
    MotionEngine engine;
    engine.set_axis_travel_preference(0, {true, 0.1, 0.7, 4.0});
    auto frame = orthogonal_frame();
    frame.action_id = "OffsetPreferredRange";
    frame.l0_reference_length = true;
    learn_l0_loop(engine, frame, 0.2, 0.4);

    require_close(process_l0(engine, frame, 0.2, 1400).raw_axes[0], 0.1);
    require_close(process_l0(engine, frame, 0.4, 1500).raw_axes[0], 0.7);
    // A short extra movement keeps the same fixed mapping and can extend
    // beyond the learned preferred interval without changing it.
    require_close(process_l0(engine, frame, 0.5, 1600).raw_axes[0], 1.0);
}

void test_rotational_preferred_travel_uses_conservative_gain_cap() {
    MotionEngine engine;
    engine.set_axis_travel_preference(2, {true, 0.2, 0.8, 4.0});
    engine.set_axis_travel_preference(3, {true, 0.2, 0.8, 4.0});
    require_close(engine.axis_travel_preferences()[2].maximum_gain, 4.0);
    require_close(engine.axis_travel_preferences()[3].maximum_gain, 2.0);
}

void test_safety_distance_blocks_far_initial_signal_and_learning() {
    MotionEngine engine;
    auto contact = engine.contact_config();
    contact.safety_distance_enabled = true;
    contact.safety_distance_meters = 0.10;
    engine.set_contact_config(contact);
    engine.set_axis_travel_preference(0, {true, 0.0, 0.6, 4.0});

    auto frame = orthogonal_frame();
    frame.action_id = "FarInitialization";
    frame.l0_reference_length = true;
    frame.participants[1].bones["M_Gen"].position.x = 0.20;
    for (int step = 0; step <= 8; ++step) {
        const auto snapshot = process_l0(engine, frame, step % 2 == 0 ? 0.1 : 0.3, step * 100);
        assert(snapshot.state == MotionState::Idle);
        require_close(snapshot.device_axes[0], 0.5);
    }

    frame.participants[1].bones["M_Gen"].position.x = 0.0;
    const auto entered = process_l0(engine, frame, 0.1, 1000);
    assert(entered.state == MotionState::Active);
    assert(entered.preferred_travel[0].state == PreferredTravelState::Learning);
    assert(entered.preferred_travel[0].stable_half_strokes == 0);

    frame.participants[1].bones["M_Gen"].position.x = 0.20;
    assert(process_l0(engine, frame, 0.2, 1100).state == MotionState::Holding);
}

void test_safety_distance_is_backward_compatible_when_disabled() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    frame.participants[1].bones["M_Gen"].position.x = 0.30;
    assert(engine.process(frame).state == MotionState::Active);
}

void test_humanoid_pelvis_plane_overrides_single_support_rotation() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    auto& reference = frame.participants[0];
    reference.bones.emplace("M_Spine1", pose("M_Spine1", {0, 1, 0}));
    reference.bones.emplace("L_Thigh", pose("L_Thigh", {-1, 0, 0}));
    reference.bones.emplace("R_Thigh", pose("R_Thigh", {1, 0, 0}));
    frame.participants[1].bones["M_Gen"].position = {0.10, 0.5, 0};
    const auto snapshot = engine.process(frame);
    // The default support mapping uses -local X. The validated pelvis plane
    // uses the named left/right landmarks, so positive world X is L2-positive.
    assert(snapshot.raw_axes[2] > 0.5);
}

void test_profile_plane_uses_native_nonhuman_landmarks() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    auto& reference = frame.participants[0];
    reference.bones.emplace("Root_M", pose("Root_M", {0, 0, 0}));
    reference.bones.emplace("Chest_M", pose("Chest_M", {0, 1, 0}));
    reference.bones.emplace("Hip_L", pose("Hip_L", {-1, 0, 0}));
    reference.bones.emplace("Hip_R", pose("Hip_R", {1, 0, 0}));
    frame.reference_plane = BodyReferencePlane{"quadruped_trunk", "Root_M", "Chest_M", "Hip_L", "Hip_R"};
    frame.participants[1].bones["M_Gen"].position = {0.10, 0.5, 0};
    const auto snapshot = engine.process(frame);
    assert(snapshot.raw_axes[2] > 0.5);
}

void test_twist_remains_relative_when_reference_crosses_a_turn() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    // The target's local Z axis travels through more than one signed-angle
    // revolution. R0 must stay the shortest displacement from its activation
    // baseline, rather than becoming a continuously increasing turn counter.
    frame.participants[1].bones["M_Gen"].rotation = {1, 0, 0, 0};
    (void)engine.process(frame);
    frame.participants[1].bones["M_Gen"].rotation = {-0.1736481776669303, 0, 0.984807753012208, 0};
    (void)engine.process(frame);
    frame.participants[1].bones["M_Gen"].rotation = {-0.9396926207859084, 0, -0.3420201433256687, 0};
    const auto snapshot = engine.process(frame);
    assert(std::abs(snapshot.contact.twist_degrees) <= 180.0 + 1e-6);
}

void test_pitch_crosses_signed_angle_seam_without_output_jump() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    const auto one_degree = std::numbers::pi / 180.0;
    // Rotating the target basis by +/-1 degree around local X places its up
    // vector on opposite numeric sides of the signed-angle 180-degree seam.
    // The physical change is only two degrees, so R2 must remain continuous.
    frame.participants[1].bones["M_Gen"].rotation = {
        std::cos(one_degree * 0.5), std::sin(one_degree * 0.5), 0, 0};
    (void)engine.process(frame);
    frame.participants[1].bones["M_Gen"].rotation = {
        std::cos(one_degree * 0.5), -std::sin(one_degree * 0.5), 0, 0};
    const auto snapshot = engine.process(frame);
    assert(std::abs(snapshot.contact.pitch_degrees) < 3.0);
    assert(std::abs(snapshot.raw_axes[5] - 0.5) < 0.06);
}

void test_target_contact_frame_replaces_only_rotation_basis() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    auto& target = frame.participants[1];
    target.bones.emplace("M_Clit", pose("M_Clit", {0, 0.5, 1.0}));
    target.bones.emplace("L_Labia", pose("L_Labia", {-1.0, 0.5, 0}));
    target.bones.emplace("R_Labia", pose("R_Labia", {1.0, 0.5, 0}));
    frame.target_frame = TargetContactFrame{
        "plane_normal", "M_Gen", "M_Gen", "M_Clit", "L_Labia", "R_Labia"};

    const auto snapshot = engine.process(frame);
    assert(snapshot.contact.target_mode == "target_contact_frame");
    // The frame changes only R0/R1/R2. Contact position and translations are
    // still sourced from the original selected M_Gen point.
    require_close(snapshot.raw_axes[0], 1.0);
    require_close(snapshot.raw_axes[1], 0.5);
    require_close(snapshot.raw_axes[2], 0.5);
}

void test_target_plane_intersection_drives_translation_axes() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    frame.l0_reference_length = true;
    auto& target = frame.participants[1];
    // The entrance point is offset from the Reference axis while the nearby
    // landmarks tilt its plane. The resulting line-plane intersection is
    // deeper than the legacy axial projection and has a lateral residual.
    target.bones["M_Gen"].position = {0.03, 0.5, 0};
    target.bones.emplace("M_Clit", pose("M_Clit", {0.03, 0.6, 0.1}));
    target.bones.emplace("L_Labia", pose("L_Labia", {-0.02, 0.5, -0.02}));
    target.bones.emplace("R_Labia", pose("R_Labia", {0.08, 0.5, 0.02}));
    frame.target_frame = TargetContactFrame{
        "plane_intersection", "M_Gen", "M_Gen", "M_Clit", "L_Labia", "R_Labia"};

    const auto snapshot = engine.process(frame);
    assert(snapshot.contact.target_mode == "target_plane_blended");
    const auto alignment = 0.01 / std::sqrt(0.004 * 0.004 + 0.01 * 0.01 + 0.01 * 0.01);
    const auto blend_position = (alignment - 0.25) / (0.75 - 0.25);
    const auto blend = blend_position * blend_position * (3.0 - 2.0 * blend_position);
    const auto expected_axial = 0.5 + 0.012 * blend;
    require_close(snapshot.contact.axial_meters, expected_axial);
    require_close(snapshot.contact.radial_meters, std::sqrt(0.03 * 0.03 + std::pow(0.5 - expected_axial, 2)));
    require_close(snapshot.raw_axes[0], expected_axial);
    require_close(snapshot.raw_axes[1], 0.5);
    require_close(snapshot.raw_axes[2], 0.4);
}

void test_target_plane_intersection_falls_back_when_parallel() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    frame.l0_reference_length = true;
    auto& target = frame.participants[1];
    // This target plane has a +Z normal while the Reference travels along +Y.
    // Their intersection is undefined, so the legacy single-point translation
    // must remain available without invalidating the motion frame.
    target.bones.emplace("M_Clit", pose("M_Clit", {0, 1.5, 0}));
    target.bones.emplace("L_Labia", pose("L_Labia", {-1.0, 0.5, 0}));
    target.bones.emplace("R_Labia", pose("R_Labia", {1.0, 0.5, 0}));
    frame.target_frame = TargetContactFrame{
        "plane_intersection", "M_Gen", "M_Gen", "M_Clit", "L_Labia", "R_Labia"};

    const auto snapshot = engine.process(frame);
    assert(snapshot.contact.target_mode == "target_plane_fallback");
    require_close(snapshot.raw_axes[0], 0.5);
    require_close(snapshot.raw_axes[1], 0.5);
    require_close(snapshot.raw_axes[2], 0.5);
}

void test_selector_resolves_frame_for_locked_functional_bone() {
    FunctionalTargetSelector selector;
    auto frame = orthogonal_frame();
    frame.action_id = "HandAction";
    auto& target = frame.participants[1];
    target.bones.erase("M_Gen");
    target.bones.emplace("R_Hand", pose("R_Hand", {0.2, 0.6, 0}));
    target.target_frames.push_back(TargetContactFrame{
        "plane_normal", "R_Hand", "R_Hand", "R_Middle_F01", "R_Pinky_F01", "R_Index_F01"});

    assert(selector.alias_target(frame, {"R_Hand"}));
    assert(frame.target_frame.has_value());
    assert(frame.target_frame->source_bone == "R_Hand");
}

void test_functional_target_priority_stays_locked_during_an_action() {
    FunctionalTargetSelector selector;
    auto frame = orthogonal_frame();
    frame.action_id = "HandAction";
    auto& target = frame.participants[1];
    target.bones.erase("M_Gen");
    target.bones.emplace("R_Hand", pose("R_Hand", {0.2, 0.6, 0}));
    target.bones.emplace("L_Hand", pose("L_Hand", {0.0, 0.4, 0}));

    assert(selector.alias_target(frame, {"R_Hand", "L_Hand"}));
    require_close(frame.participants[1].bones.at("M_Gen").position.x, 0.2);
    assert(selector.selected_bone() == "R_Hand");

    // Even when the other hand becomes much closer, the selected functional
    // target must remain stable until the action or explicit priority changes.
    frame.participants[1].bones["R_Hand"].position = {1.0, 1.0, 0};
    frame.participants[1].bones["L_Hand"].position = {0.0, 0.1, 0};
    assert(selector.alias_target(frame, {"R_Hand", "L_Hand"}));
    require_close(frame.participants[1].bones.at("M_Gen").position.x, 1.0);
    assert(selector.selected_bone() == "R_Hand");
}

void test_functional_target_releases_only_after_missing_grace() {
    FunctionalTargetSelector selector{2};
    auto frame = orthogonal_frame();
    frame.action_id = "HandAction";
    auto& target = frame.participants[1];
    target.bones.erase("M_Gen");
    target.bones.emplace("R_Hand", pose("R_Hand", {0.2, 0.6, 0}));
    target.bones.emplace("L_Hand", pose("L_Hand", {0.0, 0.4, 0}));
    assert(selector.alias_target(frame, {"R_Hand", "L_Hand"}));

    target.bones.erase("R_Hand");
    target.bones.erase("M_Gen");
    assert(!selector.alias_target(frame, {"R_Hand", "L_Hand"}));
    assert(!selector.alias_target(frame, {"R_Hand", "L_Hand"}));
    assert(selector.alias_target(frame, {"R_Hand", "L_Hand"}));
    assert(selector.selected_bone() == "L_Hand");
}

void test_functional_target_honours_explicit_reference_selection() {
    FunctionalTargetSelector selector;
    auto frame = orthogonal_frame();
    frame.action_id = "HandAction";
    frame.participants[1].bones.erase("M_Gen");
    frame.participants[1].bones.emplace("R_Hand", pose("R_Hand", {0.2, 0.6, 0}));
    Participant reference{"male:1", "male", "fallen-doll"};
    reference.bones.emplace("Penis01", pose("Penis01", {10, 0, 0}));
    Participant alternate{"female:1", "female", "fallen-doll"};
    alternate.bones.emplace("R_Hand", pose("R_Hand", {9.8, 0.4, 0}));
    frame.participants.push_back(std::move(reference));
    frame.participants.push_back(std::move(alternate));

    assert(selector.alias_target(frame, {"R_Hand"}, "Penis01", "M_Gen", "male:1"));
    assert(selector.selected_participant() == "female:1");
    require_close(frame.participants[3].bones.at("M_Gen").position.x, 9.8);
}

void test_functional_target_uses_contact_pair_for_selected_reference() {
    FunctionalTargetSelector selector;
    auto frame = orthogonal_frame();
    frame.action_id = "VaginalMouth";
    frame.participants[0].stable_key = "male:0";
    frame.participants[1].bones.emplace("M_Jaw", pose("M_Jaw", {0, 0.05, 0}));

    Participant second_reference{"male:1", "male", "fallen-doll"};
    second_reference.bones.emplace("Penis01", pose("Penis01", {10, 0, 0}));
    frame.participants.push_back(std::move(second_reference));
    frame.participants[1].bones["M_Gen"].position = {10, 0.05, 0};

    const std::unordered_map<std::string, std::vector<std::string>> pairs{
        {"male:0", {"M_Jaw"}},
        {"male:1", {"M_Gen"}},
    };
    assert(selector.alias_target(frame, {"M_Jaw", "M_Gen"}, "Penis01", "M_Gen", "male:1", pairs));
    assert(selector.selected_bone() == "M_Gen");
    require_close(frame.participants[1].bones.at("M_Gen").position.x, 10.0);
}

} // namespace

void test_adaptive_travel_uses_unclipped_measurements_without_repetition_gate() {
    const PreferredTravelConfig config{true,.15,.85,4};
    ActivityWindow clipped, drift;
    double low=1,high=0;
    for(int i=0;i<1000;++i) {
        const auto now=std::chrono::milliseconds{i*20};
        const auto angle=i*.02*2*std::numbers::pi;
        // Every original normalized sample is above 1. Learning must see the
        // real finite displacement before output clipping, then recover motion.
        const auto value=clipped.update(.06+.004*std::sin(angle),.02,"offset",now,config,1,false,.01,true);
        if(i>800) {low=std::min(low,value);high=std::max(high,value);}
        const auto moving=.01+i*.000015;
        (void)drift.update(moving,.2,"drift",now,config,1,false,.1,true);
    }
    assert(high-low>.65&&low<.2&&high>.8);
    assert(drift.status(config).state==PreferredTravelState::Learning);

    // The first measured half-stroke enables preference even below 2 mm,
    // under 60 ms, and without six similar excursions. Gain stays bounded.
    ActivityWindow short_fast;
    for (int i=0; i<4; ++i)
        (void)short_fast.update(.1+(i%2)*.0008,.2,"short-fast",
            std::chrono::milliseconds{i*20},config,1,false,.1,true);
    assert(short_fast.status(config).state!=PreferredTravelState::Learning);
    assert(short_fast.status(config).applied_gain<=config.maximum_gain);
    (void)short_fast.update(.1024,.2,"short-fast",std::chrono::milliseconds{80},config,1,false,.1,true);
    (void)short_fast.update(.1,.2,"short-fast",std::chrono::milliseconds{100},config,1,false,.1,true);
    require_close(short_fast.status(config).observed_travel,.0024/.2);
}

void test_preferred_interval_is_only_a_small_repeated_motion_goal() {
    const PreferredTravelConfig config{true,.25,.55,4};
    MotionEngine standard,driven;
    standard.set_axis_travel_preference(0,config);driven.set_axis_travel_preference(0,config);
    auto physical=orthogonal_frame();physical.all_contacts=true;physical.l0_reference_length=true;
    auto virtual_pose=physical;virtual_pose.resolved_reference_participant_key="virtual:body";
    virtual_pose.target_participant_key="body";virtual_pose.contact_route_key="virtual-body";
    virtual_pose.driven_reference_length_meters=.14;
    double standard_low=1,standard_high=0,driven_low=1,driven_high=0;
    for(int i=0;i<800;++i) {
        const double source=.5+.3*std::sin(i*.02*2*std::numbers::pi);
        const auto actual=process_l0(standard,physical,source,i*20);
        virtual_pose.monotonic_time=std::chrono::milliseconds{i*20};
        virtual_pose.capture_monotonic_us=virtual_pose.monotonic_time.count();
        virtual_pose.driven_axes=std::array<double,6>{source,.5,.5,.5,.5,.5};
        const auto body=driven.process(virtual_pose);
        assert(actual.state==MotionState::Active&&body.state==MotionState::Active);
        if(i>600) {
            require_close(actual.raw_axes[0],source);require_close(body.raw_axes[0],source);
            standard_low=std::min(standard_low,actual.raw_axes[0]);standard_high=std::max(standard_high,actual.raw_axes[0]);
            driven_low=std::min(driven_low,body.raw_axes[0]);driven_high=std::max(driven_high,body.raw_axes[0]);
        }
    }
    assert(standard_low<config.preferred_minimum&&standard_high>config.preferred_maximum);
    assert(driven_low<config.preferred_minimum&&driven_high>config.preferred_maximum);
    // A confirmed small loop may remain below the requested interval when
    // reaching it would exceed the configured gain. This is not a range clamp.
    MotionEngine limited;limited.set_axis_travel_preference(0,config);
    auto short_frame=orthogonal_frame();short_frame.all_contacts=true;short_frame.l0_reference_length=true;
    double limited_low=1,limited_high=0;EngineSnapshot small;
    for(int i=0;i<600;++i) {
        small=process_l0(limited,short_frame,.5+.01*std::sin(i*.02*2*std::numbers::pi),i*20);
        if(i>400) {limited_low=std::min(limited_low,small.raw_axes[0]);limited_high=std::max(limited_high,small.raw_axes[0]);}
    }
    assert(small.preferred_travel[0].state==PreferredTravelState::Limited);
    assert(limited_high-limited_low>.07&&limited_high-limited_low<.09);
    const auto extra=process_l0(limited,short_frame,.6,12000);
    assert(extra.raw_axes[0]>config.preferred_maximum+.15);
    // A solitary small movement remains unlearned and unchanged.
    MotionEngine one_way;one_way.set_axis_travel_preference(0,config);
    auto frame=orthogonal_frame();frame.all_contacts=true;frame.l0_reference_length=true;
    for(int i=0;i<100;++i) {
        const double source=.3+i*.0002;
        const auto result=process_l0(one_way,frame,source,i*20);
        require_close(result.raw_axes[0],source);
        assert(result.preferred_travel[0].state==PreferredTravelState::Learning);
    }
}

void test_adaptive_gain_preserves_growth_headroom_and_rest() {
    ActivityWindow window;
    const PreferredTravelConfig config{true,.25,.55,4};
    double previous=.5,low=1,high=0;
    bool larger_learned=false;
    for(int i=0;i<1400;++i) {
        const auto t=i*.02;
        const auto amplitude=t<8||t>=16?.01:.05;
        const auto value=.1+amplitude*std::sin(t*2*std::numbers::pi);
        const auto output=window.update(value,.2,"changing",std::chrono::milliseconds{i*20},config,1,false,.1,true);
        assert(std::isfinite(output)&&output>=0&&output<=1);
        if(t>10&&t<15) {low=std::min(low,output);high=std::max(high,output);}
        if(t>9.5&&t<10) larger_learned|=window.status(config).observed_travel>.4;
        if(t>19) assert(std::abs(output-previous)<.08);
        previous=output;
    }
    assert(larger_learned);
    // A larger real motion uses space outside the preferred interval.
    assert(low<config.preferred_minimum-.1&&high>config.preferred_maximum+.1);
    for(int i=1400;i<1500;++i) previous=window.update(.1,.2,"changing",std::chrono::milliseconds{i*20},config,1,false,.1,true);
    const auto held=previous;
    for(int i=1500;i<1550;++i) require_close(window.update(.1,.2,"changing",std::chrono::milliseconds{i*20},config,1,false,.1,true),held);
}

void test_dynamic_variation_keeps_extra_travel_and_uses_source_phase() {
    const L0DynamicTravelConfig config{true,.25};
    L0DynamicTravel varied,control;
    for(int cycle=0;cycle<12;++cycle) for(int i=0;i<=200;++i) {
        const double fraction=i<=100?i/100.0:(200-i)/100.0;
        const double physical=.1+.02*fraction,mapped=.15+.7*fraction;
        require_close(varied.update(mapped,config,1,"source",physical),control.update(mapped,config,1,"source",physical));
    }
    assert(varied.update(1.0,config,1,"source",.125)>.85);
    // Rebase the two observers, then vary only the mapping while the actual
    // source holds. That must not create new source turns or advance cycles.
    varied.reset();control.reset();
    for(int cycle=0;cycle<4;++cycle) for(int i=0;i<=200;++i) {
        const double fraction=i<=100?i/100.0:(200-i)/100.0;
        (void)varied.update(.15+.7*fraction,config,1,"source",.1+.02*fraction);
        (void)control.update(.15+.7*fraction,config,1,"source",.1+.02*fraction);
    }
    for(int i=0;i<100;++i) {
        (void)varied.update(.15+.03*std::sin(i*.2),config,1,"source",.1);
        (void)control.update(.15,config,1,"source",.1);
    }
    for(int i=0;i<=200;++i) {
        const double fraction=i<=100?i/100.0:(200-i)/100.0;
        require_close(varied.update(.15+.7*fraction,config,1,"source",.1+.02*fraction),
            control.update(.15+.7*fraction,config,1,"source",.1+.02*fraction));
    }
}

void test_boundary_adaptation_recovers_tip_saturated_l0() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    frame.all_contacts = true;
    frame.l0_reference_length = true;
    frame.participants[0].bones["Penis02"].position = {0.0, 0.186, 0.0};
    frame.participants[0].bones["Penis09"].position = {0.0, 0.186, 0.0};
    // Unclipped stroke inside [0, 0.186] must stay at exact 1:1 physical ratio.
    const auto natural = process_l0(engine, frame, 0.093, 0);
    require_close(natural.raw_axes[0], 0.5);
    assert(natural.preferred_travel[0].state == PreferredTravelState::Disabled);

    // Tip-saturated stroke (17.6 cm to 21.4 cm on an 18.6 cm shaft) must shift
    // inward at 1:1 natural scale without enabling Preferred Travel gain.
    MotionEngine saturated;
    double low = 1.0, high = 0.0;
    EngineSnapshot last;
    for (int i = 0; i < 300; ++i) {
        const double axial = 0.195 + 0.019 * std::sin(i * 0.02 * 2.0 * std::numbers::pi);
        last = process_l0(saturated, frame, axial, i * 20);
        if (i >= 200) {
            low = std::min(low, last.raw_axes[0]);
            high = std::max(high, last.raw_axes[0]);
        }
    }
    const double expected_travel = 0.038 / 0.186;
    assert(std::abs((high - low) - expected_travel) < 0.02);
    assert(last.preferred_travel[0].state == PreferredTravelState::Disabled);
}

void test_decoupled_reference_scales_prevent_tentacle_inflation() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    frame.all_contacts = true;
    frame.l0_reference_length = true;
    frame.participants[0].bones["Penis02"].position = {0.0, 0.80, 0.0};
    frame.participants[0].bones["Penis09"].position = {0.0, 0.80, 0.0};
    frame.reference_radius_meters = 0.045;
    frame.reference_lateral_span_meters = 0.10;
    // 6 cm off-axis: outside explicit 4.5 cm radius (even though 0.80 * 0.22 = 17.6 cm).
    frame.participants[1].bones["M_Gen"].position = {0.06, 0.40, 0.0};
    const auto outside = engine.process(frame);
    assert(!outside.contact.contact_valid);
    // 2 cm lateral offset on explicit 10 cm lateral span -> 0.5 +/- 0.10 (not 0.025).
    frame.participants[1].bones["M_Gen"].position = {0.02, 0.40, 0.0};
    const auto inside = engine.process(frame);
    assert(inside.contact.contact_valid);
    assert(std::abs(std::abs(inside.raw_axes[2] - 0.5) - 0.10) < 0.005);
}

void test_explicit_axial_span_anchors_first_contact_at_frame_one() {
    MotionEngine engine;
    auto frame = orthogonal_frame();
    frame.all_contacts = true;
    frame.l0_reference_length = true;
    frame.l0_activity_window = false;
    frame.participants[0].bones["Penis02"].position = {0.0, 0.80, 0.0};
    frame.participants[0].bones["Penis09"].position = {0.0, 0.80, 0.0};
    frame.reference_axial_span_meters = 0.18;
    // Contact starts at 65 cm along an 80 cm tentacle: frame 1 anchors at 0.5,
    // and +/-6 cm physical motion responds 1:1 immediately without learning delay.
    require_close(process_l0(engine, frame, 0.65, 0).raw_axes[0], 0.5);
    require_close(process_l0(engine, frame, 0.71, 20).raw_axes[0], 0.5 + 0.06 / 0.18);
    require_close(process_l0(engine, frame, 0.59, 40).raw_axes[0], 0.5 - 0.06 / 0.18);
}

int main() {
    test_explicit_axial_span_anchors_first_contact_at_frame_one();
    test_boundary_adaptation_recovers_tip_saturated_l0();
    test_decoupled_reference_scales_prevent_tentacle_inflation();
    test_dynamic_variation_keeps_extra_travel_and_uses_source_phase();
    test_adaptive_travel_uses_unclipped_measurements_without_repetition_gate();
    test_preferred_interval_is_only_a_small_repeated_motion_goal();
    test_adaptive_gain_preserves_growth_headroom_and_rest();
    test_contact_and_tcode();
    test_tcode_can_send_only_changed_axes_with_real_interval();
    test_slow_quantized_commands_preserve_the_observed_speed();
    test_output_soft_start_tracks_actual_command();
    test_output_reacquisition_and_target_handoff();
    test_output_handoff_does_not_apply_smart_limit_twice();
    test_interrupted_soft_start_returns_from_actual_command();
    test_safety_return_handoff_all_axes_and_reacquisition();
    test_experiment_exit_keeps_held_snapshot_identity();
    test_output_speed_limit_is_per_axis_and_time_based();
    test_output_waits_for_live_motion_and_does_not_delay_safety_return();
    test_output_speed_limit_only_affects_enabled_axes();
    test_output_axis_disable_moves_only_selected_axis_to_return_position();
    test_output_waits_at_custom_return_positions_before_live_motion();
    test_output_axis_disable_obeys_its_speed_limit();
    test_output_disabled_axis_stays_at_return_position_during_stream_return();
    test_smart_limit_value_mode_supports_zero_and_one_factors();
    test_smart_limit_speed_mode_blends_from_current_output();
    test_smart_limit_holds_endpoints_and_interpolates_between_them();
    test_smart_limit_x_coordinates_change_transition_location();
    test_smart_limit_uses_selected_driver_axes_from_one_snapshot();
    test_smart_limit_reads_disabled_driver_return_position();
    test_smart_limit_normalizes_control_points_and_driver_axis();
    test_gain_scales_output_travel();
    test_axis_inversion_is_independent();
    test_hold_and_return();
    test_custom_axis_return_position();
    test_bilateral_contact_uses_reference_depth();
    test_direct_profile_uses_reference_length_and_axis_mask();
    test_direct_profile_can_calibrate_signed_l0_range();
    test_direct_profile_can_invert_l0_without_flipping_global_setting();
    test_l0_direction_precedes_asymmetric_travel();
    test_inverted_dynamic_travel_follows_calibrated_stroke();
    test_activity_window_preserves_offset_strokes_and_resets_binding();
    test_activity_window_learns_physical_travel_without_double_expansion();
    test_activity_window_passes_continuous_slow_motion();
    test_activity_window_freezes_during_rotation();
    test_activity_window_retains_compound_loops();
    test_all_contact_activity_normalizes_measured_travel();
    test_l0_preference_follows_dominant_motion_including_cached_profiles();
    test_l0_preference_gate_observes_rotation_and_active_axis_mask();
    test_l0_dynamic_travel_is_regular_and_keeps_source_reversals();
    test_l0_dynamic_travel_runs_after_preferred_mapping();
    test_activity_preference_switch_changes_held_pose_smoothly();
    test_orbit_suppression_survives_delivery_pause();
    test_preferred_travel_relearns_sustained_motion_change();
    test_l0_preferred_travel_is_disabled_by_default();
    test_l0_preferred_travel_expands_only_after_stable_loop();
    test_l0_preferred_travel_never_shrinks_large_motion();
    test_l0_preferred_travel_ignores_trigger_after_lock();
    test_l0_preferred_travel_caps_gain_and_caches_by_action();
    test_l0_preferred_travel_does_not_learn_noise_or_one_way_motion();
    test_l0_preferred_travel_runs_before_manual_gain();
    test_preferred_travel_is_independent_for_other_axes();
    test_preferred_travel_maps_stable_endpoints_to_configured_interval();
    test_rotational_preferred_travel_uses_conservative_gain_cap();
    test_safety_distance_blocks_far_initial_signal_and_learning();
    test_safety_distance_is_backward_compatible_when_disabled();
    test_humanoid_pelvis_plane_overrides_single_support_rotation();
    test_profile_plane_uses_native_nonhuman_landmarks();
    test_twist_remains_relative_when_reference_crosses_a_turn();
    test_pitch_crosses_signed_angle_seam_without_output_jump();
    test_target_contact_frame_replaces_only_rotation_basis();
    test_target_plane_intersection_drives_translation_axes();
    test_target_plane_intersection_falls_back_when_parallel();
    test_selector_resolves_frame_for_locked_functional_bone();
    test_functional_target_priority_stays_locked_during_an_action();
    test_functional_target_releases_only_after_missing_grace();
    test_functional_target_honours_explicit_reference_selection();
    test_functional_target_uses_contact_pair_for_selected_reference();
    std::cout << "motion_bridge_core_tests: OK\n";
}
