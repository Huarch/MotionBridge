#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <optional>

namespace motion_bridge {

// Observes a source cycle without needing producer timestamps. Hysteresis is
// used only to learn extrema and count cycles, never to release held movement.
// Consumers must blend/smooth generated motion when the learned bounds change.
class MovementCycle {
public:
    void reset() { *this = {}; }
    void update(double position) {
        if (!initialized_) {
            initialized_ = true; anchor_ = extremum_ = position; return;
        }
        if (direction_ == 0) {
            if (std::abs(position - anchor_) >= kTurnDistance) {
                direction_ = position > anchor_ ? 1 : -1; extremum_ = position;
            }
        } else if ((position - extremum_) * direction_ > 0) {
            extremum_ = position;
        } else if ((extremum_ - position) * direction_ >=
            std::max(kTurnDistance, 0.12 * (ready() ? span() : std::abs(extremum_ - anchor_)))) {
            // Qualify turns against the observed stroke, so a small backstep
            // inside a large stroke cannot replace its bounds or count a cycle.
            if (direction_ > 0) { high_ = extremum_; if (!low_) low_ = anchor_; }
            else { low_ = extremum_; if (!high_) high_ = anchor_; ++cycle_; }
            direction_ = -direction_; anchor_ = extremum_; extremum_ = position;
        }
        if (!ready()) return;
        // Expansion of the current stroke must not freeze phase at old bounds.
        if (direction_ > 0) high_ = std::max(*high_, extremum_);
        else low_ = std::min(*low_, extremum_);
        const auto fraction = normalized(position);
        phase_ = static_cast<double>(cycle_ % 8) + (direction_ > 0 ? fraction * 0.5 : 1.0 - fraction * 0.5);
    }
    [[nodiscard]] bool ready() const {
        return low_ && high_ && *high_ - *low_ >= 2.0 * kTurnDistance;
    }
    [[nodiscard]] double low() const { return low_.value_or(0.0); }
    [[nodiscard]] double span() const { return ready() ? *high_ - *low_ : 1.0; }
    [[nodiscard]] double normalized(double position) const {
        return std::clamp((position - low()) / span(), 0.0, 1.0);
    }
    [[nodiscard]] double phase() const { return phase_; }
    [[nodiscard]] std::uint64_t completed_cycles() const { return cycle_; }
private:
    static constexpr double kTurnDistance = 0.005;
    bool initialized_{};
    int direction_{};
    std::uint64_t cycle_{};
    double anchor_{}, extremum_{}, phase_{};
    std::optional<double> low_, high_;
};

} // namespace motion_bridge
