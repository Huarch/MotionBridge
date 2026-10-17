#pragma once

#include "motion_bridge/types.hpp"
#include "motion_bridge/movement_cycle.hpp"
#include <algorithm>
#include <cmath>
#include <bit>
#include <numbers>
#include <random>

namespace motion_bridge {

// Movement-driven variation, before user gain/range and output protection.
// Nothing free-runs with wall time. Rhythm templates deliberately reshape L0;
// source-cycle observation and continuous offset following keep them bounded.
class DynamicMotion {
public:
    explicit DynamicMotion(std::uint32_t seed = std::random_device{}()) : random_(seed) {}
    void set_config(DynamicMotionConfig config) {
        config.strength = std::isfinite(config.strength) ? std::clamp(config.strength, 0.0, 1.0) : 0.5;
        config.templates &= kDynamicMotionAllTemplates;
        config.mode = std::clamp(config.mode, 0, 2);
        config.rest_cycles = std::clamp(config.rest_cycles, 1, 16);
        config.active_cycles = std::clamp(config.active_cycles, 1, 8);
        if (config.mode != config_.mode || config.rest_cycles != config_.rest_cycles
            || config.active_cycles != config_.active_cycles || config.enabled != config_.enabled) {
            schedule_origin_.reset(); scheduled_block_.reset();
        }
        config_ = config;
    }
    const DynamicMotionConfig& config() const { return config_; }
    void reset() {
        previous_stroke_.reset(); activations_.fill(0); strength_ = 0;
        schedule_origin_.reset(); previous_shaped_stroke_ = 0.5;
        scheduled_block_.reset(); selected_templates_ = 0; previous_choices_.fill(0);
        coupled_stroke_ = 0.5;
        steps_.fill(0); step_index_ = 0;
        rotation_accents_.fill(0);
        cycle_.reset();
        for (auto& offset : rhythm_offsets_) offset.fill(0);
        phase_ = {0.0, 2.1, 4.2, 0.7, 2.4, 4.1, 5.8, 1.4};
    }
    Axes apply(const Axes& input, const std::array<bool,6>& active_axes,
        bool rotation_valid = true, double rotation_retained = 1.0) {
        if (!active_axes[0] || !std::isfinite(input[0])) { reset(); return input; }
        cycle_.update(std::clamp(input[0], 0.0, 1.0));
        if (!previous_stroke_) {
            previous_stroke_ = input[0]; previous_shaped_stroke_ = coupled_stroke_ = std::clamp(input[0], 0.0, 1.0);
            return input;
        }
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
            // Crossfade with actual travel, so changing the switch or strength
            // or individual templates cannot jump or move a paused animation.
            const auto selected = scheduled_templates();
            // Normalize transitions to source range: a narrow animation should
            // not need dozens of cycles to leave an effect. No time-based tail.
            const auto alpha = -std::expm1(-progress / std::max(0.01, cycle_.span() * 0.35));
            strength_ += (config_.strength - strength_) * alpha;
            for (std::size_t index = 0; index < activations_.size(); ++index) {
                const auto target = config_.enabled && (selected & (1U << index)) ? 1.0 : 0.0;
                activations_[index] += (target - activations_[index]) * alpha;
                if (!target && activations_[index] < 1e-6) activations_[index] = 0;
            }
            constexpr std::array<double,8> rates{1.0, 0.618, 1.31, 0.37, 0.53, 0.31, 0.47, 0.71};
            for (std::size_t index = 0; index < phase_.size(); ++index)
                phase_[index] = std::remainder(phase_[index] + progress * (2.0 * std::numbers::pi / 3.0) * rates[index],
                    2.0 * std::numbers::pi);
        }
        if (std::all_of(activations_.begin(), activations_.end(), [](double value) { return value == 0; })) {
            previous_shaped_stroke_ = coupled_stroke_ = std::clamp(input[0], 0.0, 1.0); return input;
        }
        std::array<double,kDynamicMotionTemplateCount> weights_{};
        for (std::size_t index = 0; index < weights_.size(); ++index) weights_[index] = activations_[index] * strength_;
        const auto wave = [](double phase) { return 0.5 + 0.5 * std::sin(phase); };
        const auto lower = 0.12 * weights_[0] * wave(phase_[0]);
        const auto upper = 1.0 - 0.12 * weights_[0] * wave(phase_[1]);
        const auto blend = 0.6 * weights_[0] * wave(phase_[2]);
        const auto x = std::clamp(input[0], 0.0, 1.0);
        // The compound profile is normalized from the reference's
        // 165.267–165.733 s stroke: 30 -> 80 -> 30 -> 50 -> 30.
        constexpr std::array<std::array<double,2>,5> compound{{
            {0,0}, {0.4292,1}, {0.7146,0}, {0.8584,0.4}, {1,0}}};
        constexpr std::array<std::array<double,2>,6> staged{{
            {0,0}, {0.25,0.3}, {0.45,0.3}, {0.75,0.8}, {0.85,0.8}, {1,1}}};
        const auto span = cycle_.span();
        const auto cycle_phase = cycle_.phase();
        const auto fraction = cycle_phase - std::floor(cycle_phase);
        const auto compound_delta = cycle_.ready() ? cycle_.low() + span * profile(fraction, compound) - x : 0.0;
        const auto staged_delta = cycle_.ready() ? cycle_.low() + span * profile(cycle_.normalized(x), staged) - x : 0.0;
        follow(rhythm_offsets_[0][0], compound_delta, progress, span, 3.0);
        follow(rhythm_offsets_[1][0], staged_delta, progress, span, 3.0);
        const auto primary_weight = activations_[6] + activations_[7];
        const auto rhythmic_x = std::clamp(x + (weights_[6] * rhythm_offsets_[0][0]
            + weights_[7] * rhythm_offsets_[1][0]) / std::max(1.0, primary_weight), 0.0, 1.0);
        const auto depth_map = [&](double value) {
            return std::lerp(lower, upper, std::lerp(value, value*value*(3.0-2.0*value), blend));
        };
        auto output = input;
        output[0] = depth_map(rhythmic_x);
        // A spatial reverse-S: surge changes sides across the stroke midpoint.
        // Follow the shaped L0 with a small travel-based lag, so the return
        // takes a slightly different path without switching at reversals.
        // Neither this follower nor its curve advances while L0 is stationary.
        if (distance > 0) {
            // Exact exponential integration of a linearly moving target. Using
            // only the endpoint makes direction/pulses depend on sample spacing.
            // Use source path here: the noise-coherence window must not stretch
            // the follower's turning path when sample spacing changes.
            const auto ratio = distance / 0.035;
            const auto alpha = -std::expm1(-ratio);
            const auto ramp = ratio < 1e-4 ? ratio * (0.5 - ratio / 6.0) : 1.0 - alpha / ratio;
            coupled_stroke_ += (previous_shaped_stroke_ - coupled_stroke_) * alpha
                + (output[0] - previous_shaped_stroke_) * ramp;
        }
        previous_shaped_stroke_ = output[0];
        const auto surge_curve = -std::sin(2.0 * std::numbers::pi * coupled_stroke_);
        // A continuous direction proxy from the follower's lag. It passes
        // through zero at a reversal instead of abruptly flipping sign.
        const auto direction = std::clamp((output[0] - coupled_stroke_) / 0.035, -1.0, 1.0);
        const auto orbit = direction * std::sin(std::numbers::pi * output[0]);
        const auto pulse = std::pow(1.0 - direction * direction, 2);
        std::array<double,6> generated{}, total_weights{};
        generated[1] = 0.10 * weights_[1] * (2.0 * coupled_stroke_ - 1.0)
            + 0.12 * weights_[2] * surge_curve + 0.12 * weights_[3] * orbit
            + 0.10 * weights_[4] * pulse + 0.025 * weights_[5] * std::sin(phase_[3]);
        total_weights[1] = activations_[1] + activations_[2] + activations_[3] + activations_[4] + activations_[5];
        // These are explicitly generated accents, independent of anatomical
        // reconstruction. Slow phases vary the other axes and the surge bias.
        constexpr std::array<double,5> accents{0.025, 0.025, 0.06, 0.035, 0.05};
        for (std::size_t axis = 2; axis < 6; ++axis) {
            generated[axis] = accents[axis-1] * weights_[5] * std::sin(phase_[axis+2]);
            total_weights[axis] = activations_[5];
        }
        std::array<std::array<double,6>,4> targets{};
        if (cycle_.ready()) {
            const auto mapped_low = depth_map(cycle_.low());
            const auto mapped_span = std::max(0.001, depth_map(cycle_.low() + span) - mapped_low);
            // Pitch follows the reshaped L0, including its added short return.
            targets[0][5] = 0.08 * (2.0 * std::clamp((output[0] - mapped_low) / mapped_span, 0.0, 1.0) - 1.0);
            // One coordinated sway/twist/roll cycle per two source cycles.
            const auto paired = std::sin(std::numbers::pi * cycle_phase);
            targets[1][2] = 0.04 * paired; targets[1][3] = 0.07 * paired; targets[1][4] = -0.04 * paired;
            targets[2][3] = 0.08 * std::tanh(4.0 * std::sin(std::numbers::pi * cycle_phase / 4.0));
            // Reference 210.483–210.950 s: hold, then matched surge/pitch pulse.
            constexpr std::array<std::array<double,2>,4> combined{{{0,0}, {0.394,0}, {0.679,-1}, {1,0}}};
            const auto pulse_phase = cycle_phase + 0.5 - std::floor(cycle_phase + 0.5);
            const auto combined_value = profile(pulse_phase, combined);
            targets[3][1] = 0.07 * combined_value; targets[3][5] = 0.06 * combined_value;
        }
        constexpr std::array<std::array<bool,6>,4> affected{{
            {false,false,false,false,false,true}, {false,false,true,true,true,false},
            {false,false,false,true,false,false}, {false,true,false,false,false,true}}};
        for (std::size_t index = 0; index < targets.size(); ++index) {
            for (std::size_t axis = 1; axis < 6; ++axis) {
                auto& offset = rhythm_offsets_[index+2][axis];
                if (!active_axes[axis]) offset = 0;
                else follow(offset, targets[index][axis], progress, span, 1.5);
                if (!affected[index][axis]) continue;
                generated[axis] += weights_[index+8] * offset;
                total_weights[axis] += activations_[index+8];
            }
        }
        for (std::size_t axis = 1; axis < 6; ++axis) {
            if (!active_axes[axis]) { if (axis >= 3) rotation_accents_[axis-3] = 0; continue; }
            const auto position = std::clamp(input[axis], 0.0, 1.0);
            if (axis >= 3 && !rotation_valid) {
                output[axis] = std::clamp(position + rotation_accents_[axis-3] * std::clamp(rotation_retained, 0.0, 1.0), 0.0, 1.0);
                continue;
            }
            const auto headroom = 4.0 * position * (1.0 - position);
            // All templates sharing an axis share its amplitude budget.
            const auto accent = generated[axis] / std::max(1.0, total_weights[axis]) * headroom;
            output[axis] = position + accent;
            if (axis >= 3) rotation_accents_[axis-3] = accent;
        }
        return output;
    }
private:
    std::uint32_t scheduled_templates() {
        if (config_.mode == 0) return config_.templates;
        if (!cycle_.ready()) return 0;
        if (!schedule_origin_) schedule_origin_ = cycle_.completed_cycles();
        const auto elapsed = cycle_.completed_cycles() - *schedule_origin_;
        const auto block_length = static_cast<unsigned>(config_.rest_cycles + config_.active_cycles);
        if (elapsed % block_length < static_cast<unsigned>(config_.rest_cycles)) return 0;
        if (config_.mode == 1) return config_.templates;
        const auto block = elapsed / block_length;
        // Draw only once per burst. Each group has its own eligible pool and
        // excludes its previous choice when alternatives exist. A source pause
        // or a speed change never redraws. Only one L0 shape is chosen per burst.
        if (!scheduled_block_ || *scheduled_block_ != block) {
            constexpr auto main_mask = DynamicDepth | DynamicCompoundStroke | DynamicStagedStroke;
            const std::array<std::uint32_t,2> groups{config_.templates & main_mask, config_.templates & ~main_mask};
            selected_templates_ = 0;
            for (std::size_t group_index = 0; group_index < groups.size(); ++group_index) {
                auto eligible = groups[group_index];
                if (std::popcount(eligible) > 1) eligible &= ~previous_choices_[group_index];
                const auto count = std::popcount(eligible);
                if (!count) continue;
                auto choice = std::uniform_int_distribution<int>(0, count - 1)(random_);
                for (unsigned index = 0; index < kDynamicMotionTemplateCount; ++index) {
                    if (!(eligible & (1U << index))) continue;
                    if (choice-- != 0) continue;
                    previous_choices_[group_index] = 1U << index;
                    selected_templates_ |= 1U << index;
                    break;
                }
            }
            scheduled_block_ = block;
        }
        // Unchecking a running card fades it out immediately. New cards join
        // the eligible pool at the next burst, without interrupting this one.
        return selected_templates_ & config_.templates;
    }
    template<std::size_t N>
    static double profile(double fraction, const std::array<std::array<double,2>,N>& points) {
        for (std::size_t index = 1; index < N; ++index) {
            if (fraction > points[index][0]) continue;
            const auto t = std::clamp((fraction - points[index-1][0]) / (points[index][0] - points[index-1][0]), 0.0, 1.0);
            return std::lerp(points[index-1][1], points[index][1], t*t*(3.0-2.0*t));
        }
        return points.back()[1];
    }
    static void follow(double& current, double target, double progress, double span, double slope_limit) {
        // A learned reversal may change a target profile abruptly. Follow it
        // continuously, with a per-travel bound; never accumulate and release.
        const auto delta = (target - current) * -std::expm1(-progress / std::max(0.003, span * 0.035));
        current += std::clamp(delta, -slope_limit * progress, slope_limit * progress);
    }
    DynamicMotionConfig config_;
    std::optional<double> previous_stroke_;
    std::array<double,kDynamicMotionTemplateCount> activations_{};
    double strength_{}, previous_shaped_stroke_{0.5};
    std::optional<std::uint64_t> schedule_origin_;
    std::optional<std::uint64_t> scheduled_block_;
    std::uint32_t selected_templates_{};
    std::array<std::uint32_t,2> previous_choices_{};
    std::mt19937 random_;
    MovementCycle cycle_;
    std::array<std::array<double,6>,6> rhythm_offsets_{};
    double coupled_stroke_{0.5};
    std::array<double,8> phase_{0.0, 2.1, 4.2, 0.7, 2.4, 4.1, 5.8, 1.4};
    std::array<double,3> rotation_accents_{};
    std::array<double,4> steps_{};
    std::size_t step_index_{};
};

} // namespace motion_bridge
