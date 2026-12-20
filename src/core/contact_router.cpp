#include "motion_bridge/contact_router.hpp"
#include <algorithm>
#include <cmath>
#include <deque>
#include <span>

namespace motion_bridge {
namespace {
Vec3 sub(Vec3 a,Vec3 b) {return {a.x-b.x,a.y-b.y,a.z-b.z};}
Vec3 add(Vec3 a,Vec3 b) {return {a.x+b.x,a.y+b.y,a.z+b.z};}
Vec3 mul(Vec3 a,double s) {return {a.x*s,a.y*s,a.z*s};}
double dot(Vec3 a,Vec3 b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
Vec3 cross(Vec3 a,Vec3 b) {return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
double length(Vec3 v) {return std::hypot(v.x,v.y,v.z);}
std::optional<Vec3> unit(Vec3 v) {const double n=length(v);return n>1e-8&&std::isfinite(n)?std::optional<Vec3>(mul(v,1/n)):std::nullopt;}
double seconds(std::chrono::microseconds t) {return static_cast<double>(t.count())/1e6;}
Vec3 rotate(Quaternion q,Vec3 v) {
    const double n=std::sqrt(q.w*q.w+q.x*q.x+q.y*q.y+q.z*q.z);
    if (!std::isfinite(n)||n<1e-8) return {NAN,NAN,NAN};
    q={q.w/n,q.x/n,q.y/n,q.z/n};
    const Vec3 u{q.x,q.y,q.z};
    return add(v,add(mul(cross(u,v),2*q.w),mul(cross(u,cross(u,v)),2)));
}
struct Segment {
    Vec3 origin, direction, tip;
};
std::optional<Segment> resolve_segment(const Participant& ref,const ReferenceContactFrame& spec) {
    const auto start=ref.bones.find(spec.origin_bone);
    if(start==ref.bones.end()) return {};
    const auto origin=start->second.position;
    if(spec.fallback_length_meters) {
        const auto fallback=*spec.fallback_length_meters;
        if(!std::isfinite(fallback)||fallback<=0) return {};
        const auto end=add(origin,rotate(start->second.rotation,{fallback,0,0}));
        return Segment{origin,end,end};
    }
    const auto direction=ref.bones.find(spec.direction_bone),tip=ref.bones.find(spec.tip_bone);
    if(direction==ref.bones.end()||tip==ref.bones.end()) return {};
    const auto end=spec.tip_position_meters.value_or(tip->second.position);
    return Segment{origin,spec.direction_bone==spec.tip_bone?end:direction->second.position,end};
}
struct Candidate {
    const Participant* reference;
    const ReferenceContactFrame* spec;
    const Participant* owner;
    const TargetContactFrame* surface;
    Segment segment;
    double span;
    std::string key;
    Axes input;
    ContactObservation observation{};
    double score{}, distance{};
    bool hit{};
};
// Copy the stream envelope only. The winning route supplies its own actors,
// binding and axes; unrelated skeletons never enter the output frame.
MotionFrame routed_frame(const MotionFrame& source) {
    MotionFrame frame;
    frame.schema=source.schema;frame.game_id=source.game_id;frame.sequence=source.sequence;
    frame.monotonic_time=source.monotonic_time;frame.action_active=source.action_active;
    frame.action_id=source.action_id;frame.action_category=source.action_category;frame.action_phase=source.action_phase;
    frame.session_id=source.session_id;frame.state=source.state;frame.reason=source.reason;
    frame.edition=source.edition;frame.runtime_variant=source.runtime_variant;frame.exporter_version=source.exporter_version;
    frame.sample_unix_ms=source.sample_unix_ms;frame.capture_monotonic_us=source.capture_monotonic_us;
    frame.capture_clock_kind=source.capture_clock_kind;frame.nominal_interval_us=source.nominal_interval_us;
    frame.clock_kind=source.clock_kind;frame.all_contacts=source.all_contacts;frame.target_selection_required=true;
    frame.reference_plane=source.reference_plane;
    frame.l0_activity_window=source.l0_activity_window;frame.l0_reference_length=source.l0_reference_length;
    frame.direct_l0_min_meters=source.direct_l0_min_meters;frame.direct_l0_max_meters=source.direct_l0_max_meters;
    frame.direct_l0_inverted=source.direct_l0_inverted;
    frame.target_up_axis=source.target_up_axis;frame.target_right_axis=source.target_right_axis;
    return frame;
}
MotionFrame physical_frame(const MotionFrame& source,const Candidate& winner) {
    auto frame=routed_frame(source);
    const auto& spec=*winner.spec;
    const auto& surface=*winner.surface;
    frame.participants.reserve(2);
    frame.participants.push_back(*winner.reference);
    frame.participants.push_back(*winner.owner);
    // Read aliases from the immutable original, even when native names overlap.
    const auto alias=[&](const char* name,const std::string& native,std::optional<Vec3> position={}) {
        auto pose=winner.reference->bones.at(native);
        pose.name=name;
        if(position) pose.position=*position;
        frame.participants[0].bones.insert_or_assign(name,std::move(pose));
    };
    alias("Penis01",spec.origin_bone);
    alias("Penis02",spec.fallback_length_meters?spec.origin_bone:spec.direction_bone,winner.segment.direction);
    alias("Penis09",spec.fallback_length_meters?spec.origin_bone:spec.tip_bone,winner.segment.tip);
    alias("M_Hips",spec.support_bone);
    frame.participants[1].bones.insert_or_assign("M_Gen",winner.owner->bones.at(surface.source_bone));
    frame.contact_route_key=winner.key;frame.target_frame=surface;
    frame.target_participant_key=winner.owner->stable_key;
    frame.resolved_reference_participant_key=winner.reference->stable_key;
    if(spec.plane) frame.reference_plane=spec.plane;
    frame.active_axes=spec.active_axes;
    // Temporary orientation loss belongs to the engine's hold/return path.
    const bool orientation_declared=!surface.orientation_bone.empty()||!surface.orientation_origin_bone.empty()
        ||(!surface.forward_bone.empty()&&!surface.left_bone.empty()&&!surface.right_bone.empty());
    if(!orientation_declared) for(std::size_t i=3;i<6;++i) frame.active_axes[i]=false;
    frame.l0_activity_window=spec.activity_window;
    frame.l0_reference_length=spec.reference_length&&!spec.activity_window;
    if(spec.l0_min_meters&&spec.l0_max_meters) {
        frame.direct_l0_min_meters=spec.l0_min_meters;frame.direct_l0_max_meters=spec.l0_max_meters;
    }
    if(spec.l0_inverted) frame.direct_l0_inverted=*spec.l0_inverted;
    if(!spec.target_up_axis.empty()) frame.target_up_axis=spec.target_up_axis;
    if(!spec.target_right_axis.empty()) frame.target_right_axis=spec.target_right_axis;
    frame.driven_reference_length_meters=winner.span;
    frame.reference_radius_meters=spec.radius_meters;
    frame.reference_axial_span_meters=spec.axial_span_meters;
    frame.reference_lateral_span_meters=spec.lateral_span_meters;
    frame.contact_observation=winner.observation;
    return frame;
}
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
        for (const auto& reference : participant.reference_frames) {
            std::string ref_key = "r:" + reference.reference_id + "|" + reference.origin_bone + "|"
                + reference.direction_bone + "|" + reference.tip_bone + "|" + reference.support_bone;
            for (const auto& cb : reference.chain_bones) ref_key += "|" + cb;
            geometry.push_back(std::move(ref_key));
        }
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
    if (!source.action_active) {
        if((!source.session_id.empty() && source.session_id!=lock_session_) ||
           requested_reference_!=contact.reference_participant || source.state.empty()||source.state=="inactive"||source.state=="stopped") reset();
        else reset_tracking();
        status_.reason=source.reason.empty()?"missing_input":source.reason;return std::nullopt;
    }
    if(lock_session_!=source.session_id||lock_action_!=source.action_id
        ||requested_reference_!=contact.reference_participant) {
        reset();lock_session_=source.session_id;lock_action_=source.action_id;
        requested_reference_=contact.reference_participant;
    }
    const auto time=source.capture_monotonic_us?std::chrono::microseconds{*source.capture_monotonic_us}:source.monotonic_time;
    const auto scope=participant_scope(source);
    if (session_!=source.session_id || participant_scope_!=scope
        || (previous_ && (time<=*previous_||time-*previous_>=std::chrono::milliseconds{250}))) reset_tracking();
    session_=source.session_id;
    participant_scope_=scope;
    const double dt=previous_?seconds(time-*previous_):0;
    previous_=time;
    status_={};
    const bool virtual_declared=!driven_config_.target_participant.empty()||std::any_of(source.participants.begin(),source.participants.end(),
        [](const auto& p){return p.driven_pose.has_value();});
    std::vector<Candidate> candidates;
    const bool legacy=!virtual_declared&&config_.mode!=ContactDriveMode::Standard;
    const ReferenceContactFrame default_reference;
    // References into the source and the composite pool survive until selection.
    std::deque<TargetContactFrame> composites;
    bool incomplete=false;
    for (const auto& ref:source.participants) {
        if (!contact.reference_participant.empty()&&ref.stable_key!=contact.reference_participant) continue;
        if (!locked_reference_.empty()&&ref.stable_key!=locked_reference_) continue;
        std::span<const ReferenceContactFrame> refs=ref.reference_frames;
        if(refs.empty()&&ref.bones.contains("Penis01")) refs={&default_reference,1};
        for(const auto& spec:refs) {
            const auto segment=resolve_segment(ref,spec);
            if(!segment) {incomplete=true;continue;}
            const auto origin=segment->origin;
            auto axis=unit(sub(segment->direction,origin));
            double span=length(sub(segment->tip,origin));
            if(!axis||!std::isfinite(span)||span<=1e-5) {incomplete=true;continue;}
            std::vector<Vec3> chain_points;
            if (!spec.fallback_length_meters && spec.chain_bones.size() >= 2) {
                bool chain_ok = true;
                chain_points.reserve(spec.chain_bones.size());
                for (std::size_t idx = 0; idx < spec.chain_bones.size(); ++idx) {
                    const auto it = ref.bones.find(spec.chain_bones[idx]);
                    if (it == ref.bones.end()) { chain_ok = false; break; }
                    Vec3 pos = it->second.position;
                    if (idx + 1 == spec.chain_bones.size() && spec.tip_position_meters
                        && spec.chain_bones[idx] == spec.tip_bone) {
                        pos = *spec.tip_position_meters;
                    }
                    chain_points.push_back(pos);
                }
                if (!chain_ok) chain_points.clear();
            }
            // Root tangent for RMF initialization: first polyline segment when available.
            const auto root_tangent = chain_points.size() >= 2
                ? unit(sub(chain_points[1], chain_points[0])).value_or(*axis) : *axis;
            const auto basis=MotionEngine::reference_basis(source,ref,root_tangent,contact,&spec);
            if(!basis) {incomplete=true;continue;}
            std::optional<ReferenceCurve> curve;
            if (chain_points.size() >= 2) {
                curve = ReferenceCurve::build(chain_points, basis->right);
                if (curve && curve->is_polyline()) {
                    span = curve->total_length();
                    axis = root_tangent;
                } else {
                    curve.reset();
                }
            }
            const double effective_radius=(spec.radius_meters&&std::isfinite(*spec.radius_meters)&&*spec.radius_meters>1e-4)
                ?*spec.radius_meters:span*contact.radius_scale;
            const double effective_axial_span=(contact.axial_span_override_enabled&&std::isfinite(contact.axial_span_override_meters)&&contact.axial_span_override_meters>1e-4)
                ?contact.axial_span_override_meters
                :(spec.axial_span_meters&&std::isfinite(*spec.axial_span_meters)&&*spec.axial_span_meters>1e-4)
                    ?*spec.axial_span_meters:span;
            const double effective_lateral_span=(spec.lateral_span_meters&&std::isfinite(*spec.lateral_span_meters)&&*spec.lateral_span_meters>1e-4)
                ?*spec.lateral_span_meters:span*0.5;
            const ContactReferenceGeometry reference{origin,*axis,span,*basis,
                spec.radius_meters,spec.axial_span_meters,spec.lateral_span_meters,std::move(curve)};
            const auto& target_right=spec.target_right_axis.empty()?source.target_right_axis:spec.target_right_axis;
            const auto chain_key=ref.stable_key+"|"+(spec.reference_id.empty()?"":spec.reference_id+"|")+spec.origin_bone+"|"+spec.direction_bone+"|"+spec.tip_bone+"|"+spec.support_bone+"|";
            for(const auto& owner:source.participants) {
                if(owner.stable_key==ref.stable_key) continue;
                if(!locked_target_.empty()&&owner.stable_key!=locked_target_) continue;
                std::vector<const TargetContactFrame*> owner_composites;
                const auto project_ref = [&](Vec3 p) -> std::pair<Vec3, Vec3> {
                    if (reference.curve) {
                        const auto proj = reference.curve->project_point(p, effective_radius);
                        return {proj.frame.point, proj.frame.tangent};
                    }
                    const auto delta = sub(p, origin);
                    const double t = std::clamp(dot(delta, *axis), 0.0, span);
                    return {add(origin, mul(*axis, t)), *axis};
                };
                struct BilateralPair {
                    std::size_t right_index;
                    std::size_t left_index;
                    const char* right_semantic;
                    const char* left_semantic;
                    double max_spacing;
                };
                constexpr std::array<BilateralPair, 3> kBilateralPairs{{
                    {7, 8, "right_breast_contact", "left_breast_contact", 0.24},
                    {3, 4, "right_hand", "left_hand", 0.20},
                    {5, 6, "right_foot", "left_foot", 0.30},
                }};
                for (const auto& bp : kBilateralPairs) {
                    if (!config_.enabled[bp.right_index] || !config_.enabled[bp.left_index]) continue;
                    const TargetContactFrame* left_tf = nullptr;
                    const TargetContactFrame* right_tf = nullptr;
                    for (const auto& surface : owner.target_frames) {
                        if (surface.contact_semantic == bp.left_semantic) left_tf = &surface;
                        if (surface.contact_semantic == bp.right_semantic) right_tf = &surface;
                    }
                    if (!left_tf || !right_tf) continue;
                    // Preserve legacy calibrated-offset single-foot exclusion.
                    if (bp.right_index == 5 && (length(left_tf->origin_offset_meters) >= 1e-8
                        || length(right_tf->origin_offset_meters) >= 1e-8)) continue;
                    const auto left_it = owner.bones.find(left_tf->origin_bone);
                    const auto right_it = owner.bones.find(right_tf->origin_bone);
                    if (left_it == owner.bones.end() || right_it == owner.bones.end()) continue;
                    const Vec3 pl = left_it->second.position;
                    const Vec3 pr = right_it->second.position;
                    const double spacing = length(sub(pr, pl));
                    if (spacing < 0.02 || spacing > bp.max_spacing) continue;

                    const Vec3 mid = mul(add(pl, pr), 0.5);
                    const auto [ql, tl] = project_ref(pl);
                    const auto [qr, tr] = project_ref(pr);
                    const auto [qm, tm] = project_ref(mid);
                    const double dl = length(sub(pl, ql));
                    const double dr = length(sub(pr, qr));
                    const double dm = length(sub(mid, qm));
                    const double max_mid_dist = std::min(config_.maximum_distance_meters, effective_radius * 1.25);

                    // Left and right points must straddle opposite sides of the reference axis
                    // and their midpoint must be closer to the axis than either side alone.
                    const Vec3 vl = sub(pl, qm);
                    const Vec3 vr = sub(pr, qm);
                    const Vec3 perp_l = sub(vl, mul(tm, dot(vl, tm)));
                    const Vec3 perp_r = sub(vr, mul(tm, dot(vr, tm)));
                    const bool straddles = dot(perp_l, perp_r) < 0.0;
                    const bool balanced = std::abs(dl - dr) <= std::max(0.06, 0.5 * spacing);
                    const bool legacy_feet_within = bp.right_index == 5
                        && left_tf->mode != "foot_surface" && right_tf->mode != "foot_surface"
                        && dl <= std::min(config_.maximum_distance_meters, effective_radius * 1.3)
                        && dr <= std::min(config_.maximum_distance_meters, effective_radius * 1.3);

                    if ((dm <= max_mid_dist && dm < std::min(dl, dr) && straddles && balanced) || legacy_feet_within) {
                        auto& paired = composites.emplace_back(*right_tf);
                        paired.secondary_origin_bone = left_tf->origin_bone;
                        if (paired.mode == "hand_surface" || paired.mode == "foot_surface") {
                            paired.mode = "plane_normal";
                            paired.contact_segments.clear();
                        }
                        paired.origin_mode.clear();
                        owner_composites.push_back(&paired);
                    }
                }
                const auto count = owner.target_frames.size() + owner_composites.size();
                if(count==0) continue;
                const auto pair_key=chain_key+owner.stable_key+"|";
                for(std::size_t index=0;index<count;++index) {
                    const auto& surface=index<owner.target_frames.size()
                        ? owner.target_frames[index]
                        : *owner_composites[index - owner.target_frames.size()];
                    const auto part=std::find(kContactParts.begin(),kContactParts.end(),surface.contact_semantic);
                    if(part==kContactParts.end()||!config_.enabled[static_cast<std::size_t>(part-kContactParts.begin())]) continue;
                    Candidate c{&ref,&spec,&owner,&surface,*segment,span,
                        pair_key+surface.source_bone+"|"+surface.secondary_origin_bone,{}};
                    auto [entry,inserted]=history_.try_emplace(c.key);
                    auto& h=entry->second;
                    const auto probe=MotionEngine::probe_contact(reference,owner,surface,contact,target_right,
                        source.monotonic_time,legacy?&h.orientation:nullptr,h.arc,h.tangent);
                    if(!probe) {
                        if(inserted) history_.erase(entry);
                        incomplete=true;continue;
                    }
                    if(candidates.size()>=256) {reset_tracking();status_.reason="candidate_limit";return std::nullopt;}
                    c.observation=probe->observation;
                    c.distance=probe->distance;
                    c.hit=probe->contact_valid&&c.distance<=config_.maximum_distance_meters;
                    const double axial=probe->axial;
                    if(legacy) {
                        const double lateral_range=probe->semantic_contact?effective_lateral_span:contact.lateral_range_meters;
                        double depth=probe->axial/effective_axial_span;
                        if(contact.invert_l0!=spec.l0_inverted.value_or(source.direct_l0_inverted)) depth=1-depth;
                        // Preserve unclipped physical velocity and the continuous angle branch.
                        c.input.values={depth,0.5+dot(probe->observation.translation_delta,probe->observation.local_forward)/(2*std::max(1e-5,lateral_range)),
                            0.5+dot(probe->observation.translation_delta,probe->observation.local_right)/(2*std::max(1e-5,lateral_range)),
                            0.5+probe->degrees[0]/(2*std::max(1e-5,contact.twist_range_degrees)),
                            0.5+probe->degrees[1]/(2*std::max(1e-5,contact.tilt_range_degrees)),
                            0.5+probe->degrees[2]/(2*std::max(1e-5,contact.tilt_range_degrees))};
                    }
                    const double age=seconds(time-h.time);
                    if(h.time.count()>0&&age>0&&age<0.25) {
                        const double weight=1-std::exp(-age/0.3);
                        h.activity+=(std::min(1.0,std::abs(axial-h.axial)/age/effective_axial_span)-h.activity)*weight;
                    }
                    h.axial=axial;h.time=time;
                    if (c.hit) {
                        h.arc = probe->observation.contact_arc_meters;
                        h.tangent = probe->observation.local_tangent;
                    } else {
                        h.arc.reset();
                        h.tangent.reset();
                    }
                    c.score=1-std::min(1.0,probe->ranking_distance/std::max(0.001,effective_radius))
                        +0.15*h.activity+0.1*probe->alignment;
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
    // Auto may have provisionally sampled a different body while searching.
    // The first physical lock wins, but never override an explicit Driven target.
    if (hit && config_.mode==ContactDriveMode::Auto && locked_target_.empty() && driven_config_.target_participant.empty()) {
        locked_target_=best->owner->stable_key;
        virtual_reference_.align_to_physical_target(locked_target_);
    }
    auto locked_driven=driven_config_;
    if(locked_driven.target_participant.empty()&&!locked_target_.empty()) locked_driven.target_participant=locked_target_;
    auto virtual_sample=!virtual_declared||config_.mode==ContactDriveMode::Standard?std::optional<VirtualReferenceSample>{}:
        virtual_reference_.sample(source,dt,locked_driven,contact,config_.driven_distance_meters);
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
        status_.reference=chosen->reference->stable_key;status_.target=chosen->owner->stable_key;
        status_.part=chosen->surface->secondary_origin_bone.empty()
            ? chosen->surface->contact_semantic
            : (chosen->surface->contact_semantic == "right_breast_contact" ? "both_breasts"
               : chosen->surface->contact_semantic == "right_hand" ? "both_hands" : "both_feet");
        status_.distance_meters=chosen->distance;
    }
    status_.contact=hit;
    // Old producers without an explicit body pose keep their existing relative
    // pair solver. A declared but invalid virtual pose must never fall back.
    std::optional<Axes> legacy_axes;
    if(legacy&&chosen) legacy_axes=solver_.update(chosen->input,dt,chosen->key,driven_config_,false);
    if(driven_active_&&driven_ready) {
        status_.mode="DRIVEN";
        if(virtual_declared) {
            auto frame=routed_frame(source);
            frame.participants.push_back(source.participants[virtual_sample->participant_index]);
            frame.target_participant_key=frame.participants.front().stable_key;
            frame.resolved_reference_participant_key="virtual:"+frame.target_participant_key;
            frame.contact_route_key=std::move(virtual_sample->route_key);
            frame.driven_axes=virtual_sample->axes.values;
            frame.driven_reference_length_meters=locked_driven.reference_length_meters;
            if(locked_target_.empty()) locked_target_=frame.target_participant_key;
            status_.reason="virtual_pose_follow";status_.contact=false;
            status_.reference=frame.resolved_reference_participant_key;
            status_.target=frame.target_participant_key;status_.part="body_motion";
            status_.distance_meters=virtual_sample->displacement_meters;
            return frame;
        }
        if(locked_reference_.empty()) locked_reference_=chosen->reference->stable_key;
        if(locked_target_.empty()) locked_target_=chosen->owner->stable_key;
        status_.reason="pose_follow";
        auto frame=physical_frame(source,*chosen);
        frame.driven_axes=legacy_axes->values;
        return frame;
    }
    if(config_.mode!=ContactDriveMode::Driven&&hit&&!driven_active_) {
        // Lock actors on the first valid contact. Scores may select another
        // body part within this pair, but contact loss never transfers actors.
        if(locked_reference_.empty()) locked_reference_=chosen->reference->stable_key;
        if(locked_target_.empty()) locked_target_=chosen->owner->stable_key;
        status_.mode="STANDARD";status_.reason="contact";return physical_frame(source,*chosen);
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
