#pragma once

#include "motion_bridge/types.hpp"
#include <cmath>

namespace motion_bridge {

// A conservative play operator about each held position, never about 0.5.
// Small movements accumulate against that position; once released, the full
// measured value is retained. Geometry and L0 are not modified.
class AuxiliaryAxisHold {
public:
    void reset() { initialized_.fill(false); }
    Axes apply(const Axes& measured, const std::array<bool, 6>& active, bool rotation_valid) {
        auto result = measured;
        for (std::size_t axis = 1; axis < 6; ++axis) {
            if (!active[axis] || (axis >= 3 && !rotation_valid)) {
                initialized_[axis] = false; continue;
            }
            if (!initialized_[axis] || std::abs(measured[axis] - held_[axis]) > kTolerance) {
                held_[axis] = measured[axis]; initialized_[axis] = true;
            }
            result[axis] = held_[axis];
        }
        return result;
    }
private:
    // One quarter of a position point in a 0..100 script. This is a fixed
    // numerical tolerance, not learned anatomical noise or artistic motion.
    static constexpr double kTolerance = 0.0025;
    std::array<bool, 6> initialized_{};
    Axes held_;
};

} // namespace motion_bridge
