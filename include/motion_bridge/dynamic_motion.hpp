#pragma once

#include "motion_bridge/types.hpp"
#include "motion_bridge/movement_cycle.hpp"
#include "motion_bridge/reference_motion.hpp"
#include <algorithm>
#include <cmath>
#include <bit>
#include <random>

namespace motion_bridge {

// Complete authored poses, driven by source travel before user range/protection.
// Selected cards form a random pool; only transitions blend complete poses.
class DynamicMotion {
public:
    explicit DynamicMotion(std::uint32_t seed = std::random_device{}()) : random_(seed) {}
    void set_config(DynamicMotionConfig config) {
        config.strength = std::isfinite(config.strength) ? std::clamp(config.strength, 0.0, 1.0) : 0.5;
        config.templates &= kDynamicMotionAllTemplates;
        config.mode = config.mode <= 0 ? 0 : 1; // Legacy mode 2 maps to intermittent random.
        config.rest_cycles = std::clamp(config.rest_cycles, 1, 16);
        config.active_cycles = std::clamp(config.active_cycles, 1, 8);
        if (config.mode != config_.mode || config.rest_cycles != config_.rest_cycles
            || config.active_cycles != config_.active_cycles || config.enabled != config_.enabled) {
            block_end_.reset(); resting_ = config.mode != 0;
        }
        config_ = config;
    }
    const DynamicMotionConfig& config() const { return config_; }
    void reset() {
        previous_stroke_.reset(); activations_.fill(0); strength_ = 0;
        block_end_.reset(); choice_ = 0; resting_ = config_.mode != 0;
        steps_.fill(0); step_index_ = 0;
        cycle_.reset(); reference_ready_ = false; reference_phase_ = 0;
    }
    Axes apply(const Axes& input, const std::array<bool,6>& active_axes,
        bool /*rotation_valid*/ = true, double /*rotation_retained*/ = 1.0) {
        if (!active_axes[0] || !std::isfinite(input[0])) { reset(); return input; }
        cycle_.update(std::clamp(input[0], 0.0, 1.0));
        if (!previous_stroke_) {
            previous_stroke_ = input[0];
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
        update_reference_path(input[0], distance);
        if (progress > 0) {
            // Crossfade with actual travel, so changing the switch or strength
            // or individual templates cannot jump or move a paused animation.
            const auto selected = config_.enabled && config_.strength > 0 && reference_ready_ ? scheduled_template() : 0U;
            // Normalize transitions to source range: a narrow animation should
            // not need dozens of cycles to leave an effect. No time-based tail.
            const auto alpha = -std::expm1(-progress / std::max(0.01, cycle_.span() * 0.35));
            strength_ += (config_.strength - strength_) * alpha;
            for (std::size_t index = 0; index < activations_.size(); ++index) {
                const auto target = (selected & (1U << index)) ? 1.0 : 0.0;
                activations_[index] += (target - activations_[index]) * alpha;
                if (!target && activations_[index] < 1e-6) activations_[index] = 0;
            }
        }
        Axes pose; pose.values.fill(0);
        double weight = 0;
        for (const auto& entry : reference_motion_catalog) {
            const auto activation = activations_[std::countr_zero(entry.bit)];
            if (activation == 0) continue;
            const auto& profile = *entry.profile;
            const auto sampled = sample_reference_motion(profile,
                (reference_phase_ - profile.start_cycle_phase) / profile.source_cycles);
            for (std::size_t axis=0; axis<6; ++axis) pose[axis] += activation*sampled[axis];
            weight += activation;
        }
        if (weight == 0) return input;
        const auto mix = std::clamp(weight,0.0,1.0);
        const auto gate = std::clamp(mix*mix*mix*(mix*(mix*6.0-15.0)+10.0),0.0,1.0);
        auto output = input;
        for (std::size_t axis=0; axis<6; ++axis) {
            if (!active_axes[axis]) continue;
            const auto excursion = (pose[axis]/weight-0.5)*strength_;
            // A 20..80 reference stroke spans the learned source range.
            // Other authored depths/offsets retain that same relative scale.
            const auto target = axis==0
                ? reference_low_+reference_span_*0.5+excursion*reference_span_/0.6 : 0.5+excursion;
            // Authored rotation targets do not depend on bone orientation.
            // Source position loss still uses the engine hold/return pipeline.
            output[axis] = std::lerp(input[axis],std::clamp(target,0.0,1.0),gate);
        }
        return output;
    }
private:
    void update_reference_path(double position, double distance) {
        if (!cycle_.ready()) return;
        if (!reference_ready_) {
            reference_ready_ = true;
            reference_low_ = cycle_.low(); reference_span_ = cycle_.span();
            reference_phase_ = cycle_.phase()-std::floor(cycle_.phase());
            reference_stroke_ = previous_reference_source_ = position;
            return;
        }
        if (distance <= 0) return;
        const auto alpha = -std::expm1(-distance/std::max(0.005,cycle_.span()*0.2));
        reference_low_ += (cycle_.low()-reference_low_)*alpha;
        reference_span_ += (cycle_.span()-reference_span_)*alpha;
        const auto ratio = distance/std::max(0.001,reference_span_*0.02);
        const auto follow_alpha = -std::expm1(-ratio);
        const auto ramp = ratio<1e-4 ? ratio*(0.5-ratio/6.0) : 1.0-follow_alpha/ratio;
        const auto previous = reference_stroke_;
        reference_stroke_ += (previous_reference_source_-reference_stroke_)*follow_alpha
            + (position-previous_reference_source_)*ramp;
        previous_reference_source_ = position;
        const auto advance = std::abs(reference_stroke_-previous)/(2.0*std::max(0.01,reference_span_));
        // Re-lock gradually to real source turns, never snapping a profile
        // forward/back when a hysteresis observer confirms an endpoint.
        const auto error = std::remainder(cycle_.phase()-reference_phase_,1.0);
        reference_phase_ += advance + std::clamp(error*alpha,-advance*0.5,advance*0.5);
        reference_phase_ -= std::floor(reference_phase_/16.0)*16.0;
    }
    void draw_template(std::uint64_t cycles) {
        auto pool = config_.templates;
        if (std::popcount(pool)>1) pool &= ~choice_;
        const auto count = std::popcount(pool);
        if (!count) { choice_=0; return; }
        auto draw = std::uniform_int_distribution<int>(0,count-1)(random_);
        for (const auto& entry : reference_motion_catalog) {
            if (!(pool & entry.bit) || draw--!=0) continue;
            choice_=entry.bit;
            // Complete a two-cycle pose even when the requested length is odd.
            const auto length = entry.profile->source_cycles;
            const auto requested = static_cast<unsigned>(config_.active_cycles);
            block_end_=cycles+((requested+length-1)/length)*length;
            break;
        }
    }
    std::uint32_t scheduled_template() {
        if (!config_.templates) { choice_=0; block_end_.reset(); return 0; }
        const auto cycles=cycle_.completed_cycles();
        if (!block_end_) {
            if (config_.mode!=0) { resting_=true; block_end_=cycles+config_.rest_cycles; }
            else { resting_=false; draw_template(cycles); }
        } else if (cycles>=*block_end_) {
            if (config_.mode!=0 && !resting_) { resting_=true; block_end_=cycles+config_.rest_cycles; }
            else { resting_=false; draw_template(cycles); }
        } else if (!resting_ && !(config_.templates & choice_)) {
            draw_template(cycles);
        }
        // Additions wait for the next block; a removed running card fades
        // towards another supported pose on actual travel.
        return resting_ ? 0 : choice_;
    }
    DynamicMotionConfig config_;
    std::optional<double> previous_stroke_;
    std::array<double,kDynamicMotionTemplateCount> activations_{};
    double strength_{};
    std::optional<std::uint64_t> block_end_;
    bool resting_{};
    std::uint32_t choice_{};
    std::mt19937 random_;
    MovementCycle cycle_;
    bool reference_ready_{};
    double reference_phase_{}, reference_low_{}, reference_span_{1.0};
    double reference_stroke_{}, previous_reference_source_{};
    std::array<double,4> steps_{};
    std::size_t step_index_{};
};

} // namespace motion_bridge
