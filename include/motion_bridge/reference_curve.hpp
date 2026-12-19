#pragma once

#include "motion_bridge/types.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <vector>

namespace motion_bridge {

struct CurveLocalFrame {
    Vec3 point{};
    Vec3 tangent{};
    Vec3 right{};
    Vec3 forward{};
    std::size_t segment{};
};

struct CurveProjection {
    CurveLocalFrame frame{};
    double contact_arc{};
    double unclipped_axial{};
    double distance{};
    std::size_t segment{};
};

// Bounded piecewise-linear centerline with Rotation Minimizing Frame (RMF /
// parallel transport) local bases. A 2-point straight shaft is the 1-segment
// special case, preserving exact backward compatibility.
class ReferenceCurve {
public:
    struct Segment {
        Vec3 start{};
        Vec3 end{};
        Vec3 delta{};
        Vec3 tangent{};
        Vec3 right{};
        Vec3 forward{};
        double length{};
        double arc_start{};
        double arc_end{};
    };

    [[nodiscard]] static std::optional<ReferenceCurve> build(
        const std::vector<Vec3>& raw_points,
        Vec3 root_right_hint,
        std::optional<Vec3> single_segment_tangent_override = std::nullopt) {
        if (raw_points.size() < 2) return std::nullopt;
        for (const auto& p : raw_points) {
            if (!std::isfinite(p.x) || !std::isfinite(p.y) || !std::isfinite(p.z)) return std::nullopt;
        }
        std::vector<Vec3> pts;
        pts.reserve(raw_points.size());
        pts.push_back(raw_points.front());
        for (std::size_t i = 1; i < raw_points.size(); ++i) {
            if (mag(sub(raw_points[i], pts.back())) > 1e-6) pts.push_back(raw_points[i]);
        }
        if (pts.size() < 2) return std::nullopt;

        ReferenceCurve curve;
        curve.segments_.reserve(pts.size() - 1);
        double cumulative = 0.0;
        for (std::size_t i = 0; i + 1 < pts.size(); ++i) {
            const auto d = sub(pts[i + 1], pts[i]);
            const double len = mag(d);
            if (!std::isfinite(len) || len <= 1e-6) continue;
            auto t = scale(d, 1.0 / len);
            if (pts.size() == 2 && single_segment_tangent_override) {
                if (const auto overridden = unit(*single_segment_tangent_override)) t = *overridden;
            }
            Segment seg;
            seg.start = pts[i];
            seg.end = pts[i + 1];
            seg.delta = d;
            seg.tangent = t;
            seg.length = len;
            seg.arc_start = cumulative;
            cumulative += len;
            seg.arc_end = cumulative;
            curve.segments_.push_back(seg);
        }
        if (curve.segments_.empty() || !std::isfinite(cumulative) || cumulative <= 1e-5) return std::nullopt;
        curve.total_length_ = cumulative;

        // Initialize RMF at segment 0 from the declared body-plane right hint.
        auto r0 = unit(project_plane(root_right_hint, curve.segments_[0].tangent));
        if (!r0) {
            // Deterministic fallback perpendicular to T0 if hint is parallel.
            const Vec3 fallback = std::abs(curve.segments_[0].tangent.x) < 0.9 ? Vec3{1, 0, 0} : Vec3{0, 1, 0};
            r0 = unit(project_plane(fallback, curve.segments_[0].tangent));
        }
        if (!r0) return std::nullopt;
        auto f0 = unit(cross(*r0, curve.segments_[0].tangent));
        if (!f0) return std::nullopt;
        curve.segments_[0].right = *r0;
        curve.segments_[0].forward = *f0;

        // Parallel transport (Rotation Minimizing Frame) across consecutive segments.
        for (std::size_t i = 1; i < curve.segments_.size(); ++i) {
            const auto& prev = curve.segments_[i - 1];
            auto& cur = curve.segments_[i];
            const auto transported = parallel_transport(prev.right, prev.tangent, cur.tangent);
            auto r = unit(project_plane(transported, cur.tangent));
            if (!r) r = unit(project_plane(prev.right, cur.tangent));
            if (!r) return std::nullopt;
            auto f = unit(cross(*r, cur.tangent));
            if (!f) return std::nullopt;
            cur.right = *r;
            cur.forward = *f;
        }
        return curve;
    }

    [[nodiscard]] bool empty() const noexcept { return segments_.empty(); }
    [[nodiscard]] bool is_polyline() const noexcept { return segments_.size() > 1; }
    [[nodiscard]] double total_length() const noexcept { return total_length_; }
    [[nodiscard]] const std::vector<Segment>& segments() const noexcept { return segments_; }
    [[nodiscard]] Vec3 origin() const noexcept { return segments_.front().start; }
    [[nodiscard]] Vec3 tip() const noexcept { return segments_.back().end; }

    [[nodiscard]] Vec3 position_at(double arc) const {
        if (segments_.empty()) return {};
        const double clamped = std::clamp(arc, 0.0, total_length_);
        for (const auto& seg : segments_) {
            if (clamped <= seg.arc_end + 1e-12) {
                const double u = seg.length > 1e-9 ? std::clamp((clamped - seg.arc_start) / seg.length, 0.0, 1.0) : 0.0;
                return add(seg.start, scale(seg.delta, u));
            }
        }
        return segments_.back().end;
    }

    [[nodiscard]] CurveLocalFrame frame_at(double arc) const {
        const double s = std::clamp(arc, 0.0, total_length_);
        std::size_t idx = segments_.size() - 1;
        for (std::size_t i = 0; i < segments_.size(); ++i) {
            if (s <= segments_[i].arc_end + 1e-12) { idx = i; break; }
        }
        const auto& seg = segments_[idx];
        const double u = seg.length > 1e-9 ? std::clamp((s - seg.arc_start) / seg.length, 0.0, 1.0) : 0.0;
        const Vec3 pt = add(seg.start, scale(seg.delta, u));
        if (segments_.size() == 1) {
            return {pt, seg.tangent, seg.right, seg.forward, 0};
        }
        // Spatial tangent smoothing over a small local arc window (zero time lag).
        const double h = std::min(0.025, total_length_ * 0.12);
        const Vec3 p_minus = position_at(std::max(0.0, s - h));
        const Vec3 p_plus = position_at(std::min(total_length_, s + h));
        const Vec3 smooth_t = unit(sub(p_plus, p_minus)).value_or(seg.tangent);

        // Smooth RMF right vector across segment transitions without introducing twist.
        Vec3 blended_right = seg.right;
        if (u < 0.25 && idx > 0) {
            const double w = 0.5 + 2.0 * u; // 0.5 at node -> 1.0 at u=0.25
            blended_right = add(scale(segments_[idx - 1].right, 1.0 - w), scale(seg.right, w));
        } else if (u > 0.75 && idx + 1 < segments_.size()) {
            const double w = 0.5 + 2.0 * (1.0 - u); // 1.0 at u=0.75 -> 0.5 at node
            blended_right = add(scale(seg.right, w), scale(segments_[idx + 1].right, 1.0 - w));
        }
        const Vec3 r = unit(project_plane(blended_right, smooth_t)).value_or(seg.right);
        const Vec3 f = unit(cross(r, smooth_t)).value_or(seg.forward);
        return {pt, smooth_t, r, f, idx};
    }

    // Project a point onto the finite polyline with optional arc/tangent
    // continuity cost to prevent branch jumping on self-curving tentacles.
    [[nodiscard]] CurveProjection project_point(
        Vec3 q,
        double radius,
        std::optional<double> prev_arc = std::nullopt,
        std::optional<Vec3> prev_tangent = std::nullopt) const {
        const double r = std::max(radius, 0.01);
        const double sigma_s = std::max(0.06, r * 1.5);
        std::size_t best_idx = 0;
        double best_cost = std::numeric_limits<double>::infinity();
        double best_arc = 0.0;
        double best_dist = std::numeric_limits<double>::infinity();
        double best_raw_t = 0.0;

        for (std::size_t i = 0; i < segments_.size(); ++i) {
            const auto& seg = segments_[i];
            const Vec3 rel = sub(q, seg.start);
            const double raw_t = dot(rel, seg.tangent);
            const double clamped_t = std::clamp(raw_t, 0.0, seg.length);
            const Vec3 closest = add(seg.start, scale(seg.tangent, clamped_t));
            const double d = mag(sub(q, closest));
            const double arc = seg.arc_start + clamped_t;
            double cost = (d / r) * (d / r);
            if (prev_arc && segments_.size() > 1) {
                const double ds = (arc - *prev_arc) / sigma_s;
                cost += 0.25 * ds * ds;
                if (prev_tangent) {
                    cost += 0.15 * (1.0 - std::clamp(dot(seg.tangent, *prev_tangent), -1.0, 1.0));
                }
            }
            if (cost < best_cost) {
                best_cost = cost;
                best_idx = i;
                best_arc = arc;
                best_dist = d;
                best_raw_t = raw_t;
            }
        }

        double unclipped_axial = best_arc;
        if (best_idx == 0 && best_raw_t < 0.0) {
            unclipped_axial = best_raw_t;
        } else if (best_idx + 1 == segments_.size() && best_raw_t > segments_.back().length) {
            unclipped_axial = total_length_ + (best_raw_t - segments_.back().length);
        }
        return {frame_at(best_arc), best_arc, unclipped_axial, best_dist, best_idx};
    }

private:
    static Vec3 add(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
    static Vec3 sub(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
    static Vec3 scale(Vec3 v, double s) { return {v.x * s, v.y * s, v.z * s}; }
    static double dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    static Vec3 cross(Vec3 a, Vec3 b) {
        return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
    }
    static double mag(Vec3 v) { return std::hypot(v.x, v.y, v.z); }
    static std::optional<Vec3> unit(Vec3 v) {
        const double n = mag(v);
        return std::isfinite(n) && n > 1e-8 ? std::optional<Vec3>{scale(v, 1.0 / n)} : std::nullopt;
    }
    static Vec3 project_plane(Vec3 v, Vec3 n) {
        return sub(v, scale(n, dot(v, n)));
    }
    static Vec3 parallel_transport(Vec3 r, Vec3 t_prev, Vec3 t_next) {
        const Vec3 axis = cross(t_prev, t_next);
        const double sin_a = mag(axis);
        const double cos_a = std::clamp(dot(t_prev, t_next), -1.0, 1.0);
        if (sin_a <= 1e-8) return r;
        const Vec3 k = scale(axis, 1.0 / sin_a);
        // Rodrigues' rotation formula: r*cos + (k x r)*sin + k*(k.r)*(1 - cos)
        return add(add(scale(r, cos_a), scale(cross(k, r), sin_a)),
                   scale(k, dot(k, r) * (1.0 - cos_a)));
    }

    std::vector<Segment> segments_;
    double total_length_{};
};

} // namespace motion_bridge
