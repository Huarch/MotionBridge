#pragma once

#include "motion_bridge/contact_router.hpp"
#include "motion_bridge/output_signal_processor.hpp"
#include <QSettings>
#include <QVariantMap>
#include <algorithm>
#include <cmath>

// Shared with offline replay. Keep file migrations, device and UI state in the application.
namespace motion_bridge::pipeline_settings {

inline void apply_routing(ContactRouter& router, const QVariantMap& changes) {
    auto config=router.config();
    auto driven=router.driven_config();
    const auto number=[&](const char* key,double& target,double factor=1.0) {
        if(!changes.contains(key)) return;
        bool ok=false;const double value=changes.value(key).toDouble(&ok);
        if(ok&&std::isfinite(value)) target=value*factor;
    };
    if(changes.contains("mode")) {
        const auto mode=changes.value("mode").toString();
        if(mode==u"auto") config.mode=ContactDriveMode::Auto;
        else if(mode==u"driven") config.mode=ContactDriveMode::Driven;
        else if(mode==u"standard") config.mode=ContactDriveMode::Standard;
    }
    if(changes.value("enabledParts").toList().size()==9) {
        const auto parts=changes.value("enabledParts").toList();
        for(std::size_t i=0;i<9;++i) config.enabled[i]=parts[static_cast<qsizetype>(i)].toBool();
    }
    if(changes.contains("preferEntrances")) config.prefer_entrances=changes.value("preferEntrances").toBool();
    if(changes.contains("drivenTargetParticipant")) driven.target_participant=changes.value("drivenTargetParticipant").toString().trimmed().toStdString();
    number("virtualReferenceLengthCm",driven.reference_length_meters,0.01);
    number("maximumDistanceCm",config.maximum_distance_meters,0.01);
    number("drivenDistanceCm",config.driven_distance_meters,0.01);
    number("lostSeconds",config.lost_seconds);number("confirmSeconds",config.confirm_seconds);
    number("minimumHoldSeconds",config.minimum_hold_seconds);
    number("dampingPosition",driven.damping_position);number("dampingRotation",driven.damping_rotation);
    number("displacementLimit",driven.displacement_limit);number("boundaryStart",driven.boundary_start);
    number("boundaryStrength",driven.boundary_strength);number("maximumSpeed",driven.maximum_speed);
    for(const auto* key:{"rest","displacement","follow","spring"}) {
        const auto values=changes.value(key).toList();if(values.size()!=6) continue;
        auto* target=QString::fromLatin1(key)==u"rest"?&driven.rest.values:
            QString::fromLatin1(key)==u"displacement"?&driven.displacement:
            QString::fromLatin1(key)==u"follow"?&driven.follow:&driven.spring;
        for(qsizetype i=0;i<6;++i) {
            bool ok=false;const double v=values[i].toDouble(&ok);
            if(ok&&std::isfinite(v)) (*target)[static_cast<std::size_t>(i)]=v;
        }
    }
    router.configure(config,driven);
}

inline int output_rate_hz(const QSettings& settings) {
    return std::clamp(settings.value("output/rateHz", 50).toInt(), 20, 100);
}

inline OutputSignalConfig read_output(const QSettings& settings, OutputSignalConfig output_config) {
    output_config.soft_start_enabled = settings.value("output/softStartEnabled", true).toBool();
    output_config.soft_start_for = std::chrono::milliseconds{
        std::clamp(settings.value("output/softStartDurationMs", 600).toInt(), 0, 3000)};
    output_config.smoothing = std::clamp(settings.value("output/smoothing", 0.0).toDouble(), 0.0, 0.85);
    const auto legacy_speed_enabled = settings.value("output/speedLimitEnabled", false).toBool();
    for (int index = 0; index < 6; ++index) {
        const auto axis_name = QString::fromLatin1(kAxisNames[static_cast<std::size_t>(index)]);
        const auto prefix = QString("output/%1/").arg(axis_name);
        output_config.axis_output_enabled[static_cast<std::size_t>(index)] =
            settings.value(prefix + "axisOutputEnabled", true).toBool();
        const auto return_position_key = prefix + "returnPosition";
        const auto legacy_safe_value_key = prefix + "axisSafeValue";
        const auto return_position = std::clamp(
            settings.value(return_position_key,
                           settings.value(legacy_safe_value_key, 0.5)).toDouble(),
            0.0, 1.0);
        output_config.axis_return_position[static_cast<std::size_t>(index)] = return_position;
        output_config.speed_limit_enabled[static_cast<std::size_t>(index)] =
            settings.value(prefix + "speedLimitEnabled", legacy_speed_enabled).toBool();
        output_config.max_speed_per_second[static_cast<std::size_t>(index)] =
            std::clamp(settings.value(prefix + "maxSpeed", 4.0).toDouble(), 0.25, 10.0);
        auto& smart_limit = output_config.smart_limit[static_cast<std::size_t>(index)];
        const auto migrate_remap = !settings.contains(prefix + "smartLimitEnabled") &&
                                   settings.contains(prefix + "remapEnabled");
        smart_limit.enabled = settings.value(
            prefix + "smartLimitEnabled",
            settings.value(prefix + "remapEnabled", false)).toBool();
        smart_limit.input_axis = static_cast<std::size_t>(std::clamp(
            settings.value(prefix + "smartLimitInputAxis", migrate_remap ? index : 0).toInt(), 0, 5));
        const auto legacy_mode = settings.value(prefix + "remapMode", "value").toString();
        smart_limit.mode = settings.value(prefix + "smartLimitMode", legacy_mode).toString().compare("speed", Qt::CaseInsensitive) == 0
            ? SmartLimitMode::Speed : SmartLimitMode::Value;
        smart_limit.target_value = settings.value(
            prefix + "smartLimitTargetValue",
            settings.value(prefix + "remapTargetValue", 0.5)).toDouble();
        smart_limit.lower_input = settings.value(
            prefix + "smartLimitLowerInput",
            migrate_remap ? settings.value(prefix + "remapLowerInput", 0.0) : 0.25).toDouble();
        smart_limit.lower_factor = settings.value(
            prefix + "smartLimitLowerFactor",
            migrate_remap ? settings.value(prefix + "remapLowerFactor", settings.value(prefix + "remapFactorAtZero", 1.0)) : 1.0).toDouble();
        smart_limit.upper_input = settings.value(
            prefix + "smartLimitUpperInput",
            migrate_remap ? settings.value(prefix + "remapUpperInput", 1.0) : 0.9).toDouble();
        smart_limit.upper_factor = settings.value(
            prefix + "smartLimitUpperFactor",
            migrate_remap ? settings.value(prefix + "remapUpperFactor", settings.value(prefix + "remapFactorAtOne", 0.0)) : 0.0).toDouble();
    }
    return output_config;
}

inline void apply_engine(const QSettings& settings, MotionEngine& engine, const OutputSignalConfig& output) {
    auto contact = engine.contact_config();
    const auto contact_text = [&settings](const char* key, const std::string& fallback) { return settings.value(QString("contact/%1").arg(key), QString::fromStdString(fallback)).toString().toStdString(); };
    const auto contact_number = [&settings](const char* key, const double fallback) { return settings.value(QString("contact/%1").arg(key), fallback).toDouble(); };
    contact.origin_bone = contact_text("originBone", contact.origin_bone); contact.direction_bone = contact_text("directionBone", contact.direction_bone);
    contact.tip_bone = contact_text("tipBone", contact.tip_bone); contact.support_bone = contact_text("supportBone", contact.support_bone);
    contact.support_right_axis = contact_text("supportRightAxis", contact.support_right_axis); contact.support_up_axis = contact_text("supportUpAxis", contact.support_up_axis);
    contact.target_up_axis = contact_text("targetUpAxis", contact.target_up_axis); contact.target_right_axis = contact_text("targetRightAxis", contact.target_right_axis);
    contact.l0_min_meters = contact_number("l0MinMeters", contact.l0_min_meters); contact.l0_max_meters = contact_number("l0MaxMeters", contact.l0_max_meters);
    contact.lateral_range_meters = contact_number("lateralRangeMeters", contact.lateral_range_meters); contact.twist_range_degrees = contact_number("twistRangeDegrees", contact.twist_range_degrees);
    contact.tilt_range_degrees = contact_number("tiltRangeDegrees", contact.tilt_range_degrees); contact.radius_scale = contact_number("radiusScale", contact.radius_scale);
    contact.invert_l0 = settings.value("contact/invertL0", contact.invert_l0).toBool(); contact.require_contact = settings.value("contact/requireContact", contact.require_contact).toBool();
    contact.rotation_flip_guard_enabled = settings.value("contact/rotationFlipGuardEnabled", contact.rotation_flip_guard_enabled).toBool();
    contact.rotation_flip_guard_threshold_degrees = std::clamp(
        settings.value("contact/rotationFlipGuardThresholdDeg", contact.rotation_flip_guard_threshold_degrees).toDouble(),
        15.0, 120.0);
    contact.axial_span_override_enabled = settings.value("contact/axialSpanOverrideEnabled", contact.axial_span_override_enabled).toBool();
    contact.axial_span_override_meters = std::clamp(
        settings.value("contact/axialSpanOverrideCm", contact.axial_span_override_meters * 100.0).toDouble(),
        5.0, 50.0) / 100.0;
    contact.safety_distance_enabled = settings.value(
        "contact/safetyDistanceEnabled", settings.value("contact/workingDistanceEnabled", false)).toBool();
    contact.safety_distance_meters = std::clamp(settings.value(
        "contact/safetyDistanceCm", settings.value("contact/workingDistanceCm", 10.0)).toDouble(), 2.0, 50.0) / 100.0;
    contact.reference_participant = contact_text("referenceParticipant", contact.reference_participant);
    engine.set_contact_config(contact);

    for (std::size_t axis = 0; axis < kAxisNames.size(); ++axis) {
        engine.set_axis_return_position(axis, output.axis_return_position[axis]);
        auto travel = engine.axis_travel_preferences()[axis];
        const auto axis_name = QString::fromLatin1(kAxisNames[axis]);
        travel.enabled = settings.value(QString("motion/%1/preferredTravelEnabled").arg(axis_name), false).toBool();
        const auto minimum_key = QString("motion/%1/preferredTravelMinimum").arg(axis_name);
        const auto maximum_key = QString("motion/%1/preferredTravelMaximum").arg(axis_name);
        if (settings.contains(minimum_key) || settings.contains(maximum_key)) {
            travel.preferred_minimum = static_cast<double>(std::clamp(
                settings.value(minimum_key, static_cast<int>(std::lround(travel.preferred_minimum * 10000.0))).toInt(), 0, 8999)) / 10000.0;
            travel.preferred_maximum = static_cast<double>(std::clamp(
                settings.value(maximum_key, static_cast<int>(std::lround(travel.preferred_maximum * 10000.0))).toInt(), 1000, 9999)) / 10000.0;
        } else {
            // Migrate the v0.1.5 preview setting, where one value represented
            // only the desired span. L0 keeps its 0000-based convention;
            // other axes remain centered around 5000.
            const auto legacy_span = std::clamp(
                settings.value(QString("motion/%1/preferredTravel").arg(axis_name), 6000).toInt(), 1000, 9000);
            const auto legacy_minimum = axis == 0 ? 0 : (10000 - legacy_span) / 2;
            travel.preferred_minimum = static_cast<double>(legacy_minimum) / 10000.0;
            travel.preferred_maximum = static_cast<double>(legacy_minimum + legacy_span) / 10000.0;
        }
        travel.maximum_gain = axis < 3 ? 4.0 : 2.0;
        engine.set_axis_travel_preference(axis, travel);
    }
    auto dynamic_travel = engine.l0_dynamic_travel_config();
    dynamic_travel.enabled = settings.value("motion/L0/preferredTravelDynamicEnabled", true).toBool();
    dynamic_travel.strength = static_cast<double>(std::clamp(
        settings.value("motion/L0/preferredTravelDynamicStrength", 2500).toInt(), 0, 4500)) / 10000.0;
    engine.set_l0_dynamic_travel(dynamic_travel);
    auto tuning = engine.axis_tuning();
    for (int index = 0; index < 6; ++index) {
        auto& item = tuning[static_cast<std::size_t>(index)]; const auto axis_name = QString::fromLatin1(kAxisNames[static_cast<std::size_t>(index)]);
        item.gain = settings.value(QString("motion/%1/gain").arg(axis_name), 1.0).toDouble();
        item.center = settings.value(QString("motion/%1/center").arg(axis_name), item.center).toDouble();
        item.offset = std::clamp(settings.value(QString("motion/%1/offset").arg(axis_name), item.offset).toDouble(), -0.30, 0.30);
        item.dead_zone = settings.value(QString("motion/%1/deadZone").arg(axis_name), item.dead_zone).toDouble();
        item.output_min = settings.value(QString("motion/%1/min").arg(axis_name), item.output_min).toDouble();
        item.output_max = settings.value(QString("motion/%1/max").arg(axis_name), item.output_max).toDouble();
        item.inverted = settings.value(QString("motion/%1/inverted").arg(axis_name), item.inverted).toBool();
        const auto curve = settings.value(QString("motion/%1/curve").arg(axis_name), "LINEAR").toString().toUpper();
        item.curve = curve == u"SMOOTHERSTEP" ? MotionCurve::Smootherstep : curve == u"SMOOTHSTEP" ? MotionCurve::Smoothstep : MotionCurve::Linear;
    }
    engine.set_axis_tuning(tuning);
}

} // namespace motion_bridge::pipeline_settings
