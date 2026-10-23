#pragma once

#include "motion_bridge/types.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>

namespace motion_bridge {

// Adds a slow, repeatable depth/range envelope to an already learned L0
// stroke. The source still owns every reversal and all timing; this class only
// changes the endpoints continuously over an eight-cycle pattern.
class L0DynamicTravel {
public:
    void reset() { *this = {}; }

    double update(const double input, const L0DynamicTravelConfig& config,
                  const double expansion_weight, const std::string& key) {
        if (!config.enabled || config.strength <= 0.0 || !std::isfinite(input)) {
            reset();
            return input;
        }
        if (!initialized_ || key != key_) {
            reset();
            initialized_ = true;
            key_ = key;
            anchor_ = extremum_ = input;
            return input;
        }

        const auto advancing = expansion_weight >= 0.95;
        if (advancing) observe(input);
        if (!ready_) return input;

        const auto span = high_ - low_;
        if (span <= 0.02) return input;
        const auto position = std::clamp((input - low_) / span, 0.0, 1.0);
        if (advancing) {
            phase_ = static_cast<double>(cycles_)
                + (direction_ > 0 ? position * 0.5 : 0.5 + (1.0 - position) * 0.5);
        }

        const auto pattern = std::fmod(std::max(phase_, 0.0), 8.0);
        const auto bump = [](const double value) {
            return std::max(0.0, std::sin(std::numbers::pi * value / 4.0));
        };
        const auto deep_inset = pattern < 4.0 ? bump(pattern) : 0.0;
        const auto shallow_inset = pattern >= 4.0 ? bump(pattern - 4.0) : 0.0;
        const auto strength = std::clamp(config.strength, 0.0, 0.45)
            * std::clamp(expansion_weight, 0.0, 1.0);
        const auto target_low = low_ + span * strength * deep_inset;
        const auto target_high = high_ - span * strength * shallow_inset;
        return std::clamp(target_low + position * (target_high - target_low), 0.0, 1.0);
    }

private:
    void observe(const double input) {
        constexpr double hysteresis = 0.008;
        if (direction_ == 0) {
            if (std::abs(input - anchor_) >= hysteresis) {
                direction_ = input > anchor_ ? 1 : -1;
                extremum_ = input;
            }
            return;
        }
        if ((input - extremum_) * direction_ > 0.0) {
            extremum_ = input;
            return;
        }
        if ((extremum_ - input) * direction_ < hysteresis) return;

        if (direction_ > 0) {
            high_ = extremum_;
        } else {
            low_ = extremum_;
            if (high_ - low_ >= 0.02) {
                if (ready_) ++cycles_;
                else { ready_ = true; cycles_ = 0; phase_ = 0.0; }
            }
        }
        direction_ = -direction_;
        anchor_ = extremum_;
        extremum_ = input;
    }

    bool initialized_{}, ready_{};
    std::string key_;
    int direction_{};
    unsigned long long cycles_{};
    double anchor_{}, extremum_{}, low_{}, high_{}, phase_{};
};

} // namespace motion_bridge
