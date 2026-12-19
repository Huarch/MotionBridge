#include "motion_bridge/contact_router.hpp"
#include "motion_bridge/motion_engine.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <numbers>
using namespace motion_bridge;
namespace {
BonePose bone(std::string name,Vec3 p) {return {std::move(name),p,{}};}
void surface(Participant& p,std::string name,std::string semantic,Vec3 pos) {
    p.bones[name]=bone(name,pos);
    p.bones[name+"F"]=bone(name+"F",{pos.x,pos.y,pos.z+0.03});
    p.bones[name+"L"]=bone(name+"L",{pos.x-0.03,pos.y,pos.z});
    p.bones[name+"R"]=bone(name+"R",{pos.x+0.03,pos.y,pos.z});
    TargetContactFrame f;f.mode="plane_normal";f.source_bone=name;f.origin_bone=name;
    f.forward_bone=name+"F";f.left_bone=name+"L";f.right_bone=name+"R";f.contact_semantic=semantic;
    p.target_frames.push_back(f);
}
MotionFrame frame(double time=0.02,bool hit=true) {
    MotionFrame f;f.game_id="test";f.session_id="one";f.action_active=true;f.all_contacts=true;
    f.monotonic_time=std::chrono::microseconds{static_cast<long long>(time*1e6)};
    f.capture_monotonic_us=f.monotonic_time.count();f.action_id="hand-labelled-but-foot-contact";
    Participant r;r.stable_key="reference";
    r.bones["Penis01"]=bone("Penis01",{0,0,0});r.bones["Penis02"]=bone("Penis02",{0,0.05,0});
    r.bones["Penis09"]=bone("Penis09",{0,0.2,0});r.bones["M_Hips"]=bone("M_Hips",{0,0,0});
    r.reference_frames.push_back({});
    Participant t;t.stable_key="target";
    surface(t,"hand","right_hand",{0.3,0.1,0});surface(t,"foot","right_foot",{hit?0.0:0.2,0.1,0});
    f.participants={r,t};return f;
}
void move_surface(Participant& target,const std::string& name,Vec3 position) {
    const auto old=target.bones.at(name).position;
    for(const auto& suffix:{"","F","L","R"}) {
        auto& value=target.bones.at(name+suffix).position;
        value={value.x+position.x-old.x,value.y+position.y-old.y,value.z+position.z-old.z};
    }
}
void finite_foot_surface_tests() {
    auto sample=frame();auto& target=sample.participants[1];
    target.bones.at("foot").position={.18,.1,0};
    target.bones.at("footF").position={0,.1,0};
    target.bones.at("footL").position={0,.08,-.025};
    target.bones.at("footR").position={0,.12,.025};
    ContactRouter old;assert(!old.route(sample,{}));
    auto& spec=target.target_frames[1];spec.mode="foot_surface";
    ContactRouter router;MotionEngine engine;
    for(int i=0;i<60;++i) {
        const double y=.1+.025*std::sin(i*.12);
        target.bones.at("footF").position.y=y;
        target.bones.at("footL").position.y=y-.02;
        target.bones.at("footR").position.y=y+.02;
        sample.monotonic_time=std::chrono::milliseconds{20+i*20};sample.capture_monotonic_us=sample.monotonic_time.count();
        const auto routed=router.route(sample,{});
        assert(routed&&router.status().part=="right_foot"&&router.status().contact);
        assert(router.status().distance_meters<1e-8);
        const auto result=engine.process(*routed);
        assert(result.state==MotionState::Active&&result.contact.contact_valid);
        assert(std::abs(result.contact.axial_meters-y)<1e-8);
    }
    // A finite footprint must not admit a distant point on its infinite plane.
    for(const auto& name:{"foot","footF","footL","footR"})target.bones.at(name).position.y+=.4;
    router.reset();assert(!router.route(sample,{}));
    for(const auto& name:{"foot","footF","footL","footR"})target.bones.at(name).position.y-=.4;
    const auto geometry=MotionEngine::target_geometry(target,spec);assert(geometry&&geometry->surface_triangle);
    assert(std::isinf(MotionEngine::contact_distance(*geometry,{0,0,0},{0,0,0},.2)));
    target.bones.erase("footL");router.reset();assert(!router.route(sample,{}));
    assert(router.status().reason=="incomplete_contacts");
    target.bones["footL"]=bone("footL",target.bones.at("footR").position);
    assert(!MotionEngine::target_geometry(target,spec));
}
void finite_hand_surface_tests() {
    for(const double scale:{.5,1.0,2.0}) {
        auto sample=frame();auto& target=sample.participants[1];
        target.bones.clear();target.target_frames.clear();
        surface(target,"hand","right_hand",{.08,.28,0});
        target.bones.at("handF").position={.08,.24,0};
        target.bones.at("handL").position={.08,.24,-.03};
        target.bones.at("handR").position={.08,.24,.03};
        target.bones["finger"]=bone("finger",{0,.18,0});
        auto& spec=target.target_frames.front();spec.mode="hand_surface";
        spec.contact_segments.push_back({"handL","finger"});
        for(auto& participant:sample.participants) for(auto& [_,pose]:participant.bones)
            pose.position={pose.position.x*scale,pose.position.y*scale,pose.position.z*scale};
        ContactRouter router;MotionEngine engine;double low=1,high=0;
        for(int i=0;i<240;++i) {
            const auto next=(.28+.01*std::sin(i*.12))*scale;
            const auto delta=next-target.bones.at("hand").position.y;
            for(auto& [_,pose]:target.bones)pose.position.y+=delta;
            sample.monotonic_time=std::chrono::milliseconds{20+i*20};
            sample.capture_monotonic_us=sample.monotonic_time.count();
            const auto routed=router.route(sample,{});
            assert(routed&&router.status().part=="right_hand"&&router.status().contact);
            assert(router.status().distance_meters<1e-8);
            const auto value=engine.process(*routed);
            assert(value.state==MotionState::Active&&value.contact.contact_valid);
            // A bent finger admits contact without replacing the moving palm
            // signal with the nearest reference endpoint (which would stick).
            assert(value.contact.axial_meters>.2*scale);
            if(i==0)assert(std::abs(value.raw_axes[0]-.5)<1e-8);
            low=std::min(low,value.raw_axes[0]);high=std::max(high,value.raw_axes[0]);
        }
        assert(high-low>.09&&high-low<.11);
        const auto geometry=MotionEngine::target_geometry(target,spec);
        assert(geometry&&geometry->surface_triangle&&geometry->surface_segments.size()==1);
        target.bones.erase("finger");router.reset();
        assert(!MotionEngine::target_geometry(target,spec));
        assert(!router.route(sample,{}));
        target.bones["finger"]=bone("finger",{0,.18*scale,0});
        for(auto& [_,pose]:target.bones)pose.position.x+=.5*scale;
        router.reset();assert(!router.route(sample,{}));
    }
}
void anatomical_entrance_origin_tests() {
    auto shallow=frame();
    auto& target=shallow.participants[1];target.bones.clear();target.target_frames.clear();
    surface(target,"M_Gen","vaginal_origin",{0,.255,0});
    surface(target,"anus","anal_origin",{.035,.18,0});
    auto& spec=target.target_frames[0];spec.mode="plane_intersection";
    spec.orientation_bone="M_Gen";spec.orientation_up_axis="+local_y";spec.orientation_right_axis="+local_x";
    ContactRouter legacy;
    assert(legacy.route(shallow,{})&&legacy.status().part=="anal_origin");

    // Both openings are close. The internal pivot is past the finite shaft,
    // while the live entrance midpoint is near its tip. Use the anatomical
    // position in both selection and the engine, without an action-name gate.
    spec.origin_mode="lateral_midpoint";
    target.bones.at(spec.left_bone).position={-.003,.19,0};
    target.bones.at(spec.right_bone).position={.003,.19,0};
    ContactRouter corrected;MotionEngine engine;
    for(int i=0;i<180;++i) {
        const double depth=.18+.015*std::sin(i*.1);
        target.bones.at("M_Gen").position.y=.255+.06*std::sin(i*.07);
        target.bones.at(spec.left_bone).position.y=depth;
        target.bones.at(spec.right_bone).position.y=depth;
        shallow.monotonic_time=std::chrono::milliseconds{20+i*32};
        shallow.capture_monotonic_us=shallow.monotonic_time.count();
        const auto routed=corrected.route(shallow,{});
        assert(routed&&corrected.status().part=="vaginal_origin"&&corrected.status().contact);
        const auto measured=engine.process(*routed);
        assert(measured.state==MotionState::Active&&std::abs(measured.contact.axial_meters-depth)<1e-9);
    }
    // A missing physical rim must never silently revert to the internal
    // pivot. Put the other opening outside contact so its existence cannot
    // hide that missing-data behavior.
    target.bones.erase(spec.left_bone);
    move_surface(target,"anus",{.2,.18,0});
    shallow.monotonic_time+=std::chrono::milliseconds{32};
    shallow.capture_monotonic_us=shallow.monotonic_time.count();
    assert(!corrected.route(shallow,{})&&corrected.status().reason=="incomplete_contacts");
}
void finite_channel_contact_tests() {
    auto sample=frame();auto& target=sample.participants[1];
    target.bones.clear();target.target_frames.clear();
    surface(target,"pivot","vaginal_origin",{.005,.1,0});
    auto& spec=target.target_frames.front();spec.mode="plane_intersection";
    spec.origin_mode="lateral_midpoint";
    spec.orientation_bone="pivot";spec.orientation_up_axis="+local_y";spec.orientation_right_axis="+local_x";
    target.bones.at(spec.left_bone).position={.057,.1,0};
    target.bones.at(spec.right_bone).position={.063,.1,0};
    target.bones["inner"]=bone("inner",{.005,.1,0});
    spec.contact_interior_bone="inner";
    ContactRouter router;MotionEngine engine;
    const auto routed=router.route(sample,{});assert(routed&&router.status().contact);
    assert(std::abs(router.status().distance_meters-.005)<1e-9);
    const auto value=engine.process(*routed);
    assert(value.state==MotionState::Active&&value.contact.contact_valid);
    assert(std::abs(value.contact.radial_meters-.06)<1e-9);
    // The channel admits contact without replacing the opening's measured
    // signal position with the internal pivot or an artificial fixed pose.
    auto surface_only=*routed;surface_only.target_frame->contact_interior_bone.clear();
    auto unrestricted=ContactConfig{};unrestricted.require_contact=false;
    MotionEngine unchanged_signal(unrestricted);
    const auto original=unchanged_signal.process(surface_only);
    for(std::size_t i=0;i<6;++i) assert(std::abs(value.raw_axes[i]-original.raw_axes[i])<1e-9);

    target.bones.erase("inner");router.reset();
    assert(!router.route(sample,{})&&router.status().reason=="geometry_unavailable");
    target.bones["inner"]=bone("inner",{.07,.1,0});router.reset();
    assert(!router.route(sample,{})); // Both ends actually outside contact.

    ContactTargetGeometry channel;channel.origin={.1,.3,0};channel.interior=Vec3{-.1,.3,0};
    assert(std::abs(MotionEngine::contact_distance(channel,{0,0,0},{0,1,0},.2)-.1)<1e-9);
    channel.origin={.01,.3,0};channel.interior=Vec3{.01,-.1,0};
    assert(std::abs(MotionEngine::contact_distance(channel,{0,0,0},{0,1,0},.2)-.01)<1e-9);
    channel.origin={0,.1,0};channel.interior=channel.origin;
    assert(MotionEngine::contact_distance(channel,{0,0,0},{0,1,0},.2)<1e-9);
    channel.origin={-.1,.1,0};channel.interior=Vec3{.1,.1,0};
    assert(MotionEngine::contact_distance(channel,{0,0,0},{0,1,0},.2)<1e-9);
}
void calibrated_geometry_tests() {
    ContactRouter router;
    auto offset=frame();
    move_surface(offset.participants[1],"hand",{.06,.1,0});
    move_surface(offset.participants[1],"foot",{.02,.1,0});
    offset.participants[1].target_frames[0].origin_offset_meters={-.06,0,0};
    const auto selected=router.route(offset,{});
    assert(selected&&selected->target_frame->source_bone=="hand");

    // A calibrated bone basis takes precedence over unused surface landmarks.
    auto oriented=frame();auto& target=oriented.participants[1];
    target.bones.clear();target.target_frames.clear();
    surface(target,"mouth","mouth_origin",{0,.1,0});
    auto& mouth=target.target_frames[0];mouth.mode="plane_intersection";
    mouth.orientation_bone="head";mouth.orientation_up_axis="+local_y";mouth.orientation_right_axis="+local_x";
    target.bones["head"]=bone("head",{0,.1,0});
    target.bones["mouthF"].position={0,.13,0};
    router.reset();assert(router.route(oriented,{}));

    // Demo's pelvis landmarks can be oblique to the insertion direction even
    // while the entrance is physically on the reference segment. Perpendicular
    // normals remain valid directions even when plane intersection is unusable.
    auto oblique=frame();auto& entrance=oblique.participants[1];
    entrance.bones.clear();entrance.target_frames.clear();
    surface(entrance,"entrance","vaginal_origin",{.005,.1,0});
    entrance.target_frames[0].mode="plane_intersection";
    entrance.bones["entranceF"].position={.005,.13,0};
    router.reset();const auto positional=router.route(oblique,{});
    assert(positional&&router.status().contact);
    MotionEngine positional_engine;const auto positional_result=positional_engine.process(*positional);
    assert(positional_result.contact.valid&&positional_result.contact.contact_valid&&positional_result.contact.rotation_valid);
    assert(std::abs(std::abs(positional_result.contact.pitch_degrees)-90)<1e-7);

    auto rotating=oblique;auto& direction_spec=rotating.participants[1].target_frames[0];
    direction_spec.orientation_bone="direction";direction_spec.orientation_up_axis="+local_y";direction_spec.orientation_right_axis="+local_x";
    const auto set_tilt=[&](double time,double degrees) {
        rotating.monotonic_time=std::chrono::microseconds{static_cast<long long>(time*1e6)};
        rotating.capture_monotonic_us=rotating.monotonic_time.count();
        auto pose=bone("direction",{});const double half=degrees*3.141592653589793/360;
        pose.rotation={std::cos(half),std::sin(half),0,0};rotating.participants[1].bones["direction"]=pose;
    };
    router.reset();MotionEngine retained_engine;
    set_tilt(.02,60);const auto oriented_frame=router.route(rotating,{});assert(oriented_frame);
    const auto before_loss=retained_engine.process(*oriented_frame);assert(before_loss.contact.rotation_valid);
    set_tilt(.04,80);const auto oblique_rotation=router.route(rotating,{});assert(oblique_rotation);
    const auto tilted=retained_engine.process(*oblique_rotation);
    assert(tilted.contact.rotation_valid&&std::abs(std::abs(tilted.contact.pitch_degrees)-80)<1e-7);
    rotating.participants[1].bones.erase("direction");
    rotating.monotonic_time=std::chrono::milliseconds{60};rotating.capture_monotonic_us=60000;
    const auto temporary_loss=router.route(rotating,{});assert(temporary_loss);
    for(std::size_t axis=3;axis<6;++axis) assert(temporary_loss->active_axes[axis]);
    const auto held=retained_engine.process(*temporary_loss);assert(!held.contact.rotation_valid);
    for(std::size_t axis=3;axis<6;++axis) assert(std::abs(held.raw_axes[axis]-tilted.raw_axes[axis])<1e-9);
    rotating.monotonic_time=std::chrono::milliseconds{700};rotating.capture_monotonic_us=700000;
    const auto decay_frame=router.route(rotating,{});assert(decay_frame);
    const auto decayed=retained_engine.process(*decay_frame);
    assert(std::abs(before_loss.raw_axes[5]-.5)<1e-9);
    assert(std::abs(tilted.raw_axes[5]-.5)>.1);
    assert(std::abs(decayed.raw_axes[5]-.5)<std::abs(tilted.raw_axes[5]-.5));

    // Driven and Standard must use the same declared pelvis frame.
    auto config=router.config();config.mode=ContactDriveMode::Driven;router.configure(config);
    std::optional<MotionFrame> driven;
    for(int i=1;i<=50;++i) {
        auto pose=frame(i*.02,false);auto& reference=pose.participants[0];
        reference.bones["M_Spine1"]=bone("M_Spine1",{0,.1,0});
        reference.bones["L_Thigh"]=bone("L_Thigh",{0,0,-.05});
        reference.bones["R_Thigh"]=bone("R_Thigh",{0,0,.05});
        move_surface(pose.participants[1],"foot",{0,.1,.2+i*.0008});
        driven=router.route(pose,{});assert(driven&&driven->driven_axes);
    }
    assert((*driven->driven_axes)[2]>.5001);
    assert(std::abs((*driven->driven_axes)[1]-.5)<1e-9);
    router.configure(config);
    for(int i=1;i<=50;++i) {
        auto pose=frame(i*.02,false);
        move_surface(pose.participants[1],"foot",{.2,.1+i*.0008,0});
        driven=router.route(pose,{});assert(driven&&driven->driven_axes);
    }
    assert((*driven->driven_axes)[0]>.5001);
}
void continuous_switch_tests() {
    ContactRouter router;auto config=router.config();config.confirm_seconds=.1;router.configure(config);
    const auto sample=[&](double time,double hand_x) {
        auto pose=frame(time);move_surface(pose.participants[1],"hand",{hand_x,.1,0});
        move_surface(pose.participants[1],"foot",{.015,.1,0});
        return router.route(pose,{});
    };
    assert(sample(.02,.3)->target_frame->source_bone=="foot");
    assert(sample(.04,0)->target_frame->source_bone=="foot");
    assert(sample(.06,.014)->target_frame->source_bone=="foot"); // Advantage was interrupted.
    assert(sample(.08,0)->target_frame->source_bone=="foot");
    assert(sample(.14,0)->target_frame->source_bone=="foot");
    assert(sample(.20,0)->target_frame->source_bone=="hand");
}
void lost_incumbent_confirmation_tests() {
    ContactRouter router;auto config=router.config();config.confirm_seconds=.1;router.configure(config);
    const auto sample=[&](double time,bool incumbent_hit,bool challenger_hit) {
        auto pose=frame(time);
        move_surface(pose.participants[1],"foot",{incumbent_hit?.015:.06,.1,0});
        move_surface(pose.participants[1],"hand",{challenger_hit?0.0:.3,.1,0});
        return router.route(pose,{});
    };
    assert(sample(.02,true,false));
    // Crossing the incumbent's cylinder boundary must not bypass confirmation
    // or label its non-contact geometry as a current valid contact.
    assert(!sample(.04,false,true)&&!router.status().contact);
    assert(sample(.06,true,false)->target_frame->source_bone=="foot");
    assert(!sample(.08,false,true));
    assert(!sample(.14,false,true));
    assert(sample(.20,false,true)->target_frame->source_bone=="hand");
    // A new lifecycle must not inherit the pending selection.
    router.reset();
    assert(sample(.22,false,true)->target_frame->source_bone=="hand");
}
void entrance_surface_ranking_tests() {
    auto pose=frame();auto& target=pose.participants[1];target.bones.clear();target.target_frames.clear();
    surface(target,"entrance","vaginal_origin",{.0125,.12,0});
    surface(target,"neighbour","anal_origin",{.01,.12,0});
    for(auto& spec:target.target_frames) {
        spec.mode="plane_intersection";spec.orientation_bone=spec.source_bone;
        spec.orientation_up_axis="+local_y";spec.orientation_right_axis="+local_x";
    }
    // A conditioned surface correction can distinguish two nearby openings.
    // It must agree with the bounded correction used by the signal engine.
    const double half=50*3.141592653589793/360;
    target.bones.at("neighbour").rotation={std::cos(half),0,0,std::sin(half)};
    ContactRouter router;assert(router.route(pose,{})&&router.status().part=="vaginal_origin");
    // A perpendicular orientation remains a usable sole contact. Ranking is
    // not a new positional or rotation validity gate.
    target.target_frames.erase(target.target_frames.begin());router.reset();
    const double perpendicular=90*3.141592653589793/360;
    target.bones.at("neighbour").rotation={std::cos(perpendicular),0,0,std::sin(perpendicular)};
    assert(router.route(pose,{})&&router.status().part=="anal_origin");

    // Erika's recorded entrance remains near the shaft while its estimated
    // normal grazes it. That normal must not promote a farther neighbour.
    auto grazing=frame();auto& pair=grazing.participants[1];pair.bones.clear();pair.target_frames.clear();
    surface(pair,"entrance","vaginal_origin",{.005,.12,0});
    surface(pair,"neighbour","anal_origin",{.03,.12,0});
    for(auto& spec:pair.target_frames) {
        spec.mode="plane_intersection";spec.orientation_bone=spec.source_bone;
        spec.orientation_up_axis="+local_y";spec.orientation_right_axis="+local_x";
    }
    router.reset();
    for(int i=0;i<60;++i) {
        const auto angle=(80+i*.3)*3.141592653589793/360;
        pair.bones.at("entrance").rotation={std::cos(angle),0,0,std::sin(angle)};
        grazing.monotonic_time=std::chrono::milliseconds{20+i*32};grazing.capture_monotonic_us=grazing.monotonic_time.count();
        assert(router.route(grazing,{})&&router.status().part=="vaginal_origin"&&router.status().contact);
    }
}
}
void legacy_driven_rotation_tests() {
    ContactRoutingConfig config;config.mode=ContactDriveMode::Driven;
    const auto drive=[](ContactRouter& router,int index,int axis,double degrees,const ContactConfig& contact) {
        auto f=frame(.02*(index+1));auto& target=f.participants[1];
        // An independent L0 calibration change must not break the angular branch.
        f.participants[0].reference_frames.front().l0_inverted=index>0;
        auto& spec=target.target_frames.back();spec.orientation_bone="foot";
        spec.orientation_up_axis="+local_y";spec.orientation_right_axis="-local_x";
        const double half=degrees*std::numbers::pi/360,s=std::sin(half);
        target.bones.at("foot").rotation={std::cos(half),axis==5?-s:0,axis==3?s:0,axis==4?s:0};
        const auto routed=router.route(f,contact);
        assert(routed&&routed->driven_axes&&routed->target_frame->source_bone=="foot");
        return (*routed->driven_axes)[axis];
    };
    for(int axis=3;axis<6;++axis) for(double sign:{-1.,1.}) {
        ContactRouter crossing,control;crossing.configure(config);control.configure(config);
        ContactConfig contact;contact.twist_range_degrees=67;contact.tilt_range_degrees=32;
        // The same two-degree step must give the same response at either
        // normal/twist seam as at zero, regardless of normalization range.
        for(int i=0;i<6;++i) {
            const double actual=drive(crossing,i,axis,sign*(89+2*i),contact);
            const double expected=drive(control,i,axis,sign*2*i,contact);
            assert(std::abs(actual-expected)<1e-9);
            if(i>0) assert(sign*(actual-.5)>0);
        }
        crossing.reset_tracking();
        assert(drive(crossing,6,axis,sign*91,contact)==.5);
    }
    // A normalized displacement of 1 is not a physical line symmetry.
    DrivenConfig cfg;cfg.displacement[3]=.5;cfg.follow.fill(0);
    ContactRouter spin;spin.configure(config,cfg);
    ContactConfig contact;contact.twist_range_degrees=45;
    for(int i=0;i<=100;++i) {
        const double value=drive(spin,i,3,i*2,contact);
        if(i>=45) assert(value>.7);
    }
}
void near_singular_reference_tests() {
    auto sample=frame();
    auto& ref=sample.participants.front();
    ref.bones["M_Spine1"]=bone("M_Spine1",{0,0,.1});
    ref.bones["L_Thigh"]=bone("L_Thigh",{0,-.1,0});
    for(double noise:{-1e-5,0.,1e-5}) {
        // Both signs of an almost axial tangent must select the same
        // support axis, not normalize a tiny residual into a 180 degree flip.
        ref.bones["R_Thigh"]=bone("R_Thigh",{noise,.1,0});
        const auto basis=MotionEngine::reference_basis(sample,ref,{0,1,0},{});
        assert(basis&&std::abs(basis->right.x+1)<1e-8&&std::abs(basis->forward.z+1)<1e-8);
        const auto& owner=sample.participants.back();
        ContactAngleHistory history;
        const auto probe=MotionEngine::probe_contact({{},{0,1,0},.2,*basis},owner,owner.target_frames.back(),
            {},{},sample.monotonic_time,&history);
        ContactRouter router;
        const auto selected=router.route(sample,{});
        assert(probe&&selected&&selected->target_frame->source_bone=="foot");
        const auto output=MotionEngine{}.process(*selected).contact;
        assert(output.valid&&output.contact_valid==probe->contact_valid);
        assert(std::abs(output.axial_meters-probe->axial)<1e-8);
        assert(std::abs(output.twist_degrees-probe->degrees[0])<1e-8);
        assert(std::abs(output.roll_degrees-probe->degrees[1])<1e-8);
        assert(std::abs(output.pitch_degrees-probe->degrees[2])<1e-8);
    }
}
void reference_chain_tests() {
    auto sample=frame();auto& ref=sample.participants[0];
    sample.direct_l0_inverted=true;
    auto& first=ref.reference_frames.front();
    first.l0_min_meters=.03;first.l0_max_meters=.17;first.l0_inverted=false;
    first.target_up_axis="+local_y";first.target_right_axis="-local_z";
    ReferenceContactFrame second;second.origin_bone="base";second.direction_bone="dir";second.tip_bone="tip";
    second.l0_min_meters=.01;second.l0_max_meters=.21;second.l0_inverted=true;
    second.activity_window=true;second.target_up_axis="-local_x";second.target_right_axis="+local_y";
    ref.reference_frames.push_back(second);
    ref.bones["base"]={"base",{1,0,0},{std::sqrt(.5),0,0,std::sqrt(.5)}};
    ContactRouter router;auto selected=router.route(sample,{});
    assert(selected&&selected->direct_l0_min_meters==.03&&selected->direct_l0_max_meters==.17&&!selected->direct_l0_inverted);
    assert(selected->l0_reference_length&&!selected->l0_activity_window);
    assert(selected->target_up_axis=="+local_y"&&selected->target_right_axis=="-local_z");
    // Only the second chain is near. It has neither direction nor tip data.
    for(const auto* name:{"Penis01","Penis02","Penis09"}) ref.bones.at(name).position.x=1;
    ref.bones.at("base").position.x=0;
    router.reset_tracking();assert(!router.route(sample,{}));
    ref.reference_frames.back().fallback_length_meters=.2;
    selected=router.route(sample,{});
    assert(selected&&selected->direct_l0_min_meters==.01&&selected->direct_l0_max_meters==.21&&selected->direct_l0_inverted);
    assert(!selected->l0_reference_length&&selected->l0_activity_window);
    assert(selected->target_up_axis=="-local_x"&&selected->target_right_axis=="+local_y");
    for(const auto* name:{"Penis02","Penis09"}) {
        const auto& end=selected->participants[0].bones.at(name);
        assert(end.name==name&&std::abs(end.position.x)<1e-8&&std::abs(end.position.y-.2)<1e-8);
    }
    ref.reference_frames.back().fallback_length_meters=-.2;assert(!router.route(sample,{}));
    ref.reference_frames.back().fallback_length_meters=.2;
    ref.bones.erase("base");assert(!router.route(sample,{}));
}
void participant_lock_tests() {
    ContactRouter router;auto sample=frame();
    auto other=sample.participants[0];other.stable_key="other-reference";
    for(auto& [_,b]:other.bones)b.position.x+=2;
    sample.participants.push_back(other);
    auto selected=router.route(sample,{});assert(selected);
    assert(selected->resolved_reference_participant_key=="reference");
    // A closer second source cannot take over, even across a stream gap.
    for(auto& [_,b]:sample.participants[0].bones)b.position.x+=2;
    for(auto& [_,b]:sample.participants[2].bones)b.position.x-=2;
    for(int i=1;i<=20;++i) {
        sample.capture_monotonic_us=20'000+i*20'000;
        assert(!router.route(sample,{}));
    }
    sample.capture_monotonic_us=2'000'000;assert(!router.route(sample,{}));
    router.reset_tracking();assert(!router.route(sample,{}));
    MotionFrame waiting;waiting.session_id=sample.session_id;waiting.state="waiting";waiting.all_contacts=true;
    assert(!router.route(waiting,{}));
    sample.capture_monotonic_us=2'010'000;assert(!router.route(sample,{}));
    // Removing the target and adding a new actor also must not transfer.
    for(auto& [_,b]:sample.participants[0].bones)b.position.x-=2;
    sample.participants[1].stable_key="other-target";
    sample.capture_monotonic_us=2'020'000;assert(!router.route(sample,{}));
    sample.participants[1].stable_key="target";
    sample.capture_monotonic_us=2'040'000;assert(router.route(sample,{}));
    // Body parts within the same locked pair remain selectable.
    move_surface(sample.participants[1],"foot",{.3,.1,0});
    move_surface(sample.participants[1],"hand",{0,.1,0});
    for(int i=1;i<=20;++i) {sample.capture_monotonic_us=2'040'000+i*20'000;selected=router.route(sample,{});}
    assert(selected&&router.status().part=="right_hand");
    assert(selected->resolved_reference_participant_key=="reference"&&selected->target_participant_key=="target");
    // A real action end releases the automatic lock for the next action.
    sample.action_active=false;sample.state="inactive";assert(!router.route(sample,{}));
    sample.action_active=true;sample.state="active";sample.capture_monotonic_us=3'000'000;
    for(auto& [_,b]:sample.participants[0].bones)b.position.x+=2;
    selected=router.route(sample,{});assert(selected&&selected->resolved_reference_participant_key=="other-reference");
    // A new active action or session admits a different actor.
    sample.participants[2].stable_key="new-reference";sample.action_id="new-action";
    selected=router.route(sample,{});assert(selected&&selected->resolved_reference_participant_key=="new-reference");
    sample.participants[2].stable_key="next-reference";sample.session_id="next-session";
    selected=router.route(sample,{});assert(selected&&selected->resolved_reference_participant_key=="next-reference");
}
int main() {
    legacy_driven_rotation_tests();
    near_singular_reference_tests();
    reference_chain_tests();
    participant_lock_tests();
    finite_foot_surface_tests();
    finite_hand_surface_tests();
    anatomical_entrance_origin_tests();
    finite_channel_contact_tests();
    {
        ContactRouter diagnostics;
        const auto outside=frame(.02,false);
        assert(!diagnostics.route(outside,{}));
        assert(diagnostics.status().distance_meters>diagnostics.config().maximum_distance_meters);
        assert(diagnostics.status().reason=="outside_distance");
        // Within the user distance, the tighter physical contact region can
        // still reject the pose. Preserve the distinction in diagnostics.
        auto near=frame(.04,false);move_surface(near.participants[1],"foot",{.06,.1,0});
        diagnostics.reset();assert(!diagnostics.route(near,{}));
        assert(diagnostics.status().reason=="waiting_for_contact");
    }
    calibrated_geometry_tests();
    continuous_switch_tests();
    lost_incumbent_confirmation_tests();
    entrance_surface_ranking_tests();
    ContactRouter router;ContactConfig contact;
    auto selected=router.route(frame(),contact);
    assert(selected&&selected->target_frame->source_bone=="foot");
    assert(router.status().contact&&router.status().mode=="STANDARD");
    MotionEngine engine;
    assert(engine.process(*selected).contact.contact_valid);
    const auto binding=engine.motion_binding_key();
    auto special=frame(.04);special.action_phase="special";special.action_id="other-diagnostic-name";
    selected=router.route(special,contact);assert(selected);
    (void)engine.process(*selected);assert(engine.motion_binding_key()==binding);
    auto config=router.config();config.enabled[5]=false;router.configure(config);
    assert(!router.route(frame(),contact)); // Foot exclusion cannot reuse a prior selection.
    config.enabled[5]=true;config.maximum_distance_meters=0.01;router.configure(config);
    auto distant=frame();distant.participants[1].bones["foot"].position.x=0.02;
    assert(!router.route(distant,contact));
    config.mode=ContactDriveMode::Auto;config.lost_seconds=0.4;config.confirm_seconds=0.1;config.minimum_hold_seconds=0.1;
    config.maximum_distance_meters=0.1;router.configure(config);
    assert(!router.route(frame(0.02,false),contact));
    for(int i=2;i<=20;++i) assert(!router.route(frame(i*0.02,false),contact));
    auto driven=router.route(frame(0.44,false),contact);assert(driven&&driven->driven_axes&&router.status().mode=="DRIVEN");
    // A static relative pose stays at rest; Driven must not invent an oscillator.
    for(int i=23;i<40;++i) {
        driven=router.route(frame(i*0.02,false),contact);assert(driven&&driven->driven_axes);
        for(double v:*driven->driven_axes) assert(std::abs(v-0.5)<1e-9);
    }
    auto moved=frame(0.8,false);moved.participants[1].bones["foot"].position.y+=0.04;
    driven=router.route(moved,contact);assert(driven&&driven->driven_axes);
    assert(std::abs((*driven->driven_axes)[0]-0.5)>1e-6);
    assert(std::abs((*driven->driven_axes)[0]-0.5)<=0.06+1e-9);
    assert(router.route(frame(0.82,true),contact)->driven_axes);
    for(int i=42;i<=46;++i) (void)router.route(frame(i*0.02,true),contact);
    selected=router.route(frame(0.94,true),contact);assert(selected&&!selected->driven_axes);
    auto inactive=frame(0.96,false);inactive.action_active=false;assert(!router.route(inactive,contact));
    assert(!router.route(frame(0.98,false),contact)); // Exit resets no-contact time.
    auto missing=frame(1.0,false);missing.participants[0].bones.erase("Penis02");
    assert(!router.route(missing,contact));assert(router.status().mode=="IDLE");
    assert(!router.route(frame(2.0,false),contact)); // A stream gap also resets the timer.
    auto second=frame(2.02);auto other=second.participants[0];other.stable_key="far-reference";
    for(auto& [_,b]:other.bones) b.position.x+=2;
    second.participants.insert(second.participants.begin(),other);
    router.reset();selected=router.route(second,contact);
    assert(selected&&selected->resolved_reference_participant_key=="reference");
    contact.reference_participant="far-reference";assert(!router.route(frame(2.04),contact));
    contact.reference_participant.clear();router.reset();
    auto feet=frame(3);surface(feet.participants[1],"left-foot","left_foot",{-0.01,0.1,0});
    feet.participants[1].bones["foot"].position.x=.01;
    selected=router.route(feet,contact);assert(selected&&router.status().part=="both_feet");
    feet.participants[1].bones["left-foot"].position.x=-.4;
    feet.capture_monotonic_us=3020000;feet.monotonic_time=std::chrono::microseconds{3020000};
    selected=router.route(feet,contact);assert(!selected&&!router.status().contact);
    for(int i=1;i<=13;++i) {
        feet.monotonic_time+=std::chrono::milliseconds{20};feet.capture_monotonic_us=feet.monotonic_time.count();
        selected=router.route(feet,contact);
    }
    assert(selected&&router.status().part=="right_foot");
    const auto simulate=[](double interval) {
        ContactRouter r;auto c=r.config();c.mode=ContactDriveMode::Driven;r.configure(c);
        std::optional<MotionFrame> result;
        for(int step=1;step<=static_cast<int>(1.0/interval);++step) {
            auto f=frame(step*interval,false);f.participants[1].bones["foot"].position.y+=step*interval*.02;
            result=r.route(f,{});assert(result&&result->driven_axes);
        }
        return (*result->driven_axes)[0];
    };
    assert(std::abs(simulate(.01)-simulate(.02))<.01);
    // A new participant cannot inherit the prior group's no-contact delay.
    router.configure(config);
    for(int i=1;i<=20;++i) assert(!router.route(frame(i*.02,false),contact));
    auto replaced=frame(.42,false);replaced.participants[1].stable_key="replacement-target";
    assert(!router.route(replaced,contact));
    assert(router.status().no_contact_seconds==0);
    for(int i=22;i<=43;++i) {
        replaced=frame(i*.02,false);replaced.participants[1].stable_key="replacement-target";
        // Wire ordering alone does not change the admitted group.
        if(i%2) std::swap(replaced.participants[0],replaced.participants[1]);
        (void)router.route(replaced,contact);
    }
    assert(router.status().mode=="DRIVEN");
    auto incomplete=frame(.88,false);incomplete.participants[1].stable_key="replacement-target";
    incomplete.participants[1].bones.erase("hand");
    assert(!router.route(incomplete,contact));
    replaced=frame(.90,false);replaced.participants[1].stable_key="replacement-target";
    assert(!router.route(replaced,contact));
    assert(router.status().no_contact_seconds==0);
    router.reset();auto point=frame(4);
    point.participants[1].target_frames[1].mode="point";
    point.participants[1].target_frames[1].forward_bone.clear();point.participants[1].target_frames[1].left_bone.clear();point.participants[1].target_frames[1].right_bone.clear();
    selected=router.route(point,{});assert(selected&&!selected->active_axes[3]);
    MotionEngine point_engine;const auto point_result=point_engine.process(*selected);
    assert(point_result.contact.valid&&!point_result.contact.rotation_valid&&std::abs(point_result.raw_axes[3]-.5)<1e-9);
    // Phase 3 & 4: Curved polyline arc-length projection, zero false lateral
    // sway on curved shaft, branch continuity, and RMF zero spurious twist.
    {
        ContactRouter poly_router;
        MotionEngine poly_engine;
        MotionFrame pf;
        pf.all_contacts = true; pf.action_active = true; pf.state = "active";
        pf.session_id = "polyline-test"; pf.action_id = "curve-action";
        pf.capture_clock_kind = "ue_world_real_seconds";
        Participant ref; ref.stable_key = "tentacle";
        ref.bones["M_Hips"] = {"M_Hips", {0, 0, 0}, {}};
        ref.bones["C0"] = {"C0", {0.0, 0.0, 0.0}, {}};
        ref.bones["C1"] = {"C1", {0.0, 0.10, 0.10}, {}};
        ref.bones["C2"] = {"C2", {0.0, 0.20, 0.14}, {}};
        ref.bones["C3"] = {"C3", {0.0, 0.30, 0.10}, {}};
        ref.bones["C4"] = {"C4", {0.0, 0.40, 0.0}, {}};
        ReferenceContactFrame spec;
        spec.origin_bone = "C0"; spec.direction_bone = "C4"; spec.tip_bone = "C4"; spec.support_bone = "M_Hips";
        spec.chain_bones = {"C0", "C1", "C2", "C3", "C4"};
        spec.radius_meters = 0.04;
        spec.lateral_span_meters = 0.10;
        spec.reference_id = "main_tentacle";
        spec.activity_window = false; spec.reference_length = true;
        ref.reference_frames.push_back(spec);
        Participant target; target.stable_key = "body";
        target.bones["ring"] = {"ring", {0.0, 0.20, 0.14}, {}};
        TargetContactFrame tcf;
        tcf.mode = "point"; tcf.source_bone = tcf.origin_bone = "ring"; tcf.contact_semantic = "vaginal_origin";
        target.target_frames.push_back(tcf);
        pf.participants = {ref, target};
        pf.monotonic_time = std::chrono::milliseconds{20}; pf.capture_monotonic_us = 20000;
        const auto routed = poly_router.route(pf, {});
        assert(routed && routed->contact_observation);
        assert(routed->contact_observation->geometry_mode == "polyline");
        assert(routed->contact_observation->distance_meters < 1e-6);
        assert(std::abs(routed->contact_observation->axial_meters - routed->contact_observation->reference_length * 0.5) < 1e-3);
        const auto snap = poly_engine.process(*routed);
        assert(snap.contact.valid && snap.contact.contact_valid);
        // Hugging the curved centerline must keep L1/L2 centered at 0.5.
        assert(std::abs(snap.raw_axes[1] - 0.5) < 1e-3 && std::abs(snap.raw_axes[2] - 0.5) < 1e-3);
        // Planar YZ bend with root right = (-1,0,0) (M_Hips default -local_x) must
        // preserve RMF right along X without manufacturing spurious roll/twist.
        assert(std::abs(std::abs(routed->contact_observation->local_right.x) - 1.0) < 1e-5);
        assert(std::abs(routed->contact_observation->local_right.y) < 1e-5);
        assert(std::abs(routed->contact_observation->local_right.z) < 1e-5);

        // Self-curving U-loop branch continuity: target near segment 0 stays on
        // segment 0 even when segment 2 passes slightly closer on a noisy frame.
        const auto u_curve = ReferenceCurve::build({
            {0.0, 0.0, 0.0}, {0.0, 0.20, 0.0}, {0.04, 0.20, 0.0}, {0.04, 0.0, 0.0}
        }, {1.0, 0.0, 0.0});
        assert(u_curve && u_curve->is_polyline());
        const auto first = u_curve->project_point({0.005, 0.10, 0.0}, 0.04);
        assert(first.segment == 0);
        // Target drifts to x=0.022 (slightly closer to seg 2 at x=0.04 than seg 0 at x=0.0),
        // but arc continuity keeps it on segment 0 instead of jumping +0.24 m!
        const auto next = u_curve->project_point({0.022, 0.10, 0.0}, 0.04, first.contact_arc, first.frame.tangent);
        assert(next.segment == 0 && std::abs(next.contact_arc - first.contact_arc) < 0.02);
    }
    std::cout<<"All-contact selection, distance, exclusions, Auto timing and Driven pose tests passed\n";
}
