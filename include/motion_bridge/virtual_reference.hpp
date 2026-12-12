#pragma once
#include "motion_bridge/types.hpp"

namespace motion_bridge {
struct DrivenConfig {
    Axes rest;
    std::array<double,6> displacement{0.4,0.1,0.1,0,0,0};
    std::array<double,6> follow{0.2,0.8,0.8,0.3,0.3,0.3};
    std::array<double,6> spring{30,100,100,30,30,30};
    double damping_position{12};
    double damping_rotation{10};
    double displacement_limit{0.5};
    double boundary_start{0.7};
    double boundary_strength{3};
    double maximum_speed{3.0}; // normalised travel / second
    std::string target_participant;
    double reference_length_meters{0.14};
};

class DrivenPoseSolver {
public:
    void reset();
    [[nodiscard]] Axes update(const Axes& input, double dt, const std::string& key,
        const DrivenConfig& config, bool wrap_rotation = true);
    // Pose is anchor-relative; angular rates are independent normalized units/s.
    [[nodiscard]] Axes update(const Axes& input, double dt, const std::string& key,
        const DrivenConfig& config, const std::array<double,3>& angular_velocity);
private:
    Axes step(const Axes& input, double dt, const std::string& key, const DrivenConfig& config,
        bool wrap_rotation, const std::array<double,3>* angular_velocity);
    bool initialized_{};
    std::string key_;
    Axes position_, velocity_, anchor_, previous_;
};

struct VirtualReferenceSample {
    // Index into the sampled source. Auto can pre-warm the solver without
    // materializing a second frame while physical contact is still active.
    std::size_t participant_index{};
    std::string route_key;
    Axes axes;
    double displacement_meters{};
};

// Holds a reference pose in the selected character's root space. Only the
// application owns this state; the adapter supplies ordinary world bone poses.
class VirtualReference {
public:
    void reset();
    void align_to_physical_target(const std::string& target);
    [[nodiscard]] std::optional<VirtualReferenceSample> sample(const MotionFrame& source,
        double dt, const DrivenConfig& config, const ContactConfig& contact, double maximum_distance);
    [[nodiscard]] const std::string& reason() const { return reason_; }
private:
    std::string selected_, binding_, reason_;
    bool initialized_{};
    Vec3 origin_, up_, right_, forward_, swing_;
    double twist_angle_{};
    Quaternion rotation_, previous_rotation_;
    DrivenPoseSolver solver_;
};
} // namespace motion_bridge
