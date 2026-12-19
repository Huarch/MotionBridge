#include "skeleton_stream_input.hpp"

#include <QDateTime>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScopeGuard>

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include <unordered_set>

using namespace motion_bridge;

namespace {

constexpr qint64 kFreshFrameTimeoutMs = 1000;
constexpr qint64 kDiscoverySelectionWindowMs = 1250;
constexpr int kDiscoveryIntervalMs = 250;
constexpr qsizetype kMaximumLineBytes = 4 * 1024 * 1024;

std::optional<double> number(const QJsonValue& value) {
    return value.isDouble() ? std::optional<double>{value.toDouble()} : std::nullopt;
}

std::optional<Vec3> vec3(const QJsonValue& value) {
    const auto values = value.toArray();
    if (values.size() != 3) return std::nullopt;
    const auto x = number(values[0]); const auto y = number(values[1]); const auto z = number(values[2]);
    if (!x || !y || !z) return std::nullopt;
    return Vec3{*x, *y, *z};
}

std::optional<Quaternion> quaternion(const QJsonValue& value) {
    const auto values = value.toArray();
    if (values.size() != 4) return std::nullopt;
    const auto w = number(values[0]); const auto x = number(values[1]); const auto y = number(values[2]); const auto z = number(values[3]);
    if (!w || !x || !y || !z) return std::nullopt;
    return Quaternion{*w, *x, *y, *z};
}

Vec3 add_scaled(const Vec3 value, const Vec3 direction, const double scale) {
    return {value.x + direction.x * scale, value.y + direction.y * scale, value.z + direction.z * scale};
}

Vec3 rotate(const Quaternion value, const Vec3 vector) {
    const auto magnitude = std::sqrt(value.w * value.w + value.x * value.x + value.y * value.y + value.z * value.z);
    if (magnitude <= 1e-9) return vector;
    const auto w = value.w / magnitude;
    const auto x = value.x / magnitude;
    const auto y = value.y / magnitude;
    const auto z = value.z / magnitude;
    const auto tx = 2.0 * (y * vector.z - z * vector.y);
    const auto ty = 2.0 * (z * vector.x - x * vector.z);
    const auto tz = 2.0 * (x * vector.y - y * vector.x);
    return {
        vector.x + w * tx + (y * tz - z * ty),
        vector.y + w * ty + (z * tx - x * tz),
        vector.z + w * tz + (x * ty - y * tx),
    };
}

std::vector<std::string> contact_target_candidates(const QStringList& confirmed_bones) {
    // `contactBones` is emitted only by the Lua target contract, which was
    // resolved from the edition-specific unpacked skeleton catalog. No
    // game-specific name guessing is allowed in this bridge layer.
    std::vector<std::string> candidates;
    for (const auto& value : confirmed_bones) {
        const auto name = value.toStdString();
        if (!name.empty() && std::find(candidates.begin(), candidates.end(), name) == candidates.end()) {
            candidates.push_back(name);
        }
    }
    return candidates;
}

bool valid_driven_pose(const QJsonValue& value) {
    if(!value.isObject()) return false;
    const auto pose=value.toObject();
    for(const auto* key:{"rootBone","targetBone","upAxis","rightAxis"})
        if(!pose.value(key).isString()||pose.value(key).toString().trimmed().isEmpty()) return false;
    const auto valid_axis=[](const QString& name) {
        return name==u"+local_x"||name==u"-local_x"||name==u"+local_y"
            ||name==u"-local_y"||name==u"+local_z"||name==u"-local_z";
    };
    const auto up=pose.value("upAxis").toString(),right=pose.value("rightAxis").toString();
    return valid_axis(up)&&valid_axis(right)&&up.mid(1)!=right.mid(1)
        &&pose.value("rootBone").toString()!=pose.value("targetBone").toString();
}

std::optional<DrivenPoseFrame> driven_pose(const QJsonValue& value) {
    if(!valid_driven_pose(value)) return {};
    const auto pose=value.toObject();
    return DrivenPoseFrame{pose.value("rootBone").toString().trimmed().toStdString(),
        pose.value("targetBone").toString().trimmed().toStdString(),
        pose.value("upAxis").toString().toStdString(),pose.value("rightAxis").toString().toStdString()};
}

QString validate_target_frames(const QJsonValue& value) {
    if (!value.isArray()) return QStringLiteral("Invalid target frames");
    std::unordered_set<std::string> sources;
    for (const auto& raw_frame : value.toArray()) {
        if (!raw_frame.isObject()) return QStringLiteral("Invalid target frame");
        const auto surface = raw_frame.toObject();
        const auto mode = surface.value("mode").toString();
        if (mode != u"plane_normal" && mode != u"axis_tangent" && mode != u"plane_intersection" && mode != u"point" && mode != u"foot_surface" && mode != u"hand_surface")
            return QStringLiteral("Unknown target frame mode");
        for (const auto* field : {"translationMode", "contactSemantic", "orientationOriginBone", "orientationBone",
                "orientationUpAxis", "orientationRightAxis", "secondaryOriginBone", "originMode",
                "orientationLeftBone", "orientationRightBone", "contactInteriorBone"}) {
            if (surface.contains(field) && !surface.value(field).isString())
                return QStringLiteral("Invalid contact declaration type");
        }
        const auto translation = surface.value("translationMode").toString();
        if (!surface.value("contactInteriorBone").toString().trimmed().isEmpty()) {
            const auto semantic = surface.value("contactSemantic").toString();
            if ((semantic != u"vaginal_origin" && semantic != u"anal_origin" && semantic != u"mouth_origin")
                || (mode != u"plane_intersection" && mode != u"point" && translation != u"plane_intersection"))
                return QStringLiteral("Contact channel requires a declared entrance");
        }
        const auto origin_mode = surface.value("originMode").toString();
        if(mode==u"foot_surface" && ((surface.value("contactSemantic").toString()!=u"right_foot"
            &&surface.value("contactSemantic").toString()!=u"left_foot") || !origin_mode.isEmpty()
            || !surface.value("secondaryOriginBone").toString().isEmpty()))
            return QStringLiteral("Foot surface requires individual foot landmarks");
        if(mode==u"hand_surface" && ((surface.value("contactSemantic").toString()!=u"right_hand"
            &&surface.value("contactSemantic").toString()!=u"left_hand") || !origin_mode.isEmpty()
            || !surface.value("secondaryOriginBone").toString().isEmpty()))
            return QStringLiteral("Hand surface requires individual palm landmarks");
        if(surface.contains("contactSegments")) {
            const auto segments=surface.value("contactSegments");
            if(mode!=u"hand_surface" || !segments.isArray() || segments.toArray().size()>32)
                return QStringLiteral("Invalid finite hand segments");
            std::unordered_set<std::string> seen_segments;
            for(const auto& raw:segments.toArray()) {
                if(!raw.isArray() || raw.toArray().size()!=2) return QStringLiteral("Invalid hand segment bones");
                const auto pair=raw.toArray();
                auto a=pair[0].toString().trimmed().toStdString(),b=pair[1].toString().trimmed().toStdString();
                if(a.empty() || b.empty() || a==b) return QStringLiteral("Invalid hand segment bones");
                if(b<a) std::swap(a,b);
                if(!seen_segments.insert(std::to_string(a.size())+":"+a+b).second)
                    return QStringLiteral("Duplicate hand segment");
            }
        }
        if (!origin_mode.isEmpty() && origin_mode != u"bone" && origin_mode != u"lateral_midpoint")
            return QStringLiteral("Invalid contact origin mode");
        if (surface.contains("originOffsetMeters")) {
            const auto offset = vec3(surface.value("originOffsetMeters"));
            if (!offset || !std::isfinite(offset->x) || !std::isfinite(offset->y) || !std::isfinite(offset->z))
                return QStringLiteral("Invalid contact origin offset");
        }
        if (!translation.isEmpty() && translation != u"plane_intersection") return QStringLiteral("Unknown translation mode");
        const auto oriented_bone = surface.value("orientationBone").toString();
        const auto up = surface.value("orientationUpAxis").toString();
        const auto right = surface.value("orientationRightAxis").toString();
        const auto valid_axis = [](const QString& axis) {
            return axis == u"+local_x" || axis == u"-local_x" || axis == u"+local_y"
                || axis == u"-local_y" || axis == u"+local_z" || axis == u"-local_z";
        };
        if ((!oriented_bone.isEmpty() || !up.isEmpty() || !right.isEmpty())
            && (oriented_bone.trimmed().isEmpty() || !valid_axis(up) || !valid_axis(right) || up.mid(1) == right.mid(1)))
            return QStringLiteral("Invalid calibrated contact basis");
        if (surface.contains("l0MinMeters") || surface.contains("l0MaxMeters")) {
            const auto minimum = number(surface.value("l0MinMeters"));
            const auto maximum = number(surface.value("l0MaxMeters"));
            if (!minimum || !maximum || !std::isfinite(*minimum) || !std::isfinite(*maximum) || *maximum <= *minimum)
                return QStringLiteral("Invalid contact L0 calibration");
        }
        for (const auto* field : {"sourceBone", "originBone", "forwardBone", "leftBone", "rightBone"}) {
            if(mode==u"point"&&QString::fromLatin1(field)!=u"sourceBone"&&QString::fromLatin1(field)!=u"originBone") continue;
            if (surface.value(field).toString().trimmed().isEmpty()) return QStringLiteral("Invalid target frame bones");
        }
        if (!sources.insert(surface.value("sourceBone").toString().trimmed().toStdString()).second)
            return QStringLiteral("Duplicate contact source declaration");
    }
    return {};
}

std::vector<TargetContactFrame> target_contact_frames(const QJsonValue& value) {
    std::vector<TargetContactFrame> result;
    for (const auto& raw_value : value.toArray()) {
        const auto raw = raw_value.toObject();
        TargetContactFrame frame{
            raw.value("mode").toString().trimmed().toStdString(),
            raw.value("sourceBone").toString().trimmed().toStdString(),
            raw.value("originBone").toString().trimmed().toStdString(),
            raw.value("forwardBone").toString().trimmed().toStdString(),
            raw.value("leftBone").toString().trimmed().toStdString(),
            raw.value("rightBone").toString().trimmed().toStdString(),
            raw.value("translationMode").toString().trimmed().toStdString(),
            raw.value("contactSemantic").toString().trimmed().toStdString(),
            raw.value("orientationOriginBone").toString().trimmed().toStdString(),
            raw.value("orientationBone").toString().trimmed().toStdString(),
            raw.value("orientationUpAxis").toString().trimmed().toStdString(),
            raw.value("orientationRightAxis").toString().trimmed().toStdString(),
            raw.value("secondaryOriginBone").toString().trimmed().toStdString(),
            number(raw.value("l0MinMeters")),
            number(raw.value("l0MaxMeters")),
            raw.value("originMode").toString().trimmed().toStdString(),
            raw.value("orientationLeftBone").toString().trimmed().toStdString(),
            raw.value("orientationRightBone").toString().trimmed().toStdString(),
            vec3(raw.value("originOffsetMeters")).value_or(Vec3{}),
            raw.value("contactInteriorBone").toString().trimmed().toStdString(),
        };
        for(const auto& segment:raw.value("contactSegments").toArray()) {
            const auto pair=segment.toArray();
            frame.contact_segments.push_back({pair[0].toString().trimmed().toStdString(),pair[1].toString().trimmed().toStdString()});
        }
        // Both wire formats pass validate_target_frames first. In particular,
        // point contacts have no required orientation landmarks.
        result.push_back(std::move(frame));
    }
    return result;
}

void apply_geometry(MotionFrame& frame, const QJsonObject& geometry, const bool legacy_empty_axes_default = false) {
    const auto plane = geometry.value("referencePlane").toObject();
    if (!plane.value("centerBone").toString().isEmpty() && !plane.value("forwardBone").toString().isEmpty()
        && !plane.value("leftBone").toString().isEmpty() && !plane.value("rightBone").toString().isEmpty()) {
        frame.reference_plane = BodyReferencePlane{
            plane.value("mode").toString().toStdString(), plane.value("centerBone").toString().toStdString(),
            plane.value("forwardBone").toString().toStdString(), plane.value("leftBone").toString().toStdString(),
            plane.value("rightBone").toString().toStdString()};
    }
    if (geometry.contains("l0Normalization")) {
        const auto normalization = geometry.value("l0Normalization").toString();
        frame.l0_activity_window = normalization == u"activity_window";
        frame.l0_reference_length = normalization == u"reference_length"
            || (normalization.isEmpty() && !geometry.value("targetSemantic").toString().isEmpty());
    } else if (geometry.contains("targetSemantic")) {
        frame.l0_reference_length = !geometry.value("targetSemantic").toString().isEmpty();
    }
    const auto min = number(geometry.value("l0MinMeters"));
    const auto max = number(geometry.value("l0MaxMeters"));
    if (min && max && std::isfinite(*min) && std::isfinite(*max) && *max > *min) {
        frame.direct_l0_min_meters = *min;
        frame.direct_l0_max_meters = *max;
    }
    if (geometry.contains("l0Inverted")) frame.direct_l0_inverted = geometry.value("l0Inverted").toBool();
    const auto axes = geometry.value("outputAxes").toArray();
    if (geometry.contains("outputAxes") && (!legacy_empty_axes_default || !axes.isEmpty())) {
        frame.active_axes.fill(false);
        for (const auto& raw_axis : axes) {
            for (std::size_t index = 0; index < kAxisNames.size(); ++index) {
                if (raw_axis.toString() == QString::fromLatin1(kAxisNames[index])) frame.active_axes[index] = true;
            }
        }
    }
    const auto basis = geometry.value("targetBasis").toObject();
    if (!basis.isEmpty()) {
        frame.target_up_axis = basis.value("up").toString().toStdString();
        frame.target_right_axis = basis.value("right").toString().toStdString();
    }
}

void alias_contact_mapping(Participant& participant, const QJsonObject& mapping) {
    constexpr std::array<std::pair<const char*, const char*>, 4> names{{
        {"originBone", "Penis01"}, {"directionBone", "Penis02"},
        {"tipBone", "Penis09"}, {"supportBone", "M_Hips"}}};
    const auto source_bones = participant.bones;
    for (const auto& [field, alias] : names) {
        const auto source = mapping.value(field).toString().trimmed().toStdString();
        if (source.empty()) continue;
        const auto found = source_bones.find(source);
        if (found == source_bones.end()) continue;
        auto pose = found->second;
        pose.name = alias;
        participant.bones.insert_or_assign(alias, std::move(pose));
    }
}

void apply_axis_fallback(Participant& participant, const QJsonObject& geometry) {
    const auto fallback = geometry.value("axisFallback").toObject();
    if (fallback.value("mode").toString() != u"origin_local_x_reference_length") return;
    const auto length = fallback.value("lengthCm").toDouble() / 100.0;
    const auto origin = participant.bones.find("Penis01");
    if (origin == participant.bones.end() || length <= 1e-5) return;
    const auto axis = rotate(origin->second.rotation, {1.0, 0.0, 0.0});
    auto pose = origin->second;
    pose.position = add_scaled(origin->second.position, axis, length);
    pose.name = "Penis02";
    participant.bones.insert_or_assign("Penis02", pose);
    pose.name = "Penis09";
    participant.bones.insert_or_assign("Penis09", std::move(pose));
}

ContactCandidate contact_candidate(const QJsonObject& target) {
    return {target.value("bone").toString().trimmed().toStdString(),
        target.value("stableKey").toString().trimmed().toStdString(),
        target.value("participantTag").toString().trimmed().toStdString(),
        target.value("catalogId").toString().trimmed().toStdString()};
}

bool valid_counter(const QJsonValue& value) {
    if (!value.isDouble()) return false;
    const auto n = value.toDouble();
    return std::isfinite(n) && n >= 0 && n <= 9007199254740991.0 && std::floor(n) == n;
}

bool valid_capture_timing(const QJsonObject& packet) {
    if (packet.contains("nominalIntervalUs") && (!valid_counter(packet.value("nominalIntervalUs"))
        || packet.value("nominalIntervalUs").toDouble() <= 0)) return false;
    if (packet.contains("captureMonotonicUs") != packet.contains("captureClockKind")) return false;
    return !packet.contains("captureMonotonicUs") || (valid_counter(packet.value("captureMonotonicUs"))
        && packet.value("captureClockKind").isString() && !packet.value("captureClockKind").toString().trimmed().isEmpty());
}

void read_capture_timing(MotionFrame& frame, const QJsonObject& packet) {
    if (packet.contains("nominalIntervalUs")) frame.nominal_interval_us = packet.value("nominalIntervalUs").toVariant().toLongLong();
    if (packet.contains("captureMonotonicUs")) {
        frame.capture_monotonic_us = packet.value("captureMonotonicUs").toVariant().toLongLong();
        frame.capture_clock_kind = packet.value("captureClockKind").toString().toStdString();
    } else if (frame.nominal_interval_us) {
        const auto milliseconds = packet.value("timestampMs").toVariant().toLongLong();
        if (milliseconds >= 0 && milliseconds <= 9007199254740LL) {
            frame.capture_monotonic_us = milliseconds * 1000;
            frame.capture_clock_kind = "nominal_sampling";
        }
    }
}

bool same_capture_timing(const MotionFrame& left, const MotionFrame& right) {
    return left.capture_monotonic_us == right.capture_monotonic_us
        && left.capture_clock_kind == right.capture_clock_kind && left.nominal_interval_us == right.nominal_interval_us;
}

bool valid_axis(const QString& axis) {
    return axis == u"+local_x" || axis == u"-local_x" || axis == u"+local_y"
        || axis == u"-local_y" || axis == u"+local_z" || axis == u"-local_z";
}

bool valid_geometry(const QJsonObject& geometry) {
    if (geometry.contains("l0Normalization")) {
        const auto normalization = geometry.value("l0Normalization").toString();
        if (normalization != u"activity_window" && normalization != u"reference_length"
            && normalization != u"generic") return false;
    }
    if (geometry.contains("l0MinMeters") != geometry.contains("l0MaxMeters")) return false;
    if (geometry.contains("l0MinMeters")) {
        const auto min = number(geometry.value("l0MinMeters"));
        const auto max = number(geometry.value("l0MaxMeters"));
        if (!min || !max || !std::isfinite(*min) || !std::isfinite(*max) || *max <= *min) return false;
    }
    if (geometry.contains("l0Inverted") && !geometry.value("l0Inverted").isBool()) return false;
    if (geometry.contains("referencePlane")) {
        if (!geometry.value("referencePlane").isObject()) return false;
        const auto plane = geometry.value("referencePlane").toObject();
        for (const auto* name : {"centerBone", "forwardBone", "leftBone", "rightBone"}) {
            if (plane.value(name).toString().trimmed().isEmpty()) return false;
        }
    }
    if (geometry.contains("outputAxes")) {
        if (!geometry.value("outputAxes").isArray()) return false;
        std::unordered_set<std::string> seen;
        for (const auto& raw : geometry.value("outputAxes").toArray()) {
            const auto axis = raw.toString().toStdString();
            if (std::find_if(kAxisNames.begin(), kAxisNames.end(), [&axis](const char* name) { return axis == name; })
                    == kAxisNames.end() || !seen.insert(axis).second) return false;
        }
    }
    if (geometry.contains("targetBasis")) {
        if (!geometry.value("targetBasis").isObject()) return false;
        const auto basis = geometry.value("targetBasis").toObject();
        for (const auto* name : {"up", "right"}) {
            if (basis.contains(name) && !valid_axis(basis.value(name).toString())) return false;
        }
    }
    if (geometry.contains("axisFallback") && !geometry.value("axisFallback").isNull()) {
        if (!geometry.value("axisFallback").isObject()) return false;
        const auto fallback = geometry.value("axisFallback").toObject();
        if (fallback.value("mode").toString() != u"origin_local_x_reference_length"
            || !fallback.value("lengthCm").isDouble() || fallback.value("lengthCm").toDouble() <= 0)
            return false;
    }
    return true;
}

bool valid_reference_frames(const QJsonValue& value, bool native = false) {
    if (!value.isArray() || value.toArray().size()>32) return false;
    for (const auto& raw:value.toArray()) {
        if (!raw.isObject()) return false;
        const auto object=raw.toObject();
        if(object.contains("referenceTipOffsetMeters")
            && (!vec3(object.value("referenceTipOffsetMeters"))
                || !vec3(object.value("referenceTipPositionMeters")))) return false;
        if(object.contains("referenceTipPositionMeters")
            && !vec3(object.value("referenceTipPositionMeters"))) return false;
        for (const auto* scale_field : {"referenceRadiusMeters", "referenceAxialSpanMeters", "referenceLateralSpanMeters"}) {
            if (object.contains(scale_field)) {
                const auto v = number(object.value(scale_field));
                if (!v || *v <= 0.0) return false;
            }
        }
        if (object.contains("referenceId") && !object.value("referenceId").isString()) return false;
        if (object.contains("referenceChainBones")) {
            if (!object.value("referenceChainBones").isArray()) return false;
            const auto arr = object.value("referenceChainBones").toArray();
            if (arr.size() < 2 || arr.size() > 8) return false;
            QString prev;
            for (const auto& item : arr) {
                const auto name = item.toString().trimmed();
                if (name.isEmpty() || name == prev) return false;
                prev = name;
            }
        }
        for (const auto* field:{"referenceOriginBone","referenceDirectionBone","referenceTipBone","referenceSupportBone"})
            if (object.value(field).toString().trimmed().isEmpty()) return false;
        auto geometry = object;
        const auto basis = object.value("targetBasis").toObject();
        if (native) {
            // UE4SS serializes absent optional geometry as fixed placeholders.
            if (number(object.value("l0MinMeters")) == 0.0 && number(object.value("l0MaxMeters")) == 0.0) {
                geometry.remove("l0MinMeters");
                geometry.remove("l0MaxMeters");
            }
            if (basis.value("up") == QJsonValue("") && basis.value("right") == QJsonValue(""))
                geometry.remove("targetBasis");
            const auto plane = object.value("referencePlane").toObject();
            if (plane.value("centerBone") == QJsonValue("") && plane.value("forwardBone") == QJsonValue("") &&
                plane.value("leftBone") == QJsonValue("") && plane.value("rightBone") == QJsonValue(""))
                geometry.remove("referencePlane");
        }
        if (!valid_geometry(geometry)) return false;
        const auto up = basis.value("up").toString(), right = basis.value("right").toString();
        if (!up.isEmpty() && up.mid(1) == right.mid(1)) return false;
    }
    return true;
}

std::vector<ReferenceContactFrame> reference_contact_frames(const QJsonValue& value) {
    std::vector<ReferenceContactFrame> result;
    for(const auto& raw:value.toArray()) {
        const auto object=raw.toObject();
        ReferenceContactFrame spec;
        spec.origin_bone=object.value("referenceOriginBone").toString().toStdString();
        spec.direction_bone=object.value("referenceDirectionBone").toString().toStdString();
        spec.tip_bone=object.value("referenceTipBone").toString().toStdString();
        spec.support_bone=object.value("referenceSupportBone").toString().toStdString();
        spec.tip_position_meters=vec3(object.value("referenceTipPositionMeters"));
        if (const auto v = number(object.value("referenceRadiusMeters")); v && *v > 0.0) spec.radius_meters = *v;
        if (const auto v = number(object.value("referenceAxialSpanMeters")); v && *v > 0.0) spec.axial_span_meters = *v;
        if (const auto v = number(object.value("referenceLateralSpanMeters")); v && *v > 0.0) spec.lateral_span_meters = *v;
        if (object.value("referenceId").isString()) spec.reference_id = object.value("referenceId").toString().trimmed().toStdString();
        if (object.value("referenceChainBones").isArray()) {
            const auto arr = object.value("referenceChainBones").toArray();
            spec.chain_bones.reserve(static_cast<std::size_t>(arr.size()));
            for (const auto& item : arr) spec.chain_bones.push_back(item.toString().trimmed().toStdString());
        }
        MotionFrame geometry;apply_geometry(geometry,object);
        spec.plane=geometry.reference_plane;spec.active_axes=geometry.active_axes;spec.activity_window=geometry.l0_activity_window;
        if (object.contains("l0Normalization")) spec.reference_length=geometry.l0_reference_length;
        spec.l0_min_meters=geometry.direct_l0_min_meters;
        spec.l0_max_meters=geometry.direct_l0_max_meters;
        if (object.contains("l0Inverted")) spec.l0_inverted=geometry.direct_l0_inverted;
        spec.target_up_axis=geometry.target_up_axis;
        spec.target_right_axis=geometry.target_right_axis;
        const auto fallback=object.value("axisFallback").toObject();
        if(fallback.value("mode").toString()==u"origin_local_x_reference_length") spec.fallback_length_meters=fallback.value("lengthCm").toDouble()/100;
        result.push_back(std::move(spec));
    }
    return result;
}

QString validate_public_packet(const QJsonObject& packet) {
    if(packet.contains("contactSelection")&&packet.value("contactSelection").toString()!=u"all") return QStringLiteral("Invalid contact selection");
    if(packet.value("contactSelection").toString()==u"all"&&!packet.value("contactPairs").toArray().isEmpty()) return QStringLiteral("All-contact streams cannot include action-specific pairs");
    if (packet.value("gameId").toString().trimmed().isEmpty()) return QStringLiteral("Missing gameId");
    if (!valid_counter(packet.value("sequence")) || !valid_counter(packet.value("monotonicUs")))
        return QStringLiteral("Invalid frame counter or time");
    if (packet.contains("nominalIntervalUs") && (!valid_counter(packet.value("nominalIntervalUs"))
        || packet.value("nominalIntervalUs").toDouble() <= 0)) return QStringLiteral("Invalid nominal sample interval");
    if (!packet.value("action").isObject() || !packet.value("action").toObject().value("active").isBool())
        return QStringLiteral("Invalid action state");
    const auto action = packet.value("action").toObject();
    if (action.contains("phase") && !action.value("phase").isString()) return QStringLiteral("Invalid action phase");
    if (packet.contains("state")) {
        const auto state = packet.value("state").toString();
        if (state != u"active" && state != u"inactive" && state != u"waiting"
            && state != u"stopped" && state != u"error") return QStringLiteral("Unknown lifecycle state");
        if (packet.value("action").toObject().value("active").toBool() != (state == u"active"))
            return QStringLiteral("Conflicting lifecycle state");
    }
    if (!packet.value("participants").isArray()) return QStringLiteral("Missing participants");
    if (packet.contains("directGeometry") && (!packet.value("directGeometry").isObject()
        || !valid_geometry(packet.value("directGeometry").toObject()))) return QStringLiteral("Invalid direct geometry");
    if (packet.contains("requiredCapabilities") && !packet.value("requiredCapabilities").isArray())
        return QStringLiteral("Invalid required capabilities");
    if (packet.contains("contactPairs") && !packet.value("contactPairs").isArray())
        return QStringLiteral("Invalid contact pairs");
    if (packet.contains("contactMapping") && !packet.value("contactMapping").isObject())
        return QStringLiteral("Invalid contact mapping");
    const auto mapping = packet.value("contactMapping").toObject();
    for (const auto* field : {"originBone", "directionBone", "tipBone", "supportBone", "targetBone"}) {
        if (mapping.contains(field) && mapping.value(field).toString().trimmed().isEmpty())
            return QStringLiteral("Invalid contact mapping bone");
    }
    if (packet.contains("contactBones")) {
        if (!packet.value("contactBones").isArray()) return QStringLiteral("Invalid contact bones");
        for (const auto& raw : packet.value("contactBones").toArray()) {
            if (raw.toString().trimmed().isEmpty()) return QStringLiteral("Invalid contact bone");
        }
    }
    const auto participants = packet.value("participants").toArray();
    if (participants.size() > 64) return QStringLiteral("Too many participants");
    std::unordered_set<std::string> seen_participants;
    for (const auto& raw : participants) {
        if (!raw.isObject()) return QStringLiteral("Invalid participant");
        const auto participant = raw.toObject();
        if (participant.contains("referenceFrames")&&!valid_reference_frames(participant.value("referenceFrames"))) return QStringLiteral("Invalid reference frames");
        if (participant.contains("drivenPose")&&!valid_driven_pose(participant.value("drivenPose"))) return QStringLiteral("Invalid Driven pose");
        for (const auto* field : {"role", "skeletonId", "participantTag", "participantSlot", "catalogId"}) {
            if (participant.contains(field) && !participant.value(field).isString())
                return QStringLiteral("Invalid participant metadata");
        }
        const auto key = participant.value("stableKey").toString().trimmed().toStdString();
        if (key.empty() || !seen_participants.insert(key).second || !participant.value("bones").isArray())
            return QStringLiteral("Invalid participant identity or bones");
        const auto bones = participant.value("bones").toArray();
        if (bones.size() > 512) return QStringLiteral("Too many bones");
        std::unordered_set<std::string> seen_bones;
        for (const auto& raw_bone : bones) {
            if (!raw_bone.isObject()) return QStringLiteral("Invalid bone");
            const auto bone = raw_bone.toObject();
            const auto name = bone.value("name").toString().trimmed().toStdString();
            const auto position = vec3(bone.value("pos"));
            const auto rotation = quaternion(bone.value("rot"));
            if (name.empty() || !seen_bones.insert(name).second || !position || !rotation)
                return QStringLiteral("Invalid or duplicate bone");
            if (!std::isfinite(position->x) || !std::isfinite(position->y) || !std::isfinite(position->z))
                return QStringLiteral("Invalid bone position");
            const auto norm2 = rotation->w * rotation->w + rotation->x * rotation->x
                + rotation->y * rotation->y + rotation->z * rotation->z;
            if (!std::isfinite(norm2) || norm2 < 1e-12 || std::abs(norm2 - 1.0) > 0.02)
                return QStringLiteral("Invalid bone rotation");
        }
        if (participant.contains("targetFrames")) {
            const auto error = validate_target_frames(participant.value("targetFrames"));
            if (!error.isEmpty()) return error;
        }
    }
    for (const auto& raw_pair : packet.value("contactPairs").toArray()) {
        if (!raw_pair.isObject()) return QStringLiteral("Invalid contact pair");
        const auto pair = raw_pair.toObject();
        if (!pair.value("reference").isObject() || !pair.value("target").isObject())
            return QStringLiteral("Invalid contact pair identity");
        const auto reference = pair.value("reference").toObject();
        const auto target = pair.value("target").toObject();
        for (const auto* field : {"stableKey", "participantSlot"}) {
            if (reference.contains(field) && !reference.value(field).isString())
                return QStringLiteral("Invalid reference identity");
        }
        for (const auto* field : {"stableKey", "participantTag", "catalogId", "semantic"}) {
            if (target.contains(field) && !target.value(field).isString())
                return QStringLiteral("Invalid target identity");
        }
        if (reference.value("stableKey").toString().trimmed().isEmpty()
            && reference.value("participantSlot").toString().trimmed().isEmpty())
            return QStringLiteral("Missing reference identity");
        const auto key = reference.value("stableKey").toString().trimmed();
        const auto slot = reference.value("participantSlot").toString().trimmed();
        const auto matching_reference = std::any_of(participants.begin(), participants.end(), [&](const QJsonValue& raw) {
            const auto participant = raw.toObject();
            return (key.isEmpty() || participant.value("stableKey").toString() == key)
                && (slot.isEmpty() || participant.value("participantSlot").toString() == slot);
        });
        if (!matching_reference) return QStringLiteral("Unresolved reference identity");
        if (target.value("bone").toString().trimmed().isEmpty()) return QStringLiteral("Missing target bone");
    }
    return {};
}

} // namespace

SkeletonStreamInput::SkeletonStreamInput(QObject* parent) : QObject(parent) {
    watcher_ = new QFileSystemWatcher(this);
    stream_file_ = new QFile(this);
    pipe_server_ = new QLocalServer(this);
    poll_timer_ = new QTimer(this);
    poll_timer_->setInterval(20);
    coalesce_timer_ = new QTimer(this);
    coalesce_timer_->setSingleShot(true);
    coalesce_timer_->setInterval(1);
    discovery_timer_ = new QTimer(this);
    discovery_timer_->setInterval(kDiscoveryIntervalMs);
    connect(watcher_, &QFileSystemWatcher::fileChanged, this, &SkeletonStreamInput::read_appended);
    connect(watcher_, &QFileSystemWatcher::directoryChanged, this, &SkeletonStreamInput::read_appended);
    connect(poll_timer_, &QTimer::timeout, this, &SkeletonStreamInput::read_appended);
    connect(coalesce_timer_, &QTimer::timeout, this, &SkeletonStreamInput::emit_pending_frame);
    connect(discovery_timer_, &QTimer::timeout, this, &SkeletonStreamInput::discover_streams);
    connect(pipe_server_, &QLocalServer::newConnection, this, &SkeletonStreamInput::accept_pipe_client);
}

void SkeletonStreamInput::set_pipe_name(const QString& name) {
    const auto trimmed = name.trimmed();
    if (pipe_name_ == trimmed) return;
    pipe_name_ = trimmed;
    if (pipe_client_ != nullptr) {
        pipe_client_->disconnect(this);
        pipe_client_->close();
        pipe_client_->deleteLater();
        pipe_client_ = nullptr;
    }
    if (pipe_server_->isListening()) {
        pipe_server_->close();
        start_pipe_server();
    }
}

void SkeletonStreamInput::start_pipe_server() {
    if (pipe_name_.isEmpty() || pipe_server_->isListening()) return;
    QLocalServer::removeServer(pipe_name_);
    pipe_server_->listen(pipe_name_);
}

void SkeletonStreamInput::accept_pipe_client() {
    while (pipe_server_->hasPendingConnections()) {
        auto* client = pipe_server_->nextPendingConnection();
        if (client == nullptr) continue;
        if (pipe_client_ != nullptr) {
            pipe_client_->disconnect(this);
            pipe_client_->close();
            pipe_client_->deleteLater();
        }
        pipe_client_ = client;
        pipe_partial_line_.clear();
        pipe_discarding_oversized_line_ = false;
        reset_pending_frame();
        connect(pipe_client_, &QLocalSocket::readyRead, this, &SkeletonStreamInput::read_pipe_data);
        connect(pipe_client_, &QLocalSocket::disconnected, this, &SkeletonStreamInput::handle_pipe_disconnected);
        if (pipe_client_->bytesAvailable() > 0) read_pipe_data();
    }
}

void SkeletonStreamInput::read_pipe_data() {
    if (pipe_client_ == nullptr) return;
    const auto chunk = pipe_client_->readAll();
    if (chunk.isEmpty()) return;
    qsizetype cursor = 0;
    while (cursor < chunk.size()) {
        const auto newline = chunk.indexOf('\n', cursor);
        if (newline < 0) {
            const auto remaining = chunk.size() - cursor;
            if (!pipe_discarding_oversized_line_) {
                if (pipe_partial_line_.size() + remaining > kMaximumLineBytes) {
                    pipe_partial_line_.clear();
                    pipe_discarding_oversized_line_ = true;
                } else {
                    pipe_partial_line_.append(chunk.constData() + cursor, remaining);
                }
            }
            break;
        }
        const auto segment_len = newline - cursor;
        if (pipe_discarding_oversized_line_) {
            pipe_discarding_oversized_line_ = false;
        } else if (pipe_partial_line_.size() + segment_len <= kMaximumLineBytes) {
            pipe_partial_line_.append(chunk.constData() + cursor, segment_len);
            consume_line(pipe_partial_line_);
            pipe_partial_line_.clear();
        } else {
            pipe_partial_line_.clear();
        }
        cursor = newline + 1;
    }
    publish_freshness();
}

void SkeletonStreamInput::handle_pipe_disconnected() {
    if (pipe_client_ == nullptr) return;
    pipe_client_->deleteLater();
    pipe_client_ = nullptr;
    pipe_partial_line_.clear();
    pipe_discarding_oversized_line_ = false;
    reset_pending_frame();
    publish_freshness();
}

void SkeletonStreamInput::set_spool_path(const QString& path) {
    if (spool_path_ == path) return;
    if (!watcher_->files().isEmpty()) watcher_->removePaths(watcher_->files());
    if (!watcher_->directories().isEmpty()) watcher_->removePaths(watcher_->directories());
    spool_path_ = QDir::cleanPath(path);
    if (stream_file_->isOpen()) stream_file_->close();
    stream_file_->setFileName(spool_path_);
    offset_ = 0;
    partial_line_.clear();
    spool_head_fingerprint_.clear();
    discarding_oversized_line_ = false;
    target_selector_.reset();
    reset_pending_frame();
    current_session_id_.clear();
    last_published_sequence_.reset();
    initial_sync_pending_ = true;
    valid_frame_seen_ = false;
    valid_frame_timer_.invalidate();
    connection_known_ = false;
    watch_current_path();
    emit active_spool_path_changed(spool_path_);
}

void SkeletonStreamInput::set_discovery_root(const QString& path) {
    const auto normalized = QDir::cleanPath(path);
    if (discovery_root_ == normalized) return;
    discovery_root_ = normalized;
    discover_streams();
}

void SkeletonStreamInput::set_auto_discovery(const bool enabled) {
    if (auto_discovery_ == enabled) return;
    auto_discovery_ = enabled;
    if (auto_discovery_) {
        discover_streams();
        if (!discovery_timer_->isActive()) discovery_timer_->start();
    } else {
        discovery_timer_->stop();
    }
}

QString SkeletonStreamInput::spool_path() const { return spool_path_; }

void SkeletonStreamInput::start() {
    start_pipe_server();
    if (auto_discovery_) {
        discover_streams();
        if (!discovery_timer_->isActive()) discovery_timer_->start();
    }
    watch_current_path();
    if (initial_sync_pending_) {
        const QFileInfo info(spool_path_);
        if (info.exists()) {
            // An existing spool may contain many minutes of history. Real-time
            // startup begins at its current end; only newly appended frames are
            // useful and this prevents thousands of stale UI updates at launch.
            offset_ = info.size();
            partial_line_.clear();
            initial_sync_pending_ = false;
        }
    }
    read_appended();
    if (!poll_timer_->isActive()) poll_timer_->start();
}

void SkeletonStreamInput::stop() {
    if (poll_timer_) poll_timer_->stop();
    if (coalesce_timer_) coalesce_timer_->stop();
    if (discovery_timer_) discovery_timer_->stop();
    if (watcher_) {
        const auto files = watcher_->files();
        if (!files.isEmpty()) watcher_->removePaths(files);
        const auto dirs = watcher_->directories();
        if (!dirs.isEmpty()) watcher_->removePaths(dirs);
    }
    if (pipe_client_) {
        pipe_client_->abort();
        pipe_client_->deleteLater();
        pipe_client_ = nullptr;
    }
    if (pipe_server_) pipe_server_->close();
    if (stream_file_ && stream_file_->isOpen()) stream_file_->close();
}

void SkeletonStreamInput::discover_streams() {
    if (!auto_discovery_ || discovery_root_.isEmpty()) return;
    const QDir root(discovery_root_);
    if (!root.exists()) return;

    const auto now = QDateTime::currentDateTimeUtc();
    QFileInfo newest;
    QDirIterator it(discovery_root_, {QStringLiteral("*.ndjson")}, QDir::Files,
                    QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QFileInfo candidate(it.next());
        if (candidate.lastModified().toUTC().msecsTo(now) > kDiscoverySelectionWindowMs) continue;
        QFile probe(candidate.absoluteFilePath());
        if (!probe.open(QIODevice::ReadOnly)) continue;
        const auto first_line = probe.readLine(kMaximumLineBytes + 1);
        if (first_line.size() > kMaximumLineBytes || !first_line.endsWith('\n')) continue;
        const auto first_packet = QJsonDocument::fromJson(first_line).object();
        const auto kind = first_packet.value("type").toString();
        const auto public_frame = first_packet.value("schema").toString() == u"motion-frame/v1";
        const auto legacy_bones = kind == u"skeleton_binary"
            && (first_packet.value("schema").toString().isEmpty()
                || first_packet.value("schema").toString() == u"fallen-doll-ue-world-v1");
        const auto lifecycle = kind == u"skeleton_frame_end"
            && !first_packet.value("sessionId").toString().isEmpty()
            && valid_counter(first_packet.value("frameSequence"))
            && first_packet.value("participantCount").toInt(-1) == 0;
        if (!public_frame && !legacy_bones && !lifecycle) continue;
        if (!newest.exists() || candidate.lastModified() > newest.lastModified()
            || (candidate.lastModified() == newest.lastModified()
                && candidate.absoluteFilePath() < newest.absoluteFilePath())) {
            newest = candidate;
        }
    }
    if (newest.exists() && newest.absoluteFilePath() != spool_path_) {
        set_spool_path(newest.absoluteFilePath());
    }
}

void SkeletonStreamInput::watch_current_path() {
    if (spool_path_.isEmpty()) return;
    const QFileInfo info(spool_path_);
    const auto directory = info.absolutePath();
    if (QFileInfo::exists(directory) && !watcher_->directories().contains(directory)) watcher_->addPath(directory);
    if (info.exists() && !watcher_->files().contains(spool_path_)) watcher_->addPath(spool_path_);
}

void SkeletonStreamInput::read_appended() {
    if (pipe_client_ != nullptr && pipe_client_->state() == QLocalSocket::ConnectedState) {
        publish_freshness();
        return;
    }
    watch_current_path();
    if (!QFileInfo::exists(spool_path_)) {
        if (stream_file_->isOpen()) stream_file_->close();
        publish_connection(false, tr("Waiting for motion stream"));
        return;
    }
    if (!stream_file_->isOpen()) {
        stream_file_->setFileName(spool_path_);
        if (!stream_file_->open(QIODevice::ReadOnly)) {
            publish_connection(false, tr("Cannot read bone stream"));
            return;
        }
    }
    // Keep the cursor/session, but release the Windows file handle between
    // polls. A persistent read handle prevents the next game from replacing
    // the shared spool and can retain buffered data from the previous writer.
    const auto close_stream = qScopeGuard([this] { stream_file_->close(); });
    if (stream_file_->size() < offset_) {
        offset_ = 0;
        partial_line_.clear();
        discarding_oversized_line_ = false;
        reset_pending_frame();
        target_selector_.reset();
        current_session_id_.clear();
        last_published_sequence_.reset();
        spool_head_fingerprint_.clear();
    }
    if (stream_file_->seek(0)) {
        const auto head = stream_file_->readLine(kMaximumLineBytes + 1);
        if (head.endsWith('\n') && !spool_head_fingerprint_.isEmpty()
            && head != spool_head_fingerprint_) {
            offset_ = 0;
            partial_line_.clear();
            discarding_oversized_line_ = false;
            reset_pending_frame();
            target_selector_.reset();
            current_session_id_.clear();
            last_published_sequence_.reset();
        }
        if (head.endsWith('\n')) spool_head_fingerprint_ = head;
    }
    if (!stream_file_->seek(offset_)) return;
    while (!stream_file_->atEnd()) {
        const auto chunk = stream_file_->read(64 * 1024);
        if (chunk.isEmpty()) break;
        for (const auto byte : chunk) {
            if (byte == '\n') {
                if (!discarding_oversized_line_) consume_line(partial_line_);
                partial_line_.clear();
                discarding_oversized_line_ = false;
            } else if (!discarding_oversized_line_) {
                if (partial_line_.size() >= kMaximumLineBytes) {
                    partial_line_.clear();
                    discarding_oversized_line_ = true;
                    validation_error_ = tr("Motion frame exceeds input size limit");
                } else {
                    partial_line_.append(byte);
                }
            }
        }
    }
    offset_ = stream_file_->pos();
    publish_freshness();
}

void SkeletonStreamInput::set_reference_participant(const QString& reference) {
    const auto next_reference = reference.trimmed().toStdString();
    if (preferred_reference_participant_ == next_reference) return;
    preferred_reference_participant_ = next_reference;
    target_selector_.reset();
}

void SkeletonStreamInput::record_valid_frame(const MotionFrame& frame) {
    validation_error_.clear();
    valid_frame_timer_.restart();
    valid_frame_seen_ = true;
    last_frame_detail_ = tr("Motion stream connected");
    if (!frame.edition.empty()) last_frame_detail_ += " · " + QString::fromStdString(frame.edition);
    if (!frame.state.empty() && frame.state != "active") {
        last_frame_detail_ += " · " + QString::fromStdString(frame.state);
        if (!frame.reason.empty()) last_frame_detail_ += " (" + QString::fromStdString(frame.reason) + ")";
    }
    publish_connection(true, last_frame_detail_);
}

void SkeletonStreamInput::publish_freshness() {
    if (!validation_error_.isEmpty()) {
        publish_connection(false, validation_error_);
        return;
    }
    const auto fresh = valid_frame_seen_ && valid_frame_timer_.isValid()
        && valid_frame_timer_.elapsed() <= kFreshFrameTimeoutMs;
    publish_connection(fresh, fresh ? last_frame_detail_
                                   : tr("Waiting for fresh motion frames"));
}

void SkeletonStreamInput::publish_connection(const bool connected, const QString& detail) {
    if (connection_known_ && connected_ == connected && connection_detail_ == detail) return;
    connection_known_ = true;
    connected_ = connected;
    connection_detail_ = detail;
    emit connection_changed(connected, detail);
}

void SkeletonStreamInput::consume_line(const QByteArray& line) {
    const auto document = QJsonDocument::fromJson(line);
    if (!document.isObject()) return;
    const auto packet = document.object();
    const auto previous_capture_status = capture_.status();
    capture_.consume(line, packet);
    if (previous_capture_status != capture_.status()) emit development_capture_status(capture_.status());
    if (packet.value("schema").toString() == u"motion-frame/v1") {
        consume_motion_frame(packet);
        return;
    }
    const auto declared_schema = packet.value("schema").toString();
    if (declared_schema.startsWith(u"motion-frame/") && declared_schema != u"motion-frame/v1") {
        validation_error_ = tr("Unsupported motion schema: ") + declared_schema;
        publish_connection(false, validation_error_);
        return;
    }
    if (packet.value("type").toString() == u"skeleton_frame_end") {
        consume_frame_end(packet);
        return;
    }
    if (packet.value("type").toString() != u"skeleton_binary") return;
    const auto wire_schema = packet.value("schema").toString();
    if (!wire_schema.isEmpty() && wire_schema != u"fallen-doll-ue-world-v1") {
        validation_error_ = tr("Unsupported motion schema: ") + wire_schema;
        publish_connection(false, validation_error_);
        return;
    }
    const auto timestamp = packet.value("timestampMs").toVariant().toLongLong();
    if (timestamp <= 0) return;
    if (!valid_capture_timing(packet)) {
        validation_error_ = tr("Invalid capture timing");
        publish_connection(false, validation_error_);
        return;
    }
    const auto trailer = packet.value("trailer").toObject();
    if (trailer.contains("referenceFrames")&&!valid_reference_frames(trailer.value("referenceFrames"), true)) {reset_pending_frame();return;}
    if (trailer.contains("drivenPose")&&!valid_driven_pose(trailer.value("drivenPose"))) {reset_pending_frame();return;}
    if (trailer.contains("contactSelection")&&trailer.value("contactSelection").toString()!=u"all") {reset_pending_frame();return;}
    if (trailer.value("contactSelection").toString()==u"all"&&!trailer.value("contactPairs").toArray().isEmpty()) {reset_pending_frame();return;}
    if (trailer.contains("hanimePhase") && !trailer.value("hanimePhase").isString()) { reset_pending_frame(); return; }
    if (trailer.contains("targetFrames") && !trailer.value("targetFrames").isNull()) {
        const auto error = validate_target_frames(trailer.value("targetFrames"));
        if (!error.isEmpty()) {
            validation_error_ = error;
            publish_connection(false, validation_error_);
            return;
        }
    }
    const auto session_id = packet.value("sessionId").toString();
    const auto frame_sequence = packet.value("frameSequence").toVariant().toLongLong();
    const auto explicit_boundary = !session_id.isEmpty() && packet.value("frameSequence").isDouble()
        && packet.value("frameParticipantCount").isDouble();
    if (explicit_boundary && (!valid_counter(packet.value("frameSequence"))
        || !valid_counter(packet.value("frameParticipantCount"))
        || !valid_counter(packet.value("frameIndex"))
        || packet.value("frameParticipantCount").toInt() > 64
        || packet.value("frameIndex").toInt() >= packet.value("frameParticipantCount").toInt())) return;
    if (explicit_boundary && session_id == current_session_id_ && last_published_sequence_
        && static_cast<quint64>(frame_sequence) <= *last_published_sequence_) return;
    if (pending_timestamp_ >= 0 && (pending_timestamp_ != timestamp || pending_session_id_ != session_id
        || (explicit_boundary && pending_frame_sequence_ != frame_sequence))) {
        if (pending_explicit_boundary_) reset_pending_frame();
        else emit_pending_frame();
    }
    if (!session_id.isEmpty() && session_id != current_session_id_) {
        target_selector_.reset();
        current_session_id_ = session_id;
        last_published_sequence_.reset();
    }
    if (pending_timestamp_ < 0) {
        pending_timestamp_ = timestamp;
        pending_session_id_ = session_id;
        pending_frame_sequence_ = explicit_boundary ? frame_sequence : -1;
        pending_participant_count_ = explicit_boundary ? packet.value("frameParticipantCount").toInt(-1) : -1;
        pending_explicit_boundary_ = explicit_boundary;
        pending_frame_ = {};
        pending_frame_.game_id = "fallen-doll";
        pending_frame_.schema = "motion-frame/v1";
        pending_frame_.sequence = explicit_boundary ? static_cast<quint64>(frame_sequence) : ++sequence_;
        pending_frame_.session_id = session_id.toStdString();
        pending_frame_.state = trailer.value("hanimeActive").toBool() ? "active" : "inactive";
        pending_frame_.monotonic_time = std::chrono::milliseconds{timestamp};
        read_capture_timing(pending_frame_, packet);
        pending_frame_.action_active = trailer.value("hanimeActive").toBool();
        pending_frame_.all_contacts = trailer.value("contactSelection").toString()==u"all";
        pending_frame_.action_id = trailer.value("hanimeId").toString().toStdString();
        pending_frame_.action_category = trailer.value("hanimeCategory").toString().toStdString();
        pending_frame_.action_phase = trailer.value("hanimePhase").toString().toStdString();
        pending_confirmed_target_bones_.clear();
        pending_participant_slots_.clear();
        pending_target_bones_by_slot_.clear();
        pending_contact_pairs_.clear();
        pending_geometry_by_participant_.clear();
        pending_seen_keys_.clear();
        pending_seen_indexes_.clear();
    }
    MotionFrame timing;
    read_capture_timing(timing, packet);
    if (!same_capture_timing(pending_frame_, timing)) { reset_pending_frame(); return; }
    if (pending_frame_.all_contacts!=(trailer.value("contactSelection").toString()==u"all")) {reset_pending_frame();return;}
    if (pending_frame_.action_phase != trailer.value("hanimePhase").toString().toStdString()
        || pending_frame_.action_id != trailer.value("hanimeId").toString().toStdString()
        || pending_frame_.action_active != trailer.value("hanimeActive").toBool()) { reset_pending_frame(); return; }
    const auto direct_geometry = trailer.value("directGeometry").toObject();
    Participant participant;
    participant.stable_key = packet.value("stableKey").toString().toStdString();
    participant.skeleton_id = packet.value("modelName").toString().toStdString();
    participant.role = trailer.value("role").toString().toStdString();
    participant.participant_tag = trailer.value("participantTag").toString().toStdString();
    participant.catalog_id = trailer.value("catalogId").toString().toStdString();
    participant.participant_slot = trailer.value("participantSlot").toString().toStdString();
    if (!participant.stable_key.empty() && !direct_geometry.isEmpty()) {
        pending_geometry_by_participant_.insert_or_assign(participant.stable_key, direct_geometry);
    }
    participant.target_frames = target_contact_frames(trailer.value("targetFrames"));
    for (const auto& raw_bone_name : trailer.value("contactBones").toArray()) {
        const auto bone_name = raw_bone_name.toString();
        if (!bone_name.isEmpty() && !pending_confirmed_target_bones_.contains(bone_name)) {
            pending_confirmed_target_bones_.push_back(bone_name);
        }
    }
    for (const auto& raw_pair : trailer.value("contactPairs").toArray()) {
        const auto pair = raw_pair.toObject();
        pending_contact_pairs_.push_back(pair);
        const auto reference_slot = pair.value("reference").toObject().value("participantSlot").toString().trimmed().toStdString();
        const auto target_bone = pair.value("target").toObject().value("bone").toString().trimmed().toStdString();
        if (reference_slot.empty() || target_bone.empty()) continue;
        auto& bones = pending_target_bones_by_slot_[reference_slot];
        if (std::find(bones.begin(), bones.end(), target_bone) == bones.end()) bones.push_back(target_bone);
    }
    for (const auto& raw_bone : packet.value("bones").toArray()) {
        const auto object = raw_bone.toObject();
        const auto position = vec3(object.value("pos"));
        const auto rotation = quaternion(object.value("rot"));
        const auto name = object.value("name").toString();
        if (name.isEmpty() || !position || !rotation) continue;
        participant.bones.emplace(name.toStdString(), BonePose{name.toStdString(), *position, *rotation});
    }
    const auto participant_slot = trailer.value("participantSlot").toString().trimmed().toStdString();
    if (!participant.stable_key.empty() && !participant_slot.empty()) {
        pending_participant_slots_.insert_or_assign(participant.stable_key, participant_slot);
    }
    apply_axis_fallback(participant, direct_geometry);
    participant.reference_frames=reference_contact_frames(trailer.value("referenceFrames"));
    participant.driven_pose=driven_pose(trailer.value("drivenPose"));
    if (pending_explicit_boundary_) {
        const auto index = packet.value("frameIndex").toInt(-1);
        if (participant.stable_key.empty() || !pending_seen_keys_.insert(participant.stable_key).second
            || !pending_seen_indexes_.insert(index).second) {
            reset_pending_frame();
            return;
        }
    }
    if (!participant.bones.empty()) pending_frame_.participants.push_back(std::move(participant));
    if (!pending_explicit_boundary_ && !coalesce_timer_->isActive()) coalesce_timer_->start();
}

void SkeletonStreamInput::consume_frame_end(const QJsonObject& packet) {
    if (!valid_capture_timing(packet)) { reset_pending_frame(); return; }
    if(packet.contains("contactSelection")&&packet.value("contactSelection").toString()!=u"all") {reset_pending_frame();return;}
    const auto session = packet.value("sessionId").toString();
    const auto sequence = packet.value("frameSequence").toVariant().toLongLong();
    const auto count = packet.value("participantCount").toInt(-1);
    const auto state = packet.value("state").toString();
    if (count == 0 && pending_timestamp_ >= 0
        && (session != pending_session_id_ || sequence != pending_frame_sequence_)) reset_pending_frame();
    if (count == 0 && pending_timestamp_ < 0 && !session.isEmpty()
        && (state == u"inactive" || state == u"waiting" || state == u"stopped" || state == u"error")) {
        if (current_session_id_ != session) {
            target_selector_.reset();
            current_session_id_ = session;
            last_published_sequence_.reset();
        }
        if (last_published_sequence_ && static_cast<quint64>(sequence) <= *last_published_sequence_) return;
        MotionFrame frame;
        frame.game_id = "fallen-doll";
        frame.session_id = session.toStdString();
        frame.sequence = static_cast<quint64>(sequence);
        frame.state = state.toStdString();
        frame.all_contacts=packet.value("contactSelection").toString()==u"all";
        frame.reason = packet.value("reason").toString().toStdString();
        frame.edition = packet.value("edition").toString().toStdString();
        frame.runtime_variant = packet.value("runtimeVariant").toString().toStdString();
        frame.exporter_version = packet.value("exporterVersion").toString().toStdString();
        if (packet.value("sampleUnixMs").isDouble()) frame.sample_unix_ms = packet.value("sampleUnixMs").toVariant().toLongLong();
        frame.clock_kind = packet.value("clockKind").toString().toStdString();
        frame.monotonic_time = std::chrono::milliseconds{packet.value("timestampMs").toVariant().toLongLong()};
        read_capture_timing(frame, packet);
        record_valid_frame(frame);
        last_published_sequence_ = frame.sequence;
        emit frame_ready(std::move(frame));
        return;
    }
    if (!pending_explicit_boundary_ || pending_timestamp_ < 0 || session != pending_session_id_
        || sequence != pending_frame_sequence_) return;
    MotionFrame timing;
    read_capture_timing(timing, packet);
    if (!same_capture_timing(pending_frame_, timing)) { reset_pending_frame(); return; }
    if(packet.contains("contactSelection")&&!pending_frame_.all_contacts) {reset_pending_frame();return;}
    if (count < 0 || count != pending_participant_count_ || count != static_cast<int>(pending_frame_.participants.size())) {
        reset_pending_frame();
        return;
    }
    if (state != u"active" && state != u"inactive" && state != u"waiting"
        && state != u"stopped" && state != u"error" && state != u"unavailable") {
        reset_pending_frame();
        return;
    }
    pending_frame_.state = state.toStdString();
    pending_frame_.reason = packet.value("reason").toString().toStdString();
    pending_frame_.edition = packet.value("edition").toString().toStdString();
    pending_frame_.runtime_variant = packet.value("runtimeVariant").toString().toStdString();
    pending_frame_.exporter_version = packet.value("exporterVersion").toString().toStdString();
    if (packet.value("sampleUnixMs").isDouble()) pending_frame_.sample_unix_ms = packet.value("sampleUnixMs").toVariant().toLongLong();
    pending_frame_.clock_kind = packet.value("clockKind").toString().toStdString();
    pending_frame_.action_active = state == u"active" && pending_frame_.action_active;
    emit_pending_frame();
}

void SkeletonStreamInput::reset_pending_frame() {
    coalesce_timer_->stop();
    pending_frame_ = {};
    pending_timestamp_ = -1;
    pending_session_id_.clear();
    pending_frame_sequence_ = -1;
    pending_participant_count_ = -1;
    pending_explicit_boundary_ = false;
    pending_confirmed_target_bones_.clear();
    pending_contact_pairs_.clear();
    pending_geometry_by_participant_.clear();
    pending_seen_keys_.clear();
    pending_seen_indexes_.clear();
    pending_participant_slots_.clear();
    pending_target_bones_by_slot_.clear();
}

void SkeletonStreamInput::consume_motion_frame(const QJsonObject& packet) {
    // The public adapter protocol is deliberately accepted by the same spool
    // reader as Fallen Doll's compact stream. An external game only needs to
    // append one complete motion-frame/v1 JSON object per line; no DLL loading
    // or game-specific code is ever run inside Motion Bridge.
    if (pending_explicit_boundary_) reset_pending_frame();
    else emit_pending_frame();
    const auto validation = validate_public_packet(packet);
    if (!validation.isEmpty()) {
        validation_error_ = tr("Invalid motion frame: ") + validation;
        publish_connection(false, validation_error_);
        return;
    }
    const auto required = packet.value("requiredCapabilities").toArray();
    constexpr std::array<const char*, 7> supported{"contact-pairs/v1", "target-frames/v1", "direct-geometry/v1", "lifecycle/v1", "contact-mapping/v1", "all-contacts/v1", "reference-chain/v1"};
    for (const auto& capability : required) {
        if (!capability.isString()) {
            validation_error_ = tr("Invalid required capability");
            publish_connection(false, validation_error_);
            return;
        }
        const auto value = capability.toString().toStdString();
        if (std::find_if(supported.begin(), supported.end(), [&value](const char* item) { return value == item; }) == supported.end()) {
            validation_error_ = tr("Unsupported required capability: ") + capability.toString();
            publish_connection(false, validation_error_);
            return;
        }
    }
    if (packet.value("gameId").toString().trimmed().isEmpty()
        || !packet.value("sequence").isDouble() || !packet.value("monotonicUs").isDouble()
        || !packet.value("action").isObject() || !packet.value("participants").isArray()) return;
    const auto state = packet.value("state").toString();
    MotionFrame frame;
    frame.schema = "motion-frame/v1";
    frame.game_id = packet.value("gameId").toString().toStdString();
    frame.sequence = packet.value("sequence").toVariant().toULongLong();
    frame.monotonic_time = std::chrono::microseconds{packet.value("monotonicUs").toVariant().toLongLong()};
    frame.capture_monotonic_us = frame.monotonic_time.count();
    frame.capture_clock_kind = "producer_monotonic";
    if (packet.contains("nominalIntervalUs")) frame.nominal_interval_us = packet.value("nominalIntervalUs").toVariant().toLongLong();
    frame.session_id = packet.value("sessionId").toString().toStdString();
    frame.state = state.toStdString();
    if (!frame.session_id.empty() && current_session_id_ != QString::fromStdString(frame.session_id)) {
        target_selector_.reset();
        current_session_id_ = QString::fromStdString(frame.session_id);
        last_published_sequence_.reset();
    }
    if (!frame.session_id.empty() && last_published_sequence_ && frame.sequence <= *last_published_sequence_) return;
    frame.reason = packet.value("reason").toString().toStdString();
    frame.edition = packet.value("edition").toString().toStdString();
    const auto action = packet.value("action").toObject();
    frame.action_active = action.value("active").toBool();
    frame.all_contacts=packet.value("contactSelection").toString()==u"all";
    frame.action_id = action.value("id").toString().toStdString();
    frame.action_category = action.value("category").toString().toStdString();
    frame.action_phase = action.value("phase").toString().toStdString();
    const auto direct_geometry = packet.value("directGeometry").toObject();
    apply_geometry(frame, direct_geometry);
    const auto mapping = packet.value("contactMapping").toObject();
    if (!mapping.isEmpty()) {
        for (const auto* field : {"originBone", "directionBone", "tipBone", "supportBone", "targetBone"}) {
            if (mapping.contains(field) && mapping.value(field).toString().trimmed().isEmpty()) return;
        }
    }
    for (const auto& raw_participant : packet.value("participants").toArray()) {
        const auto raw = raw_participant.toObject();
        Participant participant;
        participant.stable_key = raw.value("stableKey").toString().toStdString();
        participant.role = raw.value("role").toString().toStdString();
        participant.skeleton_id = raw.value("skeletonId").toString().toStdString();
        participant.participant_tag = raw.value("participantTag").toString().toStdString();
        participant.catalog_id = raw.value("catalogId").toString().toStdString();
        participant.participant_slot = raw.value("participantSlot").toString().toStdString();
        participant.target_frames = target_contact_frames(raw.value("targetFrames"));
        participant.reference_frames=reference_contact_frames(raw.value("referenceFrames"));
        participant.driven_pose=driven_pose(raw.value("drivenPose"));
        for (const auto& raw_bone : raw.value("bones").toArray()) {
            const auto bone = raw_bone.toObject();
            const auto name = bone.value("name").toString();
            const auto position = vec3(bone.value("pos"));
            const auto rotation = quaternion(bone.value("rot"));
            if (name.isEmpty() || !position || !rotation) continue;
            participant.bones.emplace(name.toStdString(), BonePose{name.toStdString(), *position, *rotation});
        }
        if (!mapping.isEmpty()) alias_contact_mapping(participant, mapping);
        if (!direct_geometry.isEmpty()) apply_axis_fallback(participant, direct_geometry);
        if (!participant.bones.empty()) frame.participants.push_back(std::move(participant));
    }
    if (frame.participants.empty() && frame.action_active) return;
    std::vector<std::string> candidates;
    const auto mapped_target = mapping.value("targetBone").toString().trimmed().toStdString();
    if (!mapped_target.empty()) candidates.push_back(mapped_target);
    for (const auto& raw : packet.value("contactBones").toArray()) {
        const auto value = raw.toString().trimmed().toStdString();
        if (!value.empty() && std::find(candidates.begin(), candidates.end(), value) == candidates.end()) candidates.push_back(value);
    }
    std::unordered_map<std::string, std::vector<ContactCandidate>> pairs_by_reference;
    for (const auto& raw : packet.value("contactPairs").toArray()) {
        const auto pair = raw.toObject();
        const auto reference = pair.value("reference").toObject();
        auto reference_key = reference.value("stableKey").toString().trimmed().toStdString();
        if (reference_key.empty()) {
            const auto slot = reference.value("participantSlot").toString().trimmed().toStdString();
            for (const auto& participant : frame.participants) {
                if (!slot.empty() && participant.participant_slot == slot) { reference_key = participant.stable_key; break; }
            }
        }
        const auto candidate = contact_candidate(pair.value("target").toObject());
        if (reference_key.empty() || candidate.bone.empty()) continue;
        pairs_by_reference[reference_key].push_back(candidate);
        if (std::find(candidates.begin(), candidates.end(), candidate.bone) == candidates.end()) candidates.push_back(candidate.bone);
    }
    if (candidates.empty()) {
        for (const auto& participant : frame.participants) {
            for (const auto& target_frame : participant.target_frames) {
                if (std::find(candidates.begin(), candidates.end(), target_frame.source_bone) == candidates.end())
                    candidates.push_back(target_frame.source_bone);
            }
        }
    }
    if(frame.all_contacts) {
        target_selector_.reset();
    } else if (frame.action_active && !packet.value("contactPairs").toArray().isEmpty() && pairs_by_reference.empty()) {
        frame.target_selection_required = true;
    } else if (frame.action_active && !candidates.empty()) {
        (void)target_selector_.alias_target(frame, candidates, "Penis01", "M_Gen",
            preferred_reference_participant_, {}, pairs_by_reference);
    } else if (!frame.action_active) {
        target_selector_.reset();
    }
    record_valid_frame(frame);
    if (!frame.session_id.empty()) last_published_sequence_ = frame.sequence;
    emit frame_ready(std::move(frame));
}

void SkeletonStreamInput::emit_pending_frame() {
    if (pending_timestamp_ < 0) return;
    if (pending_frame_.participants.empty()) {
        reset_pending_frame();
        return;
    }
    if(pending_frame_.all_contacts) {
        target_selector_.reset();
        record_valid_frame(pending_frame_);
        if(pending_explicit_boundary_) last_published_sequence_=pending_frame_.sequence;
        emit frame_ready(std::move(pending_frame_));
        reset_pending_frame();
        return;
    }
    // The UE4SS stream keeps each participant's real bone names.  MotionEngine
    // deliberately consumes a stable canonical target name, so resolve the
    // action/profile semantic once all same-timestamp participants have been
    // coalesced and alias the highest-priority stable contact bone to M_Gen.
    std::unordered_map<std::string, std::vector<std::string>> candidate_bones_by_reference;
    for (const auto& [participant_key, participant_slot] : pending_participant_slots_) {
        const auto target_bones = pending_target_bones_by_slot_.find(participant_slot);
        if (target_bones != pending_target_bones_by_slot_.end() && !target_bones->second.empty()) {
            candidate_bones_by_reference.emplace(participant_key, target_bones->second);
        }
    }
    std::unordered_map<std::string, std::vector<ContactCandidate>> pairs_by_reference;
    bool unresolved_pair = false;
    for (const auto& pair : pending_contact_pairs_) {
        const auto reference = pair.value("reference").toObject();
        const auto candidate = contact_candidate(pair.value("target").toObject());
        if (candidate.bone.empty()) continue;
        auto reference_key = reference.value("stableKey").toString().trimmed().toStdString();
        const auto slot = reference.value("participantSlot").toString().trimmed().toStdString();
        if (reference_key.empty()) {
            for (const auto& [key, current_slot] : pending_participant_slots_) {
                if (slot == current_slot) { reference_key = key; break; }
            }
        }
        const auto known_slot = pending_participant_slots_.find(reference_key);
        if (reference_key.empty() || (!slot.empty()
            && (known_slot == pending_participant_slots_.end() || known_slot->second != slot))) {
            unresolved_pair = true;
            continue;
        }
        pairs_by_reference[reference_key].push_back(candidate);
    }
    if (unresolved_pair || (!pending_contact_pairs_.empty() && pairs_by_reference.empty())) {
        pending_frame_.target_selection_required = true;
    } else {
        (void)target_selector_.alias_target(
            pending_frame_,
            contact_target_candidates(pending_confirmed_target_bones_),
            "Penis01",
            "M_Gen",
            preferred_reference_participant_,
            candidate_bones_by_reference,
            pairs_by_reference);
    }
    for (const auto& participant : pending_frame_.participants) {
        if (!pending_frame_.resolved_reference_participant_key.empty()
            && participant.stable_key != pending_frame_.resolved_reference_participant_key) continue;
        if (pending_frame_.resolved_reference_participant_key.empty()
            && !preferred_reference_participant_.empty() && participant.stable_key != preferred_reference_participant_) continue;
        if (!participant.bones.contains("Penis01")) continue;
        const auto geometry = pending_geometry_by_participant_.find(participant.stable_key);
        if (geometry != pending_geometry_by_participant_.end()) apply_geometry(pending_frame_, geometry->second, true);
        break;
    }
    record_valid_frame(pending_frame_);
    if (pending_explicit_boundary_) last_published_sequence_ = pending_frame_.sequence;
    emit frame_ready(std::move(pending_frame_));
    reset_pending_frame();
}
