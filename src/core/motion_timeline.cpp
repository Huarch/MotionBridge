#include "motion_bridge/motion_timeline.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace motion_bridge {

void MotionTimeline::reset() {
    points_.clear(); offsets_.clear(); intervals_.clear();
    clock_id_.clear(); binding_id_.clear(); last_received_at_ = {};
    period_us_ = 20000; delay_us_ = 10000; burst_start_us_ = 0;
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

std::optional<EngineSnapshot> MotionTimeline::sample(const std::chrono::microseconds now) const {
    if (points_.empty()) return {};
    const auto offset = *std::min_element(offsets_.begin(), offsets_.end());
    const auto source_now = now.count() - offset - delay_us_;
    const auto right = std::upper_bound(points_.begin(), points_.end(), source_now,
        [](const auto time, const Point& point) { return time < point.source_us; });
    if (right == points_.begin() || right == points_.end()) {
        auto held = right == points_.begin() ? points_.front().snapshot : points_.back().snapshot;
        held.monotonic_time = now; return held;
    }
    const auto& left = *std::prev(right);
    const auto fraction = static_cast<double>(source_now - left.source_us) / (right->source_us - left.source_us);
    auto result = right->snapshot;
    result.monotonic_time = now;
    for (std::size_t axis = 0; axis < 6; ++axis) {
        result.raw_axes[axis] = std::lerp(left.snapshot.raw_axes[axis], right->snapshot.raw_axes[axis], fraction);
        result.device_axes[axis] = std::lerp(left.snapshot.device_axes[axis], right->snapshot.device_axes[axis], fraction);
    }
    auto& contact = result.contact;
    const auto& a = left.snapshot.contact;
    const auto& b = right->snapshot.contact;
    contact.axial_meters = std::lerp(a.axial_meters, b.axial_meters, fraction);
    contact.radial_meters = std::lerp(a.radial_meters, b.radial_meters, fraction);
    contact.twist_degrees = std::lerp(a.twist_degrees, b.twist_degrees, fraction);
    contact.roll_degrees = std::lerp(a.roll_degrees, b.roll_degrees, fraction);
    contact.pitch_degrees = std::lerp(a.pitch_degrees, b.pitch_degrees, fraction);
    contact.rotation_valid = a.rotation_valid && b.rotation_valid;
    return result;
}

} // namespace motion_bridge
