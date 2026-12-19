#pragma once

#include "motion_bridge/types.hpp"
#include <algorithm>
#include <cmath>
#include <utility>

namespace motion_bridge {

// Learn physical displacement before normalizing or clipping it. The first
// sample establishes an offset, never a zero-to-creature-length boundary.
// Preferred travel follows each measured excursion and blends mapping changes.
// Source-only normalization keeps its separate conservative learning rules.
class ActivityWindow {
public:
    void reset() { *this = {}; }

    // value and initial_center share one direction-calibrated metre coordinate.
    // output_center and the preferred interval are already in output space.
    double update(double value, double reference_length, const std::string& key,
                  std::chrono::microseconds now, const PreferredTravelConfig& config,
                  double expansion_weight = 1.0, bool normalize_observed_range = false,
                  std::optional<double> initial_center = {}, bool adaptive_enhancement = false) {
        if (!initialized_ || key != key_ || now < previous_time_
            || normalize_observed_ != normalize_observed_range
            || adaptive_ != (normalize_observed_range || adaptive_enhancement)) {
            reset(); initialized_ = true; key_ = key;
            normalize_observed_ = normalize_observed_range;
            adaptive_ = normalize_observed_range || adaptive_enhancement;
            initial_span_ = std::max(reference_length, 0.01);
            from_center_ = center_ = initial_center.value_or(value);
            initial_center_ = center_;
            from_span_ = span_ = initial_span_;
            from_natural_span_ = natural_span_ = initial_span_;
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
        if (expansion_weight < 0.95) {
            // Do not join turns across a rotation-dominant interval. Keep
            // the learned mapping and any transition already in progress.
            previous_value_.reset();
            direction_ = 0;
            last_turn_.reset(); last_turn_time_.reset();
            half_strokes_.clear(); window_turns_ = 0;
            if (!learned_) stable_count_ = 0;
        } else {
            observe(value, now, config);
        }
        previous_config_ = config;
        previous_time_ = now;
        const auto [center, span] = mapping(now);
        // Source normalization is independent of preferred device travel.
        // Rotation-dominant motion still blends back to physical scale.
        // When adaptive boundary-shift runs without Preferred Travel enabled,
        // gain stays 1:1 so boundary unclipping does not require expansion_weight.
        const double effective_weight = (adaptive_ && !normalize_observed_ && !config.enabled) ? 1.0 : expansion_weight;
        const auto natural_center = adaptive_ && !normalize_observed_ ? initial_center_ : center;
        const auto natural = 0.5 + (value - natural_center) / (normalize_observed_ ? initial_span_ : natural_span(now));
        const auto preferred = output_center(now) + (value - center) / span;
        return clamp(natural + (preferred - natural) * effective_weight);
    }

    double output_center(std::chrono::microseconds now, double expansion_weight = 1.0) const {
        const auto blend = transition_ ? progress(now) : 1.0;
        const auto preferred_center = from_output_center_ + (output_center_ - from_output_center_) * blend;
        const auto natural_center = adaptive_ && !normalize_observed_
            ? .5 + (mapping(now).first - initial_center_) / initial_span_ : .5;
        return natural_center + (preferred_center - natural_center) * expansion_weight;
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
    void observe(double value, std::chrono::microseconds now, const PreferredTravelConfig& config) {
        if (!previous_value_) {
            anchor_ = extremum_ = value; extremum_time_ = now;
            window_started_ = now; window_low_ = window_high_ = value;
        }
        const auto dt = std::max(0.0, std::chrono::duration<double>(now - previous_time_).count());
        if (adaptive_ && previous_value_ && std::abs(value - *previous_value_) > 1e-6)
            noise_travel_ *= std::exp(-std::min(dt, .1) / 3.0);
        previous_value_ = value;
        window_low_ = std::min(window_low_, value); window_high_ = std::max(window_high_, value);
        const bool direct_preference = adaptive_ && config.enabled;
        const auto hysteresis = direct_preference ? 0.0005 : adaptive_ ? std::max(0.0005, noise_travel_ * 1.5)
            : std::max(0.0005, initial_span_ * 0.008);
        if (direction_ == 0) {
            if (std::abs(value - anchor_) >= hysteresis) {
                direction_ = value > anchor_ ? 1 : -1;
                extremum_ = value; extremum_time_ = now;
            }
        } else if ((value - extremum_) * direction_ > 0) {
            extremum_ = value; extremum_time_ = now;
        } else if ((extremum_ - value) * direction_ >= hysteresis) {
            ++window_turns_;
            if (last_turn_) {
                const auto low = std::min(*last_turn_, extremum_);
                const auto high = std::max(*last_turn_, extremum_);
                const bool credible_time = !adaptive_ || !last_turn_time_
                    || extremum_time_ - *last_turn_time_ >= std::chrono::milliseconds{60};
                if (direct_preference) {
                    // One measured half-stroke is sufficient. No repetition,
                    // speed or amplitude classification gates user-enabled gain.
                    stable_count_ = 1;
                    set_window((low + high) * .5, high - low, now, config);
                } else if (credible_time && high - low >= minimum_travel()) {
                    half_strokes_.emplace_back(low, high);
                    if (half_strokes_.size() > 8) half_strokes_.erase(half_strokes_.begin());
                    learn(now, config);
                } else if (!credible_time) noise_travel_ = std::max(noise_travel_, high - low);
            }
            last_turn_ = extremum_; last_turn_time_ = extremum_time_;
            direction_ = -direction_; extremum_ = value; extremum_time_ = now;
        }
        // A compound loop need not have equal half-strokes. Use a complete
        // observation window as a fallback, requiring real reversals so a
        // pause or a one-way drift cannot become an invented stroke.
        if (!direct_preference && now - window_started_ >= std::chrono::seconds{12}) {
            if (window_turns_ >= 6 && window_high_ - window_low_ >= minimum_travel()
                && (!adaptive_ || half_strokes_.size() >= 6)) {
                stable_count_ = window_turns_;
                if (adaptive_) {
                    // Outliers or one-way drift plus tiny reversals must not
                    // expand the entire twelve-second min/max envelope.
                    std::vector<double> lows, highs;
                    for (const auto& [low, high] : half_strokes_) { lows.push_back(low); highs.push_back(high); }
                    const auto low = median(lows), high = median(highs);
                    const auto center = (low + high) * .5;
                    const auto repeated = std::count_if(half_strokes_.begin(), half_strokes_.end(), [center, low, high](const auto& stroke) {
                        return std::abs((stroke.first + stroke.second) * .5 - center) <= (high - low) * .5;
                    });
                    if (repeated >= 6 && high - low >= minimum_travel()) set_window(center, high - low, now, config);
                } else set_window((window_low_ + window_high_) * 0.5, window_high_ - window_low_, now, config);
            }
            window_started_ = now; window_low_ = window_high_ = value; window_turns_ = 0;
        }
    }

    static double clamp(double value) { return std::clamp(value, 0.0, 1.0); }
    double minimum_travel() const {
        return adaptive_ ? std::max(0.002, noise_travel_ * 4.0) : std::max(0.002, initial_span_ * 0.02);
    }
    static double median(std::vector<double> values) {
        std::sort(values.begin(), values.end());
        return (values[(values.size() - 1) / 2] + values[values.size() / 2]) * 0.5;
    }
    double progress(std::chrono::microseconds now) const {
        const auto t = clamp(double((now - *transition_).count()) / transition_duration_us_);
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
        if (adaptive_ && !normalize_observed_ && !config.enabled && half_strokes_.size() >= 2) {
            const auto& a = half_strokes_[half_strokes_.size() - 2];
            const auto& b = half_strokes_.back();
            const auto low = std::min(a.first, b.first);
            const auto high = std::max(a.second, b.second);
            const auto lower_bound = initial_center_ - initial_span_ * 0.5;
            const auto upper_bound = initial_center_ + initial_span_ * 0.5;
            const bool clipped = low < lower_bound - 1e-4 || high > upper_bound + 1e-4;
            const auto smaller = std::min(a.second - a.first, b.second - b.first);
            const auto larger = std::max(a.second - a.first, b.second - b.first);
            if (clipped && larger <= std::max(smaller * 1.5, minimum_travel() * 2.0)
                && std::abs((a.first + a.second) - (b.first + b.second)) <= std::max(smaller, minimum_travel())) {
                set_window((a.first + a.second + b.first + b.second) * 0.25,
                    (smaller + larger) * 0.5, now, config);
                half_strokes_.clear(); return;
            }
        }
        if (adaptive_ && learned_ && half_strokes_.size() >= 2) {
            const auto& a = half_strokes_[half_strokes_.size() - 2];
            const auto& b = half_strokes_.back();
            const auto smaller = std::min(a.second - a.first, b.second - b.first);
            const auto larger = std::max(a.second - a.first, b.second - b.first);
            if (smaller > observed_travel_ * 1.5 && larger <= smaller * 1.25
                && std::abs((a.first + a.second) - (b.first + b.second)) <= smaller * .5) {
                set_window((a.first + a.second + b.first + b.second) * .25,
                    (smaller + larger) * .5, now, config);
                half_strokes_.clear();return;
            }
        }
        if (half_strokes_.size() < 6) return;
        std::vector<double> travels, centers;
        for (const auto& [low, high] : half_strokes_) travels.push_back(high - low);
        const auto candidate = median(travels);
        travels.clear();
        for (const auto& [low, high] : half_strokes_) {
            if (std::abs(high - low - candidate) <= std::max(adaptive_ ? 0.0005 : initial_span_ * 0.015, candidate * 0.2)) {
                travels.push_back(high - low); centers.push_back((high + low) * 0.5);
            }
        }
        if (adaptive_ && !centers.empty()) {
            const auto center = median(centers);
            std::vector<double> coherent_travels, coherent_centers;
            for (std::size_t i = 0; i < centers.size(); ++i) {
                if (std::abs(centers[i] - center) <= std::max(.0005, candidate * .2)) {
                    coherent_travels.push_back(travels[i]);coherent_centers.push_back(centers[i]);
                }
            }
            travels = std::move(coherent_travels);centers = std::move(coherent_centers);
        }
        stable_count_ = static_cast<unsigned int>(travels.size());
        if (stable_count_ < 6) return;
        set_window(median(centers), median(travels), now, config);
        half_strokes_.clear();
    }
    void set_window(double next_center, double travel, std::chrono::microseconds now,
                    const PreferredTravelConfig& config, bool force = false) {
        const auto old_travel = observed_travel_;
        const auto preferred_travel = config.enabled ? config.preferred_maximum - config.preferred_minimum : 0.8;
        if (force || !learned_ || travel < old_travel * .8) expanded_goal_ = preferred_travel;
        if (adaptive_ && learned_ && config.enabled && travel > old_travel * 1.25)
            expanded_goal_ = std::max(expanded_goal_, std::min(1.0, travel / mapping(now).second));
        // Preferred travel is an expansion goal, never a clamp. Preserve a
        // larger natural stroke and let confirmed growth use device headroom.
        const auto desired_travel = adaptive_ && config.enabled
            ? std::max({preferred_travel, expanded_goal_, normalize_observed_ ? 0.0 : std::min(1.0, travel / initial_span_)})
            : preferred_travel;
        const bool boundary_only = adaptive_ && !normalize_observed_ && !config.enabled;
        const auto desired_span = boundary_only
            ? std::max(initial_span_, travel)
            : travel / std::max(desired_travel, 0.1);
        const auto next_natural_span = normalize_observed_ ? travel / 0.8 : adaptive_ ? initial_span_
            : std::max(travel / 0.8, initial_span_);
        const auto next_span = boundary_only
            ? std::max(initial_span_, travel)
            : std::max({desired_span, (normalize_observed_ ? next_natural_span : initial_span_)
                / (config.enabled ? config.maximum_gain : 1.0), adaptive_ && !config.enabled ? noise_travel_ / .015 : 0.0});
        const auto natural_center = .5 + (next_center - initial_center_) / initial_span_;
        const auto desired_center = config.enabled ? (config.preferred_minimum + config.preferred_maximum) * .5 : .5;
        const auto output_travel = std::min(1.0, travel / next_span);
        const auto next_output_center = adaptive_ ? std::clamp(
            !normalize_observed_ && next_span >= initial_span_ * (1.0 - 1e-9) ? natural_center : desired_center,
            output_travel * .5, 1.0 - output_travel * .5) : desired_center;
        const auto center_tolerance = adaptive_ ? std::max(.0005, travel * .1) : initial_span_ * .05;
        if (force || !learned_ || std::abs(next_center - center_) > center_tolerance
            || std::abs(next_span - span_) > span_ * 0.1 || next_output_center != output_center_) {
            const auto current = mapping(now);
            from_natural_span_ = natural_span(now); natural_span_ = next_natural_span;
            from_center_ = current.first; from_span_ = current.second;
            const auto blend = transition_ ? progress(now) : 1.0;
            from_output_center_ += (output_center_ - from_output_center_) * blend;
            output_center_ = next_output_center;
            center_ = next_center; span_ = next_span; transition_ = now;
            transition_duration_us_ = !adaptive_ || force || !learned_ ? 500000.0
                : travel > old_travel * 1.25 ? 180000.0 : travel < old_travel * .8 ? 1500000.0 : 500000.0;
        }
        observed_travel_ = travel;
        limited_ = desired_span < next_span;
        learned_ = true;
    }

    bool initialized_{}, learned_{}, limited_{};
    bool normalize_observed_{};
    bool adaptive_{};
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
    std::optional<std::chrono::microseconds> last_turn_time_;
    std::chrono::microseconds extremum_time_{};
    std::optional<double> previous_value_;
    double noise_travel_{}, transition_duration_us_{500000.0}, initial_center_{}, expanded_goal_{};
    std::vector<std::pair<double, double>> half_strokes_;
};

} // namespace motion_bridge
