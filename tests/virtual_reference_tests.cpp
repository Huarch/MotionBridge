#include "motion_bridge/contact_router.hpp"
#include "motion_bridge/motion_engine.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <iostream>
#include <numbers>
using namespace motion_bridge;
namespace {
MotionFrame sample(int index=0,double displacement=0) {
    MotionFrame f;f.game_id="virtual-test";f.session_id="one";f.action_active=true;f.all_contacts=true;
    f.capture_monotonic_us=20000+index*20000;f.monotonic_time=std::chrono::microseconds{*f.capture_monotonic_us};
    Participant p;p.stable_key="woman-a";p.skeleton_id="rig-a";
    p.driven_pose=DrivenPoseFrame{"native-root","native-body","+local_y","-local_x"};
    p.bones["native-root"]={"native-root",{2,3,4},{}};
    p.bones["native-body"]={"native-body",{2,3.8+displacement,4},{}};
    f.participants={p};return f;
}
void configure(ContactRouter& router,ContactDriveMode mode=ContactDriveMode::Driven) {
    auto c=router.config();c.mode=mode;c.lost_seconds=.1;c.confirm_seconds=.06;c.minimum_hold_seconds=.06;
    router.configure(c);
}
void single_character_tests() {
    ContactRouter router;configure(router);MotionEngine engine;
    for(int i=0;i<30;++i) {
        const auto routed=router.route(sample(i),{});
        assert(routed&&routed->driven_axes&&routed->participants.size()==1);
        assert(router.status().mode=="DRIVEN"&&!router.status().contact);
        const auto result=engine.process(*routed);
        assert(result.state==MotionState::Active&&result.contact.valid&&!result.contact.contact_valid);
        for(double value:result.raw_axes.values) assert(std::abs(value-.5)<1e-9);
    }
    double maximum=.5,previous=.5;
    for(int i=30;i<100;++i) {
        const auto routed=router.route(sample(i,.04*std::sin((i-30)*.06)),{});assert(routed);
        const double value=(*routed->driven_axes)[0];maximum=std::max(maximum,value);
        assert(std::abs(value-previous)<=router.driven_config().maximum_speed*.02+1e-9);
        previous=value;
    }
    assert(maximum>.52);
    auto missing=sample(100);missing.participants[0].bones.erase("native-root");
    assert(!router.route(missing,{})&&router.status().reason=="virtual_pose_incomplete");
    auto recovered=router.route(sample(101,.04),{});assert(recovered);
    for(double value:*recovered->driven_axes) assert(std::abs(value-.5)<1e-9);
    auto stopped=sample(102);stopped.action_active=false;assert(!router.route(stopped,{}));
    assert(router.route(sample(103),{}));
    ContactRouter standard;assert(!standard.route(sample(),{}));
}
void root_space_and_rotation_tests() {
    ContactRouter baseline,transformed;configure(baseline);configure(transformed);
    for(int i=0;i<80;++i) {
        auto a=sample(i,.03*std::sin(i*.1));auto b=a;
        const double theta=i*.02,c=std::cos(theta),s=std::sin(theta);
        for(auto& [_,bone]:b.participants[0].bones) {
            const auto p=bone.position;
            bone.position={c*p.x-s*p.y+i*.03,s*p.x+c*p.y-5,p.z+2};
            bone.rotation={std::cos(theta/2),0,0,std::sin(theta/2)};
        }
        const auto one=baseline.route(a,{}),two=transformed.route(b,{});assert(one&&two);
        for(std::size_t axis=0;axis<6;++axis) assert(std::abs((*one->driven_axes)[axis]-(*two->driven_axes)[axis])<1e-9);
    }
    ContactRouter spin;configure(spin);double previous=.5,largest=0;
    for(int i=0;i<=220;++i) {
        auto f=sample(i);const double angle=i*.04;
        f.participants[0].bones["native-body"].rotation={std::cos(angle/2),0,std::sin(angle/2),0};
        // Quaternion sign changes must not create a velocity impulse.
        if(i%2) {auto& q=f.participants[0].bones["native-body"].rotation;q={-q.w,-q.x,-q.y,-q.z};}
        const auto value=spin.route(f,{});assert(value);
        const double rotation=(*value->driven_axes)[3];largest=std::max(largest,rotation);
        assert(std::abs(rotation-previous)<=spin.driven_config().maximum_speed*.02+1e-9);
        if(i>20) assert(rotation>.5);
        previous=rotation;
    }
    assert(largest>.51);
    // Oblique turns cannot be unwrapped independently per Euler/vector
    // component: that creates false impulses at the absolute 180-degree cut.
    ContactRouter oblique;configure(oblique);previous=.5;
    for(int i=0;i<=330;++i) {
        auto f=sample(i);const double angle=i*.04,s=std::sin(angle/2)/std::sqrt(3.0);
        f.participants[0].bones["native-body"].rotation={std::cos(angle/2),s,s,s};
        const auto value=oblique.route(f,{});assert(value);
        const double rotation=(*value->driven_axes)[3];
        if(i>65) assert(std::abs(rotation-previous)<.001);
        previous=rotation;
    }
}
MotionFrame physical_contact(int index) {
    auto contact_frame=sample(index);auto& target=contact_frame.participants[0];
    TargetContactFrame surface;surface.mode="point";surface.source_bone="native-body";surface.origin_bone="native-body";
    surface.contact_semantic="right_hand";target.target_frames={surface};
    Participant reference;reference.stable_key="physical-reference";reference.reference_frames.push_back({});
    reference.bones["Penis01"]={"Penis01",{2,3.7,4},{}};
    reference.bones["Penis02"]={"Penis02",{2,3.8,4},{}};
    reference.bones["Penis09"]={"Penis09",{2,3.9,4},{}};
    reference.bones["M_Hips"]={"M_Hips",{2,3.6,4},{}};
    contact_frame.participants.push_back(reference);
    return contact_frame;
}
void rotation_convention_tests() {
    // Same local basis in both paths: up=Y, right=-X, forward=-Z.
    for(int axis=3;axis<6;++axis) for(double sign:{-1.,1.}) {
        ContactRouter standard,follow,pose;MotionEngine engine;
        configure(follow);configure(pose);
        auto cfg=pose.driven_config();cfg.follow.fill(0);cfg.displacement.fill(.5);
        pose.configure(pose.config(),cfg);
        for(int i=0;i<=10;++i) {
            auto f=physical_contact(i);auto& target=f.participants.front();
            auto& spec=target.target_frames.front();spec.orientation_bone="native-body";
            spec.orientation_up_axis="+local_y";spec.orientation_right_axis="-local_x";
            const double half=i*sign*std::numbers::pi/360,s=std::sin(half);
            target.bones.at("native-body").rotation={std::cos(half),axis==5?-s:0,axis==3?s:0,axis==4?s:0};
            const auto physical=standard.route(f,{}),velocity=follow.route(f,{}),spring=pose.route(f,{});
            assert(physical&&velocity&&spring&&velocity->driven_axes&&spring->driven_axes);
            const auto result=engine.process(*physical);assert(result.contact.rotation_valid);
            if(i>0) {
                assert(sign*(result.raw_axes[axis]-.5)>0);
                assert(sign*((*velocity->driven_axes)[axis]-.5)>0);
                assert(sign*((*spring->driven_axes)[axis]-.5)>0);
            }
        }
    }
}
void closed_swing_loop_tests() {
    ContactRouter router;configure(router);
    auto cfg=router.driven_config();cfg.follow.fill(0);cfg.displacement.fill(.5);
    router.configure(router.config(),cfg);
    // Trace a 20 x 20 degree square in the swing plane. No pose contains
    // twist, although integrating the incremental logarithms yields a phase.
    for(int i=0;i<=100*40;++i) {
        const int step=i%40;
        const double roll=2*std::clamp(std::min(step,30-step),0,10);
        const double pitch=2*std::clamp(std::min(step-10,40-step),0,10);
        const double norm=std::hypot(roll,pitch),half=norm*std::numbers::pi/360;
        const double scale=norm>0?std::sin(half)/norm:0;
        auto f=sample(i);
        f.participants[0].bones.at("native-body").rotation={std::cos(half),-pitch*scale,0,roll*scale};
        const auto routed=router.route(f,{});assert(routed&&routed->driven_axes);
        assert(std::abs((*routed->driven_axes)[3]-.5)<1e-9);
    }
    // The pose channel itself must retain accumulated real turns through
    // both quaternion signs, even with follow disabled.
    router.reset();
    for(int i=0;i<=200;++i) {
        auto f=sample(i);const double half=i*std::numbers::pi/50,sign=i%2?-1.:1.;
        f.participants[0].bones.at("native-body").rotation={sign*std::cos(half),0,sign*std::sin(half),0};
        const auto routed=router.route(f,{});assert(routed&&routed->driven_axes);
        if(i>=50) assert((*routed->driven_axes)[3]>.7);
    }
}
void auto_and_validity_tests() {
    ContactRouter router;configure(router,ContactDriveMode::Auto);
    for(int i=0;i<5;++i) assert(!router.route(sample(i),{}));
    assert(router.route(sample(6,.02),{}));
    auto missing=sample(7);missing.participants[0].bones.erase("native-body");assert(!router.route(missing,{}));
    assert(!router.route(sample(8),{}));
    for(int i=9;i<15;++i) (void)router.route(sample(i),{});
    assert(router.status().mode=="DRIVEN");
    // Repeated invalid samples must not reanchor and admit an out-of-range pose.
    for(int i=15;i<25;++i) {
        assert(!router.route(sample(i,2),{}));
        assert(router.status().reason=="virtual_outside_distance");
    }
    assert(!router.route(sample(25),{}));
    // A valid physical contact is still the Auto return criterion.
    router.reset();
    for(int i=0;i<7;++i) (void)router.route(sample(i),{});
    auto contact_frame=physical_contact(7);
    auto routed=router.route(contact_frame,{});assert(routed&&!routed->driven_axes&&router.status().contact);
    // Preserve the group while moving the physical source out of contact.
    for(int i=8;i<18;++i) {
        auto f=contact_frame;f.capture_monotonic_us=20000+i*20000;
        for(auto& [_,bone]:f.participants[1].bones) bone.position.x+=.4;
        (void)router.route(f,{});
    }
    assert(router.status().mode=="DRIVEN");
    contact_frame.capture_monotonic_us=20000+18*20000;
    routed=router.route(contact_frame,{});assert(routed&&routed->driven_axes);
    for(int i=19;i<=23;++i) {contact_frame.capture_monotonic_us=20000+i*20000;routed=router.route(contact_frame,{});}
    assert(routed&&!routed->driven_axes&&router.status().mode=="STANDARD");
    // Unknown physical contact data must not be treated as proven no-contact.
    contact_frame.participants[1].bones.erase("Penis02");
    for(int i=24;i<40;++i) {contact_frame.capture_monotonic_us=20000+i*20000;assert(!router.route(contact_frame,{}));}
}
void auto_physical_target_tests() {
    for (const bool prewarm:{false,true}) {
        ContactRouter router;configure(router,ContactDriveMode::Auto);
        auto group=physical_contact(0);
        group.participants[0].stable_key="woman-b";
        group.participants.insert(group.participants.begin(),sample().participants.front());
        const auto route=[&](int i,bool touching) {
            group.capture_monotonic_us=20'000+i*20'000;
            for(auto& [_,bone]:group.participants.back().bones) bone.position.x=touching?2:2.4;
            return router.route(group,{});
        };
        // A sorts first and may already have a virtual anchor. Only B has physical contact.
        if(prewarm) assert(!route(0,false));
        auto routed=route(1,true);
        assert(routed&&!routed->driven_axes&&routed->target_participant_key=="woman-b");
        for(int i=2;i<=10;++i) routed=route(i,false);
        assert(routed&&routed->driven_axes&&routed->target_participant_key=="woman-b");
        assert(router.status().reference=="virtual:woman-b"&&router.status().mode=="DRIVEN");
        group.participants[1].driven_pose.reset();
        for(int i=11;i<=20;++i) assert(!route(i,false));
        assert(router.status().reason=="virtual_target_missing");

        // An explicit Driven choice is independent of the physical target.
        group.participants[1].driven_pose=group.participants[0].driven_pose;
        auto cfg=router.driven_config();cfg.target_participant="woman-a";router.configure(router.config(),cfg);
        routed=route(21,true);assert(routed&&routed->target_participant_key=="woman-b");
        for(int i=22;i<=30;++i) routed=route(i,false);
        assert(routed&&routed->driven_axes&&routed->target_participant_key=="woman-a");
    }
}
void participant_tests() {
    ContactRouter router;configure(router);
    auto pair=sample();auto other=pair.participants[0];other.stable_key="woman-b";pair.participants.push_back(other);
    assert(router.route(pair,{})->target_participant_key=="woman-a");
    std::swap(pair.participants[0],pair.participants[1]);pair.capture_monotonic_us=40000;
    assert(router.route(pair,{})->target_participant_key=="woman-a");
    auto cfg=router.driven_config();cfg.target_participant="woman-b";router.configure(router.config(),cfg);
    assert(router.route(pair,{})->target_participant_key=="woman-b");
    cfg.target_participant="absent";router.configure(router.config(),cfg);
    assert(!router.route(pair,{})&&router.status().reason=="virtual_target_missing");
    cfg.target_participant.clear();router.configure(router.config(),cfg);
    assert(router.route(sample(),{}));
    auto invalid=sample(1);invalid.participants[0].bones["native-root"].rotation={0,0,0,0};
    assert(!router.route(invalid,{}));
    auto new_session=sample(2,.08);new_session.session_id="two";
    const auto result=router.route(new_session,{});assert(result);
    for(double value:*result->driven_axes) assert(std::abs(value-.5)<1e-9);
}
void preferred_and_dynamic_body_motion_tests() {
    ContactRouter router;configure(router);
    MotionEngine ordinary,preferred,dynamic;
    preferred.set_axis_travel_preference(0,{true,.15,.85,4});
    dynamic.set_axis_travel_preference(0,{true,.15,.85,4});dynamic.set_l0_dynamic_travel({true,.25});
    double original_low=1,original_high=0,enhanced_low=1,enhanced_high=0,difference=0;
    EngineSnapshot final;
    for(int i=0;i<1300;++i) {
        const auto routed=router.route(sample(i,.03*std::sin(i*.02*2*std::numbers::pi)),{});assert(routed);
        const auto base=ordinary.process(*routed),enhanced=preferred.process(*routed),varied=dynamic.process(*routed);
        if(i>800) {
            assert(enhanced.preferred_travel[0].state!=PreferredTravelState::Learning);
            original_low=std::min(original_low,base.raw_axes[0]);original_high=std::max(original_high,base.raw_axes[0]);
            enhanced_low=std::min(enhanced_low,enhanced.raw_axes[0]);enhanced_high=std::max(enhanced_high,enhanced.raw_axes[0]);
            difference=std::max(difference,std::abs(varied.raw_axes[0]-enhanced.raw_axes[0]));
        }
        final=enhanced;
    }
    assert(enhanced_high-enhanced_low>(original_high-original_low)*1.5);
    assert(difference>.01);
    assert(!final.contact.contact_valid&&final.contact.reason=="driven");
}
} // namespace
int main() {
    preferred_and_dynamic_body_motion_tests();
    rotation_convention_tests();closed_swing_loop_tests();
    single_character_tests();root_space_and_rotation_tests();auto_and_validity_tests();auto_physical_target_tests();participant_tests();
    std::cout<<"Independent virtual reference, root-space motion and lifecycle tests passed\n";
}
