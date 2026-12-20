#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace motion_bridge {

inline constexpr std::array<const char*, 6> kAxisNames{"L0", "L1", "L2", "R0", "R1", "R2"};

struct Vec3 {
    double x{};
    double y{};
    double z{};
};

struct Quaternion {
    double w{1.0};
    double x{};
    double y{};
    double z{};
};

struct BonePose {
    std::string name;
    Vec3 position;
    Quaternion rotation;
};

// Optional adapter-declared contact surface. Nearby landmarks supply an
// orientation for R0/R1/R2 when the geometry is valid. Adapters may opt translations
// into plane_intersection; an empty mode keeps the legacy single-point path.
struct TargetContactFrame {
    std::string mode;
    std::string source_bone;
    std::string origin_bone;
    std::string forward_bone;
    std::string left_bone;
    std::string right_bone;
    std::string translation_mode;
    // Explicit adapter opt-in. Never infer a motion model from a bone name,
    // action category, or an alias shared by different contact types.
    std::string contact_semantic;
    // Mouth orientation can use rigid head landmarks independently of its
    // physical entrance anchor. A calibrated bone basis has highest priority.
    std::string orientation_origin_bone;
    std::string orientation_bone;
    std::string orientation_up_axis;
    std::string orientation_right_axis;
    // Explicit simultaneous surface contact; never inferred from proximity.
    std::string secondary_origin_bone;
    std::optional<double> l0_min_meters;
    std::optional<double> l0_max_meters;
    // Physical contact center and orientation landmarks are independent.
    std::string origin_mode;
    std::string orientation_left_bone;
    std::string orientation_right_bone;
    Vec3 origin_offset_meters;
    // Optional adapter-declared inner landmark. Contact occupies the finite
    // channel from the physical opening to this point; signal origin stays
    // at the opening. Never infer an inner landmark from its bone name.
    std::string contact_interior_bone;
    // Explicit finite finger-bone segments supplement a palm triangle. They
    // affect contact only; the signal follows the stable palm centroid.
    std::vector<std::array<std::string, 2>> contact_segments;
};

struct BodyReferencePlane {
    std::string mode;
    std::string center_bone;
    std::string forward_bone;
    std::string left_bone;
    std::string right_bone;
};

struct ReferenceContactFrame {
    std::string origin_bone{"Penis01"};
    std::string direction_bone{"Penis02"};
    std::string tip_bone{"Penis09"};
    std::string support_bone{"M_Hips"};
    std::optional<BodyReferencePlane> plane;
    std::array<bool, 6> active_axes{true,true,true,true,true,true};
    bool activity_window{};
    std::optional<double> fallback_length_meters;
    // Adapter-evaluated mesh tip from the declared tip bone's current world
    // transform, scale and a mesh-weight-derived local endpoint.
    std::optional<Vec3> tip_position_meters;
    bool reference_length{true};
    std::optional<double> l0_min_meters;
    std::optional<double> l0_max_meters;
    std::optional<bool> l0_inverted;
    std::string target_up_axis;
    std::string target_right_axis;
    // Independent physical geometry/mapping scales so long appendages do not
    // inflate contact radius or dull lateral sensitivity.
    std::optional<double> radius_meters;
    std::optional<double> axial_span_meters;
    std::optional<double> lateral_span_meters;
    // Ordered centerline bones (root -> tip, 2..8 points) for curved appendages.
    // Empty keeps the legacy 2-point straight line.
    std::vector<std::string> chain_bones;
    std::string reference_id;
};

// Adapter-declared real bones for an independent computational reference.
// No actor, synthetic bone or contact claim is added to the game stream.
struct DrivenPoseFrame {
    std::string root_bone;
    std::string target_bone;
    std::string up_axis;
    std::string right_axis;
};

struct Participant {
    std::string stable_key;
    std::string role;
    std::string skeleton_id;
    // Human-readable identity supplied by the game adapter. `stable_key`
    // remains the internal selection key because it is unique and durable.
    std::string participant_tag;
    std::unordered_map<std::string, BonePose> bones;
    std::vector<TargetContactFrame> target_frames;
    std::string catalog_id;
    std::string participant_slot;
    std::vector<ReferenceContactFrame> reference_frames;
    std::optional<DrivenPoseFrame> driven_pose;
};

// Unified single-solve geometry observation shared by ContactRouter and
// MotionEngine so routing and 6-DOF signal generation always use the exact
// same centerline segment, local basis, arc length and contact decision.
struct ContactObservation {
    Vec3 reference_origin{};
    Vec3 local_tangent{};
    Vec3 local_right{};
    Vec3 local_forward{};
    double reference_length{};
    double axial_meters{};
    double contact_arc_meters{};
    double distance_meters{};
    double radial_meters{};
    double contact_radius_meters{};
    Vec3 translation_delta{};
    bool contact_valid{};
    bool semantic_contact{};
    bool plane_requested{};
    bool plane_used{};
    bool plane_blended{};
    std::string target_mode{"single_bone"};
    std::string geometry_mode{"line"};
    std::size_t active_segment{};
    double confidence{1.0};
    std::optional<Vec3> target_origin;
    std::optional<Vec3> target_up;
    std::optional<Vec3> target_right;
};

// A game adapter may provide a verified body plane with native bone names.
// It is independent of any one game or species naming convention.
struct MotionFrame {
    std::string schema{"motion-frame/v1"};
    std::string game_id;
    std::uint64_t sequence{};
    std::chrono::microseconds monotonic_time{};
    bool action_active{};
    std::string action_id;
    std::string action_category;
    std::vector<Participant> participants;
    // Game adapters may declare that L0 is normalized by the live reference
    // axis length instead of the generic human 8-27 cm range.
    bool l0_reference_length{};
    // A calibrated game profile can supply a local signed stroke range. This
    // takes precedence over the generic or full-reference L0 mapping.
    std::optional<double> direct_l0_min_meters;
    std::optional<double> direct_l0_max_meters;
    bool direct_l0_inverted{};
    std::array<bool, 6> active_axes{true, true, true, true, true, true};
    // Optional low-cost body landmarks supplied by the game profile. When
    // absent, Fallen Doll's original humanoid pelvis names remain supported.
    std::optional<BodyReferencePlane> reference_plane;
    // Resolved after participant and functional-bone selection for this action.
    std::optional<TargetContactFrame> target_frame;
    // Resolved adapter selection. Prevents a different participant with the
    // same functional target bone from taking precedence in MotionEngine.
    std::string target_participant_key;
    std::string resolved_reference_participant_key;
    bool target_selection_required{};
    std::string session_id;
    std::string state;
    std::string reason;
    std::string edition;
    std::string runtime_variant;
    std::string exporter_version;
    std::optional<std::int64_t> sample_unix_ms;
    std::optional<std::int64_t> capture_monotonic_us;
    std::string capture_clock_kind;
    std::optional<std::int64_t> nominal_interval_us;
    std::string clock_kind;
    std::string target_up_axis;
    std::string target_right_axis;
    std::string action_phase;
    // Empirical nonhuman travel is distinct from full reference length.
    bool l0_activity_window{};
    bool all_contacts{};
    std::string contact_route_key;
    // Internal solver result; never accepted directly from a wire packet.
    std::optional<std::array<double,6>> driven_axes;
    std::optional<double> driven_reference_length_meters;
    // Independent physical geometry/mapping scales forwarded from ReferenceContactFrame.
    std::optional<double> reference_radius_meters;
    std::optional<double> reference_axial_span_meters;
    std::optional<double> reference_lateral_span_meters;
    // Pre-solved contact observation from ContactRouter (internal, never parsed from wire).
    std::optional<ContactObservation> contact_observation;
};

struct Axes {
    std::array<double, 6> values{0.5, 0.5, 0.5, 0.5, 0.5, 0.5};

    [[nodiscard]] double& operator[](std::size_t index) { return values[index]; }
    [[nodiscard]] double operator[](std::size_t index) const { return values[index]; }
};

struct ContactConfig {
    std::string reference_participant;
    std::string origin_bone{"Penis01"};
    std::string direction_bone{"Penis02"};
    std::string tip_bone{"Penis09"};
    std::string support_bone{"M_Hips"};
    std::string target_bone{"M_Gen"};
    // Optional second contact bone for bilateral Hand/Foot mapping. When set,
    // its line to target_bone supplies twist and prevents false ankle/hand tilt.
    std::string target_secondary_bone;
    std::string support_right_axis{"-local_x"};
    std::string support_up_axis{"+local_y"};
    std::string target_up_axis{"-local_y"};
    std::string target_right_axis{"+local_z"};
    double l0_min_meters{0.08};
    double l0_max_meters{0.27};
    double lateral_range_meters{0.15};
    double twist_range_degrees{60.0};
    double tilt_range_degrees{30.0};
    double radius_scale{0.22};
    double safety_distance_meters{0.10};
    bool invert_l0{};
    bool require_contact{};
    bool safety_distance_enabled{};
    bool rotation_flip_guard_enabled{true};
    double rotation_flip_guard_threshold_degrees{60.0};
    bool axial_span_override_enabled{};
    double axial_span_override_meters{0.18};
};

enum class MotionCurve { Linear, Smoothstep, Smootherstep };

struct AxisTuning {
    double gain{1.0};
    double center{0.5};
    double offset{};
    double dead_zone{};
    MotionCurve curve{MotionCurve::Linear};
    double output_min{};
    double output_max{1.0};
    bool enabled{true};
    bool inverted{};
};

enum class PreferredTravelState { Disabled, Learning, Locked, Limited };

struct PreferredTravelConfig {
    bool enabled{};
    // Desired output interval for the learned stable motion. The preferred
    // span is maximum - minimum; extra motion may still use remaining output
    // headroom outside this interval.
    double preferred_minimum{};
    double preferred_maximum{0.6};
    double maximum_gain{4.0};
};

struct L0DynamicTravelConfig {
    bool enabled{};
    // Fraction of the learned preferred span that may be removed from one
    // endpoint. The engine clamps this to 45%, leaving a useful stroke.
    double strength{0.25};
};

struct PreferredTravelStatus {
    PreferredTravelState state{PreferredTravelState::Disabled};
    double observed_travel{};
    double applied_gain{1.0};
    unsigned int stable_half_strokes{};
};

struct SafetyConfig {
    std::chrono::milliseconds hold_for{250};
    std::chrono::milliseconds return_for{600};
    std::array<double, 6> return_positions{0.5, 0.5, 0.5, 0.5, 0.5, 0.5};
};

enum class MotionState { Idle, Active, Holding, Returning, Fault };

enum class StrokeDirection { Unknown, Increasing, Decreasing, Paused };
struct StrokePhase {
    StrokeDirection direction{StrokeDirection::Unknown};
    std::optional<std::int64_t> last_turn_source_us;
    std::optional<std::int64_t> cycle_duration_us;
    bool estimated_time{};
};

struct ContactStatus {
    bool valid{};
    bool contact_valid{};
    std::string reason{"missing_input"};
    double reference_length{};
    double axial_meters{};
    double radial_meters{};
    double twist_degrees{};
    double roll_degrees{};
    double pitch_degrees{};
    std::string target_mode{"single_bone"};
    bool rotation_valid{};
};

struct EngineSnapshot {
    std::uint64_t sequence{};
    std::chrono::microseconds monotonic_time{};
    MotionState state{MotionState::Idle};
    Axes raw_axes;
    Axes device_axes;
    std::array<PreferredTravelStatus, 6> preferred_travel;
    ContactStatus contact;
    std::string action_id;
    std::string action_category;
    std::string action_phase;
    StrokePhase stroke_phase;
    // Internal safety clock, independent of output shaping. A receiver can
    // rebase return from its last command while preserving this deadline.
    std::optional<double> safety_return_progress{};
    // Identity of the measured pose. Holding/Returning keep this even when
    // the live engine binding is cleared by an explicit experiment exit.
    std::string motion_binding_key{};
};

} // namespace motion_bridge
