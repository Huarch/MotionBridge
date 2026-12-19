#include "motion_bridge/motion_engine.hpp"
#include <cmath>
#include <iostream>
#include <limits>
#include <numbers>
#include <stdexcept>

using namespace motion_bridge;
namespace {
int checks{};
void require(bool value,const char* message){++checks;if(!value)throw std::runtime_error(message);}
void close(double a,double b,const char* message){require(std::abs(a-b)<1e-7,message);}
Vec3 add(Vec3 a,Vec3 b){return {a.x+b.x,a.y+b.y,a.z+b.z};}
Quaternion mul(Quaternion a,Quaternion b){return {a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z,
    a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
    a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w};}
Vec3 rotate(Quaternion q,Vec3 v){auto a=mul(mul(q,{0,v.x,v.y,v.z}),{q.w,-q.x,-q.y,-q.z});return {a.x,a.y,a.z};}
Quaternion turn(Vec3 axis,double angle){double h=angle*std::numbers::pi/360;return {std::cos(h),axis.x*std::sin(h),axis.y*std::sin(h),axis.z*std::sin(h)};}
Quaternion orientation(double twist,double roll,double pitch){double n=std::hypot(roll,pitch);return mul(n>0?turn({pitch/n,0,-roll/n},n):Quaternion{},turn({0,1,0},twist));}
MotionFrame frame(const std::string& semantic){
    MotionFrame f;f.action_active=true;f.action_id="contact-fixture";f.action_category="other";
    Participant r;r.stable_key="reference";r.skeleton_id="reference";
    for(const auto& b:{BonePose{"Penis01",{0,0,0},{}},BonePose{"Penis02",{0,.026,0},{}},BonePose{"Penis09",{0,.2,0},{}},
        BonePose{"M_Hips",{0,0,0},{}},BonePose{"M_Spine1",{0,0,.12},{}},BonePose{"L_Thigh",{-.08,0,0},{}},BonePose{"R_Thigh",{.08,0,0},{}}})r.bones[b.name]=b;
    Participant t;t.stable_key="target";t.skeleton_id="target";
    f.participants={r,t};
    f.target_frame=TargetContactFrame{"plane_normal","contact","contact","forward","left","right","",semantic};
    auto& p=f.participants[1];p.bones["M_Gen"]={"M_Gen",{0,.15,0},{}};p.bones["contact"]={"contact",{0,.15,0},{}};
    return f;
}
void entrance(MotionFrame& f,Quaternion q){
    auto& p=f.participants[1];auto o=p.bones.at("contact").position;
    f.target_frame->mode="plane_intersection";
    p.bones["forward"]={"forward",add(o,rotate(q,{0,0,-.08})),{}};
    p.bones["left"]={"left",add(o,rotate(q,{-.04,0,0})),{}};
    p.bones["right"]={"right",add(o,rotate(q,{.04,0,0})),{}};
}
void surface(MotionFrame& f,Quaternion q={}){
    auto& p=f.participants[1];auto o=p.bones.at("contact").position;
    // A side surface has a radial -X normal and contains the shaft (+Y).
    p.bones["forward"]={"forward",add(o,rotate(q,{0,.08,0})),{}};
    p.bones["left"]={"left",add(o,rotate(q,{0,0,-.04})),{}};
    p.bones["right"]={"right",add(o,rotate(q,{0,0,.04})),{}};
}
void equal_axes(const EngineSnapshot& a,const EngineSnapshot& b){for(std::size_t i=0;i<6;++i)close(a.raw_axes[i],b.raw_axes[i],"Same relative pose must produce the same axes");}
void test_anal_geometry_without_entry_phase_zero(){
    auto f=frame("anal_origin");entrance(f,orientation(20,15,-10));
    MotionEngine early,late;auto initial=frame("anal_origin");entrance(initial,orientation(-15,-10,8));(void)early.process(initial);
    auto a=early.process(f),b=late.process(f);equal_axes(a,b);
    require(a.contact.target_mode=="anal_contact_frame","Anal semantic must select its own model");
    close(a.raw_axes[0],.75,"Anal entrance must use physical anchor and live length");
    close(a.contact.twist_degrees,20,"Anal twist geometry differs");close(a.contact.roll_degrees,15,"Anal roll geometry differs");
}
void test_mouth_uses_rigid_head_independently_of_jaw(){
    auto f=frame("mouth_origin");f.target_frame->mode="plane_intersection";f.target_frame->orientation_origin_bone="head";
    auto& p=f.participants[1];auto q=orientation(12,16,-9);
    p.bones["head"]={"head",{0,.05,0},{}};p.bones["forward"]={"forward",{0,.15,.08},{}};
    p.bones["left"]={"left",add({0,.05,0},rotate(q,{-.02,.06,0})),{}};
    p.bones["right"]={"right",add({0,.05,0},rotate(q,{.02,.06,0})),{}};
    MotionEngine a,b;auto expected=a.process(f);
    close(expected.contact.roll_degrees,16,"Mouth must use head-derived roll on its first frame");
    close(expected.contact.pitch_degrees,-9,"Mouth must use head-derived pitch");
    p.bones["contact"].rotation=turn({1,0,0},65);
    p.bones["forward"].position={8,7,6};
    equal_axes(expected,b.process(f));
    p.bones.erase("head");f.monotonic_time=std::chrono::milliseconds{20};auto lost=a.process(f);
    require(lost.state==MotionState::Active&&!lost.contact.rotation_valid,"Missing head direction must preserve the mouth position");
    close(lost.raw_axes[0],.75,"Mouth depth must stay fresh during orientation loss");
}
void test_hand_and_foot_surface_is_not_an_entrance(){
    for(const auto* semantic:{"right_hand","left_hand","right_foot","left_foot"}){
        auto f=frame(semantic);surface(f);MotionEngine e;auto s=e.process(f);
        require(s.state==MotionState::Active&&s.contact.rotation_valid,"Radial palm/sole normal must remain usable");
        close(s.contact.roll_degrees,0,"A side surface containing the shaft must not manufacture tilt");
        close(s.contact.pitch_degrees,0,"A radial surface normal is not a 90-degree insertion tilt");
        close(s.raw_axes[0],(.15-.08)/(.27-.08),"Uncalibrated surface must preserve the legacy L0 window");
        auto tilted=frame(semantic);surface(tilted,turn({0,0,1},12));MotionEngine b;auto tilt=b.process(tilted);
        close(tilt.contact.roll_degrees,-12,"Surface swing must measure shaft direction in the contact plane");
        auto in_plane=frame(semantic);surface(in_plane,turn({1,0,0},30));MotionEngine c;
        const auto turn_in_plane=c.process(in_plane);
        require(turn_in_plane.contact.rotation_valid,"In-plane hand/foot direction must remain usable");
        close(turn_in_plane.contact.pitch_degrees,30,"Hand/foot longitudinal tangent must retain in-plane rotation");
    }
}
void test_calibrated_hand_basis_and_range_have_priority(){
    auto f=frame("right_hand");surface(f);auto& spec=*f.target_frame;
    spec.orientation_bone="contact";spec.orientation_up_axis="+local_z";spec.orientation_right_axis="-local_y";
    spec.l0_min_meters=.08;spec.l0_max_meters=.27;
    // This rigid rotation maps local +Z to shaft +Y and local -Y to right +X.
    f.participants[1].bones.at("contact").rotation=mul(orientation(18,12,-8),{.5,-.5,.5,.5});
    MotionEngine e;auto s=e.process(f);
    close(s.contact.twist_degrees,18,"Historic hand axes must override the deforming finger plane");
    close(s.contact.roll_degrees,12,"Calibrated hand roll differs");close(s.contact.pitch_degrees,-8,"Calibrated hand pitch differs");
    close(s.raw_axes[0],(.15-.08)/.19,"Historic hand L0 calibration must remain authoritative");
    f.direct_l0_min_meters=0;f.direct_l0_max_meters=.2;
    close(e.process(f).raw_axes[0],.75,"Root direct calibration must keep highest priority");
}
void test_breast_uses_normal_and_lateral_tangent(){
    for(const auto* semantic:{"right_breast_contact","left_breast_contact"}){
        auto f=frame(semantic);f.target_frame->mode="axis_tangent";auto& p=f.participants[1];auto o=p.bones.at("contact").position;
        p.bones["forward"]={"forward",add(o,{0,0,-.03}),{}};
        p.bones["left"]={"left",add(o,{-.08,0,0}),{}};p.bones["right"]={"right",add(o,{.08,0,0}),{}};
        MotionEngine e;auto s=e.process(f);
        require(s.contact.target_mode=="breast_contact_frame"&&s.contact.rotation_valid,"Breast surface must select its normal/tangent model");
        close(s.contact.roll_degrees,0,"Breast radial normal must not become insertion tilt");close(s.contact.twist_degrees,0,"Breast lateral tangent must supply a consistent twist reference");
    }
}
void test_pure_stroke_and_world_transform(){
    for(const auto* semantic:{"right_hand","left_foot","right_breast_contact"}){
        auto f=frame(semantic);surface(f);f.participants[0].bones.at("M_Spine1").position={0,.1,.1};
        MotionEngine e;
        for(int i=0;i<100;++i){double axial=.15+.04*std::sin(i*.1);f.participants[1].bones.at("contact").position={0,axial,0};surface(f);
            auto s=e.process(f);close(s.raw_axes[1],.5,"Pure stroke must not leak into surge");close(s.raw_axes[2],.5,"Pure stroke must not leak into sway");}
        auto expected=e.process(f);auto q=turn({0,0,1},37);
        for(auto& p:f.participants)for(auto& [name,b]:p.bones){b.position=add(rotate(q,b.position),{3,2,1});b.rotation=mul(q,b.rotation);}
        MotionEngine moved;equal_axes(expected,moved.process(f));
    }
}
void test_explicit_bilateral_midpoint_and_required_side(){
    auto f=frame("right_hand");surface(f,turn({0,0,1},10));
    f.participants[1].bones["second"]={"second",{0,.25,0},{}};
    MotionEngine e;auto single=e.process(f);close(single.contact.axial_meters,.15,"A second candidate must not implicitly average contacts");
    f.target_frame->secondary_origin_bone="second";auto pair=e.process(f);
    close(pair.contact.axial_meters,.2,"Explicit paired contact must use its midpoint");
    close(pair.contact.roll_degrees,-10,"Paired surface orientation must not be forced to neutral");
    f.participants[1].bones.erase("second");Participant decoy;decoy.stable_key="decoy";decoy.bones["second"]={"second",{0,.25,0},{}};f.participants.push_back(decoy);
    f.monotonic_time=std::chrono::milliseconds{20};require(e.process(f).state==MotionState::Holding,"Required second contact must not switch to another participant");
}
void test_surface_degeneracy_and_binding_isolation(){
    auto f=frame("left_hand");surface(f,turn({0,0,1},15));MotionEngine e;(void)e.process(f);
    f.participants[1].bones.erase("left");f.participants[1].bones.at("contact").position.y=.17;
    f.monotonic_time=std::chrono::milliseconds{20};auto s=e.process(f);
    require(s.state==MotionState::Active&&!s.contact.rotation_valid,"Missing surface direction must degrade rotations only");
    close(s.contact.axial_meters,.17,"Missing direction must not freeze position");
    f.target_frame->contact_semantic="right_foot";s=e.process(f);
    close(s.contact.roll_degrees,0,"Held orientation must not cross a contact-type change");
}
void test_expired_orientation_does_not_choose_a_stale_twist_branch(){
    for(const bool publish_dropout:{false,true}){
        auto f=frame("right_hand");surface(f);
        f.target_frame->orientation_bone="direction";
        f.target_frame->orientation_up_axis="+local_y";
        f.target_frame->orientation_right_axis="+local_x";
        auto& p=f.participants[1];p.bones["direction"]={"direction",{},orientation(60,0,0)};
        MotionEngine e;close(e.process(f).contact.twist_degrees,60,"Initial calibrated twist differs");
        if(publish_dropout){
            p.bones.erase("direction");f.monotonic_time=std::chrono::milliseconds{900};
            const auto returned=e.process(f);
            require(returned.state==MotionState::Active&&!returned.contact.rotation_valid,"Only rotations must degrade during direction loss");
            close(returned.raw_axes[3],.5,"Expired rotation must return to neutral");
            close(returned.contact.axial_meters,.15,"Fresh contact position must survive direction loss");
        }
        p.bones["direction"]={"direction",{},orientation(-60,0,0)};
        f.monotonic_time=std::chrono::milliseconds{1000};
        const auto resumed=e.process(f);MotionEngine fresh;
        equal_axes(resumed,fresh.process(f));
        close(resumed.contact.twist_degrees,-60,"Restored direction must not unwrap against an expired angle");
    }
}
void test_invalid_numeric_geometry_uses_position_loss_safety(){
    for(const bool overflowing_length:{false,true}){
        auto f=frame("right_hand");surface(f);MotionEngine e;
        const auto valid=e.process(f);
        if(overflowing_length){
            const auto huge=std::numeric_limits<double>::max();
            f.participants[0].bones.at("Penis09").position={huge,huge,0};
        }else{
            f.participants[1].bones.at("contact").position.x=std::numeric_limits<double>::quiet_NaN();
        }
        f.monotonic_time=std::chrono::milliseconds{20};
        const auto held=e.process(f);
        require(held.state==MotionState::Holding,"Unusable numeric geometry must hold the last valid output");
        equal_axes(valid,held);
    }
}
void test_stop_restarts_geometry_while_waiting_retains_continuity(){
    for(const auto* state:{"inactive","stopped",""}){
        auto f=frame("anal_origin");entrance(f,orientation(60,0,0));MotionEngine e;
        const auto initial=e.process(f);
        f.action_active=false;f.state=state;f.monotonic_time=std::chrono::milliseconds{100};
        const auto stopped=e.process(f);
        require(stopped.state==MotionState::Holding,"An explicit stop must preserve the existing output hold");
        equal_axes(initial,stopped);
        f.action_active=true;f.state="active";f.monotonic_time=std::chrono::milliseconds{200};
        entrance(f,orientation(-60,0,0));MotionEngine fresh;
        equal_axes(e.process(f),fresh.process(f));
    }
    auto f=frame("anal_origin");entrance(f,orientation(80,0,0));MotionEngine e;(void)e.process(f);
    f.action_active=false;f.state="waiting";f.monotonic_time=std::chrono::milliseconds{100};
    require(e.process(f).state==MotionState::Holding,"A brief wait must preserve output holding");
    f.action_active=true;f.state="active";f.monotonic_time=std::chrono::milliseconds{200};
    entrance(f,orientation(100,0,0));
    close(e.process(f).contact.twist_degrees,100,"A brief wait must not reset an ongoing seam crossing");
}
void test_mouth_center_and_local_offset_are_physical_positions(){
    auto f=frame("mouth_origin");auto& spec=*f.target_frame;auto& p=f.participants[1];
    spec.mode="plane_intersection";spec.origin_mode="lateral_midpoint";
    spec.orientation_origin_bone="head";spec.orientation_left_bone="eye_left";spec.orientation_right_bone="eye_right";
    p.bones["left"]={"left",{-.02,.1,0},{}};p.bones["right"]={"right",{.02,.1,0},{}};
    p.bones["head"]={"head",{0,.03,0},{}};
    const auto q=orientation(10,12,-8);
    p.bones["eye_left"]={"eye_left",add({0,.03,0},rotate(q,{-.02,.06,0})),{}};
    p.bones["eye_right"]={"eye_right",add({0,.03,0},rotate(q,{.02,.06,0})),{}};
    MotionEngine a,b;const auto centered=a.process(f);
    require(centered.contact.rotation_valid,"Separate eye direction landmarks must be usable");
    close(centered.raw_axes[0],.5,"Mouth depth must use lip center rather than jaw pivot");
    p.bones.at("contact").position={0,.18,0};p.bones.at("contact").rotation=turn({1,0,0},45);
    equal_axes(centered,b.process(f));
    p.bones.erase("eye_left");f.monotonic_time=std::chrono::milliseconds{20};
    const auto missing_direction=a.process(f);
    require(missing_direction.state==MotionState::Active&&!missing_direction.contact.rotation_valid,"Missing eye direction must preserve lip-center position");
    close(missing_direction.raw_axes[0],.5,"Direction loss must not change mouth depth");
    p.bones.erase("left");f.monotonic_time=std::chrono::milliseconds{40};
    require(a.process(f).state==MotionState::Holding,"Missing required lip position must not fall back to the jaw");
    auto offset=frame("anal_origin");entrance(offset,{});offset.target_frame->origin_offset_meters={0,.02,0};
    MotionEngine shifted;close(shifted.process(offset).raw_axes[0],.85,"Declared local calibration offset must affect contact depth");
}
void test_action_phase_isolates_continuity_and_tracks_sampled_turns(){
    auto f=frame("anal_origin");entrance(f,orientation(80,0,0));f.action_phase="normal";
    MotionEngine e;auto tuning=e.axis_tuning();tuning[3].gain=2;e.set_axis_tuning(tuning);(void)e.process(f);
    entrance(f,orientation(100,0,0));f.action_phase="finish";
    MotionEngine fresh;fresh.set_axis_tuning(tuning);auto actual=e.process(f),expected=fresh.process(f);equal_axes(actual,expected);
    close(actual.device_axes[3],expected.device_axes[3],"A stage change must reset the gain envelope as well as angle continuity");
    require(e.process(f).action_phase=="finish","Snapshot must retain the declared action stage");
    StrokePhaseTracker tracker;f.capture_clock_kind="ue_world_real_seconds";f.nominal_interval_us=20000;
    const auto observe=[&](double position,std::int64_t time){f.capture_monotonic_us=time;return tracker.update(position,f);};
    (void)observe(.2,0);(void)observe(.8,20000);
    auto status=observe(.2,40000);
    require(status.direction==StrokeDirection::Decreasing&&status.last_turn_source_us==20000,"Turn must retain extremum time rather than reversal arrival");
    (void)observe(.8,60000);status=observe(.2,80000);
    require(status.cycle_duration_us==40000,"Cycle period must use repeated measured extrema");
    for(int i=5;i<=11;++i)status=observe(.2,i*20000);
    require(status.direction==StrokeDirection::Paused&&!status.cycle_duration_us,"A hold must not retain a running cycle estimate");
    status=observe(.6,1000);
    require(status.direction==StrokeDirection::Unknown&&!status.last_turn_source_us,"Clock regression must discard old turns");
    f.capture_monotonic_us.reset();require(tracker.update(.3,f).direction==StrokeDirection::Unknown,"Unclocked legacy input must not invent phase timing");
}
void test_auxiliary_hold_preserves_offsets_and_slow_motion(){
    AuxiliaryAxisHold hold;Axes input;input[3]=.9;
    std::array<bool,6> active{true,true,true,true,true,true};
    close(hold.apply(input,active,true)[3],.9,"A stationary twist must retain its noncentral offset");
    input[0]=.72;input[3]=.901;
    auto held=hold.apply(input,active,true);
    close(held[0],.72,"Stroke must bypass auxiliary smoothing");
    require(held[3]>.9&&held[3]<.901,"Small measured changes must be attenuated without a hard hold");
    for(int i=1;i<=20;++i){input[3]=.9+i*.001;held=hold.apply(input,active,true);require(std::abs(held[3]-input[3])<=.0025,"Slow drift must accumulate and remain within the declared tolerance");}
    input[5]=.85;close(hold.apply(input,active,true)[5],.85,"Strong pitch motion must remain measured independently of stroke");
    input[3]=.919;close(hold.apply(input,active,false)[3],.919,"Orientation-loss safety must bypass auxiliary holding");
    input[3]=.921;close(hold.apply(input,active,true)[3],.921,"Restored orientation must start from its fresh measured value");
    hold.reset();input[3]=.1;close(hold.apply(input,active,true)[3],.1,"A new contact or action stage must not inherit the old offset");
    auto f=frame("anal_origin");entrance(f,orientation(50,0,0));MotionEngine engine;
    const auto start=engine.process(f);entrance(f,orientation(50.1,0,0));f.monotonic_time=std::chrono::milliseconds{20};
    const auto noisy=engine.process(f);
    require(noisy.raw_axes[3]!=start.raw_axes[3],"Contact geometry must remain visible before auxiliary holding");
    require(noisy.device_axes[3]>start.device_axes[3]&&noisy.device_axes[3]<noisy.raw_axes[3],"Explicit contact output must smoothly attenuate minor orientation changes");
}
void test_slow_auxiliary_motion_is_continuous_in_both_directions(){
    for(double direction:{-1.0,1.0}){
        AuxiliaryAxisHold filter;Axes input;std::array<bool,6> active{true,true,true,true,true,true};
        double previous=.5;
        for(int i=0;i<=400;++i){
            input[5]=.5+direction*.001*i*.02;
            auto result=filter.apply(input,active,true,std::chrono::microseconds{i*20000LL});
            if(i){const auto step=(result[5]-previous)*direction;
                require(step>0,"Slow auxiliary drift must move each tick instead of accumulating a plateau");
                require(step<=.00002+1e-9,"Slow auxiliary drift must not create a catch-up velocity pulse");
                require(std::abs(result[5]-input[5])<.00004,"Slow auxiliary drift must retain bounded short lag");}
            previous=result[5];
        }
        for(int i=401;i<=500;++i){const auto result=filter.apply(input,active,true,std::chrono::microseconds{i*20000LL});previous=result[5];}
        close(previous,input[5],"Stopping at a noncentral position must retain that position");
    }
}

void test_rotation_flip_guard_rejects_singularity_spike(){
    MotionEngine guarded;
    auto f=frame("anal_origin");
    f.monotonic_time=std::chrono::microseconds{20000};
    entrance(f,orientation(10,5,-5));
    const auto base=guarded.process(f);
    close(base.contact.twist_degrees,10,"Baseline twist before flip differs");
    require(base.contact.rotation_valid,"Baseline rotation must be valid");

    // Sudden 80-degree single-frame twist spike (> 45 deg default threshold) must be held.
    f.monotonic_time=std::chrono::microseconds{40000};
    entrance(f,orientation(90,5,-5));
    const auto spiked=guarded.process(f);
    require(!spiked.contact.rotation_valid,"Flip guard must flag single-frame singularity spike");
    close(spiked.contact.twist_degrees,10,"Flip guard must hold pre-flip twist angle");

    // Returning near baseline resumes tracking cleanly.
    f.monotonic_time=std::chrono::microseconds{60000};
    entrance(f,orientation(14,6,-4));
    const auto recovered=guarded.process(f);
    require(recovered.contact.rotation_valid,"Rotation must recover after transient spike");
    close(recovered.contact.twist_degrees,14,"Recovered twist angle differs");

    // Disabling flip guard allows the large single-frame jump through.
    MotionEngine unguarded;
    auto cfg=unguarded.contact_config();
    cfg.rotation_flip_guard_enabled=false;
    unguarded.set_contact_config(cfg);
    f.monotonic_time=std::chrono::microseconds{20000};
    entrance(f,orientation(10,5,-5));
    (void)unguarded.process(f);
    f.monotonic_time=std::chrono::microseconds{40000};
    entrance(f,orientation(90,5,-5));
    const auto allowed=unguarded.process(f);
    require(allowed.contact.rotation_valid,"Disabled flip guard must accept large rotation jump");
    close(allowed.contact.twist_degrees,90,"Disabled flip guard twist differs");
}

}
int main(){try{
    test_anal_geometry_without_entry_phase_zero();test_mouth_uses_rigid_head_independently_of_jaw();
    test_hand_and_foot_surface_is_not_an_entrance();test_calibrated_hand_basis_and_range_have_priority();
    test_breast_uses_normal_and_lateral_tangent();test_pure_stroke_and_world_transform();
    test_explicit_bilateral_midpoint_and_required_side();test_surface_degeneracy_and_binding_isolation();
    test_expired_orientation_does_not_choose_a_stale_twist_branch();
    test_invalid_numeric_geometry_uses_position_loss_safety();
    test_stop_restarts_geometry_while_waiting_retains_continuity();
    test_mouth_center_and_local_offset_are_physical_positions();
    test_action_phase_isolates_continuity_and_tracks_sampled_turns();
    test_auxiliary_hold_preserves_offsets_and_slow_motion();
    test_slow_auxiliary_motion_is_continuous_in_both_directions();
    test_rotation_flip_guard_rejects_singularity_spike();
    std::cout<<"Contact model geometry checks passed: "<<checks<<'\n';
}catch(const std::exception& e){std::cerr<<"Contact model test failed after "<<checks<<" checks: "<<e.what()<<'\n';return 1;}}
