pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "WorkbenchText.js" as Texts

WorkbenchControls.Section {
    id: root
    required property var controller
    required property int axisIndex
    property int sectionIndex: 0
    readonly property var settings: controller.axisOutputSettings[axisIndex] || ({})
    readonly property var preference: controller.axisTravelPreferences[axisIndex] || ({})
    readonly property var status: controller.axisTravelStatuses[axisIndex] || ({})
    readonly property var axisNames: ["L0", "L1", "L2", "R0", "R1", "R2"]
    readonly property var axisDescriptions: (qsTr(""), Texts.axisLabels())
    readonly property bool outputEnabled: settings.axisEnabled !== false
    readonly property real gain: controller.axisGains[axisIndex] ?? 1
    readonly property real minimum: controller.axisMinimums[axisIndex] ?? 0
    readonly property real maximum: controller.axisMaximums[axisIndex] ?? 1
    readonly property bool preferredEnabled: preference.enabled === true
    readonly property real preferredMin: preference.preferredMinimum ?? (axisIndex === 0 ? 0 : 20)
    readonly property real preferredMax: preference.preferredMaximum ?? (axisIndex === 0 ? 60 : 80)
    function finishEditing() { forceActiveFocus(Qt.OtherFocusReason) }
    function preferenceStatus() {
        if (!preferredEnabled) return qsTr("Off")
        if (status.state === "learning") return qsTr("Measuring travel")
        if (status.state === "limited") return qsTr("Gain limited · %1×").arg((status.automaticGain ?? 1).toFixed(2))
        return qsTr("Active · %1×").arg((status.automaticGain ?? 1).toFixed(2))
    }
    padding: 0
    background: Item {}
    contentItem: ColumnLayout {
        spacing: 18
        RowLayout {
            Layout.fillWidth: true
            WorkbenchControls.TextLabel { theme: root.theme; kind: "heading"; text: root.axisNames[root.axisIndex] + "  " + root.axisDescriptions[root.axisIndex] }
            Item { Layout.fillWidth: true }
            WorkbenchControls.Switch { objectName: "axisOutputEnabled"; theme: root.theme; text: qsTr("Output this axis"); checked: root.outputEnabled; onToggled: root.controller.set_axis_output_enabled(root.axisIndex, checked) }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 5
            Repeater {
                model: [qsTr("Basic"), qsTr("Travel enhancement"), qsTr("Protection")]
                WorkbenchControls.TabButton {
                    required property int index
                    required property string modelData
                    theme: root.theme; text: modelData; selected: root.sectionIndex === index; quiet: !selected
                    Layout.fillWidth: true; Layout.minimumWidth: 0
                    objectName: "axisSection" + index
                    onClicked: { root.finishEditing(); root.sectionIndex = index }
                }
            }
        }
        ColumnLayout {
            visible: root.sectionIndex === 0
            Layout.fillWidth: true; spacing: 8
            WorkbenchControls.SettingRow {
                theme: root.theme; Layout.fillWidth: true
                title: qsTr("Motion gain")
                WorkbenchControls.ValueSlider { objectName: "axisGainSlider"; theme: root.theme; Layout.preferredWidth: 180; Layout.fillWidth: true; Layout.minimumWidth: 60; from: .25; to: 4; stepSize: .05; value: root.gain; onMoved: root.controller.set_axis_gain(root.axisIndex,value) }
                WorkbenchControls.NumberBox { objectName: "axisGain"; theme: root.theme; Layout.preferredWidth: 112; value: root.gain; from: .25; to: 4; stepSize: .05; decimals: 2; onValueModified: nextValue=>root.controller.set_axis_gain(root.axisIndex,nextValue) }
            }
            WorkbenchControls.SettingRow {
                theme: root.theme; Layout.fillWidth: true
                title: qsTr("Center offset (%)")
                WorkbenchControls.ValueSlider { objectName: "axisOffsetSlider"; theme: root.theme; Layout.preferredWidth: 180; Layout.fillWidth: true; Layout.minimumWidth: 60; from: -.30; to: .30; stepSize: .01; value: Number(root.settings.offset ?? 0); onMoved: root.controller.set_axis_offset(root.axisIndex, value) }
                WorkbenchControls.NumberBox { objectName: "axisOffset"; theme: root.theme; Layout.preferredWidth: 112; value: Number(root.settings.offset ?? 0) * 100; from: -30; to: 30; stepSize: 1; decimals: 0; onValueModified: nextValue => root.controller.set_axis_offset(root.axisIndex, nextValue / 100) }
            }
            WorkbenchControls.SettingRow {
                theme: root.theme; Layout.fillWidth: true
                title: qsTr("Device output range")
                ColumnLayout {
                    spacing: 5
                    WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Minimum position (%)") }
                    WorkbenchControls.NumberBox { objectName: "axisOutputMinimum"; theme: root.theme; Layout.preferredWidth: 140; from: 0; to: Math.max(0,root.maximum*100-1); stepSize: .5; decimals: 1; value: root.minimum*100; onValueModified: nextValue=>root.controller.set_axis_range(root.axisIndex,nextValue/100,root.maximum) }
                }
                ColumnLayout {
                    spacing: 5
                    WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Maximum position (%)") }
                    WorkbenchControls.NumberBox { objectName: "axisOutputMaximum"; theme: root.theme; Layout.preferredWidth: 140; from: Math.min(100,root.minimum*100+1); to: 100; stepSize: .5; decimals: 1; value: root.maximum*100; onValueModified: nextValue=>root.controller.set_axis_range(root.axisIndex,root.minimum,nextValue/100) }
                }
            }
            WorkbenchControls.SettingRow {
                theme: root.theme; Layout.fillWidth: true; title: qsTr("Reverse direction")
                WorkbenchControls.Switch { objectName: "axisInverted"; theme: root.theme; checked: root.settings.inverted===true; onToggled: root.controller.set_axis_inverted(root.axisIndex,checked); Accessible.name: qsTr("Reverse direction") }
            }
            WorkbenchControls.SettingRow {
                visible: root.axisIndex === 0
                theme: root.theme; Layout.fillWidth: true
                title: qsTr("Custom physical span")
                WorkbenchControls.Switch { objectName: "axialSpanOverrideEnabled"; theme: root.theme; checked: root.controller.axialSpanOverrideEnabled === true; onToggled: root.controller.set_axial_span_override_enabled(checked); Accessible.name: qsTr("Custom physical span") }
            }
            WorkbenchControls.SettingRow {
                visible: root.axisIndex === 0
                theme: root.theme; Layout.fillWidth: true; enabled: root.controller.axialSpanOverrideEnabled === true
                title: qsTr("Physical span (cm)")
                WorkbenchControls.NumberBox { objectName: "axialSpanOverrideCm"; theme: root.theme; value: root.controller.axialSpanOverrideCm ?? 18; from: 5; to: 50; stepSize: .5; decimals: 1; Layout.preferredWidth: 132; onValueModified: nextValue => root.controller.set_axial_span_override_cm(nextValue) }
            }
        }
        ColumnLayout {
            visible: root.sectionIndex === 1
            Layout.fillWidth: true; spacing: 8
            WorkbenchControls.SettingRow {
                theme: root.theme; Layout.fillWidth: true
                title: qsTr("Enable preferred travel")
                WorkbenchControls.Switch { objectName: "preferredTravelEnabled"; theme: root.theme; checked: root.preferredEnabled; onToggled: root.controller.set_axis_preferred_travel_enabled(root.axisIndex,checked); Accessible.name: qsTr("Enable preferred travel") }
            }
            WorkbenchControls.SettingRow {
                theme: root.theme; Layout.fillWidth: true; enabled: root.preferredEnabled
                title: qsTr("Preferred travel interval")
                ColumnLayout {
                    spacing: 5
                    WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Preferred start (%)") }
                    WorkbenchControls.NumberBox { objectName: "preferredMinimum"; theme: root.theme; Layout.preferredWidth: 140; value: root.preferredMin; from: 0; to: Math.max(0,root.preferredMax-10); stepSize: .5; decimals: 1; onValueModified: nextValue=>root.controller.set_axis_preferred_travel_range(root.axisIndex,nextValue,root.preferredMax) }
                }
                ColumnLayout {
                    spacing: 5
                    WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Preferred end (%)") }
                    WorkbenchControls.NumberBox { objectName: "preferredMaximum"; theme: root.theme; Layout.preferredWidth: 140; value: root.preferredMax; from: Math.min(100,root.preferredMin+10); to: 100; stepSize: .5; decimals: 1; onValueModified: nextValue=>root.controller.set_axis_preferred_travel_range(root.axisIndex,root.preferredMin,nextValue) }
                }
            }
            WorkbenchControls.SettingRow {
                visible: root.axisIndex===0
                theme: root.theme; Layout.fillWidth: true; enabled: root.preferredEnabled
                title: qsTr("Dynamic variation")
                WorkbenchControls.Switch { objectName: "dynamicTravelEnabled"; theme: root.theme; checked: root.preference.dynamicEnabled===true; onToggled: root.controller.set_l0_dynamic_travel_enabled(checked); Accessible.name: qsTr("Dynamic variation") }
            }
            WorkbenchControls.SettingRow {
                visible: root.axisIndex===0
                theme: root.theme; Layout.fillWidth: true; enabled: root.preferredEnabled&&root.preference.dynamicEnabled===true
                title: qsTr("Variation strength (%)")
                WorkbenchControls.NumberBox { objectName: "dynamicTravelStrength"; theme: root.theme; Layout.preferredWidth: 140; value: root.preference.dynamicStrength??25; from: 0; to: 45; onValueModified: nextValue=>root.controller.set_l0_dynamic_travel_strength(nextValue) }
            }
            WorkbenchControls.SettingRow {
                theme: root.theme; Layout.fillWidth: true
                title: root.preferenceStatus()
                WorkbenchControls.ActionButton { objectName: "relearnTravel"; theme: root.theme; text: qsTr("Remeasure"); enabled: root.preferredEnabled; onClicked: root.controller.reset_axis_travel_learning(root.axisIndex) }
            }
        }
        ColumnLayout {
            visible: root.sectionIndex === 2
            Layout.fillWidth: true; spacing: 8
            WorkbenchControls.SettingRow {
                theme: root.theme; Layout.fillWidth: true
                title: qsTr("Return position (%)")
                WorkbenchControls.NumberBox { objectName: "axisReturnPosition"; theme: root.theme; value: (root.settings.returnPosition ?? .5)*100; stepSize: .5; decimals: 1; Layout.preferredWidth: 132; onValueModified: nextValue => root.controller.set_axis_return_position(root.axisIndex, nextValue/100) }
            }
            WorkbenchControls.SettingRow {
                theme: root.theme; Layout.fillWidth: true
                title: qsTr("Output smoothing (%)")
                WorkbenchControls.ValueSlider { objectName: "outputSmoothingSlider"; theme: root.theme; Layout.preferredWidth: 160; Layout.fillWidth: true; Layout.minimumWidth: 60; from: 0; to: .85; stepSize: .05; value: Number(root.controller.outputSmoothing ?? 0); onMoved: root.controller.set_output_smoothing(value) }
                WorkbenchControls.NumberBox { objectName: "outputSmoothing"; theme: root.theme; Layout.preferredWidth: 112; value: Number(root.controller.outputSmoothing ?? 0) * 100; from: 0; to: 85; stepSize: 5; decimals: 0; onValueModified: nextValue => root.controller.set_output_smoothing(nextValue / 100) }
            }
            WorkbenchControls.SettingRow {
                theme: root.theme; Layout.fillWidth: true
                title: qsTr("Enable speed limit")
                WorkbenchControls.Switch { objectName: "axisSpeedEnabled"; theme: root.theme; checked: root.settings.speedEnabled === true; onToggled: root.controller.set_axis_speed_limit_enabled(root.axisIndex, checked); Accessible.name: qsTr("Enable speed limit") }
            }
            WorkbenchControls.SettingRow {
                theme: root.theme; Layout.fillWidth: true; enabled: root.settings.speedEnabled === true
                title: qsTr("Maximum travel per second")
                WorkbenchControls.NumberBox { objectName: "axisSpeedLimit"; theme: root.theme; value: root.settings.maxSpeed ?? 4; from: .25; to: 10; stepSize: .25; decimals: 2; Layout.preferredWidth: 132; onValueModified: nextValue => root.controller.set_axis_speed_limit(root.axisIndex, nextValue) }
            }
            WorkbenchControls.SettingRow {
                visible: root.axisIndex >= 3
                theme: root.theme; Layout.fillWidth: true
                title: qsTr("Rotation flip protection")
                WorkbenchControls.Switch { objectName: "rotationFlipGuardEnabled"; theme: root.theme; checked: root.controller.rotationFlipGuardEnabled !== false; onToggled: root.controller.set_rotation_flip_guard_enabled(checked); Accessible.name: qsTr("Rotation flip protection") }
            }
            WorkbenchControls.SettingRow {
                visible: root.axisIndex >= 3
                theme: root.theme; Layout.fillWidth: true; enabled: root.controller.rotationFlipGuardEnabled !== false
                title: qsTr("Flip jump threshold (°)")
                WorkbenchControls.NumberBox { objectName: "rotationFlipGuardThreshold"; theme: root.theme; value: root.controller.rotationFlipGuardThresholdDeg ?? 60; from: 15; to: 120; stepSize: 5; decimals: 0; Layout.preferredWidth: 132; onValueModified: nextValue => root.controller.set_rotation_flip_guard_threshold_deg(nextValue) }
            }
            WorkbenchControls.Section {
                theme: root.theme; Layout.fillWidth: true; padding: 16
                contentItem: SmartLimitEditor { Layout.fillWidth: true; theme: root.theme; controller: root.controller; axisIndex: root.axisIndex; settings: root.settings }
            }
        }
    }
}
