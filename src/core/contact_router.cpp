#include "motion_bridge/contact_router.hpp"
#include "motion_bridge/motion_engine.hpp"
#include <algorithm>
#include <cmath>

namespace motion_bridge {
namespace {
Vec3 sub(Vec3 a,Vec3 b) {return {a.x-b.x,a.y-b.y,a.z-b.z};}
Vec3 add(Vec3 a,Vec3 b) {return {a.x+b.x,a.y+b.y,a.z+b.z};}
Vec3 mul(Vec3 a,double s) {return {a.x*s,a.y*s,a.z*s};}
double dot(Vec3 a,Vec3 b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
Vec3 cross(Vec3 a,Vec3 b) {return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
double length(Vec3 v) {return std::hypot(v.x,v.y,v.z);}
std::optional<Vec3> unit(Vec3 v) {const double n=length(v);return n>1e-8&&std::isfinite(n)?std::optional<Vec3>(mul(v,1/n)):std::nullopt;}
bool finite(Vec3 v) {return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
double seconds(std::chrono::microseconds t) {return static_cast<double>(t.count())/1e6;}
Vec3 rotate(Quaternion q,Vec3 v) {
    const double n=std::sqrt(q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z);
    if (!std::isfinite(n)||n<1e-8) return {NAN,NAN,NAN};
    q={q.w/n,q.x/n,q.y/n,q.z/n};
    const Vec3 u{q.x,q.y,q.z};
    return add(v,add(mul(cross(u,v),2*q.w),mul(cross(u,cross(u,v)),2)));
}
struct Candidate {
    std::string key;
    MotionFrame frame;
    Axes input;
    double score{}, distance{};
    bool hit{};
};
double bounded(double v,double lo,double hi,double fallback) {return std::isfinite(v)?std::clamp(v,lo,hi):fallback;}
std::string participant_scope(const MotionFrame& frame) {
    std::vector<std::string> participants;
    for (const auto& participant : frame.participants) {
        std::string key;
        const auto append = [&key](const std::string& value) {
            key += std::to_string(value.size()) + ":" + value;
        };
        append(participant.stable_key);
        append(participant.skeleton_id);
        append(participant.catalog_id);
        std::vector<std::string> geometry;
        for (const auto& reference : participant.reference_frames)
            geometry.push_back("r:" + reference.origin_bone + "|" + reference.direction_bone + "|" + reference.tip_bone + "|" + reference.support_bone);
        for (const auto& target : participant.target_frames) {
            geometry.push_back("t:" + target.mode + "|" + target.contact_semantic + "|" + target.source_bone + "|" + target.origin_bone + "|" + target.secondary_origin_bone + "|" + target.contact_interior_bone);
            for(const auto& pair:target.contact_segments) geometry.push_back("s:"+target.source_bone+"|"+pair[0]+"|"+pair[1]);
        }
        if (participant.driven_pose) {
            const auto& pose=*participant.driven_pose;
            geometry.push_back("v:"+pose.root_bone+"|"+pose.target_bone+"|"+pose.up_axis+"|"+pose.right_axis);
        }
        std::sort(geometry.begin(), geometry.end());
        for (const auto& value : geometry) append(value);
        participants.push_back(std::move(key));
    }
    std::sort(participants.begin(), participants.end());
    std::string result;
    for (const auto& value : participants) result += std::to_string(value.size()) + ":" + value;
    return result;
}
}
void ContactRouter::configure(ContactRoutingConfig config, DrivenConfig driven) {
    config.maximum_distance_meters=bounded(config.maximum_distance_meters,0.001,0.5,0.1);
    config.driven_distance_meters=bounded(config.driven_distance_meters,0.01,5,1.5);
    config.lost_seconds=bounded(config.lost_seconds,0,30,1);
    config.confirm_seconds=bounded(config.confirm_seconds,0,5,0.25);
    config.minimum_hold_seconds=bounded(config.minimum_hold_seconds,0,10,1);
    driven.reference_length_meters=bounded(driven.reference_length_meters,0.03,1.0,0.14);
    driven.maximum_speed=bounded(driven.maximum_speed,0.01,20,3);
    driven.damping_position=bounded(driven.damping_position,0,50,12);
    driven.damping_rotation=bounded(driven.damping_rotation,0,50,10);
    driven.displacement_limit=bounded(driven.displacement_limit,0,2,0.5);
    driven.boundary_start=bounded(driven.boundary_start,0.1,0.95,0.7);
    driven.boundary_strength=bounded(driven.boundary_strength,0,10,3);
    for(std::size_t i=0;i<6;++i) {
        driven.rest[i]=bounded(driven.rest[i],0,1,0.5);
        driven.spring[i]=bounded(driven.spring[i],0,200,30);
        driven.follow[i]=bounded(driven.follow[i],0,1,0.3);
        driven.displacement[i]=bounded(driven.displacement[i],0,1,0.1);
    }
    config_=config; driven_config_=driven; reset();
}
void ContactRouter::reset() {
    lock_session_.clear();lock_action_.clear();requested_reference_.clear();
    locked_reference_.clear();locked_target_.clear();
    reset_tracking();
}
void ContactRouter::reset_tracking() {
    status_={}; session_.clear(); participant_scope_.clear(); selected_.clear(); challenger_.clear();
    previous_.reset(); no_contact_.reset(); confirmed_.reset(); switched_.reset(); challenge_since_.reset();
    history_.clear(); solver_.reset(); virtual_reference_.reset(); driven_active_=false;
}
std::optional<MotionFrame> ContactRouter::route(const MotionFrame& source,const ContactConfig& contact) {
    if(lock_session_!=source.session_id||lock_action_!=source.action_id
        ||requested_reference_!=contact.reference_participant) {
        reset();lock_session_=source.session_id;lock_action_=source.action_id;
        requested_reference_=contact.reference_participant;
    }
    const auto time=source.capture_monotonic_us?std::chrono::microseconds{*source.capture_monotonic_us}:source.monotonic_time;
    const auto scope=participant_scope(source);
    if (session_!=source.session_id || participant_scope_!=scope
        || (previous_ && (time<=*previous_||time-*previous_>std::chrono::milliseconds{250}))) reset_tracking();
    session_=source.session_id;
    participant_scope_=scope;
    const double dt=previous_?seconds(time-*previous_):0;
    previous_=time;
    status_={};
    if (!source.action_active) {
        if(source.state.empty()||source.state=="inactive"||source.state=="stopped") reset();
        else reset_tracking();
        status_.reason=source.reason.empty()?"missing_input":source.reason;return std::nullopt;
    }
    const bool virtual_declared=!driven_config_.target_participant.empty()||std::any_of(source.participants.begin(),source.participants.end(),
        [](const auto& p){return p.driven_pose.has_value();});
    auto locked_driven=driven_config_;
    if(locked_driven.target_participant.empty()&&!locked_target_.empty()) locked_driven.target_participant=locked_target_;
    auto virtual_sample=config_.mode==ContactDriveMode::Standard?std::optional<VirtualReferenceSample>{}:
        virtual_reference_.sample(source,dt,locked_driven,contact,config_.driven_distance_meters);
    std::vector<Candidate> candidates;
    auto metadata=source;
    metadata.participants.clear();
    bool incomplete=false;
    for (const auto& ref:source.participants) {
        if (!contact.reference_participant.empty()&&ref.stable_key!=contact.reference_participant) continue;
        if (!locked_reference_.empty()&&ref.stable_key!=locked_reference_) continue;
        auto refs=ref.reference_frames;
        if (refs.empty()&&ref.bones.contains("Penis01")) refs.push_back({});
        for (const auto& spec:refs) {
            Participant reference=ref;
            const std::array<std::pair<std::string,const char*>,4> mappings{{
                {spec.origin_bone,"Penis01"},{spec.direction_bone,"Penis02"},{spec.tip_bone,"Penis09"},{spec.support_bone,"M_Hips"}}};
            bool ready=true;
            for(const auto& [native,alias]:mappings) {
                const auto found=ref.bones.find(native);
                if(found==ref.bones.end()) {ready=false;break;}
                auto pose=found->second; pose.name=alias;
                if(spec.tip_position_meters && (pose.name=="Penis09"
                    || (pose.name=="Penis02"&&spec.direction_bone==spec.tip_bone)))
                    pose.position=*spec.tip_position_meters;
                reference.bones.insert_or_assign(alias,pose);
            }
            if (!ready) {incomplete=true;continue;}
            if (spec.fallback_length_meters) {
                const auto origin=reference.bones.at("Penis01");
                auto end=origin;end.position=add(origin.position,rotate(origin.rotation,{*spec.fallback_length_meters,0,0}));
                reference.bones.insert_or_assign("Penis02",end);reference.bones.insert_or_assign("Penis09",end);
            }
            const auto origin=reference.bones.at("Penis01").position;
            const auto axis=unit(sub(reference.bones.at("Penis02").position,origin));
            const double span=length(sub(reference.bones.at("Penis09").position,origin));
            if(!axis||!std::isfinite(span)||span<=1e-5) {incomplete=true;continue;}
            auto reference_frame=metadata;
            reference_frame.reference_plane=spec.plane?spec.plane:source.reference_plane;
            auto basis_config=contact;basis_config.support_bone="M_Hips";
            const auto basis=MotionEngine::reference_basis(reference_frame,reference,*axis,basis_config);
            if(!basis) {incomplete=true;continue;}
            for(const auto& owner:source.participants) {
                if(owner.stable_key==ref.stable_key) continue;
                if(!locked_target_.empty()&&owner.stable_key!=locked_target_) continue;
                auto surfaces=owner.target_frames;
                if(config_.enabled[5]&&config_.enabled[6]) {
                    const TargetContactFrame* left_foot=nullptr;const TargetContactFrame* right_foot=nullptr;
                    for(const auto& surface:owner.target_frames) {
                        if(surface.contact_semantic=="left_foot") left_foot=&surface;
                        if(surface.contact_semantic=="right_foot") right_foot=&surface;
                    }
                    // A composite stores one secondary bone, without a second
                    // origin offset. Keep calibrated offset feet individual.
                    if(left_foot&&right_foot&&left_foot->mode!="foot_surface"&&right_foot->mode!="foot_surface"
                        &&left_foot->origin_mode.empty()&&right_foot->origin_mode.empty()
                        &&length(left_foot->origin_offset_meters)<1e-8&&length(right_foot->origin_offset_meters)<1e-8) {
                        const auto left=owner.bones.find(left_foot->origin_bone),right=owner.bones.find(right_foot->origin_bone);
                        const auto within=[&](Vec3 p) {
                            const auto delta=sub(p,origin);const double t=std::clamp(dot(delta,*axis),0.0,span);
                            return length(sub(delta,mul(*axis,t)))<=std::min(config_.maximum_distance_meters,span*contact.radius_scale*1.3);
                        };
                        if(left!=owner.bones.end()&&right!=owner.bones.end()&&length(sub(left->second.position,right->second.position))<=0.35
                            &&within(left->second.position)&&within(right->second.position)) {
                            auto paired=*right_foot;paired.secondary_origin_bone=left_foot->origin_bone;surfaces.push_back(std::move(paired));
                        }
                    }
                }
                for(const auto& surface:surfaces) {
                    const auto part=std::find(kContactParts.begin(),kContactParts.end(),surface.contact_semantic);
                    if(part==kContactParts.end()||!config_.enabled[static_cast<std::size_t>(part-kContactParts.begin())]) continue;
                    const auto point=owner.bones.find(surface.source_bone);
                    const auto geometry=MotionEngine::target_geometry(owner,surface);
                    if(!geometry||point==owner.bones.end()) {incomplete=true;continue;}
                    const auto anchor=geometry->surface_triangle && surface.mode!="hand_surface"
                        ? MotionEngine::contact_point(*geometry,origin,*axis,span) : geometry->origin;
                    if(!finite(anchor)) {incomplete=true;continue;}
                    if(candidates.size()>=256) {reset_tracking();status_.reason="candidate_limit";return std::nullopt;}
                    Candidate c;
                    c.key=ref.stable_key+"|"+spec.origin_bone+"|"+spec.direction_bone+"|"+spec.tip_bone+"|"+spec.support_bone+"|"+owner.stable_key+"|"+surface.source_bone+"|"+surface.secondary_origin_bone;
                    c.frame=metadata;c.frame.participants={reference,owner};
                    c.frame.contact_route_key=c.key;
                    c.frame.target_frame=surface;c.frame.target_participant_key=owner.stable_key;
                    c.frame.resolved_reference_participant_key=ref.stable_key;c.frame.target_selection_required=true;
                    c.frame.reference_plane=spec.plane?spec.plane:source.reference_plane;
                    c.frame.active_axes=spec.active_axes;c.frame.l0_reference_length=true;
                    c.frame.driven_reference_length_meters=span;
                    c.frame.l0_activity_window=spec.activity_window;
                    c.frame.participants[1].bones.insert_or_assign("M_Gen",point->second);
                    auto probe_config=contact;probe_config.reference_participant=ref.stable_key;
                    probe_config.origin_bone="Penis01";probe_config.direction_bone="Penis02";probe_config.tip_bone="Penis09";
                    probe_config.support_bone="M_Hips";probe_config.target_bone="M_Gen";probe_config.target_secondary_bone.clear();
                    probe_config.require_contact=false;probe_config.safety_distance_enabled=false;
                    // Evaluate the same surface geometry as Standard, without learning or shaping.
                    auto probe_frame=c.frame;probe_frame.l0_activity_window=false;
                    MotionEngine probe(probe_config);
                    const auto evaluated=probe.process(probe_frame);
                    if(!evaluated.contact.valid) {incomplete=true;continue;}
                    const auto delta=sub(anchor,origin); const double axial=dot(delta,*axis);
                    const double radial=length(sub(delta,mul(*axis,axial)));
                    const double end_distance=std::max({0.0,-axial,axial-span});
                    c.distance=std::hypot(radial,end_distance);
                    if(geometry->interior||geometry->surface_triangle) c.distance=MotionEngine::contact_distance(*geometry,origin,*axis,span);
                    c.hit=evaluated.contact.contact_valid&&c.distance<=config_.maximum_distance_meters;
                    double alignment=1.0;
                    if(geometry->normal) alignment=std::abs(dot(*geometry->normal,*axis));
                    // Plane intersection can be ill-conditioned at oblique
                    // angles. It neither invalidates contact nor rotation;
                    // alignment is a ranking input only.
                    // Axis capability is distinct from this sample's angle
                    // validity. The stateful engine owns bounded hold/return
                    // for temporary orientation loss; masking it here would
                    // force a one-frame jump to neutral.
                    const bool orientation_declared=!surface.orientation_bone.empty()||!surface.orientation_origin_bone.empty()
                        ||(!surface.forward_bone.empty()&&!surface.left_bone.empty()&&!surface.right_bone.empty());
                    if(!orientation_declared) for(std::size_t i=3;i<6;++i) c.frame.active_axes[i]=false;
                    const double lateral_range=geometry->semantic_contact?span*.5:contact.lateral_range_meters;
                    double depth=evaluated.contact.axial_meters/span;
                    if(contact.invert_l0!=c.frame.direct_l0_inverted) depth=1-depth;
                    // Preserve Standard's axis signs and units, without
                    // clamping far poses: Driven still needs their velocity.
                    c.input.values={depth,0.5+dot(delta,basis->forward)/(2*std::max(1e-5,lateral_range)),
                        0.5+dot(delta,basis->right)/(2*std::max(1e-5,lateral_range)),
                        0.5+evaluated.contact.twist_degrees/(2*std::max(1e-5,contact.twist_range_degrees)),
                        0.5+evaluated.contact.roll_degrees/(2*std::max(1e-5,contact.tilt_range_degrees)),
                        0.5+evaluated.contact.pitch_degrees/(2*std::max(1e-5,contact.tilt_range_degrees))};
                    auto& h=history_[c.key];
                    const double age=seconds(time-h.time);
                    if(h.time.count()>0&&age>0&&age<0.25) {
                        const double weight=1-std::exp(-age/0.3);
                        h.activity+=(std::min(1.0,std::abs(axial-h.axial)/age/span)-h.activity)*weight;
                    }
                    h.axial=axial;h.time=time;
                    double ranking_distance=c.distance;
                    if(!geometry->interior&&geometry->normal&&(surface.contact_semantic=="vaginal_origin"
                        ||surface.contact_semantic=="anal_origin"||surface.contact_semantic=="mouth_origin")) {
                        // Use the same conditioned, bounded surface correction
                        // as signal generation. A raw line/plane division can
                        // send ranking distance to metres at grazing angles,
                        // promoting a neighbour despite a valid nearby opening.
                        const double along=evaluated.contact.axial_meters;
                        ranking_distance=std::hypot(length(sub(delta,mul(*axis,along))),
                            std::max({0.0,-along,along-span}));
                    }
                    // Intersection conditioning affects ranking only. It must
                    // not discard positional contact or a valid rotation.
                    c.score=1-std::min(1.0,ranking_distance/std::max(0.001,span*contact.radius_scale)) + 0.15*h.activity + 0.1*alignment;
                    if(!surface.secondary_origin_bone.empty()) c.score+=0.03;
                    if(config_.prefer_entrances&&(surface.contact_semantic=="vaginal_origin"||surface.contact_semantic=="anal_origin")) c.score+=0.05;
                    candidates.push_back(std::move(c));
                }
            }
        }
    }
    std::erase_if(history_,[time](const auto& item){return time-item.second.time>std::chrono::seconds{2};});
    if(candidates.empty()&&config_.mode==ContactDriveMode::Standard) {reset_tracking();status_.reason="geometry_unavailable";return std::nullopt;}
    Candidate* current=nullptr;Candidate* best=nullptr;Candidate* nearest=nullptr;
    for(auto& c:candidates) {
        if(c.key==selected_) current=&c;
        if(c.hit&&(!best||c.score>best->score+1e-9||(std::abs(c.score-best->score)<1e-9&&c.key==selected_))) best=&c;
        if(!nearest||c.distance<nearest->distance) nearest=&c;
    }
    bool pending_switch=false;
    if(best&&!selected_.empty()&&best->key!=selected_) {
        if(current&&current->hit&&best->score<current->score+0.1) {best=current;challenger_.clear();challenge_since_.reset();}
        else {
            if(challenger_!=best->key) {challenger_=best->key;challenge_since_=time;}
            if(!challenge_since_||seconds(time-*challenge_since_)<config_.confirm_seconds) {
                best=current;pending_switch=true;
            }
        }
    } else {challenger_.clear();challenge_since_.reset();}
    Candidate* chosen=best?best:current&&current->distance<=config_.driven_distance_meters?current:nearest;
    if(chosen&&!pending_switch&&chosen->key!=selected_) {selected_=chosen->key;confirmed_.reset();}
    // A lost incumbent must not become a contact merely because another
    // opening is waiting for confirmation. Preserve normal hold/return.
    const bool hit=best&&best->hit;
    if(hit) {no_contact_.reset();if(!confirmed_) confirmed_=time;}
    else {confirmed_.reset();if(!no_contact_) no_contact_=time;}
    const double lost=no_contact_?seconds(time-*no_contact_):0;
    const bool hold_done=!switched_||seconds(time-*switched_)>=config_.minimum_hold_seconds;
    const bool driven_ready=virtual_declared
        ? virtual_sample.has_value() && (config_.mode==ContactDriveMode::Driven||!incomplete)
        : !incomplete && chosen && chosen->distance<=config_.driven_distance_meters;
    bool next_driven=driven_active_;
    if(config_.mode==ContactDriveMode::Standard) next_driven=false;
    else if(config_.mode==ContactDriveMode::Driven) next_driven=driven_ready;
    else if(!driven_active_&&!hit&&lost>=config_.lost_seconds&&hold_done&&driven_ready) next_driven=true;
    else if(driven_active_&&hit&&confirmed_&&seconds(time-*confirmed_)>=config_.confirm_seconds&&hold_done) next_driven=false;
    if(driven_active_&&!driven_ready&&hit) next_driven=false;
    if(next_driven!=driven_active_) {driven_active_=next_driven;switched_=time;}
    status_.no_contact_seconds=lost;
    if(chosen) {
        status_.reference=chosen->frame.resolved_reference_participant_key;status_.target=chosen->frame.target_participant_key;
        status_.part=chosen->frame.target_frame->secondary_origin_bone.empty()?chosen->frame.target_frame->contact_semantic:"both_feet";
        status_.distance_meters=chosen->distance;
    }
    status_.contact=hit;
    // Old producers without an explicit body pose keep their existing relative
    // pair solver. A declared but invalid virtual pose must never fall back.
    std::optional<Axes> legacy_axes;
    if(!virtual_declared&&chosen) legacy_axes=solver_.update(chosen->input,dt,chosen->key,driven_config_);
    if(driven_active_&&driven_ready) {
        status_.mode="DRIVEN";
        if(virtual_declared) {
            if(locked_target_.empty()) locked_target_=virtual_sample->frame.target_participant_key;
            status_.reason="virtual_pose_follow";status_.contact=false;
            status_.reference=virtual_sample->frame.resolved_reference_participant_key;
            status_.target=virtual_sample->frame.target_participant_key;status_.part="body_motion";
            status_.distance_meters=virtual_sample->displacement_meters;
            return std::move(virtual_sample->frame);
        }
        if(locked_reference_.empty()) locked_reference_=chosen->frame.resolved_reference_participant_key;
        if(locked_target_.empty()) locked_target_=chosen->frame.target_participant_key;
        status_.reason="pose_follow";chosen->frame.driven_axes=legacy_axes->values;
        return std::move(chosen->frame);
    }
    if(config_.mode!=ContactDriveMode::Driven&&hit&&!driven_active_) {
        // Lock actors on the first valid contact. Scores may select another
        // body part within this pair, but contact loss never transfers actors.
        if(locked_reference_.empty()) locked_reference_=chosen->frame.resolved_reference_participant_key;
        if(locked_target_.empty()) locked_target_=chosen->frame.target_participant_key;
        status_.mode="STANDARD";status_.reason="contact";return std::move(chosen->frame);
    }
    // Incomplete input is not evidence of no contact and must not arm Driven.
    if(incomplete) {no_contact_.reset();confirmed_.reset();switched_.reset();driven_active_=false;solver_.reset();virtual_reference_.reset();status_.reason="incomplete_contacts";}
    // Diagnose the actual contact limit, not the separate far-pose solver
    // limit. Otherwise an out-of-range source is labelled merely waiting.
    else if(config_.mode!=ContactDriveMode::Standard&&virtual_declared&&!virtual_sample) {
        no_contact_.reset();confirmed_.reset();switched_.reset();driven_active_=false;
        status_.reason=virtual_reference_.reason();
    }
    else if(!chosen&&!virtual_sample) {reset_tracking();status_.reason="geometry_unavailable";}
    else status_.reason=chosen&&chosen->distance>config_.maximum_distance_meters?"outside_distance":"waiting_for_contact";
    status_.mode="IDLE";
    return std::nullopt;
}
}
