#include "motion_bridge/motion_engine.hpp"

#include <cmath>
#include <iostream>
#include <numbers>
#include <stdexcept>

using namespace motion_bridge;

namespace {
int checks{};
void require(bool value, const char* message) {
    ++checks;
    if (!value) throw std::runtime_error(message);
}
void close(double actual, double expected, const char* message) {
    require(std::abs(actual - expected) < 1e-7, message);
}
Vec3 add(Vec3 a, Vec3 b) { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
Vec3 scale(Vec3 a, double s) { return {a.x*s, a.y*s, a.z*s}; }
Quaternion multiply(Quaternion a, Quaternion b) {
    return {a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z,
        a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
        a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
        a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w};
}
Vec3 rotate(Quaternion q, Vec3 v) {
    auto r=multiply(multiply(q,{0,v.x,v.y,v.z}),{q.w,-q.x,-q.y,-q.z});
    return {r.x,r.y,r.z};
}
Quaternion angle(Vec3 v, double degrees) {
    auto h=degrees*std::numbers::pi/360.0;
    return {std::cos(h),v.x*std::sin(h),v.y*std::sin(h),v.z*std::sin(h)};
}
Quaternion orientation(double twist, double roll, double pitch) {
    auto tilt=std::hypot(roll,pitch);
    auto swing=tilt>0 ? angle({pitch/tilt,0,-roll/tilt},tilt) : Quaternion{};
    return multiply(swing,angle({0,1,0},twist));
}
void target_pose(MotionFrame& f, Quaternion q, Vec3 origin={0,.1,0}) {
    auto& p=f.participants[1];
    p.bones["M_Gen"]={"M_Gen",origin,{}};
    p.bones["M_Spine1"]={"M_Spine1",add(origin,rotate(q,{0,0,-.1})),{}};
    p.bones["L_Thigh"]={"L_Thigh",add(origin,rotate(q,{-.06,0,0})),{}};
    p.bones["R_Thigh"]={"R_Thigh",add(origin,rotate(q,{.06,0,0})),{}};
}
MotionFrame frame(double twist=0, double roll=0, double pitch=0) {
    MotionFrame f;
    f.action_active=true; f.action_id="vaginal-fixture"; f.action_category="vaginal";
    f.game_id="geometry-test";
    Participant r; r.stable_key="reference"; r.skeleton_id="reference-fixture";
    for (const auto& b : {BonePose{"Penis01",{0,0,0},{}},BonePose{"Penis02",{0,.026,0},{}},
            BonePose{"Penis09",{0,.2,0},{}},BonePose{"M_Hips",{0,0,0},{}},
            BonePose{"M_Spine1",{0,0,.12},{}},BonePose{"L_Thigh",{-.08,0,0},{}},
            BonePose{"R_Thigh",{.08,0,0},{}}}) r.bones.emplace(b.name,b);
    Participant t; t.stable_key="target"; t.skeleton_id="target-fixture";
    f.participants={r,t};
    f.target_frame=TargetContactFrame{"plane_intersection","M_Gen","M_Gen","M_Spine1",
        "L_Thigh","R_Thigh","plane_intersection","vaginal_origin"};
    target_pose(f,orientation(twist,roll,pitch));
    return f;
}
void axes_equal(const EngineSnapshot& a,const EngineSnapshot& b,const char* message) {
    for(std::size_t i=0;i<6;++i)close(a.raw_axes[i],b.raw_axes[i],message);
}
void test_geometry_zero_is_independent_of_entry_phase() {
    MotionEngine early,late;
    (void)early.process(frame(-25,-12,9));
    auto common=frame(20,15,-10); common.monotonic_time=std::chrono::milliseconds{20};
    auto a=early.process(common),b=late.process(common);
    require(a.state==MotionState::Active && b.state==MotionState::Active,"Valid entrance must be active");
    axes_equal(a,b,"Same geometry must not depend on activation pose");
    close(a.contact.twist_degrees,20,"Twist must be relative to geometric reference");
    close(a.contact.roll_degrees,15,"Roll must be relative to geometric reference");
    close(a.contact.pitch_degrees,-10,"Pitch must be relative to geometric reference");
    early.reset_binding_state();
    axes_equal(early.process(common),b,"Session reset must not recenter a valid entrance pose");
}
void test_compound_tilt_does_not_create_twist() {
    for(double roll : {-24.,-12.,0.,12.,24.}) {
        for(double pitch : {-24.,-12.,0.,12.,24.}) {
            MotionEngine e; auto s=e.process(frame(0,roll,pitch));
            close(s.contact.twist_degrees,0,"Compound tilt must not create axial twist");
            close(s.contact.roll_degrees,roll,"Swing roll component differs");
            close(s.contact.pitch_degrees,pitch,"Swing pitch component differs");
        }
    }
}
void test_normal_and_lateral_line_symmetries() {
    auto original=frame(22,12,-8);
    MotionEngine a,b,c;
    auto expected=a.process(original);
    auto flip=original;
    auto& p=flip.participants[1];
    auto o=p.bones.at("M_Gen").position;
    auto v=p.bones.at("M_Spine1").position;
    p.bones.at("M_Spine1").position={2*o.x-v.x,2*o.y-v.y,2*o.z-v.z};
    axes_equal(expected,b.process(flip),"Equivalent plane normal must not create tilt");
    flip=original;
    std::swap(flip.participants[1].bones.at("L_Thigh").position,flip.participants[1].bones.at("R_Thigh").position);
    axes_equal(expected,c.process(flip),"Equivalent lateral line must not create a half-turn twist");
}
void test_scene_transform_and_uniform_scale_invariance() {
    auto f=frame(18,9,-14); target_pose(f,orientation(18,9,-14),{.01,.11,.008});
    MotionEngine a,b,c; auto expected=a.process(f);
    auto q=angle({.3,.4,std::sqrt(.75)},67);
    auto moved=f;
    for(auto& p:moved.participants)for(auto& [name,bone]:p.bones) {
        bone.position=add(rotate(q,bone.position),{7,-3,2});
        bone.rotation=multiply(q,bone.rotation);
    }
    axes_equal(expected,b.process(moved),"World rotation/translation must cancel in relative geometry");
    for(auto& p:f.participants)for(auto& [name,bone]:p.bones)bone.position=scale(bone.position,3);
    axes_equal(expected,c.process(f),"Uniform character scale must preserve normalized geometry");
}
void test_live_length_and_calibrated_range_precedence() {
    MotionEngine e; auto f=frame();
    target_pose(f,{}, {0,.15,0});
    close(e.process(f).raw_axes[0],.75,"Vaginal L0 must use live shaft length without a settings toggle");
    f.direct_l0_min_meters=.05; f.direct_l0_max_meters=.15;
    close(e.process(f).raw_axes[0],1,"Explicit adapter calibration must retain precedence");
    f.direct_l0_inverted=true;
    close(e.process(f).raw_axes[0],0,"Per-action L0 inversion must be preserved");
}
void test_declared_entrance_anchor_controls_all_translations() {
    auto f=frame();
    f.target_frame->origin_bone="entrance_anchor";
    f.participants[1].bones["entrance_anchor"]={"entrance_anchor",{.02,.13,.01},{}};
    MotionEngine e;auto s=e.process(f);
    close(s.raw_axes[0],.65,"L0 must use the declared physical entrance anchor");
    close(s.raw_axes[1],.55,"Surge must use the same entrance anchor as L0");
    close(s.raw_axes[2],.6,"Sway must use the same entrance anchor as L0");
    f.participants[1].bones.erase("entrance_anchor");
    f.monotonic_time=std::chrono::milliseconds{20};
    require(e.process(f).state==MotionState::Holding,"Missing physical entrance position must not silently use a different anchor");
}
void test_twist_seam_does_not_reverse_the_actuator() {
    MotionEngine e;double previous=.5;
    for(double twist : {0.,30.,60.,80.,89.,91.,100.,110.,100.,91.,89.,80.,60.,30.,0.}) {
        auto s=e.process(frame(twist));
        close(s.contact.twist_degrees,twist,"Twist must remain continuous across the lateral-line seam");
        require(std::abs(s.raw_axes[3]-previous)<.26,"A twist seam must not jump across actuator travel");
        previous=s.raw_axes[3];
    }
}
void test_pure_axial_motion_does_not_leak_into_lateral_axes() {
    MotionEngine e; auto f=frame();
    // Deliberately incline the source pelvis relative to the shaft and make
    // the target normal perpendicular. The legacy fallback projected an axial
    // stroke onto this pelvis plane.
    f.participants[0].bones.at("M_Spine1").position={0,.10,.10};
    for(int i=0;i<10;++i) {
        target_pose(f,angle({1,0,0},90),{0,.04+i*.01,0});
        f.monotonic_time=std::chrono::milliseconds{i*20};
        auto s=e.process(f);
        require(s.state==MotionState::Active&&s.contact.rotation_valid,"Perpendicular normals must preserve position and orientation");
        close(s.raw_axes[0],(.04+i*.01)/.2,"Axial fallback must follow current position");
        close(s.raw_axes[1],.5,"Pure stroke must not create surge");
        close(s.raw_axes[2],.5,"Pure stroke must not create sway");
    }
}
void test_orientation_loss_holds_then_returns_only_rotations() {
    MotionEngine e; auto initial=e.process(frame(20,18,12));
    auto f=frame(); target_pose(f,{}, {.01,.14,0});
    f.participants[1].bones.erase("L_Thigh");
    f.monotonic_time=std::chrono::milliseconds{100};
    auto held=e.process(f);
    require(held.state==MotionState::Active && !held.contact.rotation_valid,"Orientation loss must keep fresh positions active and report degraded rotation");
    close(held.raw_axes[0],.7,"Position must continue while rotations hold");
    for(std::size_t i=3;i<6;++i)close(held.raw_axes[i],initial.raw_axes[i],"Short rotation dropout must hold its own last valid orientation");
    f.monotonic_time=std::chrono::milliseconds{550};
    auto returning=e.process(f);
    close(returning.contact.roll_degrees,9,"Unavailable rotation must return after its bounded hold");
    close(returning.raw_axes[0],.7,"Rotation return must not freeze L0");
    f.monotonic_time=std::chrono::milliseconds{900};
    auto neutral=e.process(f);
    for(std::size_t i=3;i<6;++i)close(neutral.raw_axes[i],.5,"Stale rotations must not remain held indefinitely");
    f.action_id="different-action"; f.monotonic_time=std::chrono::milliseconds{1000};
    neutral=e.process(f);
    for(std::size_t i=3;i<6;++i)close(neutral.raw_axes[i],.5,"A new action must not inherit held rotations");
}
void test_oblique_tilt_tracks_through_perpendicular_without_branch_reversal() {
    for(const auto tilt_axis:{Vec3{1,0,0},Vec3{0,0,-1}}) {
        for(const auto sign:{-1.,1.}) {
            MotionEngine engine,moved;
            for(int i=0;i<=240;++i) {
                const double degrees=sign*(i<=120?i:240-i);
                auto f=frame();target_pose(f,angle(tilt_axis,degrees));
                f.monotonic_time=std::chrono::milliseconds{i*20};
                // Equivalent source-plane descriptions must not undo the
                // branch chosen across 90 degrees.
                if(i%2) std::swap(f.participants[1].bones.at("L_Thigh").position,
                    f.participants[1].bones.at("R_Thigh").position);
                const auto value=engine.process(f);
                require(value.contact.rotation_valid,"A valid oblique basis must not fail an intersection threshold");
                close(tilt_axis.x==1?value.contact.pitch_degrees:value.contact.roll_degrees,
                    degrees,"Tilt must track through 90 degrees without reversing");
                close(value.contact.twist_degrees,0,"Oblique tilt must not manufacture twist");
                // Change world coordinates at every sample; retained branch
                // information must be relative to the current reference.
                const auto q=angle({0,0,1},i*.7);
                for(auto& p:f.participants)for(auto& [name,b]:p.bones) {
                    b.position=add(rotate(q,b.position),{3,2,-1});b.rotation=multiply(q,b.rotation);
                }
                axes_equal(value,moved.process(f),"Orientation history must survive a changing world basis");
            }
        }
    }
    // Starting at a perpendicular pose is valid too; no earlier sample is
    // required to make the first directional measurement.
    auto f=frame();target_pose(f,angle({1,0,0},90));MotionEngine initial;
    const auto value=initial.process(f);
    require(value.contact.rotation_valid,"First perpendicular orientation must be measurable");
    close(value.contact.pitch_degrees,90,"First perpendicular orientation must retain its geometric angle");
}
void test_degenerate_landmarks_keep_positions_and_respect_axis_mask() {
    MotionEngine e; auto f=frame(5,8,11);
    (void)e.process(f);
    f.participants[1].bones.erase("L_Thigh");
    f.participants[1].bones.at("M_Gen").position={.02,.13,.01};
    f.active_axes[4]=false; f.monotonic_time=std::chrono::milliseconds{20};
    auto s=e.process(f);
    require(s.state==MotionState::Active && !s.contact.rotation_valid,"Missing direction landmark must degrade only orientation");
    close(s.raw_axes[0],.65,"Missing direction landmark must retain axial position");
    close(s.raw_axes[1],.55,"Missing direction landmark must retain surge");
    close(s.raw_axes[2],.6,"Missing direction landmark must retain sway");
    close(s.raw_axes[4],.5,"Adapter-disabled rotation must stay neutral during an orientation hold");
}
void test_small_angle_sweep_and_no_temporal_phase_replacement() {
    MotionEngine e;
    for(int i=0;i<300;++i) {
        double phase=i*.09;
        double axial=.10+.04*std::sin(phase);
        double roll=18*std::sin(phase*.5),pitch=22*std::cos(phase*1.25),twist=35*std::sin(phase*.25);
        auto f=frame(twist,roll,pitch);target_pose(f,orientation(twist,roll,pitch),{0,axial,0});
        f.monotonic_time=std::chrono::milliseconds{i*20};
        auto s=e.process(f);
        close(s.raw_axes[0],axial/.2,"Actual stroke peaks and pauses must not be replaced by an oscillator");
        close(s.contact.roll_degrees,roll,"Slower roll must retain its own phase");
        close(s.contact.pitch_degrees,pitch,"Pitch must retain a phase independent from L0");
        close(s.contact.twist_degrees,twist,"Slow twist must retain its independent phase");
        for(std::size_t j=0;j<6;++j) {
            require(std::isfinite(s.raw_axes[j]) && s.raw_axes[j]>=0 && s.raw_axes[j]<=1,"Geometry outputs must remain finite and bounded");
            if(j==0)close(s.device_axes[j],s.raw_axes[j],"Default stroke must retain the measured trajectory");
            else require(std::abs(s.device_axes[j]-s.raw_axes[j])<=.0025+1e-12,"Auxiliary output deviation must stay within its numerical hold tolerance");
        }
    }
}
void test_opt_in_does_not_depend_on_category_or_alias() {
    auto f=frame(20,15,10);f.target_frame->contact_semantic.clear();
    MotionEngine a;auto generic=a.process(f);
    close(generic.raw_axes[0],(.1-.08)/(.27-.08),"Vaginal category or M_Gen alias must not silently change the generic model");
    close(generic.raw_axes[4],.5,"Generic activation baseline must remain compatible");
    f.target_frame->contact_semantic="future-contact-model";
    MotionEngine b;axes_equal(generic,b.process(f),"Unknown optional semantics must preserve generic behavior");
}
void test_stream_loss_marks_held_rotation_stale() {
    MotionEngine e;
    require(!e.process_missing(std::chrono::milliseconds{0}).contact.rotation_valid,
            "No input must not claim a valid orientation");
    auto valid=e.process(frame(20,10,5));
    require(valid.contact.rotation_valid,"Fresh geometry must report valid orientation");
    auto held=e.process_missing(std::chrono::milliseconds{20});
    require(held.state==MotionState::Holding && !held.contact.rotation_valid,
            "Whole-frame loss must mark held orientation stale");
    auto returning=e.process_missing(std::chrono::milliseconds{550});
    require(returning.state==MotionState::Returning && !returning.contact.rotation_valid,
            "Whole-frame return must not claim fresh orientation");
}
} // namespace

int main() {
    try {
        test_geometry_zero_is_independent_of_entry_phase();
        test_compound_tilt_does_not_create_twist();
        test_normal_and_lateral_line_symmetries();
        test_scene_transform_and_uniform_scale_invariance();
        test_live_length_and_calibrated_range_precedence();
        test_declared_entrance_anchor_controls_all_translations();
        test_twist_seam_does_not_reverse_the_actuator();
        test_pure_axial_motion_does_not_leak_into_lateral_axes();
        test_orientation_loss_holds_then_returns_only_rotations();
        test_oblique_tilt_tracks_through_perpendicular_without_branch_reversal();
        test_degenerate_landmarks_keep_positions_and_respect_axis_mask();
        test_small_angle_sweep_and_no_temporal_phase_replacement();
        test_opt_in_does_not_depend_on_category_or_alias();
        test_stream_loss_marks_held_rotation_stale();
        std::cout<<"Vaginal contact geometry checks passed: "<<checks<<'\n';
    } catch(const std::exception& error) {
        std::cerr<<"Vaginal contact test failed after "<<checks<<" checks: "<<error.what()<<'\n';
        return 1;
    }
}
