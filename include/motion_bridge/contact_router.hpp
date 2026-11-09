#pragma once
#include "motion_bridge/types.hpp"
#include <unordered_map>

namespace motion_bridge {
inline constexpr std::array<const char*,9> kContactParts{"vaginal_origin","anal_origin","mouth_origin",
    "right_hand","left_hand","right_foot","left_foot","right_breast_contact","left_breast_contact"};
enum class ContactDriveMode { Standard, Driven, Auto };
struct ContactRoutingConfig {
    ContactDriveMode mode{ContactDriveMode::Standard};
    std::array<bool,9> enabled{true,true,true,true,true,true,true,true,true};
    double maximum_distance_meters{0.10};
    double driven_distance_meters{1.5};
    double lost_seconds{1.0};
    double confirm_seconds{0.25};
    double minimum_hold_seconds{1.0};
    bool prefer_entrances{true};
};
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
};
struct ContactRoutingStatus {
    std::string mode{"IDLE"};
    std::string reason{"missing_input"};
    std::string reference;
    std::string target;
    std::string part;
    bool contact{};
    double distance_meters{};
    double no_contact_seconds{};
};
// Selects physical contacts before MotionEngine's shaping and device processing.
class ContactRouter {
public:
    void configure(ContactRoutingConfig config, DrivenConfig driven = {});
    void reset();
    [[nodiscard]] std::optional<MotionFrame> route(const MotionFrame& frame, const ContactConfig& contact);
    [[nodiscard]] const ContactRoutingStatus& status() const { return status_; }
    [[nodiscard]] const ContactRoutingConfig& config() const { return config_; }
    [[nodiscard]] const DrivenConfig& driven_config() const { return driven_config_; }
private:
    struct History { double axial{}; double activity{}; std::chrono::microseconds time{}; };
    ContactRoutingConfig config_;
    DrivenConfig driven_config_;
    ContactRoutingStatus status_;
    std::string session_, participant_scope_, selected_, challenger_, solver_key_;
    std::optional<std::chrono::microseconds> previous_, no_contact_, confirmed_, switched_, challenge_since_;
    std::unordered_map<std::string,History> history_;
    Axes position_, velocity_, anchor_, previous_target_;
    bool solver_initialized_{};
    bool driven_active_{};
};
}
