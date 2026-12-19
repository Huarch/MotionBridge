#pragma once
#include "motion_bridge/motion_engine.hpp"
#include "motion_bridge/virtual_reference.hpp"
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
    // Clear timing and pose history without releasing the current actor pair.
    void reset_tracking();
    [[nodiscard]] std::optional<MotionFrame> route(const MotionFrame& frame, const ContactConfig& contact);
    [[nodiscard]] const ContactRoutingStatus& status() const { return status_; }
    [[nodiscard]] const ContactRoutingConfig& config() const { return config_; }
    [[nodiscard]] const DrivenConfig& driven_config() const { return driven_config_; }
private:
    struct History {
        double axial{}, activity{};
        std::chrono::microseconds time{};
        ContactAngleHistory orientation;
        std::optional<double> arc;
        std::optional<Vec3> tangent;
    };
    ContactRoutingConfig config_;
    DrivenConfig driven_config_;
    ContactRoutingStatus status_;
    std::string session_, participant_scope_, selected_, challenger_;
    std::string lock_session_, lock_action_, requested_reference_, locked_reference_, locked_target_;
    std::optional<std::chrono::microseconds> previous_, no_contact_, confirmed_, switched_, challenge_since_;
    std::unordered_map<std::string,History> history_;
    DrivenPoseSolver solver_;
    VirtualReference virtual_reference_;
    bool driven_active_{};
};
}
