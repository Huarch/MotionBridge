#pragma once

#include "motion_bridge/types.hpp"
#include <algorithm>
#include <cmath>

namespace motion_bridge {

// Smooth small auxiliary changes without accumulating a displacement for a
// later release. A constant noncentral input stays constant; strong measured
// motion passes directly. Geometry and L0 are not modified.
class AuxiliaryAxisHold {
public:
    void reset() { initialized_.fill(false); previous_time_.reset(); }
    Axes apply(const Axes& measured, const std::array<bool, 6>& active, bool rotation_valid,
        std::chrono::microseconds sampled_at = {}, std::int64_t nominal_interval_us = 20000) {
        auto elapsed_us = std::clamp<std::int64_t>(nominal_interval_us, 1000, 100000);
        if (previous_time_ && sampled_at > *previous_time_)
            elapsed_us = std::clamp<std::int64_t>((sampled_at - *previous_time_).count(), 1, 100000);
        previous_time_ = sampled_at;
        const auto base_alpha = -std::expm1(-static_cast<double>(elapsed_us) / 40000.0);
        auto result = measured;
        for (std::size_t axis = 1; axis < 6; ++axis) {
            if (!active[axis] || (axis >= 3 && !rotation_valid)) {
                initialized_[axis] = false; continue;
            }
            if (!initialized_[axis]) {
                held_[axis] = measured[axis]; initialized_[axis] = true;
            } else {
                const auto error = measured[axis] - held_[axis];
                const auto amount = std::clamp(std::abs(error) / kTolerance, 0.0, 1.0);
                const auto weight = amount * amount * (3.0 - 2.0 * amount);
                const auto alpha = base_alpha + (1.0 - base_alpha) * weight;
                held_[axis] += alpha * error;
            }
            result[axis] = held_[axis];
        }
        return result;
    }
private:
    // Above one quarter of a position point, measured motion passes directly.
    // Below it the response changes continuously; there is no release threshold.
    static constexpr double kTolerance = 0.0025;
    std::array<bool, 6> initialized_{};
    Axes held_;
    std::optional<std::chrono::microseconds> previous_time_;
};

} // namespace motion_bridge
