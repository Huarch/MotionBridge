#pragma once

#include "motion_bridge/types.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace motion_bridge {

// Movement-driven variation, before user gain/range and output protection.
// Nothing free-runs with wall time. The bounded monotone stroke mapping and
// slow parameter changes retain the input's direction and turning points.
class DynamicMotion {
public:
    void set_config(DynamicMotionConfig config) {
        config.strength = std::isfinite(config.strength) ? std::clamp(config.strength, 0.0, 1.0) : 0.5;
        config_ = config;
    }
    const DynamicMotionConfig& config() const { return config_; }
    void reset() {
        previous_stroke_.reset(); applied_strength_ = 0;
        steps_.fill(0); step_index_ = 0;
        rotation_accents_.fill(0);
        phase_ = {0.0, 2.1, 4.2, 0.7, 2.4, 4.1, 5.8, 1.4};
    }
    Axes apply(const Axes& input, const std::array<bool,6>& active_axes,
        bool rotation_valid = true, double rotation_retained = 1.0) {
        if (!active_axes[0] || !std::isfinite(input[0])) { reset(); return input; }
        if (!previous_stroke_) { previous_stroke_ = input[0]; return input; }
        const auto step = input[0] - *previous_stroke_;
        const auto distance = std::abs(step);
        previous_stroke_ = input[0];
        steps_[step_index_] = step; step_index_ = (step_index_ + 1) % steps_.size();
        double net = 0, path = 0;
        for (const auto delta : steps_) { net += delta; path += std::abs(delta); }
        const auto coherence = path > 0 ? std::min(1.0, std::abs(net) / path) : 0.0;
        // Alternating measurement noise contributes little travel. No stored
        // motion is released later, and producer clock metadata is optional.
        const auto progress = distance * coherence * coherence;
        if (progress > 0) {
            const auto target_strength = config_.enabled ? config_.strength : 0.0;
            // Crossfade with actual travel, so changing the switch or strength
            // cannot introduce a position jump or move a stationary animation.
            applied_strength_ += (target_strength - applied_strength_) * -std::expm1(-progress * 0.4);
            constexpr std::array<double,8> rates{1.0, 0.618, 1.31, 0.37, 0.53, 0.31, 0.47, 0.71};
            for (std::size_t index = 0; index < phase_.size(); ++index)
                phase_[index] = std::remainder(phase_[index] + progress * (2.0 * std::numbers::pi / 3.0) * rates[index],
                    2.0 * std::numbers::pi);
        }
        if (applied_strength_ == 0) return input;
        const auto wave = [](double phase) { return 0.5 + 0.5 * std::sin(phase); };
        const auto lower = 0.12 * applied_strength_ * wave(phase_[0]);
        const auto upper = 1.0 - 0.12 * applied_strength_ * wave(phase_[1]);
        const auto blend = 0.6 * applied_strength_ * wave(phase_[2]);
        const auto x = std::clamp(input[0], 0.0, 1.0);
        const auto shaped = std::lerp(x, x*x*(3.0-2.0*x), blend);
        auto output = input;
        output[0] = std::lerp(lower, upper, shaped);
        // These are explicitly generated accents, independent of anatomical
        // reconstruction. Their own slow phases avoid a fixed L0-axis fit.
        constexpr std::array<double,5> accents{0.025, 0.025, 0.06, 0.035, 0.05};
        for (std::size_t axis = 1; axis < 6; ++axis) {
            if (!active_axes[axis]) { if (axis >= 3) rotation_accents_[axis-3] = 0; continue; }
            const auto position = std::clamp(input[axis], 0.0, 1.0);
            if (axis >= 3 && !rotation_valid) {
                output[axis] = std::clamp(position + rotation_accents_[axis-3] * std::clamp(rotation_retained, 0.0, 1.0), 0.0, 1.0);
                continue;
            }
            const auto headroom = 4.0 * position * (1.0 - position);
            const auto accent = accents[axis-1] * applied_strength_ * std::sin(phase_[axis+2]) * headroom;
            output[axis] = position + accent;
            if (axis >= 3) rotation_accents_[axis-3] = accent;
        }
        return output;
    }
private:
    DynamicMotionConfig config_;
    std::optional<double> previous_stroke_;
    double applied_strength_{};
    std::array<double,8> phase_{0.0, 2.1, 4.2, 0.7, 2.4, 4.1, 5.8, 1.4};
    std::array<double,3> rotation_accents_{};
    std::array<double,4> steps_{};
    std::size_t step_index_{};
};

} // namespace motion_bridge
