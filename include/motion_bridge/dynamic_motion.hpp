#pragma once

#include "motion_bridge/types.hpp"
#include "motion_bridge/movement_cycle.hpp"
#include "motion_bridge/reference_motion.hpp"
#include <algorithm>
#include <cmath>
#include <bit>
#include <random>

namespace motion_bridge {

// Complete authored poses at the reference's original millisecond timing.
// Source movement gates playback; it does not stretch or speed-limit the sample.
class DynamicMotion {
public:
    explicit DynamicMotion(std::uint32_t seed = std::random_device{}()) : random_(seed) {}
    void set_config(DynamicMotionConfig config) {
        config.strength = std::isfinite(config.strength) ? std::clamp(config.strength,0.0,1.0) : 0.5;
        config.templates &= kDynamicMotionAllTemplates;
        config.mode = config.mode <= 0 ? 0 : 1;
        config.rest_cycles = std::clamp(config.rest_cycles,1,16);
        config.active_cycles = std::clamp(config.active_cycles,1,8);
        if (config.mode != config_.mode || config.rest_cycles != config_.rest_cycles
            || config.active_cycles != config_.active_cycles || config.enabled != config_.enabled) {
            block_end_.reset(); active_end_phase_.reset(); resting_ = config.mode != 0;
        }
        config_ = config;
    }
    const DynamicMotionConfig& config() const { return config_; }
    void reset() {
        previous_stroke_.reset(); previous_time_.reset(); previous_output_.reset();
        activations_.fill(0); phases_.fill(0); strength_=0;
        block_end_.reset(); active_end_phase_.reset(); choice_=0; resting_=config_.mode!=0;
        cycle_.reset();
    }
    Axes apply(const Axes& input, const std::array<bool,6>& active_axes,
        bool /*rotation_valid*/ = true, double /*rotation_retained*/ = 1.0,
        std::optional<std::chrono::microseconds> sample_time = std::nullopt,
        std::int64_t nominal_interval_us = 20000) {
        if (!active_axes[0] || !std::isfinite(input[0])) { reset(); return input; }
        if (sample_time && previous_time_ && *sample_time<*previous_time_) reset();
        const auto nominal=std::chrono::microseconds{std::clamp<std::int64_t>(nominal_interval_us,1000,250000)};
        auto elapsed=sample_time && previous_time_ ? *sample_time-*previous_time_ : nominal;
        previous_time_=sample_time;
        // A missing stream interval is not script playback time to catch up.
        if (elapsed>std::max(std::chrono::microseconds{250000},nominal*4)) elapsed=nominal;
        const auto elapsed_ms=elapsed.count()/1000.0;
        cycle_.update(std::clamp(input[0],0.0,1.0));
        if (!previous_stroke_) { previous_stroke_=input[0]; previous_output_=input; return input; }
        const auto step=input[0]-*previous_stroke_;
        previous_stroke_=input[0];
        // Reversals and a small stroke do not slow the authored clock.
        // An unchanged source position pauses playback without time debt.
        const auto moving=step!=0;
        if (moving && elapsed_ms>0) {
            for (const auto& entry:reference_motion_catalog) {
                const auto index=std::countr_zero(entry.bit);
                if (activations_[index]>0)
                    phases_[index]+=elapsed_ms/entry.profile->duration_ms;
            }
            const auto selected=config_.enabled && config_.strength>0 && cycle_.ready() ? scheduled_template() : 0U;
            // Fade poses together in sample time, independent of game speed.
            // Pauses hold both the reference clock and this transition.
            const auto alpha=-std::expm1(-elapsed_ms/80.0);
            strength_+=(config_.strength-strength_)*alpha;
            for (std::size_t index=0; index<activations_.size(); ++index) {
                const auto target=(selected & (1U<<index)) ? 1.0 : 0.0;
                activations_[index]+=(target-activations_[index])*alpha;
                if (!target && activations_[index]<1e-6) activations_[index]=0;
            }
        }
        Axes pose; pose.values.fill(0); double weight=0;
        for (const auto& entry:reference_motion_catalog) {
            const auto index=std::countr_zero(entry.bit);
            const auto activation=activations_[index];
            if (activation==0) continue;
            const auto sampled=sample_reference_motion(*entry.profile,phases_[index]);
            for (std::size_t axis=0; axis<6; ++axis) pose[axis]+=activation*sampled[axis];
            weight+=activation;
        }
        if (weight==0) { previous_output_=input; return input; }
        if (!moving) {
            auto held=*previous_output_;
            for (std::size_t axis=0; axis<6; ++axis) if (!active_axes[axis]) held[axis]=input[axis];
            previous_output_=held; return held;
        }
        const auto mix=std::clamp(weight,0.0,1.0);
        const auto gate=std::clamp(mix*mix*mix*(mix*(mix*6.0-15.0)+10.0),0.0,1.0);
        auto output=input;
        for (std::size_t axis=0; axis<6; ++axis) if (active_axes[axis]) {
            // All axes retain authored positions and timing at full strength.
            // User gain/range and output protection are applied afterwards.
            const auto target=0.5+(pose[axis]/weight-0.5)*strength_;
            output[axis]=std::lerp(input[axis],std::clamp(target,0.0,1.0),gate);
        }
        previous_output_=output; return output;
    }
private:
    void draw_template() {
        auto pool=config_.templates;
        if (std::popcount(pool)>1) pool &= ~choice_;
        const auto count=std::popcount(pool);
        if (!count) { choice_=0; return; }
        auto draw=std::uniform_int_distribution<int>(0,count-1)(random_);
        for (const auto& entry:reference_motion_catalog) {
            if (!(pool & entry.bit) || draw--!=0) continue;
            choice_=entry.bit;
            const auto index=std::countr_zero(entry.bit);
            // Keep a still-fading sample's clock continuous when reselected.
            if (activations_[index]==0) phases_[index]=0;
            const auto length=entry.profile->source_cycles;
            const auto requested=static_cast<unsigned>(config_.active_cycles);
            active_end_phase_=phases_[index]+(requested+length-1)/length;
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
        } else if (phases_[std::countr_zero(choice_)]>=*active_end_phase_) {
            if (config_.mode!=0) {
                resting_=true; block_end_=cycles+config_.rest_cycles; active_end_phase_.reset(); return 0;
            }
            draw_template();
        }
        return choice_;
    }
    DynamicMotionConfig config_;
    std::optional<double> previous_stroke_;
    std::optional<std::chrono::microseconds> previous_time_;
    std::optional<Axes> previous_output_;
    std::array<double,kDynamicMotionTemplateCount> activations_{},phases_{};
    double strength_{};
    std::optional<std::uint64_t> block_end_;
    std::optional<double> active_end_phase_;
    bool resting_{};
    std::uint32_t choice_{};
    std::mt19937 random_;
    MovementCycle cycle_;
};

} // namespace motion_bridge
