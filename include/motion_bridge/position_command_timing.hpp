#pragma once

#include <algorithm>
#include <chrono>
#include <cmath>
#include <optional>

namespace motion_bridge {

// Observe the unquantized trajectory even when a transport suppresses equal
// integer targets. Idle time is never treated as time spent moving.
class PositionCommandTiming {
public:
    void reset() { *this = {}; }
    void observe(double value, std::chrono::microseconds now) {
        if (!std::isfinite(value)) { reset(); return; }
        const auto elapsed = previous_time_ ? (now - *previous_time_).count() : 0;
        if (previous_time_ && elapsed > 0 && elapsed <= 200000) {
            instantaneous_speed_ = (value - previous_value_) * 1000000.0 / elapsed;
        } else instantaneous_speed_ = 0;
        previous_value_ = value; previous_time_ = now;
    }
    [[nodiscard]] std::chrono::milliseconds duration(double previous_target, double next_target,
        std::chrono::milliseconds nominal, int maximum_ms) const {
        const auto upper = std::max(1, maximum_ms);
        const auto lower = std::clamp<long long>(nominal.count(), 1, upper);
        const auto step = next_target - previous_target;
        // Use the fresh signed velocity for both speeding up and slowing down.
        // An earlier fast segment must not shorten a newly slow command.
        const auto speed = step * instantaneous_speed_ > 0 ? std::abs(instantaneous_speed_) : 0.0;
        if (step == 0 || speed <= 1e-12 || !std::isfinite(speed)) return std::chrono::milliseconds{lower};
        const auto wanted = std::clamp(std::abs(step) * 1000.0 / speed,
            static_cast<double>(lower), static_cast<double>(upper));
        return std::chrono::milliseconds{static_cast<long long>(std::ceil(wanted - 1e-8))};
    }
private:
    std::optional<std::chrono::microseconds> previous_time_;
    double previous_value_{}, instantaneous_speed_{};
};

// A tenth of one device position unit suppresses boundary chatter without
// collecting a macroscopic displacement. The resolution belongs to the device.
inline int quantize_position(double value, int minimum, int maximum, std::optional<int> previous = {}) {
    const auto scaled = minimum + std::clamp(value, 0.0, 1.0) * (static_cast<double>(maximum) - minimum);
    if (previous && *previous >= minimum && *previous <= maximum && std::abs(scaled - *previous) <= 0.6) return *previous;
    return static_cast<int>(std::lround(scaled));
}

} // namespace motion_bridge
