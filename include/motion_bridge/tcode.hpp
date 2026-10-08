#pragma once

#include "motion_bridge/types.hpp"

#include <array>
#include <chrono>
#include <string>
#include <limits>

namespace motion_bridge {

using AxisMask = std::array<bool, 6>;
inline constexpr int kMaximumTCodeIntervalMs = std::numeric_limits<int>::max();

[[nodiscard]] std::string encode_tcode(const Axes& axes, std::chrono::milliseconds interval);
[[nodiscard]] std::string encode_tcode(const Axes& axes, std::chrono::milliseconds interval, const AxisMask& included_axes);
[[nodiscard]] std::string encode_tcode(const Axes& axes, const std::array<std::chrono::milliseconds, 6>& intervals, const AxisMask& included_axes);

} // namespace motion_bridge
