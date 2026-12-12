#include "motion_bridge/virtual_reference.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace motion_bridge {
namespace {
Vec3 subtract(Vec3 a, Vec3 b) { return {a.x-b.x,a.y-b.y,a.z-b.z}; }
Vec3 scale(Vec3 v, double n) { return {v.x*n,v.y*n,v.z*n}; }
double dot(Vec3 a, Vec3 b) { return a.x*b.x+a.y*b.y+a.z*b.z; }
Vec3 cross(Vec3 a, Vec3 b) { return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x}; }
bool finite(Vec3 v) { return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z); }
std::optional<Quaternion> normalized(Quaternion q) {
    const double n=std::hypot(std::hypot(q.w,q.x),std::hypot(q.y,q.z));
    if(!std::isfinite(n)||n<1e-8) return {};
    return Quaternion{q.w/n,q.x/n,q.y/n,q.z/n};
}
Quaternion inverse(Quaternion q) { return {q.w,-q.x,-q.y,-q.z}; }
Quaternion multiply(Quaternion a, Quaternion b) {
    return {a.w*b.w-a.x*b.x-a.y*b.y-a.z*b.z,
        a.w*b.x+a.x*b.w+a.y*b.z-a.z*b.y,
        a.w*b.y-a.x*b.z+a.y*b.w+a.z*b.x,
        a.w*b.z+a.x*b.y-a.y*b.x+a.z*b.w};
}
Vec3 rotate(Quaternion q,Vec3 v) {
    const auto p=multiply(multiply(q,{0,v.x,v.y,v.z}),inverse(q));
    return {p.x,p.y,p.z};
}
std::optional<Vec3> axis(const std::string& name) {
    if(name=="+local_x") return Vec3{1,0,0};
    if(name=="-local_x") return Vec3{-1,0,0};
    if(name=="+local_y") return Vec3{0,1,0};
    if(name=="-local_y") return Vec3{0,-1,0};
    if(name=="+local_z") return Vec3{0,0,1};
    if(name=="-local_z") return Vec3{0,0,-1};
    return {};
}
Vec3 rotation_vector(Quaternion q) {
    // q and -q describe the same pose. Incremental rotations use the shortest
    // logarithm, including when an absolute pose crosses 180 or 360 degrees.
    if(q.w<0) q={-q.w,-q.x,-q.y,-q.z};
    const double n=std::hypot(q.x,q.y,q.z);
    if(n<1e-9) return {};
    return scale({q.x,q.y,q.z},2*std::atan2(n,q.w)/n);
}
} // namespace

void DrivenPoseSolver::reset() {
    initialized_=false;key_.clear();position_={};velocity_.values.fill(0);anchor_={};previous_={};
}
Axes DrivenPoseSolver::update(const Axes& input,double dt,const std::string& key,
    const DrivenConfig& cfg,bool wrap_rotation) {
    return step(input,dt,key,cfg,wrap_rotation,nullptr);
}
Axes DrivenPoseSolver::update(const Axes& input,double dt,const std::string& key,
    const DrivenConfig& cfg,const std::array<double,3>& angular_velocity) {
    return step(input,dt,key,cfg,false,&angular_velocity);
}
Axes DrivenPoseSolver::step(const Axes& input,double dt,const std::string& key,
    const DrivenConfig& cfg,bool wrap_rotation,const std::array<double,3>* angular_velocity) {
    if(!initialized_||key_!=key) {
        initialized_=true;key_=key;position_=cfg.rest;velocity_.values.fill(0);anchor_=input;previous_=input;
        dt=0;
    }
    if(dt>0) for(std::size_t i=0;i<6;++i) {
        double displacement=input[i]-anchor_[i],change=input[i]-previous_[i];
        if(wrap_rotation&&i>=3) {displacement=std::remainder(displacement,2.0);change=std::remainder(change,2.0);}
        const double desired=cfg.rest[i]+std::clamp(displacement,-cfg.displacement_limit,cfg.displacement_limit)*cfg.displacement[i];
        const double rate=i>=3&&angular_velocity?(*angular_velocity)[i-3]:change/dt;
        const double follow=std::clamp(rate,-cfg.maximum_speed,cfg.maximum_speed)*cfg.follow[i];
        const int steps=std::max(1,static_cast<int>(std::ceil(dt/0.005)));
        const double step=dt/steps;
        for(int n=0;n<steps;++n) {
            const double edge=std::abs(position_[i]-.5)*2;
            const double boundary=std::max(0.0,(edge-cfg.boundary_start)/(1-cfg.boundary_start));
            const double force=-std::copysign(cfg.spring[i]*cfg.boundary_strength*boundary*boundary,position_[i]-.5);
            const double damping=i<3?cfg.damping_position:cfg.damping_rotation;
            velocity_[i]+=step*(cfg.spring[i]*(desired-position_[i])+force-damping*(velocity_[i]-follow));
            velocity_[i]=std::clamp(velocity_[i],-cfg.maximum_speed,cfg.maximum_speed);
            position_[i]=std::clamp(position_[i]+step*velocity_[i],0.0,1.0);
            if((position_[i]<=0&&velocity_[i]<0)||(position_[i]>=1&&velocity_[i]>0)) velocity_[i]=0;
        }
    }
    previous_=input;
    return position_;
}

void VirtualReference::reset() {
    selected_.clear();binding_.clear();reason_.clear();initialized_=false;solver_.reset();
    swing_={};twist_angle_=0;previous_rotation_={};
}
void VirtualReference::align_to_physical_target(const std::string& target) {
    if (selected_ == target) return;
    reset();
    selected_ = target;
}
std::optional<VirtualReferenceSample> VirtualReference::sample(const MotionFrame& source,
    double dt,const DrivenConfig& cfg,const ContactConfig& contact,double maximum_distance) {
    const Participant* selected=nullptr;
    for(const auto& p:source.participants) {
        if(!p.driven_pose||p.stable_key.empty()) continue;
        if(!cfg.target_participant.empty()&&p.stable_key!=cfg.target_participant) continue;
        // Retain an admitted instance even if another character is listed first.
        if(p.stable_key==selected_) {selected=&p;break;}
        if(!selected||p.stable_key<selected->stable_key) selected=&p;
    }
    const auto reject=[this](const char* reason,bool preserve_reference=false)->std::optional<VirtualReferenceSample> {
        if(!preserve_reference) initialized_=false;
        solver_.reset();reason_=reason;return {};
    };
    if(!selected) return reject(cfg.target_participant.empty()?"virtual_reference_unavailable":"virtual_target_missing");
    // Do not silently transfer a disappearing target to another character.
    if(!selected_.empty()&&selected->stable_key!=selected_) return reject("virtual_target_missing");
    selected_=selected->stable_key;
    const auto& spec=*selected->driven_pose;
    const auto root=selected->bones.find(spec.root_bone),target=selected->bones.find(spec.target_bone);
    const auto up=axis(spec.up_axis),right=axis(spec.right_axis);
    if(spec.root_bone==spec.target_bone||root==selected->bones.end()||target==selected->bones.end()||!up||!right||std::abs(dot(*up,*right))>1e-6
        ||!finite(root->second.position)||!finite(target->second.position)) return reject("virtual_pose_incomplete");
    const auto root_rotation=normalized(root->second.rotation),target_rotation=normalized(target->second.rotation);
    if(!root_rotation||!target_rotation) return reject("virtual_pose_incomplete");
    const auto position=rotate(inverse(*root_rotation),subtract(target->second.position,root->second.position));
    const auto rotation=multiply(inverse(*root_rotation),*target_rotation);
    if(!finite(position)) return reject("virtual_pose_incomplete");
    const auto binding=selected_+"|"+spec.root_bone+"|"+spec.target_bone+"|"+spec.up_axis+"|"+spec.right_axis;
    if(!initialized_||binding_!=binding) {
        initialized_=true;binding_=binding;origin_=position;rotation_=rotation;
        up_=*up;right_=*right;forward_=cross(right_,up_);
        swing_={};twist_angle_=0;previous_rotation_={};solver_.reset();dt=0;
    }
    // The virtual segment is centered on the initial target, with its axes
    // fixed in root space. Target pose never overwrites this rest reference.
    const auto displacement=rotate(inverse(rotation_),subtract(position,origin_));
    const double distance=std::hypot(displacement.x,displacement.y,displacement.z);
    if(!std::isfinite(distance)||distance>maximum_distance) return reject("virtual_outside_distance",true);
    const auto relative_rotation=multiply(inverse(rotation_),rotation);
    // The spring follows the absolute pose, not the path integral of angular
    // velocity. Factor relative = swing * twist, unwrapping only the axial turn.
    const double parallel=dot({relative_rotation.x,relative_rotation.y,relative_rotation.z},up_);
    const auto projected=scale(up_,parallel);
    if(const auto axial=normalized({relative_rotation.w,projected.x,projected.y,projected.z})) {
        const double angle=2*std::atan2(parallel,relative_rotation.w);
        twist_angle_+=std::remainder(angle-twist_angle_,2*std::numbers::pi);
        swing_=rotation_vector(multiply(relative_rotation,inverse(*axial)));
    }
    // At an antipodal swing the split is undefined: retain the last spring
    // pose. Follow still uses the shortest measured step in the anchor basis.
    const auto angular_step=rotation_vector(multiply(relative_rotation,inverse(previous_rotation_)));
    previous_rotation_=relative_rotation;
    const double twist=2*std::max(1e-5,contact.twist_range_degrees)*std::numbers::pi/180;
    const double tilt=2*std::max(1e-5,contact.tilt_range_degrees)*std::numbers::pi/180;
    const double lateral=2*std::max(1e-5,contact.lateral_range_meters);
    Axes input;
    input.values={.5+dot(displacement,up_)/cfg.reference_length_meters*(contact.invert_l0?-1:1),
        .5+dot(displacement,forward_)/lateral,.5+dot(displacement,right_)/lateral,
        .5+twist_angle_/twist,.5-dot(swing_,forward_)/tilt,.5+dot(swing_,right_)/tilt};
    const auto rate=dt>0?scale(angular_step,1/dt):Vec3{};
    const std::array<double,3> angular_velocity{dot(rate,up_)/twist,-dot(rate,forward_)/tilt,dot(rate,right_)/tilt};
    for(const auto v:input.values) if(!std::isfinite(v)) return reject("virtual_pose_incomplete");
    const auto axes=solver_.update(input,dt,binding_,cfg,angular_velocity);
    reason_="virtual_pose_follow";
    return VirtualReferenceSample{static_cast<std::size_t>(selected-source.participants.data()),
        "virtual|"+binding_,axes,distance};
}
} // namespace motion_bridge
