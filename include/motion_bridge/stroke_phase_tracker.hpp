#pragma once

#include "motion_bridge/types.hpp"
#include <algorithm>
#include <cmath>

namespace motion_bridge {

// Observes actual axial reversals. It never predicts motion or derives other
// axes from L0. Times refer to the sampled extremum, not its delivery batch.
class StrokePhaseTracker {
public:
    void reset() { *this = {}; }
    StrokePhase update(double position, const MotionFrame& frame) {
        if (!frame.capture_monotonic_us || !std::isfinite(position)) { reset(); return {}; }
        const auto now = *frame.capture_monotonic_us;
        const auto clock = frame.session_id + "|" + frame.capture_clock_kind;
        const auto max_gap = std::max<std::int64_t>(100000,
            std::clamp<std::int64_t>(frame.nominal_interval_us.value_or(20000), 1000, 100000) * 4);
        if (!initialized_ || clock != clock_ || now < previous_us_ || now - previous_us_ > max_gap) {
            reset(); initialized_ = true; clock_ = clock;
            anchor_ = extremum_ = movement_anchor_ = position; extremum_us_ = movement_us_ = now;
        } else {
            if (std::abs(position - movement_anchor_) >= 0.0005) {
                movement_us_ = now; movement_anchor_ = position;
            }
            if (direction_ == 0) {
                if (std::abs(position - anchor_) >= 0.005) direction_ = position > anchor_ ? 1 : -1;
                if (direction_ != 0) { extremum_ = position; extremum_us_ = now; }
            } else if ((position - extremum_) * direction_ > 0) {
                extremum_ = position; extremum_us_ = now;
            } else if ((extremum_ - position) * direction_ >= 0.005) {
                auto& same_turn = direction_ > 0 ? last_high_us_ : last_low_us_;
                if (same_turn) status_.cycle_duration_us = extremum_us_ - *same_turn;
                same_turn = extremum_us_;
                status_.last_turn_source_us = extremum_us_;
                direction_ = -direction_; extremum_ = position; extremum_us_ = now;
            }
        }
        previous_us_ = now;
        status_.direction = now - movement_us_ >= 120000 ? StrokeDirection::Paused
            : direction_ > 0 ? StrokeDirection::Increasing
            : direction_ < 0 ? StrokeDirection::Decreasing : StrokeDirection::Unknown;
        if (status_.direction == StrokeDirection::Paused) {
            status_.cycle_duration_us.reset(); last_high_us_.reset(); last_low_us_.reset();
        }
        status_.estimated_time = frame.capture_clock_kind == "nominal_sampling";
        return status_;
    }
private:
    bool initialized_{};
    std::string clock_;
    int direction_{};
    double anchor_{}, extremum_{}, movement_anchor_{};
    std::int64_t previous_us_{}, extremum_us_{}, movement_us_{};
    std::optional<std::int64_t> last_high_us_, last_low_us_;
    StrokePhase status_;
};

} // namespace motion_bridge
