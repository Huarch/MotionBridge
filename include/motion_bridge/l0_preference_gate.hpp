#pragma once

#include "motion_bridge/types.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace motion_bridge {

// Compare physical movement before any device gain/range/quantization. Angular
// changes are converted to displacement at the reference's tip/radius. This
// compares L0 with rotation only: L1/L2 translation must not suppress preferred
// travel. It never synthesizes or removes an axis motion.
class L0PreferenceGate {
public:
    void reset() { *this = {}; }
    double update(const std::array<double, 6>& source, double length,
                  const std::array<bool, 6>& active, bool rotation_valid,
                  const std::string& key, std::chrono::microseconds now) {
        if (!initialized_ || key != key_ || now < previous_time_) {
            reset(); initialized_ = true; key_ = key;
            previous_ = source; previous_time_ = now; rotation_valid_ = rotation_valid;
            return weight_;
        }
        if (now == previous_time_) return weight_;
        if (now - previous_time_ > std::chrono::milliseconds{250}) {
            // A delivery pause supplies no evidence that L0 became dominant.
            // Rebase velocity observations while retaining suppression/gain.
            previous_ = source; previous_time_ = now; rotation_valid_ = rotation_valid;
            axial_power_ = rotation_power_ = 0.0;
            return weight_;
        }
        const auto dt = std::chrono::duration<double>(now - previous_time_).count();
        const auto blend = -std::expm1(-dt / 0.6);
        double axial = 0.0, rotation = 0.0;
        for (std::size_t axis = 0; axis < 6; ++axis) {
            if (axis == 1 || axis == 2) continue;
            if (!active[axis] || (axis >= 3 && (!rotation_valid || !rotation_valid_))) continue;
            auto delta = source[axis] - previous_[axis];
            if (axis >= 3) delta = std::remainder(delta, 180.0) * std::numbers::pi / 180.0
                * length * (axis == 3 ? 0.22 : 0.5);
            const auto power = (delta / dt) * (delta / dt);
            if (axis == 0) axial = power; else rotation += power;
        }
        axial_power_ += (axial - axial_power_) * blend;
        rotation_power_ += (rotation - rotation_power_) * blend;
        if (rotation_power_ > 1e-12 && rotation_power_ > axial_power_ * 4.0) suppressed_ = true;
        else if (axial_power_ > 1e-12 && axial_power_ >= rotation_power_) suppressed_ = false;
        const auto target = suppressed_ ? 0.0 : 1.0;
        weight_ += (target - weight_) * -std::expm1(-dt / 0.25);
        previous_ = source; previous_time_ = now; rotation_valid_ = rotation_valid;
        return weight_;
    }
private:
    bool initialized_{}, rotation_valid_{}, suppressed_{};
    std::string key_;
    std::chrono::microseconds previous_time_{};
    std::array<double, 6> previous_{};
    double axial_power_{}, rotation_power_{}, weight_{1.0};
};

} // namespace motion_bridge
