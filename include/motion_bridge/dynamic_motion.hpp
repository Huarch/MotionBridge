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
            block_end_.reset(); active_end_phase_.reset(); resting_ = config.mode != 0;
        }
        config_ = config;
    }
    const DynamicMotionConfig& config() const { return config_; }
    void reset() {
        previous_stroke_.reset(); previous_output_.reset(); speed_guard_ = false; activations_.fill(0); strength_ = 0;
        block_end_.reset(); active_end_phase_.reset(); choice_ = 0; resting_ = config_.mode != 0;
        steps_.fill(0); step_index_ = 0;
        cycle_.reset(); reference_ready_ = false; reference_phase_ = 0;
    }
    Axes apply(const Axes& input, const std::array<bool,6>& active_axes,
        bool /*rotation_valid*/ = true, double /*rotation_retained*/ = 1.0) {
        if (!active_axes[0] || !std::isfinite(input[0])) { reset(); return input; }
        cycle_.update(std::clamp(input[0], 0.0, 1.0));
        if (!previous_stroke_) {
            previous_stroke_ = input[0]; previous_output_ = input;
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
        advance_reference_phase(distance,active_axes);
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
        if (weight == 0) return follow_output(input,active_axes,distance);
        speed_guard_ = true;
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
        return follow_output(output,active_axes,distance);
    }
private:
    void update_reference_path(double position, double distance) {
        reference_distance_=0;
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
        reference_distance_ = std::min(distance,std::abs(reference_stroke_-previous));
    }
    void advance_reference_phase(double distance, const std::array<bool,6>& active_axes) {
        if (!reference_ready_ || distance<=0) return;
        double weight=0; std::array<double,6> slopes{};
        const auto& peaks=reference_motion_catalog_slopes();
        for (std::size_t i=0; i<reference_motion_catalog.size(); ++i) {
            const auto& entry=reference_motion_catalog[i];
            const auto activation=activations_[std::countr_zero(entry.bit)];
            weight+=activation;
            for (std::size_t axis=0; axis<6; ++axis)
                slopes[axis]+=activation*peaks[i][axis]/entry.profile->source_cycles;
        }
        double maximum_slope=0;
        if (weight>0) for (std::size_t axis=0; axis<6; ++axis) {
            if (!active_axes[axis]) continue;
            const auto scale=axis==0 ? reference_span_/0.6 : 1.0;
            maximum_slope=std::max(maximum_slope,slopes[axis]*scale/weight);
        }
        // Preserve the sample's relative timing by slowing its whole clock.
        // Strength changes amplitude without changing this speed reference.
        const auto requested=reference_distance_/(2.0*std::max(0.01,reference_span_));
        const auto allowed=maximum_slope>0 ? distance/maximum_slope : requested;
        reference_phase_+=std::min(requested,allowed);
    }
    Axes follow_output(const Axes& target, const std::array<bool,6>& active_axes,
        double distance) {
        if (!speed_guard_) { previous_output_=target; return target; }
        double largest=0;
        for (std::size_t axis=0; axis<6; ++axis) if (active_axes[axis])
            largest=std::max(largest,std::abs(target[axis]-(*previous_output_)[axis]));
        const auto fraction=largest>distance ? distance/largest : 1.0;
        auto output=target;
        for (std::size_t axis=0; axis<6; ++axis) if (active_axes[axis])
            output[axis]=std::lerp((*previous_output_)[axis],target[axis],fraction);
        // One vector-wide fraction preserves axis coordination. Unused
        // movement budget is discarded; it cannot be released after a pause.
        previous_output_=output;
        if (fraction==1 && std::all_of(activations_.begin(),activations_.end(),[](double a){ return a==0; }))
            speed_guard_=false;
        return output;
    }
    void draw_template() {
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
            active_end_phase_=reference_phase_+((requested+length-1)/length)*length;
            break;
        }
    }
    std::uint32_t scheduled_template() {
        if (!config_.templates) { choice_=0; block_end_.reset(); active_end_phase_.reset(); return 0; }
        const auto cycles=cycle_.completed_cycles();
        if (resting_) {
            if (!block_end_) block_end_=cycles+config_.rest_cycles;
            if (cycles<*block_end_) return 0;
            resting_=false; block_end_.reset(); draw_template();
        } else if (!active_end_phase_ || !(config_.templates & choice_)) {
            draw_template();
        } else if (reference_phase_>=*active_end_phase_) {
            if (config_.mode!=0) {
                resting_=true; block_end_=cycles+config_.rest_cycles; active_end_phase_.reset(); return 0;
            }
            draw_template();
        }
        return choice_;
    }
    DynamicMotionConfig config_;
    std::optional<double> previous_stroke_;
    std::optional<Axes> previous_output_;
    bool speed_guard_{};
    std::array<double,kDynamicMotionTemplateCount> activations_{};
    double strength_{};
    std::optional<std::uint64_t> block_end_;
    std::optional<double> active_end_phase_;
    bool resting_{};
    std::uint32_t choice_{};
    std::mt19937 random_;
    MovementCycle cycle_;
    bool reference_ready_{};
    double reference_phase_{}, reference_low_{}, reference_span_{1.0};
    double reference_stroke_{}, previous_reference_source_{}, reference_distance_{};
    std::array<double,4> steps_{};
    std::size_t step_index_{};
};

} // namespace motion_bridge
