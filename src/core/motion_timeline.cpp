#include "motion_bridge/motion_timeline.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace motion_bridge {
namespace {
double interior_slope(double before, double after, double before_step, double after_step) {
    if (before == 0 || after == 0 || std::signbit(before) != std::signbit(after)) return 0;
    const auto first_weight = 2 * after_step + before_step;
    const auto second_weight = after_step + 2 * before_step;
    return (first_weight + second_weight) / (first_weight / before + second_weight / after);
}
double endpoint_slope(double first, double second, double first_step, double second_step) {
    const auto slope = ((2 * first_step + second_step) * first - first_step * second) / (first_step + second_step);
    if (first == 0 || std::signbit(slope) != std::signbit(first)) return 0;
    return std::copysign(std::min(std::abs(slope), 3 * std::abs(first)), first);
}
} // namespace

void MotionTimeline::reset() {
    points_.clear(); offsets_.clear(); intervals_.clear();
    clock_id_.clear(); binding_id_.clear(); last_received_at_ = {};
    period_us_ = 20000; delay_us_ = 10000; burst_start_us_ = 0;
    playhead_us_.reset();
}

bool MotionTimeline::clock_regressed(const std::string& clock_id, const std::int64_t source_us) const {
    return !points_.empty() && clock_id == clock_id_ && source_us < points_.back().source_us;
}

void MotionTimeline::push(const EngineSnapshot& snapshot, const std::optional<std::int64_t> source_us,
    const std::chrono::microseconds received_at, const std::string& clock_id,
    const std::string& binding_id, const std::optional<std::int64_t> nominal_interval_us) {
    if (!source_us || *source_us < 0) { reset(); return; }
    if (!points_.empty() && (clock_id != clock_id_ || binding_id != binding_id_
        || *source_us < points_.back().source_us
        || *source_us - points_.back().source_us > std::max<std::int64_t>(100000, period_us_ * 4))) reset();
    if (points_.empty()) {
        clock_id_ = clock_id; binding_id_ = binding_id;
        if (nominal_interval_us) period_us_ = std::clamp<std::int64_t>(*nominal_interval_us, 1000, 100000);
        delay_us_ = std::clamp<std::int64_t>(period_us_ / 2, 5000, 20000);
        burst_start_us_ = *source_us;
    } else if (*source_us > points_.back().source_us) {
        const auto step = *source_us - points_.back().source_us;
        if (step >= 1000 && step <= 100000) {
            intervals_.push_back(step);
            if (intervals_.size() > 7) intervals_.pop_front();
            auto sorted = std::vector<std::int64_t>(intervals_.begin(), intervals_.end());
            std::sort(sorted.begin(), sorted.end()); period_us_ = sorted[sorted.size() / 2];
        }
        if (received_at - last_received_at_ > std::chrono::microseconds{period_us_ / 4}) burst_start_us_ = *source_us;
        const auto wanted = std::clamp<std::int64_t>(std::max(period_us_ / 2, *source_us - burst_start_us_), 5000, 60000);
        delay_us_ = wanted >= delay_us_ ? wanted : std::max(wanted, delay_us_ - period_us_ / 4);
    }
    offsets_.push_back(received_at.count() - *source_us);
    if (offsets_.size() > 32) offsets_.pop_front();
    last_received_at_ = received_at;
    if (!points_.empty() && *source_us == points_.back().source_us) points_.back().snapshot = snapshot;
    else points_.push_back({*source_us, snapshot});
    if (points_.size() > 128) points_.pop_front();
}

std::optional<EngineSnapshot> MotionTimeline::sample(const std::chrono::microseconds now) {
    if (points_.empty()) return {};
    const auto offset = *std::min_element(offsets_.begin(), offsets_.end());
    const auto wanted = std::clamp(now.count() - offset - delay_us_, points_.front().source_us, points_.back().source_us);
    // Increasing the buffer delay may hold playback briefly, never replay a
    // completed stroke backwards. Do not run this cursor beyond measured data.
    const auto source_now = playhead_us_ ? std::max(wanted, *playhead_us_) : wanted;
    playhead_us_ = source_now;
    const auto right = std::upper_bound(points_.begin(), points_.end(), source_now,
        [](const auto time, const Point& point) { return time < point.source_us; });
    if (right == points_.begin() || right == points_.end()) {
        auto held = right == points_.begin() ? points_.front().snapshot : points_.back().snapshot;
        held.monotonic_time = now; return held;
    }
    const auto& left = *std::prev(right);
    const auto fraction = static_cast<double>(source_now - left.source_us) / (right->source_us - left.source_us);
    const auto span = static_cast<double>(right->source_us - left.source_us);
    const auto interpolate = [&](const auto& value) {
        const auto first = value(left.snapshot), second = value(right->snapshot);
        const auto secant = (second - first) / span;
        if (secant == 0) return first; // Exact stationary offsets stay stationary.
        auto left_slope = secant, right_slope = secant;
        const auto left_it = std::prev(right);
        const auto after_it = std::next(right);
        if (left_it != points_.begin()) {
            const auto before_it = std::prev(left_it);
            const auto step = static_cast<double>(left.source_us - before_it->source_us);
            const auto slope = (first - value(before_it->snapshot)) / step;
            left_slope = interior_slope(slope, secant, step, span);
            if (after_it == points_.end()) right_slope = endpoint_slope(secant, slope, span, step);
        }
        if (after_it != points_.end()) {
            const auto step = static_cast<double>(after_it->source_us - right->source_us);
            const auto slope = (value(after_it->snapshot) - second) / step;
            right_slope = interior_slope(secant, slope, span, step);
            if (left_it == points_.begin()) left_slope = endpoint_slope(secant, slope, span, step);
        }
        const auto t2 = fraction * fraction, t3 = t2 * fraction;
        const auto curve = (2*t3 - 3*t2 + 1)*first + (t3 - 2*t2 + fraction)*span*left_slope
            + (-2*t3 + 3*t2)*second + (t3 - t2)*span*right_slope;
        return std::clamp(curve, std::min(first, second), std::max(first, second));
    };
    auto result = right->snapshot;
    result.monotonic_time = now;
    for (std::size_t axis = 0; axis < 6; ++axis) {
        result.raw_axes[axis] = interpolate([axis](const auto& s) { return s.raw_axes[axis]; });
        result.device_axes[axis] = interpolate([axis](const auto& s) { return s.device_axes[axis]; });
    }
    auto& contact = result.contact;
    const auto& a = left.snapshot.contact;
    const auto& b = right->snapshot.contact;
    contact.axial_meters = interpolate([](const auto& s) { return s.contact.axial_meters; });
    contact.radial_meters = interpolate([](const auto& s) { return s.contact.radial_meters; });
    contact.twist_degrees = interpolate([](const auto& s) { return s.contact.twist_degrees; });
    contact.roll_degrees = interpolate([](const auto& s) { return s.contact.roll_degrees; });
    contact.pitch_degrees = interpolate([](const auto& s) { return s.contact.pitch_degrees; });
    contact.rotation_valid = a.rotation_valid && b.rotation_valid;
    return result;
}

} // namespace motion_bridge
