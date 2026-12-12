#pragma once

#include "motion_bridge/types.hpp"
#include <deque>

namespace motion_bridge {

// Aligns a producer clock to receiver time, retaining the samples that may
// arrive together. All axes use one source-time interpolation parameter.
class MotionTimeline {
public:
    void reset();
    [[nodiscard]] std::int64_t delay_us() const noexcept { return points_.empty() ? 0 : delay_us_; }
    [[nodiscard]] bool clock_regressed(const std::string& clock_id, std::int64_t source_us) const;
    void push(const EngineSnapshot& snapshot, std::optional<std::int64_t> source_us,
        std::chrono::microseconds received_at, const std::string& clock_id,
        const std::string& binding_id, std::optional<std::int64_t> nominal_interval_us = {});
    [[nodiscard]] std::optional<EngineSnapshot> sample(std::chrono::microseconds now);

private:
    struct Point { std::int64_t source_us; EngineSnapshot snapshot; };
    std::deque<Point> points_;
    std::deque<std::int64_t> offsets_;
    std::deque<std::int64_t> intervals_;
    std::string clock_id_, binding_id_;
    std::chrono::microseconds last_received_at_{};
    std::int64_t period_us_{20000};
    std::int64_t delay_us_{10000};
    std::int64_t burst_start_us_{};
    std::optional<std::int64_t> playhead_us_;
};

} // namespace motion_bridge
