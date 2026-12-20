#include "motion_bridge/motion_engine.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>
#include <vector>

namespace motion_bridge {
namespace {

constexpr double kEpsilon = 1e-8;
constexpr double kPlaneIntersectionBlendStartAlignment = 0.25;
constexpr double kPlaneIntersectionFullAlignment = 0.75;
constexpr double kPlaneIntersectionMaximumCorrectionFraction = 0.25;
constexpr double kTravelReversalHysteresis = 0.008;
constexpr double kTravelMinimumHalfStroke = 0.02;
constexpr double kTravelAbsoluteTolerance = 0.015;
constexpr std::size_t kTravelCandidateLimit = 8;
constexpr std::size_t kTravelRequiredStableHalfStrokes = 6;
constexpr auto kTravelTransitionDuration = std::chrono::microseconds{500000};

[[nodiscard]] Vec3 add(const Vec3 left, const Vec3 right) { return {left.x + right.x, left.y + right.y, left.z + right.z}; }
[[nodiscard]] Vec3 subtract(const Vec3 left, const Vec3 right) { return {left.x - right.x, left.y - right.y, left.z - right.z}; }
[[nodiscard]] Vec3 scale(const Vec3 value, const double scalar) { return {value.x * scalar, value.y * scalar, value.z * scalar}; }
[[nodiscard]] double dot(const Vec3 left, const Vec3 right) { return left.x * right.x + left.y * right.y + left.z * right.z; }
[[nodiscard]] Vec3 cross(const Vec3 left, const Vec3 right) {
    return {left.y * right.z - left.z * right.y, left.z * right.x - left.x * right.z, left.x * right.y - left.y * right.x};
}
[[nodiscard]] double magnitude(const Vec3 value) { return std::hypot(value.x, value.y, value.z); }
[[nodiscard]] std::optional<Vec3> normalize(const Vec3 value) {
    const auto length = magnitude(value);
    return !std::isfinite(length) || length <= kEpsilon
        ? std::nullopt : std::optional<Vec3>{scale(value, 1.0 / length)};
}
[[nodiscard]] Vec3 project_on_plane(const Vec3 value, const Vec3 normal) {
    const auto normalized = normalize(normal);
    return normalized ? subtract(value, scale(*normalized, dot(value, *normalized))) : value;
}
[[nodiscard]] Quaternion normalized(const Quaternion value) {
    const auto length = std::sqrt(value.w * value.w + value.x * value.x + value.y * value.y + value.z * value.z);
    return length <= kEpsilon ? Quaternion{} : Quaternion{value.w / length, value.x / length, value.y / length, value.z / length};
}
[[nodiscard]] Quaternion multiply(const Quaternion left, const Quaternion right) {
    return {
        left.w * right.w - left.x * right.x - left.y * right.y - left.z * right.z,
        left.w * right.x + left.x * right.w + left.y * right.z - left.z * right.y,
        left.w * right.y - left.x * right.z + left.y * right.w + left.z * right.x,
        left.w * right.z + left.x * right.y - left.y * right.x + left.z * right.w,
    };
}
[[nodiscard]] Vec3 rotate(const Quaternion rotation, const Vec3 vector) {
    const auto q = normalized(rotation);
    const auto rotated = multiply(multiply(q, Quaternion{0.0, vector.x, vector.y, vector.z}), Quaternion{q.w, -q.x, -q.y, -q.z});
    return {rotated.x, rotated.y, rotated.z};
}
[[nodiscard]] Vec3 local_axis(const Quaternion rotation, const std::string& name) {
    const auto sign = !name.empty() && name.front() == '-' ? -1.0 : 1.0;
    if (name.ends_with("local_y")) return rotate(rotation, {0.0, sign, 0.0});
    if (name.ends_with("local_z")) return rotate(rotation, {0.0, 0.0, sign});
    return rotate(rotation, {sign, 0.0, 0.0});
}
[[nodiscard]] double signed_angle_degrees(const Vec3 start, const Vec3 end, const Vec3 axis) {
    const auto a = normalize(start); const auto b = normalize(end); const auto n = normalize(axis);
    if (!a || !b || !n) return 0.0;
    return std::atan2(dot(*n, cross(*a, *b)), std::clamp(dot(*a, *b), -1.0, 1.0)) * 180.0 / std::numbers::pi;
}
[[nodiscard]] double range01(const double value, const double minimum, const double maximum) {
    return maximum <= minimum + kEpsilon ? 0.5 : clamp01((value - minimum) / (maximum - minimum));
}
[[nodiscard]] double symmetric01(const double value, const double maximum) {
    return maximum <= kEpsilon ? 0.5 : clamp01(0.5 + value / (2.0 * maximum));
}
[[nodiscard]] double smoothstep01(const double value) {
    const auto t = clamp01(value);
    return t * t * (3.0 - 2.0 * t);
}
[[nodiscard]] double median(std::vector<double> values) {
    if (values.empty()) return 0.0;
    std::sort(values.begin(), values.end());
    const auto middle = values.size() / 2;
    return values.size() % 2 == 0 ? (values[middle - 1] + values[middle]) * 0.5 : values[middle];
}
[[nodiscard]] const Participant* participant(const MotionFrame& frame, const std::string& key, const std::string& required_bone) {
    if (!key.empty()) {
        const auto found = std::find_if(frame.participants.begin(), frame.participants.end(), [&key](const Participant& item) { return item.stable_key == key; });
        return found == frame.participants.end() ? nullptr : &*found;
    }
    const auto found = std::find_if(frame.participants.begin(), frame.participants.end(), [&required_bone](const Participant& item) {
        return item.bones.contains(required_bone);
    });
    return found == frame.participants.end() ? nullptr : &*found;
}
[[nodiscard]] const BonePose* bone(const Participant* item, const std::string& name) {
    if (item == nullptr) return nullptr;
    const auto found = item->bones.find(name);
    return found == item->bones.end() ? nullptr : &found->second;
}
struct PelvisPlane {
    Vec3 normal;
    Vec3 tangent;
};
struct TargetBasis {
    Vec3 origin;
    Vec3 up;
    Vec3 right;
};

[[nodiscard]] std::optional<Vec3> contact_origin(const TargetContactFrame& spec, const Participant* item) {
    const auto* anchor = bone(item, spec.origin_bone);
    if (!anchor) return {};
    auto position = anchor->position;
    if (spec.origin_mode == "lateral_midpoint" || spec.mode == "hand_surface") {
        const auto* left = bone(item, spec.left_bone);
        const auto* right = bone(item, spec.right_bone);
        if (!left || !right) return {};
        position = spec.mode == "hand_surface"
            ? scale(add(position, add(left->position, right->position)), 1.0 / 3.0)
            : scale(add(left->position, right->position), 0.5);
    }
    return add(position, rotate(anchor->rotation, spec.origin_offset_meters));
}

enum class ContactModel { Generic, Entrance, Hand, Foot, Breast };

[[nodiscard]] ContactModel contact_model(const TargetContactFrame& spec) {
    if ((spec.mode == "plane_intersection" || spec.mode == "point" || spec.translation_mode == "plane_intersection")
        && (spec.contact_semantic == "vaginal_origin" || spec.contact_semantic == "anal_origin"
            || spec.contact_semantic == "mouth_origin")) return ContactModel::Entrance;
    if (spec.contact_semantic == "right_hand" || spec.contact_semantic == "left_hand") return ContactModel::Hand;
    if (spec.contact_semantic == "right_foot" || spec.contact_semantic == "left_foot") return ContactModel::Foot;
    if (spec.contact_semantic == "right_breast_contact" || spec.contact_semantic == "left_breast_contact") return ContactModel::Breast;
    return ContactModel::Generic;
}

[[nodiscard]] std::optional<TargetBasis> surface_rotation_basis(
    const TargetBasis& surface, const Vec3 axis, const ContactModel model) {
    // A surface normal is not an insertion direction. Hands/feet retain the
    // longitudinal tangent from their landmarks, including rotation within
    // the surface. Breasts use the closest shaft direction in their surface.
    const auto normal = normalize(surface.up);
    if (!normal) return std::nullopt;
    const auto along = model == ContactModel::Breast
        ? normalize(project_on_plane(axis, *normal))
        : normalize(cross(*normal, surface.right));
    if (!along) return std::nullopt;
    const auto right = model == ContactModel::Breast
        ? normalize(project_on_plane(surface.right, *along)) : normal;
    return right ? std::optional<TargetBasis>{{surface.origin, *along, *right}} : std::nullopt;
}

[[nodiscard]] std::optional<std::array<double, 3>> contact_frame_angles(
    const TargetBasis& target,
    const Vec3 axis,
    const Vec3 reference_right,
    const Vec3 reference_forward,
    const std::optional<std::array<double, 3>>& previous_angles) {
    auto normal = normalize(target.up);
    if (!normal) return std::nullopt;
    auto preferred_normal = axis;
    if (previous_angles) {
        // Reconstruct the previous normal in this frame's reference basis.
        // Keeping a world-space normal would mistake a rigid scene rotation
        // for relative motion. Only the sign of this equivalent plane normal
        // uses history; the measured angles remain absolute geometric angles.
        const auto tilt = add(scale(reference_forward, -(*previous_angles)[1]),
            scale(reference_right, (*previous_angles)[2]));
        const auto degrees = magnitude(tilt);
        if (degrees > kEpsilon) {
            const auto half = degrees * std::numbers::pi / 360.0;
            const auto vector = scale(tilt, std::sin(half) / degrees);
            preferred_normal = rotate({std::cos(half), vector.x, vector.y, vector.z}, axis);
        }
    }
    // Opposite normals describe the same surface. Choose the nearest branch
    // initially, then preserve it through a perpendicular pose. Re-selecting
    // the nearest shaft hemisphere every sample reverses tilt at 90 degrees.
    auto preference = dot(preferred_normal, *normal);
    if (std::abs(preference) <= kEpsilon) {
        // Deterministic initial tie, including after a rigid world transform.
        preference = dot(reference_forward, *normal);
        if (std::abs(preference) <= kEpsilon) preference = dot(reference_right, *normal);
    }
    if (preference < 0.0) {
        *normal = scale(*normal, -1.0);
    }
    const auto alignment = std::clamp(dot(axis, *normal), -1.0, 1.0);
    // Plane intersection divides by alignment; rotation does not. Even an
    // exactly perpendicular normal has a well-defined 90-degree swing. Only
    // the antipodal swing has no unique shortest rotation axis.
    if (1.0 + alignment <= kEpsilon) return std::nullopt;

    const auto swing_axis = cross(axis, *normal);
    const auto swing = normalized(Quaternion{1.0 + alignment, swing_axis.x, swing_axis.y, swing_axis.z});
    const auto unswung_right = rotate(Quaternion{swing.w, -swing.x, -swing.y, -swing.z}, target.right);
    const auto tangent = normalize(project_on_plane(unswung_right, axis));
    if (!tangent) return std::nullopt;
    // The pelvic left/right landmarks describe a line. Its half-turn symmetry
    // must not become a spurious 180-degree device twist in a facing pose.
    auto twist = std::remainder(signed_angle_degrees(reference_right, *tangent, axis), 180.0);
    // At the equivalent +/-90-degree line endpoint, rigid world transforms
    // can change the sign of numerical roundoff. Choose one canonical tie;
    // an existing binding's unwrapping still retains its direction of travel.
    if (std::abs(std::abs(twist) - 90.0) < 1e-7) twist = 90.0;

    Vec3 tilt{};
    const auto sine = magnitude(swing_axis);
    if (sine > kEpsilon) {
        const auto degrees = std::atan2(sine, alignment) * 180.0 / std::numbers::pi;
        tilt = scale(swing_axis, degrees / sine);
    }
    // Express the minimum swing in one shaft-local frame. Removing it before
    // twist calculation prevents compound tilt from manufacturing axial twist.
    return std::array<double, 3>{twist, -dot(tilt, reference_forward), dot(tilt, reference_right)};
}

[[nodiscard]] std::optional<TargetBasis> target_contact_basis(
    const TargetContactFrame& spec, const Participant* item) {
    const auto* origin = bone(item, spec.origin_bone);
    const auto position = contact_origin(spec, item);
    if (!origin || !position) return std::nullopt;
    if (!spec.orientation_bone.empty()) {
        const auto* oriented = bone(item, spec.orientation_bone);
        const auto valid_axis = [](const std::string& value) {
            return value == "+local_x" || value == "-local_x" || value == "+local_y"
                || value == "-local_y" || value == "+local_z" || value == "-local_z";
        };
        if (!oriented || !valid_axis(spec.orientation_up_axis) || !valid_axis(spec.orientation_right_axis)) return std::nullopt;
        const auto up = normalize(local_axis(oriented->rotation, spec.orientation_up_axis));
        const auto right = up ? normalize(project_on_plane(local_axis(oriented->rotation, spec.orientation_right_axis), *up)) : std::nullopt;
        return right ? std::optional<TargetBasis>{{*position, *up, *right}} : std::nullopt;
    }
    if (spec.contact_semantic == "mouth_origin" && !spec.orientation_origin_bone.empty()) {
        const auto* head = bone(item, spec.orientation_origin_bone);
        const auto* left = bone(item, spec.orientation_left_bone.empty() ? spec.left_bone : spec.orientation_left_bone);
        const auto* right = bone(item, spec.orientation_right_bone.empty() ? spec.right_bone : spec.orientation_right_bone);
        if (!head || !left || !right) return {};
        const auto up = normalize(subtract(scale(add(left->position, right->position), 0.5), head->position));
        const auto tangent = up ? normalize(project_on_plane(subtract(right->position, left->position), *up)) : std::nullopt;
        return tangent ? std::optional<TargetBasis>{{*position, *up, *tangent}} : std::nullopt;
    }
    const auto* forward = bone(item, spec.forward_bone);
    const auto* left = bone(item, spec.left_bone);
    const auto* right = bone(item, spec.right_bone);
    if (!origin || !forward || !left || !right) return std::nullopt;

    const auto lateral = normalize(subtract(right->position, left->position));
    if (!lateral) return std::nullopt;
    if (spec.mode == "plane_normal" || spec.mode == "plane_intersection" || spec.mode == "foot_surface" || spec.mode == "hand_surface") {
        // Direction landmarks describe the surface independently from the
        // physical entrance anchor. For a body plane this is the line from the
        // thigh midpoint to the spine; for a local contact ring it is the line
        // from the lateral midpoint to the forward landmark.
        const auto lateral_midpoint = scale(add(left->position, right->position), 0.5);
        const auto longitudinal = normalize(subtract(forward->position,
            (spec.mode=="foot_surface" || spec.mode=="hand_surface") ? origin->position : lateral_midpoint));
        if (!longitudinal) return std::nullopt;
        const auto up = normalize(cross(*lateral, *longitudinal));
        if (!up) return std::nullopt;
        const auto tangent = normalize(project_on_plane(*lateral, *up));
        // The declared origin is the physical entrance and therefore anchors
        // the plane. The other landmarks determine its orientation only. An
        // averaged landmark position would move the entrance toward the labia,
        // anal ring, or lips by an arbitrary rig-dependent offset.
        return tangent ? std::optional<TargetBasis>{TargetBasis{*position, *up, *tangent}} : std::nullopt;
    }
    if (spec.mode == "axis_tangent") {
        const auto up = normalize(subtract(origin->position, forward->position));
        if (!up) return std::nullopt;
        const auto tangent = normalize(project_on_plane(*lateral, *up));
        return tangent ? std::optional<TargetBasis>{TargetBasis{*position, *up, *tangent}} : std::nullopt;
    }
    return std::nullopt;
}
[[nodiscard]] std::optional<PelvisPlane> plane_from_landmarks(
    const Participant* item,
    const std::string& center_name,
    const std::string& forward_name,
    const std::string& left_name,
    const std::string& right_name) {
    const auto* center = bone(item, center_name);
    const auto* forward = bone(item, forward_name);
    const auto* left = bone(item, left_name);
    const auto* right = bone(item, right_name);
    if (!center || !forward || !left || !right) return std::nullopt;
    const auto lateral = normalize(subtract(right->position, left->position));
    const auto vertical = normalize(subtract(forward->position, center->position));
    if (!lateral || !vertical) return std::nullopt;
    const auto normal = normalize(cross(*lateral, *vertical));
    if (!normal) return std::nullopt;
    const auto tangent = normalize(project_on_plane(*lateral, *normal));
    if (!tangent) return std::nullopt;
    return PelvisPlane{*normal, *tangent};
}
[[nodiscard]] std::optional<PelvisPlane> reference_plane(const std::optional<BodyReferencePlane>& declared,
    const Participant* item, const std::string& hips) {
    if (declared) {
        const auto& plane = *declared;
        if (const auto custom = plane_from_landmarks(item, plane.center_bone, plane.forward_bone, plane.left_bone, plane.right_bone)) {
            return custom;
        }
    }
    return plane_from_landmarks(item, hips, "M_Spine1", "L_Thigh", "R_Thigh");
}
[[nodiscard]] double shape(const double value, const MotionCurve curve) {
    switch (curve) {
    case MotionCurve::Smoothstep: return value * value * (3.0 - 2.0 * value);
    case MotionCurve::Smootherstep: return value * value * value * (value * (value * 6.0 - 15.0) + 10.0);
    default: return value;
    }
}
[[nodiscard]] double tune_value(double value, const AxisTuning& tuning, const double gain_center) {
    value = clamp01(value);
    const auto center = std::clamp(tuning.center, 0.0, 1.0);
    const auto gain = std::clamp(tuning.gain, 0.25, 4.0);
    const auto dead_zone = std::clamp(tuning.dead_zone, 0.0, 0.4);
    const auto positive = value >= center;
    const auto span = positive ? std::max(1.0 - center, kEpsilon) : std::max(center, kEpsilon);
    auto progress = positive ? (value - center) / span : (center - value) / span;
    progress = std::max(0.0, (progress - dead_zone) / std::max(1.0 - dead_zone, kEpsilon));
    const auto shaped = shape(progress, tuning.curve);
    const auto normalized_value = positive ? center + span * shaped : center - span * shaped;
    const auto lower = std::clamp(std::min(tuning.output_min, tuning.output_max), 0.0, 1.0);
    const auto upper = std::clamp(std::max(tuning.output_min, tuning.output_max), 0.0, 1.0);
    // The geometric signal is already normalised by the game adapter.  Gain
    // must therefore enlarge the *observed motion* around its own neutral
    // value, not around a fixed 0.5.  A fixed midpoint clipped short L0
    // strokes that happened to live entirely in one half of the range.
    const auto center_output = lower + std::clamp(gain_center, 0.0, 1.0) * (upper - lower);
    const auto unscaled_output = lower + normalized_value * (upper - lower);
    // Gain changes the device's excursion around its selected center.  Apply
    // it after dead-zone and curve shaping so it controls travel, not input
    // sensitivity or the shape of the response curve.
    auto output = center_output + (unscaled_output - center_output) * gain
        + std::clamp(tuning.offset, -0.30, 0.30);
    output = std::clamp(output, lower, upper);
    if (tuning.inverted) output = lower + upper - output;
    return tuning.enabled ? clamp01(output) : 0.5;
}

[[nodiscard]] double shortest_angle_delta(const double current, const double baseline) {
    // R0 is a relative actuator, not an accumulated turn counter.  A moving
    // reference axis can cross the signed-angle seam during ordinary motion;
    // retain the equivalent turn closest to the baseline so that seam
    // crossings cannot make a toy spin through multiple revolutions.
    return std::remainder(current - baseline, 360.0);
}

struct ContactProjection {
    Vec3 point;
    double distance;
};

[[nodiscard]] ContactProjection segment_projection(Vec3 origin, Vec3 u, Vec3 target, Vec3 v) {
    const auto r = subtract(origin, target);
    const auto a = dot(u, u), e = dot(v, v), c = dot(u, r), f = dot(v, r);
    if (!std::isfinite(a) || !std::isfinite(e) || !std::isfinite(c) || !std::isfinite(f)
        || a <= kEpsilon * kEpsilon) return {{}, std::numeric_limits<double>::infinity()};
    double s = 0, t = 0;
    if (e <= kEpsilon * kEpsilon) s = std::clamp(-c / a, 0.0, 1.0);
    else {
        const auto b = dot(u, v), denominator = a * e - b * b;
        if (denominator > a * e * 1e-12) s = std::clamp((b * f - c * e) / denominator, 0.0, 1.0);
        t = (b * s + f) / e;
        if (t < 0) { t = 0; s = std::clamp(-c / a, 0.0, 1.0); }
        else if (t > 1) { t = 1; s = std::clamp((b - c) / a, 0.0, 1.0); }
    }
    return {add(target, scale(v, t)), magnitude(subtract(add(r, scale(u, s)), scale(v, t)))};
}

[[nodiscard]] Vec3 triangle_point(Vec3 p, const std::array<Vec3, 3>& triangle) {
    const auto a=triangle[0], b=triangle[1], c=triangle[2];
    const auto ab=subtract(b,a), ac=subtract(c,a), ap=subtract(p,a);
    const auto d1=dot(ab,ap), d2=dot(ac,ap);
    if(d1<=0 && d2<=0) return a;
    const auto bp=subtract(p,b);const auto d3=dot(ab,bp), d4=dot(ac,bp);
    if(d3>=0 && d4<=d3) return b;
    const auto vc=d1*d4-d3*d2;
    if(vc<=0 && d1>=0 && d3<=0) return add(a,scale(ab,d1/(d1-d3)));
    const auto cp=subtract(p,c);const auto d5=dot(ab,cp), d6=dot(ac,cp);
    if(d6>=0 && d5<=d6) return c;
    const auto vb=d5*d2-d1*d6;
    if(vb<=0 && d2>=0 && d6<=0) return add(a,scale(ac,d2/(d2-d6)));
    const auto va=d3*d6-d5*d4;
    if(va<=0 && d4-d3>=0 && d5-d6>=0) return add(b,scale(subtract(c,b),(d4-d3)/((d4-d3)+(d5-d6))));
    const auto inverse=1/(va+vb+vc);
    return add(a,add(scale(ab,vb*inverse),scale(ac,vc*inverse)));
}

[[nodiscard]] ContactProjection surface_projection(const ContactTargetGeometry& target,
    Vec3 origin, Vec3 axis, double span) {
    const auto u=scale(axis,span);
    if(!std::isfinite(dot(u,u)) || dot(u,u)<=kEpsilon*kEpsilon)
        return {{},std::numeric_limits<double>::infinity()};
    if(!target.surface_triangle)
        return segment_projection(origin,u,target.origin,target.interior?subtract(*target.interior,target.origin):Vec3{});
    const auto& triangle=*target.surface_triangle;
    const auto centre=scale(add(add(triangle[0],triangle[1]),triangle[2]),1.0/3);
    ContactProjection best{{},std::numeric_limits<double>::infinity()};
    const auto consider=[&](ContactProjection candidate) {
        if(candidate.distance<best.distance-1e-10 || (std::abs(candidate.distance-best.distance)<=1e-10
            && magnitude(subtract(candidate.point,centre))<magnitude(subtract(best.point,centre)))) best=candidate;
    };
    for(std::size_t i=0;i<3;++i)
        consider(segment_projection(origin,u,triangle[i],subtract(triangle[(i+1)%3],triangle[i])));
    const auto endpoint=[&](Vec3 p) {const auto q=triangle_point(p,triangle);consider({q,magnitude(subtract(p,q))});};
    endpoint(origin);endpoint(add(origin,u));
    // Parallel overlapping surfaces have many equally close points. Include
    // the finite shaft point nearest the foot centre for a stable geometric tie.
    const auto shaft_centre=add(origin,scale(u,std::clamp(dot(subtract(centre,origin),u)/dot(u,u),0.0,1.0)));
    endpoint(shaft_centre);
    const auto normal=cross(subtract(triangle[1],triangle[0]),subtract(triangle[2],triangle[0]));
    const auto denominator=dot(normal,u);
    if(std::abs(denominator)>kEpsilon*kEpsilon) {
        const auto t=dot(normal,subtract(triangle[0],origin))/denominator;
        if(t>=0 && t<=1) {
            const auto p=add(origin,scale(u,t)), q=triangle_point(p,triangle);
            if(magnitude(subtract(p,q))<1e-9) consider({q,0});
        }
    }
    return best;
}

[[nodiscard]] ContactProjection contact_projection(const ContactTargetGeometry& target,
    Vec3 origin, Vec3 axis, double span) {
    auto best=surface_projection(target,origin,axis,span);
    for(const auto& segment:target.surface_segments) {
        const auto candidate=segment_projection(origin,scale(axis,span),segment[0],subtract(segment[1],segment[0]));
        if(candidate.distance<best.distance) best=candidate;
    }
    return best;
}

[[nodiscard]] std::optional<ContactTargetGeometry> build_target_geometry(const Participant& participant,
    const TargetContactFrame& spec, const BonePose& source, ContactModel model, const std::optional<TargetBasis>& basis) {
    auto origin = model == ContactModel::Generic
        ? std::optional<Vec3>{source.position} : contact_origin(spec, &participant);
    if (!origin) return {};
    if (model != ContactModel::Generic && model != ContactModel::Entrance && !spec.secondary_origin_bone.empty()) {
        const auto* secondary = bone(&participant, spec.secondary_origin_bone);
        if (!secondary) return {};
        *origin = scale(add(*origin, secondary->position), 0.5);
    }
    std::optional<Vec3> interior;
    if (!spec.contact_interior_bone.empty()) {
        if (model != ContactModel::Entrance) return {};
        const auto* inner = bone(&participant, spec.contact_interior_bone);
        if (!inner || !std::isfinite(inner->position.x) || !std::isfinite(inner->position.y)
            || !std::isfinite(inner->position.z)) return {};
        interior = inner->position;
    }
    std::optional<std::array<Vec3,3>> triangle;
    if(spec.mode=="foot_surface" || spec.mode=="hand_surface") {
        if((spec.mode=="foot_surface" ? model!=ContactModel::Foot : model!=ContactModel::Hand)
            || !spec.secondary_origin_bone.empty() || !spec.origin_mode.empty()) return {};
        const auto* left=bone(&participant,spec.left_bone);const auto* right=bone(&participant,spec.right_bone);
        const auto* wrist=bone(&participant,spec.origin_bone);
        if(!left || !right || !wrist || !basis) return {};
        const auto corner=spec.mode=="hand_surface"
            ? add(wrist->position,rotate(wrist->rotation,spec.origin_offset_meters)) : *origin;
        const auto area=magnitude(cross(subtract(left->position,corner),subtract(right->position,corner)));
        if(!std::isfinite(area) || area<=kEpsilon) return {};
        triangle=std::array<Vec3,3>{corner,left->position,right->position};
    }
    std::vector<std::array<Vec3,2>> segments;
    if(!spec.contact_segments.empty() && spec.mode!="hand_surface") return {};
    segments.reserve(spec.contact_segments.size());
    for(const auto& pair:spec.contact_segments) {
        const auto* start=bone(&participant,pair[0]);const auto* end=bone(&participant,pair[1]);
        const auto finite=[](Vec3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);};
        if(pair[0].empty() || pair[0]==pair[1] || !start || !end || !finite(start->position) || !finite(end->position)) return {};
        segments.push_back({start->position,end->position});
    }
    return ContactTargetGeometry{*origin, basis ? std::optional<Vec3>{basis->up} : std::nullopt,
        model != ContactModel::Generic, interior, triangle, std::move(segments)};
}

struct ContactPosition {
    Vec3 delta, translation_delta;
    double axial{}, radial_distance{}, distance{}, radius{};
    bool contact_valid{}, requested{}, used{}, blended{};
    Vec3 local_tangent{}, local_right{}, local_forward{};
    double contact_arc{};
    std::size_t active_segment{};
    bool polyline{};
};

[[nodiscard]] std::optional<ContactPosition> measure_position(const ContactReferenceGeometry& reference,
    const ContactTargetGeometry& target, const TargetContactFrame* spec, ContactModel model,
    const std::optional<TargetBasis>& basis, double radius_scale,
    std::optional<double> previous_arc = std::nullopt, std::optional<Vec3> previous_tangent = std::nullopt) {
    const auto origin = reference.origin;
    const auto axis = reference.axis;
    const auto length = reference.length;
    const auto& axes = reference.basis;
    const auto radius = (reference.contact_radius_meters && std::isfinite(*reference.contact_radius_meters)
        && *reference.contact_radius_meters > kEpsilon)
        ? *reference.contact_radius_meters : length * radius_scale;
    const bool channel = target.surface_triangle || target.interior;
    const bool semantic = model != ContactModel::Generic;

    if (reference.curve && reference.curve->is_polyline()) {
        const auto& curve = *reference.curve;
        ContactProjection best_surface{{}, std::numeric_limits<double>::infinity()};
        if (channel) {
            for (const auto& seg : curve.segments()) {
                const auto candidate = contact_projection(target, seg.start, seg.tangent, seg.length);
                if (candidate.distance < best_surface.distance) best_surface = candidate;
            }
        }
        // A foot follows the nearest contact point; a palm follows its moving centroid;
        // an entrance keeps its physical opening as the signal anchor.
        const auto anchor = target.surface_triangle && model == ContactModel::Foot ? best_surface.point : target.origin;
        const auto proj = curve.project_point(anchor, radius, previous_arc, previous_tangent);
        if (!std::isfinite(proj.unclipped_axial) || !std::isfinite(proj.distance)) return {};
        const double distance = channel ? best_surface.distance : proj.distance;
        if (!std::isfinite(distance)) return {};
        const Vec3 local_delta = subtract(anchor, proj.frame.point);
        const Vec3 translation = project_on_plane(local_delta, proj.frame.tangent);
        const double radial_distance = magnitude(translation);
        const bool valid = channel ? distance <= radius : proj.distance <= radius;
        return ContactPosition{
            local_delta, translation, proj.unclipped_axial, radial_distance, distance, radius, valid,
            false, false, false,
            proj.frame.tangent, proj.frame.right, proj.frame.forward,
            proj.contact_arc, proj.segment, true
        };
    }

    const auto projection = channel ? contact_projection(target, origin, axis, length) : ContactProjection{};
    // A foot follows the nearest point; a palm follows its moving centroid.
    const auto anchor = target.surface_triangle && model == ContactModel::Foot ? projection.point : target.origin;
    const auto delta = subtract(anchor, origin);
    auto axial = dot(delta, axis);
    if (!std::isfinite(axial)) return {};
    const auto radial = subtract(delta, scale(axis, std::clamp(axial, 0.0, length)));
    const auto distance = channel ? projection.distance : magnitude(radial);
    if (!std::isfinite(distance)) return {};
    // Only transverse displacement drives surge/sway for semantic contacts.
    auto translation = semantic ? project_on_plane(delta, axis)
        : axes.plane_normal ? project_on_plane(delta, *axes.plane_normal) : radial;
    auto radial_distance = semantic ? magnitude(translation) : distance;
    const bool requested = spec && (spec->mode == "plane_intersection" || spec->translation_mode == "plane_intersection");
    bool used = false, blended = false;
    if (requested && basis && (!semantic || model == ContactModel::Entrance)) {
        const auto alignment = dot(axis, basis->up);
        if (std::abs(alignment) > kEpsilon) {
            const auto intersection = dot(subtract(basis->origin, origin), basis->up) / alignment;
            if (std::isfinite(intersection)) {
                const auto blend = smoothstep01((std::abs(alignment) - kPlaneIntersectionBlendStartAlignment)
                    / (kPlaneIntersectionFullAlignment - kPlaneIntersectionBlendStartAlignment));
                const auto limit = length * kPlaneIntersectionMaximumCorrectionFraction;
                axial += std::clamp(intersection - axial, -limit, limit) * blend;
                if (!semantic) {
                    translation = subtract(basis->origin, add(origin, scale(axis, axial)));
                    radial_distance = magnitude(translation);
                }
                used = blend > kEpsilon;
                blended = used && blend < 1.0 - kEpsilon;
            }
        }
    }
    const bool valid = channel ? distance <= radius
        : radial_distance <= radius && axial >= -radius && axial <= length + radius;
    return ContactPosition{
        delta, translation, axial, radial_distance, distance, radius, valid, requested, used, blended,
        axis, axes.right, axes.forward, std::clamp(axial, 0.0, length), 0, false
    };
}

[[nodiscard]] std::string surface_binding(const TargetContactFrame& spec) {
    std::string segment_binding;
    for(const auto& pair:spec.contact_segments)
        segment_binding+="|"+std::to_string(pair[0].size())+":"+pair[0]+pair[1];
    return spec.mode + ":" + spec.source_bone + ":"
            + spec.origin_bone + ":" + spec.forward_bone + ":"
            + spec.left_bone + ":" + spec.right_bone + ":"
            + spec.translation_mode + ":" + spec.contact_semantic
            + ":" + spec.orientation_origin_bone + ":" + spec.orientation_bone
            + ":" + spec.orientation_up_axis + ":" + spec.orientation_right_axis
            + ":" + spec.secondary_origin_bone + ":" + spec.origin_mode
            + ":" + spec.orientation_left_bone + ":" + spec.orientation_right_bone
            + ":" + std::to_string(spec.origin_offset_meters.x)
            + ":" + std::to_string(spec.origin_offset_meters.y)
            + ":" + std::to_string(spec.origin_offset_meters.z) + segment_binding;
}

[[nodiscard]] std::array<double, 3> measure_rotation(const TargetContactFrame& spec, ContactModel model,
    std::optional<TargetBasis> basis, Vec3 axis, const ContactReferenceBasis& axes, std::chrono::microseconds now,
    const SafetyConfig& safety, const ContactConfig& contact, ContactAngleHistory& history, bool& valid) {
    const auto age = std::max(std::chrono::microseconds::zero(), now - history.time);
    if (age >= safety.hold_for + safety.return_for) history.degrees.reset();
    if (basis && model != ContactModel::Entrance && spec.orientation_bone.empty())
        basis = surface_rotation_basis(*basis, axis, model);
    auto angles = basis ? contact_frame_angles(*basis, axis, axes.right, axes.forward, history.degrees) : std::nullopt;
    valid = angles.has_value();
    if (angles) {
        // Unwrap the physical line before normalizing by actuator range.
        if (history.degrees) (*angles)[0] = (*history.degrees)[0]
            + std::remainder((*angles)[0] - (*history.degrees)[0], 180.0);
        const bool flipped = contact.rotation_flip_guard_enabled && history.degrees
            && age < safety.hold_for
            && (std::abs((*angles)[0] - (*history.degrees)[0]) > contact.rotation_flip_guard_threshold_degrees
                || std::abs((*angles)[1] - (*history.degrees)[1]) > contact.rotation_flip_guard_threshold_degrees
                || std::abs((*angles)[2] - (*history.degrees)[2]) > contact.rotation_flip_guard_threshold_degrees);
        if (!flipped) {
            history.degrees = angles;
            history.time = now;
            return *angles;
        }
        valid = false;
    }
    if (!history.degrees) return {};
    auto held = *history.degrees;
    if (age > safety.hold_for) {
        const auto retained = safety.return_for.count() <= 0 ? 0.0
            : 1.0 - clamp01(static_cast<double>((age - safety.hold_for).count()) / (safety.return_for.count() * 1000.0));
        for (auto& angle : held) angle *= retained;
    }
    return held;
}

[[nodiscard]] std::string describe_target_mode(ContactModel model, const TargetContactFrame* spec,
    bool bilateral, const ContactPosition& position, bool has_basis) {
    const bool entrance = model == ContactModel::Entrance && spec != nullptr;
    if (entrance && spec->contact_semantic == "vaginal_origin") return "vaginal_contact_frame";
    if (entrance) return spec->contact_semantic == "anal_origin" ? "anal_contact_frame" : "mouth_contact_frame";
    if (model == ContactModel::Hand) return "hand_contact_frame";
    if (model == ContactModel::Foot) return "foot_contact_frame";
    if (model == ContactModel::Breast) return "breast_contact_frame";
    if (bilateral) return "bilateral_reference_axis";
    if (position.blended) return "target_plane_blended";
    if (position.used) return "target_plane_intersection";
    if (position.requested) return "target_plane_fallback";
    return has_basis ? "target_contact_frame" : "single_bone";
}

} // namespace

double clamp01(const double value) noexcept { return std::clamp(value, 0.0, 1.0); }

std::optional<ContactTargetGeometry> MotionEngine::target_geometry(
    const Participant& participant, const TargetContactFrame& spec) {
    const auto* source = bone(&participant, spec.source_bone);
    if (!source) return {};
    return build_target_geometry(participant, spec, *source, contact_model(spec), target_contact_basis(spec, &participant));
}

std::optional<ContactProbe> MotionEngine::probe_contact(const ContactReferenceGeometry& reference,
    const Participant& owner, const TargetContactFrame& surface, const ContactConfig& config,
    const std::string& target_right_axis, std::chrono::microseconds now, ContactAngleHistory* history,
    std::optional<double> previous_arc, std::optional<Vec3> previous_tangent) {
    const auto* source = bone(&owner, surface.source_bone);
    if (!source) return {};
    const auto model = contact_model(surface);
    const auto basis = target_contact_basis(surface, &owner);
    if (model == ContactModel::Generic) {
        // Generic single-bone rotation needs a transverse right vector even
        // on its first (zero-baseline) sample. Do not lock an unusable pair.
        const auto right = basis ? basis->right : local_axis(source->rotation,
            target_right_axis.empty() ? config.target_right_axis : target_right_axis);
        if (!normalize(project_on_plane(right, reference.axis))) return {};
    }
    const auto geometry = build_target_geometry(owner, surface, *source, model, basis);
    if (!geometry) return {};
    const auto position = measure_position(reference, *geometry, &surface, model, basis, config.radius_scale,
        previous_arc, previous_tangent);
    if (!position) return {};
    ContactProbe result;
    result.delta = position->delta;
    result.axial = position->axial;
    result.distance = result.ranking_distance = position->distance;
    result.contact_valid = position->contact_valid;
    result.semantic_contact = geometry->semantic_contact;
    ContactObservation obs;
    obs.reference_origin = reference.origin;
    obs.local_tangent = position->local_tangent;
    obs.local_right = position->local_right;
    obs.local_forward = position->local_forward;
    obs.reference_length = reference.length;
    obs.axial_meters = position->axial;
    obs.contact_arc_meters = position->contact_arc;
    obs.distance_meters = position->distance;
    obs.radial_meters = position->radial_distance;
    obs.contact_radius_meters = position->radius;
    obs.translation_delta = position->translation_delta;
    obs.contact_valid = position->contact_valid;
    obs.semantic_contact = geometry->semantic_contact;
    obs.plane_requested = position->requested;
    obs.plane_used = position->used;
    obs.plane_blended = position->blended;
    obs.target_mode = describe_target_mode(model, &surface, false, *position, basis.has_value());
    obs.geometry_mode = position->polyline ? "polyline" : "line";
    obs.active_segment = position->active_segment;
    if (basis) {
        obs.target_origin = basis->origin;
        obs.target_up = basis->up;
        obs.target_right = basis->right;
    }
    result.observation = std::move(obs);
    if (basis) result.alignment = std::abs(dot(basis->up, position->local_tangent));
    if (!position->polyline && !geometry->interior && basis && (surface.contact_semantic == "vaginal_origin"
        || surface.contact_semantic == "anal_origin" || surface.contact_semantic == "mouth_origin")) {
        // Rank by the same bounded correction used for signal generation.
        result.ranking_distance = std::hypot(magnitude(subtract(result.delta, scale(reference.axis, result.axial))),
            std::max({0.0, -result.axial, result.axial - reference.length}));
    }
    if (history && result.semantic_contact) {
        auto binding = surface_binding(surface);
        if (binding != history->binding) { history->binding = std::move(binding); history->degrees.reset(); }
        bool valid;
        const ContactReferenceBasis local_basis{position->local_right, position->local_forward, std::nullopt};
        result.degrees = measure_rotation(surface, model, basis, position->local_tangent, local_basis, now, {}, config, *history, valid);
    }
    return result;
}

double MotionEngine::contact_distance(const ContactTargetGeometry& target,
    Vec3 reference_origin, Vec3 reference_axis, double reference_length) {
    return contact_projection(target,reference_origin,reference_axis,reference_length).distance;
}

std::optional<ContactReferenceBasis> MotionEngine::reference_basis(
    const MotionFrame& frame, const Participant& reference, Vec3 axis, const ContactConfig& config,
    const ReferenceContactFrame* spec) {
    const auto* support = bone(&reference, spec ? spec->support_bone : config.support_bone);
    if (!support) return {};
    const auto plane = reference_plane(spec && spec->plane ? spec->plane : frame.reference_plane,
        &reference, spec ? spec->support_bone : "M_Hips");
    const auto projected = [axis](Vec3 direction) -> std::optional<Vec3> {
        const auto transverse = project_on_plane(direction, axis);
        // All inputs are unit vectors. Avoid amplifying landmark noise when
        // the tangent is nearly parallel to the axis (sin(theta) < 0.01).
        if (dot(transverse, transverse) < 1e-4) return {};
        return normalize(transverse);
    };
    auto right = plane ? projected(plane->tangent) : std::optional<Vec3>{};
    if (!right) right = projected(local_axis(support->rotation, config.support_right_axis));
    if (!right) right = projected(local_axis(support->rotation, config.support_up_axis));
    if (!right) return {};
    const auto forward = normalize(cross(*right, axis));
    if (!forward) return {};
    return ContactReferenceBasis{*right, *forward, plane ? std::optional<Vec3>{plane->normal} : std::nullopt};
}

MotionEngine::MotionEngine(ContactConfig contact, SafetyConfig safety) : contact_(std::move(contact)), safety_(safety) {
    for (std::size_t axis = 1; axis < travel_configs_.size(); ++axis) {
        travel_configs_[axis].preferred_minimum = 0.2;
        travel_configs_[axis].preferred_maximum = 0.8;
    }
    for (std::size_t axis = 3; axis < travel_configs_.size(); ++axis) {
        travel_configs_[axis].maximum_gain = 2.0;
    }
}
void MotionEngine::set_contact_config(ContactConfig contact) {
    contact_ = std::move(contact);
    for (auto& runtime : travel_runtime_) runtime.cache.clear();
    reset_binding_state();
}
void MotionEngine::reset_binding_state() {
    last_valid_.reset();
    reset_live_binding_state();
}
void MotionEngine::reset_live_binding_state() {
    l0_preference_gate_.reset();
    l0_dynamic_travel_.reset();
    activity_window_.reset();
    stroke_phase_tracker_.reset();
    auxiliary_axis_hold_.reset();
    learning_clock_key_.clear(); previous_learning_time_.reset();
    orientation_ = {};
    rotation_center_ = {};
    twist_baseline_.reset();
    roll_baseline_.reset();
    pitch_baseline_.reset();
    gain_binding_key_.clear();
    gain_envelope_valid_.fill(false);
    for (std::size_t axis = 0; axis < travel_runtime_.size(); ++axis) reset_axis_travel_live_state(axis, {});
}
void MotionEngine::set_axis_tuning(std::array<AxisTuning, 6> tuning) { tuning_ = std::move(tuning); }
void MotionEngine::set_axis_return_position(const std::size_t axis, const double position) {
    if (axis >= safety_.return_positions.size()) return;
    safety_.return_positions[axis] = clamp01(position);
}
void MotionEngine::set_axis_travel_preference(const std::size_t axis, PreferredTravelConfig config) {
    if (axis >= travel_configs_.size()) return;
    config.preferred_minimum = std::clamp(config.preferred_minimum, 0.0, 0.9);
    config.preferred_maximum = std::clamp(config.preferred_maximum, 0.1, 1.0);
    if (config.preferred_maximum - config.preferred_minimum < 0.1) {
        config.preferred_maximum = std::min(1.0, config.preferred_minimum + 0.1);
        config.preferred_minimum = std::max(0.0, config.preferred_maximum - 0.1);
    }
    const auto maximum_allowed_gain = axis < 3 ? 4.0 : 2.0;
    config.maximum_gain = std::clamp(config.maximum_gain, 1.0, maximum_allowed_gain);
    travel_configs_[axis] = config;
    if (axis == 0) l0_dynamic_travel_.reset();
    if (!config.enabled) {
        travel_runtime_[axis].status = {};
        travel_runtime_[axis].optimized_center.reset();
    }
}
void MotionEngine::set_l0_dynamic_travel(L0DynamicTravelConfig config) {
    config.strength = std::clamp(config.strength, 0.0, 0.45);
    if (config.enabled != l0_dynamic_travel_config_.enabled
        || std::abs(config.strength - l0_dynamic_travel_config_.strength) > kEpsilon) {
        l0_dynamic_travel_.reset();
    }
    l0_dynamic_travel_config_ = config;
}
void MotionEngine::reset_axis_travel_learning(const std::size_t axis) {
    if (axis >= travel_runtime_.size()) return;
    if (axis == 0) { activity_window_.reset(); l0_dynamic_travel_.reset(); }
    auto& runtime = travel_runtime_[axis];
    if (!runtime.profile_key.empty()) runtime.cache.erase(runtime.profile_key);
    const auto active_key = runtime.profile_key;
    reset_axis_travel_live_state(axis, active_key);
}
const ContactConfig& MotionEngine::contact_config() const noexcept { return contact_; }
const std::string& MotionEngine::motion_binding_key() const noexcept { return orientation_.binding; }
const std::array<AxisTuning, 6>& MotionEngine::axis_tuning() const noexcept { return tuning_; }
const std::array<PreferredTravelConfig, 6>& MotionEngine::axis_travel_preferences() const noexcept { return travel_configs_; }
const L0DynamicTravelConfig& MotionEngine::l0_dynamic_travel_config() const noexcept { return l0_dynamic_travel_config_; }

void MotionEngine::reset_axis_travel_live_state(const std::size_t axis, const std::string& profile_key) {
    auto& runtime = travel_runtime_[axis];
    runtime.profile_key = profile_key;
    runtime.profile.reset();
    runtime.previous_profile.reset();
    runtime.transition_at.reset();
    runtime.has_sample = false;
    runtime.anchor = 0.0;
    runtime.extremum = 0.0;
    runtime.direction = 0;
    runtime.last_turning_point.reset();
    runtime.half_strokes.clear();
    runtime.optimized_center.reset();
    runtime.status = travel_configs_[axis].enabled
        ? PreferredTravelStatus{PreferredTravelState::Learning, 0.0, 1.0, 0}
        : PreferredTravelStatus{};
    if (const auto cached = runtime.cache.find(profile_key); cached != runtime.cache.end()) {
        runtime.profile = cached->second;
    }
}

void MotionEngine::record_axis_turning_point(const std::size_t axis, const double value, const std::chrono::microseconds now) {
    auto& runtime = travel_runtime_[axis];
    if (runtime.last_turning_point) {
        const auto low = std::min(*runtime.last_turning_point, value);
        const auto high = std::max(*runtime.last_turning_point, value);
        if (high - low >= kTravelMinimumHalfStroke) {
            runtime.half_strokes.emplace_back(low, high);
            if (runtime.half_strokes.size() > kTravelCandidateLimit) {
                runtime.half_strokes.erase(runtime.half_strokes.begin());
            }
        }
    }
    runtime.last_turning_point = value;

    std::vector<double> travels;
    travels.reserve(runtime.half_strokes.size());
    for (const auto& [low, high] : runtime.half_strokes) travels.push_back(high - low);
    const auto candidate_travel = median(travels);
    runtime.status.observed_travel = candidate_travel;
    runtime.status.stable_half_strokes = static_cast<unsigned int>(runtime.half_strokes.size());
    if (runtime.half_strokes.size() < kTravelRequiredStableHalfStrokes) return;
    const auto tolerance = std::max(kTravelAbsoluteTolerance, candidate_travel * 0.2);
    std::vector<double> stable_travels;
    std::vector<double> stable_centers;
    for (const auto& [low, high] : runtime.half_strokes) {
        const auto travel = high - low;
        if (std::abs(travel - candidate_travel) > tolerance) continue;
        stable_travels.push_back(travel);
        stable_centers.push_back((low + high) * 0.5);
    }
    runtime.status.stable_half_strokes = static_cast<unsigned int>(stable_travels.size());
    if (stable_travels.size() < kTravelRequiredStableHalfStrokes) return;

    const auto candidate_center = median(stable_centers);
    std::vector<double> coherent_centers, coherent_travels;
    for (std::size_t i = 0; i < stable_centers.size(); ++i) {
        if (std::abs(stable_centers[i] - candidate_center) <= tolerance) {
            coherent_centers.push_back(stable_centers[i]);
            coherent_travels.push_back(stable_travels[i]);
        }
    }
    if (coherent_centers.size() < kTravelRequiredStableHalfStrokes) return;
    if (runtime.transition_at && now - *runtime.transition_at < kTravelTransitionDuration) return;
    const PreferredTravelProfile candidate{median(coherent_centers), median(coherent_travels)};
    runtime.half_strokes.clear();
    if (runtime.profile && std::abs(candidate.center - runtime.profile->center) <= tolerance
        && std::abs(candidate.travel - runtime.profile->travel) <= tolerance) return;
    runtime.previous_profile = runtime.profile;
    runtime.profile = candidate;
    runtime.cache[runtime.profile_key] = *runtime.profile;
    runtime.transition_at = now;
    // Manual Gain must begin observing the newly expanded primary motion,
    // rather than retaining the smaller pre-learning envelope.
    gain_envelope_valid_[axis] = false;
}

double MotionEngine::optimize_axis(const std::size_t axis, const double value, const std::string& profile_key, const std::chrono::microseconds now, const double expansion_weight) {
    auto& runtime = travel_runtime_[axis];
    const auto& config = travel_configs_[axis];
    runtime.optimized_center.reset();
    if (!config.enabled) {
        runtime.status = {};
        return value;
    }
    if (profile_key != runtime.profile_key) reset_axis_travel_live_state(axis, profile_key);

    if (expansion_weight < 0.95) {
        runtime.has_sample = false; runtime.direction = 0;
        runtime.last_turning_point.reset(); runtime.half_strokes.clear();
        if (!runtime.profile) {
            runtime.status = {PreferredTravelState::Learning, 0.0, 1.0, 0};
            return value;
        }
    }

    if (expansion_weight >= 0.95) {
        if (!runtime.has_sample) {
            runtime.has_sample = true;
            runtime.anchor = value;
            runtime.extremum = value;
        } else if (runtime.direction == 0) {
            if (value >= runtime.anchor + kTravelReversalHysteresis) {
                runtime.direction = 1;
                runtime.extremum = value;
            } else if (value <= runtime.anchor - kTravelReversalHysteresis) {
                runtime.direction = -1;
                runtime.extremum = value;
            }
        } else if (runtime.direction > 0) {
            if (value > runtime.extremum) {
                runtime.extremum = value;
            } else if (value <= runtime.extremum - kTravelReversalHysteresis) {
                record_axis_turning_point(axis, runtime.extremum, now);
                runtime.direction = -1;
                runtime.extremum = value;
            }
        } else {
            if (value < runtime.extremum) {
                runtime.extremum = value;
            } else if (value >= runtime.extremum + kTravelReversalHysteresis) {
                record_axis_turning_point(axis, runtime.extremum, now);
                runtime.direction = 1;
                runtime.extremum = value;
            }
        }
    }

    if (!runtime.profile) {
        runtime.status.state = PreferredTravelState::Learning;
        runtime.status.applied_gain = 1.0;
        return value;
    }

    const auto source_travel = std::max(runtime.profile->travel, kEpsilon);
    const auto preferred_travel = config.preferred_maximum - config.preferred_minimum;
    const auto desired_gain = preferred_travel / source_travel;
    const auto gain = std::clamp(desired_gain, 1.0, config.maximum_gain);
    const auto enlarging = gain > 1.0 + kEpsilon;
    const auto expanded_travel = source_travel * gain;
    const auto target_center = enlarging
        ? config.preferred_minimum + expanded_travel * 0.5
        : runtime.profile->center;
    const auto optimized_center = runtime.profile->center + (target_center - runtime.profile->center) * expansion_weight;
    runtime.optimized_center = optimized_center;
    const auto optimized = value + (clamp01(target_center + (value - runtime.profile->center) * gain) - value) * expansion_weight;
    runtime.status.observed_travel = source_travel;
    runtime.status.applied_gain = 1.0 + (gain - 1.0) * expansion_weight;
    runtime.status.stable_half_strokes = static_cast<unsigned int>(kTravelRequiredStableHalfStrokes);
    runtime.status.state = expansion_weight < 0.95 || desired_gain > config.maximum_gain + kEpsilon
        ? PreferredTravelState::Limited : PreferredTravelState::Locked;
    if (!runtime.transition_at) return optimized;
    const auto elapsed = std::max(std::chrono::microseconds::zero(), now - *runtime.transition_at);
    const auto blend = smoothstep01(static_cast<double>(elapsed.count()) /
                                    static_cast<double>(kTravelTransitionDuration.count()));
    auto previous_value = value;
    auto previous_center = runtime.profile->center;
    auto previous_gain = 1.0;
    if (runtime.previous_profile) {
        const auto& previous = *runtime.previous_profile;
        previous_gain = std::clamp(preferred_travel / std::max(previous.travel, kEpsilon), 1.0, config.maximum_gain);
        const auto center = previous_gain > 1.0 + kEpsilon
            ? config.preferred_minimum + previous.travel * previous_gain * 0.5 : previous.center;
        previous_value += (clamp01(center + (value - previous.center) * previous_gain) - value) * expansion_weight;
        previous_center = previous.center + (center - previous.center) * expansion_weight;
        previous_gain = 1.0 + (previous_gain - 1.0) * expansion_weight;
    }
    runtime.optimized_center = previous_center + (optimized_center - previous_center) * blend;
    runtime.status.applied_gain = previous_gain + (runtime.status.applied_gain - previous_gain) * blend;
    if (elapsed >= kTravelTransitionDuration) {
        runtime.transition_at.reset(); runtime.previous_profile.reset();
    }
    return previous_value + (optimized - previous_value) * blend;
}

std::array<PreferredTravelStatus, 6> MotionEngine::enhance_axes(Axes& raw, const MotionFrame& frame,
    const std::string& profile_key, std::chrono::microseconds learning_time,
    double l0_weight, bool window, std::optional<double> physical_l0) {
    const auto clock = frame.session_id + "|" + (frame.capture_monotonic_us ? frame.capture_clock_kind : "receiver");
    if (clock != learning_clock_key_ || (previous_learning_time_ && learning_time < *previous_learning_time_)) {
        for (std::size_t i = 0; i < raw.values.size(); ++i) reset_axis_travel_live_state(i, profile_key);
        auxiliary_axis_hold_.reset();l0_dynamic_travel_.reset();learning_clock_key_ = clock;
    }
    previous_learning_time_ = learning_time;
    for (std::size_t i = 0; i < raw.values.size(); ++i) {
        if (i == 0 && window) {
            travel_runtime_[0].status = activity_window_.status(travel_configs_[0], l0_weight);
            const auto center = activity_window_.output_center(learning_time, l0_weight);
            if (travel_runtime_[0].status.state == PreferredTravelState::Learning)
                travel_runtime_[0].optimized_center.reset();
            else travel_runtime_[0].optimized_center = center;
        } else raw[i] = frame.active_axes[i]
            ? clamp01(optimize_axis(i, raw[i], profile_key, learning_time, i == 0 ? l0_weight : 1.0)) : .5;
    }
    auto dynamic = l0_dynamic_travel_config_;
    dynamic.enabled = dynamic.enabled && travel_configs_[0].enabled && frame.active_axes[0]
        && travel_runtime_[0].status.state != PreferredTravelState::Disabled
        && travel_runtime_[0].status.state != PreferredTravelState::Learning;
    raw[0] = l0_dynamic_travel_.update(raw[0], dynamic, l0_weight, clock + "|" + profile_key, physical_l0);
    std::array<PreferredTravelStatus, 6> statuses;
    for (std::size_t i = 0; i < statuses.size(); ++i) statuses[i] = travel_runtime_[i].status;
    return statuses;
}

std::optional<EngineSnapshot> MotionEngine::calculate(const MotionFrame& frame) {
    if (frame.action_active && frame.driven_axes) {
        const auto binding=frame.resolved_reference_participant_key + "|driven|" + frame.target_participant_key + "|" + frame.contact_route_key;
        if(orientation_.binding!=binding) reset_live_binding_state();
        Axes raw;
        raw.values = *frame.driven_axes;
        for (std::size_t axis=0; axis<6; ++axis) {
            if (!std::isfinite(raw[axis])) return std::nullopt;
            raw[axis] = frame.active_axes[axis] ? clamp01(raw[axis]) : 0.5;
        }
        orientation_.binding = binding;
        const auto learning_time = frame.capture_monotonic_us
            ? std::chrono::microseconds{*frame.capture_monotonic_us} : frame.monotonic_time;
        const auto length = frame.driven_reference_length_meters.value_or(.14);
        if (!std::isfinite(length) || length <= 1e-5) return std::nullopt;
        const auto source = raw;
        const auto key = frame.session_id + "|" + frame.capture_clock_kind + "|" + binding;
        const double weight = l0_preference_gate_.update({source[0] * length,
            source[1] * contact_.lateral_range_meters * 2, source[2] * contact_.lateral_range_meters * 2,
            source[3] * contact_.twist_range_degrees * 2, source[4] * contact_.tilt_range_degrees * 2,
            source[5] * contact_.tilt_range_degrees * 2}, length, frame.active_axes, true, key, learning_time);
        const bool window = travel_configs_[0].enabled && frame.active_axes[0];
        if (window) raw[0] = activity_window_.update(source[0] * length, length, key, learning_time,
            travel_configs_[0], weight, false, .5 * length, true);
        else activity_window_.reset();
        const auto statuses = enhance_axes(raw, frame, binding, learning_time, weight, window, source[0] * length);
        const auto phase = stroke_phase_tracker_.update(source[0], frame);
        return EngineSnapshot{frame.sequence, frame.monotonic_time, MotionState::Active, raw,
            tune(raw, frame.active_axes, orientation_.binding), statuses, {true,false,"driven",length,0,0,0,0,0,"driven",true},
            frame.action_id,frame.action_category,frame.action_phase,phase};
    }
    if (frame.target_selection_required && frame.target_participant_key.empty()) return std::nullopt;
    const auto reference_key = contact_.reference_participant.empty()
        ? frame.resolved_reference_participant_key : contact_.reference_participant;
    const auto* reference = participant(frame, reference_key, contact_.origin_bone);
    if (!reference_key.empty() && (reference == nullptr || reference->stable_key != reference_key)) return std::nullopt;
    const auto* target_owner = participant(frame, frame.target_participant_key, contact_.target_bone);
    if (!frame.target_participant_key.empty() &&
        (target_owner == nullptr || target_owner->stable_key != frame.target_participant_key)) return std::nullopt;
    if (!frame.action_active || !reference || !target_owner) return std::nullopt;

    const auto* secondary_target = contact_.target_secondary_bone.empty()
        ? nullptr : bone(target_owner, contact_.target_secondary_bone);
    const auto bilateral = secondary_target != nullptr;
    const auto* spec = !bilateral && frame.target_frame ? &*frame.target_frame : nullptr;
    const auto model = spec ? contact_model(*spec) : ContactModel::Generic;
    const auto geometry_contact = model != ContactModel::Generic;
    const auto entrance_contact = model == ContactModel::Entrance;
    const auto vaginal_contact = entrance_contact && spec->contact_semantic == "vaginal_origin";
    const auto hand_surface = spec && spec->mode == "hand_surface";

    const auto* target = bone(target_owner, contact_.target_bone);
    Vec3 active_axis{};
    double length{};
    ContactReferenceBasis active_reference_axes{};
    std::optional<TargetBasis> contact_basis;
    double axial{};
    Vec3 translation_delta{};
    double distance_meters{};
    double radial_meters{};
    bool contact_valid{};
    std::string target_mode;
    if (frame.contact_observation && !bilateral) {
        const auto& obs = *frame.contact_observation;
        if (!std::isfinite(obs.reference_length) || obs.reference_length <= kEpsilon
            || !std::isfinite(obs.axial_meters) || !std::isfinite(obs.distance_meters)) return std::nullopt;
        active_axis = obs.local_tangent;
        length = obs.reference_length;
        active_reference_axes = {obs.local_right, obs.local_forward, std::nullopt};
        axial = obs.axial_meters;
        translation_delta = obs.translation_delta;
        distance_meters = obs.distance_meters;
        radial_meters = obs.radial_meters;
        contact_valid = obs.contact_valid;
        target_mode = obs.target_mode;
        if (obs.target_origin && obs.target_up && obs.target_right) {
            contact_basis = TargetBasis{*obs.target_origin, *obs.target_up, *obs.target_right};
        }
        if (!geometry_contact && !target) return std::nullopt;
    } else {
        const auto* origin = bone(reference, contact_.origin_bone);
        const auto* direction = bone(reference, contact_.direction_bone);
        const auto* tip = bone(reference, contact_.tip_bone);
        const auto* support = bone(reference, contact_.support_bone);
        if (!origin || !direction || !tip || !support || !target) return std::nullopt;
        const auto axis = normalize(subtract(direction->position, origin->position));
        length = magnitude(subtract(tip->position, origin->position));
        if (!axis || !std::isfinite(length) || length <= kEpsilon) return std::nullopt;
        const auto reference_axes = reference_basis(frame, *reference, *axis, contact_);
        if (!reference_axes) return std::nullopt;
        active_axis = *axis;
        active_reference_axes = *reference_axes;
        contact_basis = spec ? target_contact_basis(*spec, target_owner) : std::nullopt;
        ContactTargetGeometry single;
        single.origin = target->position;
        const auto geometry = geometry_contact
            ? build_target_geometry(*target_owner, *spec, *target, model, contact_basis) : std::nullopt;
        if (geometry_contact && !geometry) return std::nullopt;
        const ContactReferenceGeometry reference_geometry{origin->position, active_axis, length, active_reference_axes,
            frame.reference_radius_meters, frame.reference_axial_span_meters, frame.reference_lateral_span_meters};
        const auto position = measure_position(reference_geometry,
            geometry ? *geometry : single, spec, model, contact_basis, contact_.radius_scale);
        if (!position) return std::nullopt;
        axial = position->axial;
        translation_delta = position->translation_delta;
        distance_meters = position->distance;
        radial_meters = position->radial_distance;
        contact_valid = position->contact_valid;
        target_mode = describe_target_mode(model, spec, bilateral, *position, contact_basis.has_value());
    }
    if (contact_.safety_distance_enabled
        && distance_meters > std::clamp(contact_.safety_distance_meters, 0.02, 0.50)) return std::nullopt;
    const auto& reference_right = active_reference_axes.right;
    const auto& reference_forward = active_reference_axes.forward;
    if (contact_.require_contact && !contact_valid) return std::nullopt;

    const bool invert_l0 = contact_.invert_l0 != frame.direct_l0_inverted;
    const auto action_binding=frame.all_contacts?frame.contact_route_key:frame.action_id+"|"+frame.action_phase;
    const auto binding_key = reference->stable_key + "|" + target_owner->stable_key + "|" + action_binding + "|"
        + contact_.target_bone + "|" + contact_.target_secondary_bone + "|" + contact_.target_up_axis + "|" + contact_.target_right_axis
        + "|" + frame.target_up_axis + "|" + frame.target_right_axis
        + "|" + (frame.target_frame ? surface_binding(*frame.target_frame) : "single_bone");
    const auto travel_profile_key = frame.game_id + "|" + action_binding + (invert_l0 ? "|l0:inverted|" : "|")
        + reference->skeleton_id + "|"
        + target_owner->skeleton_id + "|" + contact_.origin_bone + "|" + contact_.direction_bone + "|"
        + contact_.tip_bone + "|" + contact_.target_bone + "|" + contact_.target_secondary_bone + "|"
        + (frame.target_frame ? frame.target_frame->mode + ":" + frame.target_frame->source_bone + ":"
            + frame.target_frame->origin_bone + ":" + frame.target_frame->translation_mode
            + ":" + frame.target_frame->contact_semantic + ":" + frame.target_frame->secondary_origin_bone
            + ":" + frame.target_frame->origin_mode
            + ":" + std::to_string(frame.target_frame->origin_offset_meters.x)
            + ":" + std::to_string(frame.target_frame->origin_offset_meters.y)
            + ":" + std::to_string(frame.target_frame->origin_offset_meters.z)
            + ":" + (frame.target_frame->l0_min_meters ? std::to_string(*frame.target_frame->l0_min_meters) : "")
            + ":" + (frame.target_frame->l0_max_meters ? std::to_string(*frame.target_frame->l0_max_meters) : "") : "single_bone");
    const auto binding_changed = binding_key != orientation_.binding;
    if (binding_changed) { stroke_phase_tracker_.reset(); auxiliary_axis_hold_.reset(); }
    if (last_valid_ && frame.monotonic_time - last_valid_time_ >= safety_.hold_for + safety_.return_for) {
        auxiliary_axis_hold_.reset();
    }
    double twist{};
    double roll{};
    double pitch{};
    bool rotation_valid = true;
    if (geometry_contact) {
        if (binding_changed) orientation_.degrees.reset();
        const auto angles = measure_rotation(*spec, model, contact_basis, active_axis, active_reference_axes,
            frame.monotonic_time, safety_, contact_, orientation_, rotation_valid);
        twist = angles[0]; roll = angles[1]; pitch = angles[2];
    } else {
        const auto target_right = bilateral
            ? project_on_plane(subtract(target->position, secondary_target->position), active_axis)
            : project_on_plane(contact_basis ? contact_basis->right : local_axis(target->rotation,
                frame.target_right_axis.empty() ? contact_.target_right_axis : frame.target_right_axis), active_axis);
        const auto target_up = bilateral ? active_axis
            : contact_basis ? contact_basis->up
            : local_axis(target->rotation, frame.target_up_axis.empty() ? contact_.target_up_axis : frame.target_up_axis);
        if (magnitude(target_right) <= kEpsilon) return std::nullopt;
        const auto wrapped_twist = signed_angle_degrees(reference_right, target_right, active_axis);
        const auto wrapped_roll = -signed_angle_degrees(active_axis, project_on_plane(target_up, reference_forward), reference_forward);
        const auto wrapped_pitch = signed_angle_degrees(active_axis, project_on_plane(target_up, reference_right), reference_right);
        if (binding_changed || !twist_baseline_ || !roll_baseline_ || !pitch_baseline_) {
            twist_baseline_ = wrapped_twist;
            roll_baseline_ = wrapped_roll;
            pitch_baseline_ = wrapped_pitch;
        }
        twist = shortest_angle_delta(wrapped_twist, *twist_baseline_);
        roll = shortest_angle_delta(wrapped_roll, *roll_baseline_);
        pitch = shortest_angle_delta(wrapped_pitch, *pitch_baseline_);
    }
    orientation_.binding = binding_key;

    const auto learning_time = frame.capture_monotonic_us
        ? std::chrono::microseconds{*frame.capture_monotonic_us} : frame.monotonic_time;
    // Changing direction invalidates L0 observations, not the rotation branch.
    if (invert_l0 != l0_inverted_) {
        l0_inverted_ = invert_l0;
        gain_envelope_valid_[0] = false;
        activity_window_.reset(); l0_preference_gate_.reset(); stroke_phase_tracker_.reset();
    }
    // Reflect the coordinate and its center together. Unlike length - axial,
    // this cannot introduce a false stroke when the measured length varies.
    const bool override_axial_span = contact_.axial_span_override_enabled
        && std::isfinite(contact_.axial_span_override_meters)
        && contact_.axial_span_override_meters > kEpsilon;
    const double axial_span = override_axial_span
        ? contact_.axial_span_override_meters
        : (frame.reference_axial_span_meters && std::isfinite(*frame.reference_axial_span_meters)
            && *frame.reference_axial_span_meters > kEpsilon)
            ? *frame.reference_axial_span_meters : length;
    const double physical_l0 = invert_l0 ? -axial : axial;
    const auto l0_expansion_weight = l0_preference_gate_.update(
        {physical_l0, dot(translation_delta, reference_forward), dot(translation_delta, reference_right), twist, roll, pitch},
        axial_span, frame.active_axes, rotation_valid,
        frame.session_id + "|" + frame.capture_clock_kind + "|" + binding_key, learning_time);
    // A palm is a moving surface, not an insertion-depth socket. Measure its
    // centroid displacement before clipping; contact still uses its finite
    // triangle. An endpoint projection would stick to the reference tip.
    // For all-contact streams without explicit L0 bounds, ActivityWindow also
    // provides shift-first boundary adaptation at 1:1 physical scale when
    // Preferred Travel is off, recovering strokes that exceed the shaft tip.
    const auto relative_surface = hand_surface && frame.all_contacts;
    const auto reference_l0_domain = bilateral || frame.l0_reference_length || entrance_contact;
    const auto activity_window = (relative_surface || frame.l0_activity_window
        || (frame.all_contacts && (travel_configs_[0].enabled || reference_l0_domain))) && frame.active_axes[0]
        && !(frame.direct_l0_min_meters && frame.direct_l0_max_meters)
        && !(geometry_contact && frame.target_frame->l0_min_meters && frame.target_frame->l0_max_meters);
    if (!activity_window) activity_window_.reset();
    Axes raw;
    if (activity_window) {
        // When an adapter declares an explicit axial mapping span (e.g. 18 cm
        // physical device stroke on an 80 cm tentacle), anchor the 1:1 window
        // to the first contact arc position so motion responds immediately from
        // frame 1 without saturating or waiting for adaptive learning.
        const bool explicit_axial_span = override_axial_span || (frame.reference_axial_span_meters
            && std::isfinite(*frame.reference_axial_span_meters) && *frame.reference_axial_span_meters > kEpsilon);
        const auto initial_center = !relative_surface && !frame.l0_activity_window && !explicit_axial_span && frame.all_contacts
            ? std::optional<double>{(invert_l0 ? -.5 : .5) * axial_span} : std::nullopt;
        raw[0] = activity_window_.update(physical_l0, axial_span,
            frame.session_id + "|" + frame.capture_clock_kind + "|" + binding_key, learning_time,
            travel_configs_[0], l0_expansion_weight, frame.l0_activity_window && frame.all_contacts,
            initial_center, frame.all_contacts);
    } else {
        const auto absolute_l0 = frame.direct_l0_min_meters && frame.direct_l0_max_meters
            ? range01(axial, *frame.direct_l0_min_meters, *frame.direct_l0_max_meters)
            : geometry_contact && frame.target_frame->l0_min_meters && frame.target_frame->l0_max_meters
                ? range01(axial, *frame.target_frame->l0_min_meters, *frame.target_frame->l0_max_meters)
            : reference_l0_domain
                ? range01(axial, 0.0, axial_span)
                : range01(axial, contact_.l0_min_meters, contact_.l0_max_meters);
        raw[0] = invert_l0 ? 1.0 - absolute_l0 : absolute_l0;
    }
    const auto lateral_range = (frame.reference_lateral_span_meters && std::isfinite(*frame.reference_lateral_span_meters)
        && *frame.reference_lateral_span_meters > kEpsilon)
        ? *frame.reference_lateral_span_meters
        : (geometry_contact ? length * 0.5 : contact_.lateral_range_meters);
    double out_twist = twist;
    double out_roll = roll;
    double out_pitch = pitch;
    if (frame.all_contacts && geometry_contact) {
        const auto age = std::max(std::chrono::microseconds::zero(),
            frame.monotonic_time - rotation_center_.last_valid_time);
        const bool reset_center = binding_changed || rotation_center_.binding != binding_key
            || !rotation_center_.baseline_deg || age >= safety_.hold_for + safety_.return_for;
        if (reset_center) {
            rotation_center_.binding = binding_key;
            rotation_center_.last_relative_deg = {0.0, 0.0, 0.0};
            if (rotation_valid) {
                rotation_center_.baseline_deg = std::array<double, 3>{twist, roll, pitch};
                rotation_center_.last_valid_time = frame.monotonic_time;
            } else {
                rotation_center_.baseline_deg.reset();
            }
            out_twist = 0.0; out_roll = 0.0; out_pitch = 0.0;
        } else if (rotation_valid) {
            const double dt = std::clamp(
                std::chrono::duration<double>(frame.monotonic_time - rotation_center_.last_valid_time).count(),
                0.0, 0.25);
            const std::array<double, 3> measured{twist, roll, pitch};
            std::array<double, 3> rel{};
            const double alpha = dt > 0.0 ? (1.0 - std::exp(-dt / 2.0)) : 0.0;
            for (std::size_t i = 0; i < 3; ++i) {
                rel[i] = measured[i] - (*rotation_center_.baseline_deg)[i];
                (*rotation_center_.baseline_deg)[i] += rel[i] * alpha;
            }
            rotation_center_.last_relative_deg = rel;
            rotation_center_.last_valid_time = frame.monotonic_time;
            out_twist = rel[0]; out_roll = rel[1]; out_pitch = rel[2];
        } else {
            auto held = rotation_center_.last_relative_deg;
            if (age > safety_.hold_for) {
                const double retained = safety_.return_for.count() <= 0 ? 0.0
                    : 1.0 - clamp01(static_cast<double>((age - safety_.hold_for).count())
                        / (safety_.return_for.count() * 1000.0));
                for (auto& angle : held) angle *= retained;
            }
            out_twist = held[0]; out_roll = held[1]; out_pitch = held[2];
        }
    }
    raw[1] = symmetric01(dot(translation_delta, reference_forward), lateral_range);
    raw[2] = symmetric01(dot(translation_delta, reference_right), lateral_range);
    raw[3] = symmetric01(out_twist, contact_.twist_range_degrees);
    raw[4] = symmetric01(out_roll, contact_.tilt_range_degrees);
    raw[5] = symmetric01(out_pitch, contact_.tilt_range_degrees);
    // Finite source coordinates can still overflow intermediate geometry.
    // Invalid results follow the same hold/return path as missing positions.
    for (const auto value : raw.values) if (!std::isfinite(value)) return std::nullopt;
    const auto stroke_phase = stroke_phase_tracker_.update(physical_l0 / length, frame);
    const auto travel_statuses = enhance_axes(raw, frame, travel_profile_key, learning_time,
        l0_expansion_weight, activity_window, frame.all_contacts ? std::optional<double>{physical_l0} : std::nullopt);
    const auto intent = geometry_contact ? auxiliary_axis_hold_.apply(raw, frame.active_axes, rotation_valid,
        learning_time, frame.nominal_interval_us.value_or(20000)) : raw;
    return EngineSnapshot{frame.sequence, frame.monotonic_time, MotionState::Active, raw, tune(intent, frame.active_axes, binding_key), travel_statuses,
        {true, contact_valid, !rotation_valid ? (vaginal_contact ? "vaginal_orientation_unavailable" : "contact_orientation_unavailable")
                : contact_valid ? "ok" : "outside_contact_radius", length, axial, radial_meters, twist, roll, pitch,
            target_mode, rotation_valid},
        frame.action_id, frame.action_category, frame.action_phase, stroke_phase};
}

Axes MotionEngine::tune(const Axes& raw, const std::array<bool, 6>& active_axes, const std::string& binding_key) {
    if (gain_binding_key_ != binding_key) {
        gain_binding_key_ = binding_key;
        gain_envelope_valid_.fill(false);
    }
    Axes result;
    for (std::size_t index = 0; index < result.values.size(); ++index) {
        if (active_axes[index]) {
            if (!gain_envelope_valid_[index]) {
                gain_min_[index] = raw[index];
                gain_max_[index] = raw[index];
                gain_envelope_valid_[index] = true;
            } else {
                gain_min_[index] = std::min(gain_min_[index], raw[index]);
                gain_max_[index] = std::max(gain_max_[index], raw[index]);
            }
        }
        const auto gain_center = travel_runtime_[index].optimized_center
            ? *travel_runtime_[index].optimized_center
            : gain_envelope_valid_[index]
            ? (gain_min_[index] + gain_max_[index]) * 0.5
            : tuning_[index].center;
        result[index] = tune_value(raw[index], tuning_[index], gain_center);
    }
    return result;
}

EngineSnapshot MotionEngine::apply_safety(EngineSnapshot next, const std::chrono::microseconds now) {
    if (next.contact.valid) {
        next.motion_binding_key = orientation_.binding;
        last_valid_ = next;
        last_valid_time_ = now;
        return next;
    }
    return process_missing(now);
}

EngineSnapshot MotionEngine::process(const MotionFrame& frame) {
    const auto now = frame.monotonic_time;
    if (!frame.action_active && (frame.state.empty() || frame.state == "inactive" || frame.state == "stopped")) {
        // An explicit stop ends angular continuity and live travel learning.
        // Retain the last output for the existing hold/return safety path;
        // transient waiting/error frames still preserve bounded continuity.
        reset_live_binding_state();
    }
    if (const auto calculated = calculate(frame)) return apply_safety(*calculated, now);
    return process_missing(now);
}

EngineSnapshot MotionEngine::process_missing(const std::chrono::microseconds now) {
    if (!last_valid_) return {0, now, MotionState::Idle, {}, {}, {}, {false, false, "no_active_contact"}, {}, {}, {}, {}};
    const auto elapsed = now - last_valid_time_;
    if (elapsed <= safety_.hold_for) {
        auto snapshot = *last_valid_; snapshot.monotonic_time = now; snapshot.state = MotionState::Holding; snapshot.contact.valid = false; snapshot.contact.rotation_valid = false; snapshot.contact.reason = "hold"; snapshot.stroke_phase = {}; return snapshot;
    }
    const auto return_elapsed = elapsed - safety_.hold_for;
    const auto ratio = safety_.return_for.count() <= 0 ? 1.0 : std::clamp(static_cast<double>(return_elapsed.count()) / (safety_.return_for.count() * 1000.0), 0.0, 1.0);
    auto snapshot = *last_valid_;
    snapshot.monotonic_time = now;
    snapshot.state = ratio >= 1.0 ? MotionState::Idle : MotionState::Returning;
    snapshot.contact.valid = false;
    snapshot.contact.rotation_valid = false;
    snapshot.contact.reason = ratio >= 1.0 ? "idle" : "returning";
    snapshot.stroke_phase = {};
    snapshot.safety_return_progress = ratio;
    for (std::size_t index = 0; index < 6; ++index) {
        snapshot.raw_axes[index] = snapshot.raw_axes[index] + (0.5 - snapshot.raw_axes[index]) * ratio;
        const auto return_position = safety_.return_positions[index];
        snapshot.device_axes[index] += (return_position - snapshot.device_axes[index]) * ratio;
    }
    return snapshot;
}

const char* to_string(const MotionState state) noexcept {
    switch (state) {
    case MotionState::Active: return "active";
    case MotionState::Holding: return "holding";
    case MotionState::Returning: return "returning";
    case MotionState::Fault: return "fault";
    default: return "idle";
    }
}

const char* to_string(const PreferredTravelState state) noexcept {
    switch (state) {
    case PreferredTravelState::Learning: return "learning";
    case PreferredTravelState::Locked: return "locked";
    case PreferredTravelState::Limited: return "limited";
    default: return "disabled";
    }
}

} // namespace motion_bridge
