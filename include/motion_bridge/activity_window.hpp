#pragma once

#include "motion_bridge/types.hpp"
#include <algorithm>
#include <cmath>
#include <utility>

namespace motion_bridge {

// Learn physical displacement before normalizing or clipping it. The first
// sample establishes an offset, never a zero-to-creature-length boundary.
// Mapping changes require repeated reversals and blend over time; slow motion
// is passed continuously, without an accumulate-and-release threshold.
class ActivityWindow {
public:
    void reset() { *this = {}; }

    double update(double value, double reference_length, const std::string& key,
                  std::chrono::microseconds now, const PreferredTravelConfig& config,
                  double expansion_weight = 1.0, bool normalize_observed_range = false) {
        if (!initialized_ || key != key_ || now < previous_time_
            || normalize_observed_ != normalize_observed_range) {
            reset(); initialized_ = true; key_ = key;
            normalize_observed_ = normalize_observed_range;
            initial_span_ = std::max(reference_length, 0.01);
            from_center_ = center_ = anchor_ = extremum_ = value;
            from_span_ = span_ = initial_span_;
            from_natural_span_ = natural_span_ = initial_span_;
            window_started_ = now; window_low_ = window_high_ = value;
        }
        if (previous_config_ && learned_
            && (previous_config_->enabled != config.enabled
                || previous_config_->preferred_minimum != config.preferred_minimum
                || previous_config_->preferred_maximum != config.preferred_maximum
                || previous_config_->maximum_gain != config.maximum_gain)) {
            // Settings must take effect even if the animation holds a pose.
            // Start from the current mapping rather than waiting for a turn.
            set_window(center_, observed_travel_, now, config, true);
        }
        previous_config_ = config;
        previous_time_ = now;
        window_low_ = std::min(window_low_, value); window_high_ = std::max(window_high_, value);
        const auto hysteresis = normalize_observed_ ? 0.0005 : std::max(0.0005, initial_span_ * 0.008);
        if (direction_ == 0) {
            if (std::abs(value - anchor_) >= hysteresis) {
                direction_ = value > anchor_ ? 1 : -1;
                extremum_ = value;
            }
        } else if ((value - extremum_) * direction_ > 0) {
            extremum_ = value;
        } else if ((extremum_ - value) * direction_ >= hysteresis) {
            ++window_turns_;
            if (last_turn_) {
                const auto low = std::min(*last_turn_, extremum_);
                const auto high = std::max(*last_turn_, extremum_);
                if (high - low >= minimum_travel()) {
                    half_strokes_.emplace_back(low, high);
                    if (half_strokes_.size() > 8) half_strokes_.erase(half_strokes_.begin());
                    learn(now, config);
                }
            }
            last_turn_ = extremum_;
            direction_ = -direction_; extremum_ = value;
        }
        // A compound loop need not have equal half-strokes. Use a complete
        // observation window as a fallback, requiring real reversals so a
        // pause or a one-way drift cannot become an invented stroke.
        if (now - window_started_ >= std::chrono::seconds{12}) {
            if (window_turns_ >= 6 && window_high_ - window_low_ >= minimum_travel()) {
                stable_count_ = window_turns_;
                set_window((window_low_ + window_high_) * 0.5, window_high_ - window_low_, now, config);
            }
            window_started_ = now; window_low_ = window_high_ = value; window_turns_ = 0;
        }
        const auto [center, span] = mapping(now);
        // Source normalization is independent of preferred device travel.
        // Rotation-dominant motion still blends back to physical scale.
        const auto natural = 0.5 + (value - center) / (normalize_observed_ ? initial_span_ : natural_span(now));
        const auto preferred = output_center(now) + (value - center) / span;
        return clamp(natural + (preferred - natural) * expansion_weight);
    }

    double output_center(std::chrono::microseconds now, double expansion_weight = 1.0) const {
        const auto blend = transition_ ? progress(now) : 1.0;
        return 0.5 + (from_output_center_ + (output_center_ - from_output_center_) * blend - 0.5) * expansion_weight;
    }

    PreferredTravelStatus status(const PreferredTravelConfig& config, double expansion_weight = 1.0) const {
        if (!config.enabled) return {};
        return {learned_ ? (limited_ || expansion_weight < 0.95 ? PreferredTravelState::Limited : PreferredTravelState::Locked)
                         : PreferredTravelState::Learning,
                observed_travel_ / initial_span_, (normalize_observed_ ? natural_span_ : initial_span_)
                    * ((1.0 - expansion_weight) / (normalize_observed_ ? initial_span_ : natural_span_)
                        + expansion_weight / span_), stable_count_};
    }

private:
    static double clamp(double value) { return std::clamp(value, 0.0, 1.0); }
    double minimum_travel() const {
        return normalize_observed_ ? 0.002 : std::max(0.002, initial_span_ * 0.02);
    }
    static double median(std::vector<double> values) {
        std::sort(values.begin(), values.end());
        return (values[(values.size() - 1) / 2] + values[values.size() / 2]) * 0.5;
    }
    double progress(std::chrono::microseconds now) const {
        const auto t = clamp(double((now - *transition_).count()) / 500000.0);
        return t * t * (3.0 - 2.0 * t);
    }
    std::pair<double, double> mapping(std::chrono::microseconds now) const {
        const auto t = transition_ ? progress(now) : 1.0;
        return {from_center_ + (center_ - from_center_) * t,
                from_span_ + (span_ - from_span_) * t};
    }
    double natural_span(std::chrono::microseconds now) const {
        const auto t = transition_ ? progress(now) : 1.0;
        return from_natural_span_ + (natural_span_ - from_natural_span_) * t;
    }
    void learn(std::chrono::microseconds now, const PreferredTravelConfig& config) {
        if (half_strokes_.size() < 6) return;
        std::vector<double> travels, centers;
        for (const auto& [low, high] : half_strokes_) travels.push_back(high - low);
        const auto candidate = median(travels);
        travels.clear();
        for (const auto& [low, high] : half_strokes_) {
            if (std::abs(high - low - candidate) <= std::max(normalize_observed_ ? 0.0005 : initial_span_ * 0.015, candidate * 0.2)) {
                travels.push_back(high - low); centers.push_back((high + low) * 0.5);
            }
        }
        stable_count_ = static_cast<unsigned int>(travels.size());
        if (stable_count_ < 6) return;
        set_window(median(centers), median(travels), now, config);
        half_strokes_.clear();
    }
    void set_window(double next_center, double travel, std::chrono::microseconds now,
                    const PreferredTravelConfig& config, bool force = false) {
        observed_travel_ = travel;
        const auto desired_travel = config.enabled ? config.preferred_maximum - config.preferred_minimum : 0.8;
        const auto desired_span = observed_travel_ / std::max(desired_travel, 0.1);
        const auto next_natural_span = normalize_observed_ ? observed_travel_ / 0.8
            : std::max(observed_travel_ / 0.8, initial_span_);
        const auto next_span = std::max(desired_span, (normalize_observed_ ? next_natural_span : initial_span_)
            / (config.enabled ? config.maximum_gain : 1.0));
        const auto next_output_center = config.enabled ? (config.preferred_minimum + config.preferred_maximum) * 0.5 : 0.5;
        if (force || !learned_ || std::abs(next_center - center_) > initial_span_ * 0.05
            || std::abs(next_span - span_) > span_ * 0.1 || next_output_center != output_center_) {
            const auto current = mapping(now);
            from_natural_span_ = natural_span(now); natural_span_ = next_natural_span;
            from_center_ = current.first; from_span_ = current.second;
            const auto blend = transition_ ? progress(now) : 1.0;
            from_output_center_ += (output_center_ - from_output_center_) * blend;
            output_center_ = next_output_center;
            center_ = next_center; span_ = next_span; transition_ = now;
        }
        limited_ = desired_span < next_span;
        learned_ = true;
    }

    bool initialized_{}, learned_{}, limited_{};
    bool normalize_observed_{};
    std::string key_;
    std::chrono::microseconds previous_time_{};
    std::chrono::microseconds window_started_{};
    std::optional<std::chrono::microseconds> transition_;
    std::optional<PreferredTravelConfig> previous_config_;
    double initial_span_{1.0}, from_center_{}, center_{}, from_span_{1.0}, span_{1.0};
    double from_natural_span_{1.0}, natural_span_{1.0};
    double from_output_center_{0.5}, output_center_{0.5};
    double anchor_{}, extremum_{}, observed_travel_{};
    double window_low_{}, window_high_{};
    int direction_{};
    unsigned int stable_count_{};
    unsigned int window_turns_{};
    std::optional<double> last_turn_;
    std::vector<std::pair<double, double>> half_strokes_;
};

} // namespace motion_bridge
