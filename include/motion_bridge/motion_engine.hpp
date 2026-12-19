#pragma once

#include "motion_bridge/types.hpp"
#include "motion_bridge/reference_curve.hpp"
#include "motion_bridge/stroke_phase_tracker.hpp"
#include "motion_bridge/auxiliary_axis_hold.hpp"
#include "motion_bridge/activity_window.hpp"
#include "motion_bridge/l0_preference_gate.hpp"
#include "motion_bridge/l0_dynamic_travel.hpp"

#include <chrono>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace motion_bridge {

struct ContactTargetGeometry {
    Vec3 origin;
    std::optional<Vec3> normal;
    bool semantic_contact{};
    std::optional<Vec3> interior;
    std::optional<std::array<Vec3, 3>> surface_triangle;
    std::vector<std::array<Vec3, 2>> surface_segments;
};

struct ContactReferenceBasis {
    Vec3 right;
    Vec3 forward;
    std::optional<Vec3> plane_normal;
};

struct ContactReferenceGeometry {
    Vec3 origin, axis;
    double length;
    ContactReferenceBasis basis;
    std::optional<double> contact_radius_meters{};
    std::optional<double> axial_span_meters{};
    std::optional<double> lateral_span_meters{};
    std::optional<ReferenceCurve> curve{};
};

struct ContactProbe {
    Vec3 delta;
    double axial{}, distance{}, ranking_distance{}, alignment{1.0};
    bool contact_valid{}, semantic_contact{};
    std::array<double, 3> degrees{};
    ContactObservation observation{};
};

// Only the physical orientation branch survives between candidate probes.
struct ContactAngleHistory {
    std::string binding;
    std::optional<std::array<double, 3>> degrees;
    std::chrono::microseconds time{};
};

class MotionEngine {
public:
    explicit MotionEngine(ContactConfig contact = {}, SafetyConfig safety = {});

    void set_contact_config(ContactConfig contact);
    void set_axis_tuning(std::array<AxisTuning, 6> tuning);
    void set_axis_return_position(std::size_t axis, double position);
    void set_axis_travel_preference(std::size_t axis, PreferredTravelConfig config);
    void set_l0_dynamic_travel(L0DynamicTravelConfig config);
    void reset_axis_travel_learning(std::size_t axis);
    void reset_binding_state();
    [[nodiscard]] const ContactConfig& contact_config() const noexcept;
    [[nodiscard]] const std::string& motion_binding_key() const noexcept;
    [[nodiscard]] const std::array<AxisTuning, 6>& axis_tuning() const noexcept;
    [[nodiscard]] const std::array<PreferredTravelConfig, 6>& axis_travel_preferences() const noexcept;
    [[nodiscard]] const L0DynamicTravelConfig& l0_dynamic_travel_config() const noexcept;

    [[nodiscard]] EngineSnapshot process(const MotionFrame& frame);
    [[nodiscard]] EngineSnapshot process_missing(std::chrono::microseconds now);
    // A candidate needs no frame, tuning or learning state. Only legacy
    // Driven requests continuous rotation measurements via history.
    [[nodiscard]] static std::optional<ContactProbe> probe_contact(const ContactReferenceGeometry& reference,
        const Participant& owner, const TargetContactFrame& surface, const ContactConfig& config,
        const std::string& target_right_axis, std::chrono::microseconds now, ContactAngleHistory* history = nullptr,
        std::optional<double> previous_arc = std::nullopt, std::optional<Vec3> previous_tangent = std::nullopt);
    // Pure geometry shared by selection and signal generation. These calls
    // do not tune, learn, retain a target or update the device safety state.
    [[nodiscard]] static std::optional<ContactTargetGeometry> target_geometry(
        const Participant& participant, const TargetContactFrame& frame);
    [[nodiscard]] static double contact_distance(const ContactTargetGeometry& target,
        Vec3 reference_origin, Vec3 reference_axis, double reference_length);
    [[nodiscard]] static std::optional<ContactReferenceBasis> reference_basis(
        const MotionFrame& frame, const Participant& reference, Vec3 axis, const ContactConfig& config,
        const ReferenceContactFrame* spec = nullptr);

private:
    void reset_live_binding_state();
    [[nodiscard]] std::optional<EngineSnapshot> calculate(const MotionFrame& frame);
    [[nodiscard]] Axes tune(const Axes& raw, const std::array<bool, 6>& active_axes, const std::string& binding_key);
    [[nodiscard]] EngineSnapshot apply_safety(EngineSnapshot next, std::chrono::microseconds now);
    [[nodiscard]] double optimize_axis(std::size_t axis, double value, const std::string& profile_key, std::chrono::microseconds now, double expansion_weight = 1.0);
    void reset_axis_travel_live_state(std::size_t axis, const std::string& profile_key);
    void record_axis_turning_point(std::size_t axis, double value, std::chrono::microseconds now);
    [[nodiscard]] std::array<PreferredTravelStatus, 6> enhance_axes(Axes& raw, const MotionFrame& frame,
        const std::string& profile_key, std::chrono::microseconds learning_time,
        double l0_weight, bool activity_window,
        std::optional<double> physical_l0 = {});

    struct PreferredTravelProfile {
        double center{0.5};
        double travel{};
    };

    struct PreferredTravelRuntime {
        PreferredTravelStatus status;
        std::unordered_map<std::string, PreferredTravelProfile> cache;
        std::string profile_key;
        std::optional<PreferredTravelProfile> profile;
        std::optional<PreferredTravelProfile> previous_profile;
        std::optional<std::chrono::microseconds> transition_at;
        bool has_sample{};
        double anchor{};
        double extremum{};
        int direction{};
        std::optional<double> last_turning_point;
        std::vector<std::pair<double, double>> half_strokes;
        std::optional<double> optimized_center;
    };

    ContactConfig contact_;
    SafetyConfig safety_;
    std::array<AxisTuning, 6> tuning_{};
    std::optional<EngineSnapshot> last_valid_;
    std::chrono::microseconds last_valid_time_{};
    ContactAngleHistory orientation_;
    struct RotationCenterState {
        std::string binding;
        std::optional<std::array<double, 3>> baseline_deg;
        std::array<double, 3> last_relative_deg{};
        std::chrono::microseconds last_valid_time{};
    };
    RotationCenterState rotation_center_;
    std::optional<double> twist_baseline_;
    std::optional<double> roll_baseline_;
    std::optional<double> pitch_baseline_;
    // Gain expands an animation about its observed neutral position, rather
    // than the arbitrary global 0.5.  The envelope is reset only when the
    // reference/target/action binding changes, so it cannot drift while a
    // loop is playing.
    std::string gain_binding_key_;
    std::array<double, 6> gain_min_{};
    std::array<double, 6> gain_max_{};
    std::array<bool, 6> gain_envelope_valid_{};
    std::array<PreferredTravelConfig, 6> travel_configs_{};
    std::array<PreferredTravelRuntime, 6> travel_runtime_{};
    bool l0_inverted_{};
    StrokePhaseTracker stroke_phase_tracker_;
    AuxiliaryAxisHold auxiliary_axis_hold_;
    ActivityWindow activity_window_;
    L0PreferenceGate l0_preference_gate_;
    L0DynamicTravelConfig l0_dynamic_travel_config_{};
    L0DynamicTravel l0_dynamic_travel_;
    std::string learning_clock_key_;
    std::optional<std::chrono::microseconds> previous_learning_time_;
};

[[nodiscard]] const char* to_string(MotionState state) noexcept;
[[nodiscard]] const char* to_string(PreferredTravelState state) noexcept;
[[nodiscard]] double clamp01(double value) noexcept;

} // namespace motion_bridge
