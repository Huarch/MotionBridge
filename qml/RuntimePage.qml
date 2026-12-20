pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "WorkbenchText.js" as Texts

ScrollView {
    id: root
    required property var theme
    required property var controller
    signal deviceRequested()
    readonly property var route: controller.contactRoutingStatus || ({})
    readonly property var names: ["L0","L1","L2","R0","R1","R2"]
    readonly property var descriptions: (qsTr(""), Texts.axisLabels())
    function participantLabel(key) {
        const choices=(route.participants||[]).concat(controller.referenceParticipants||[],route.drivenTargets||[])
        const found=choices.find(item=>item.key===key && key)
        return found ? found.label : key ? qsTr("Detected participant") : qsTr("Waiting for data")
    }
    contentWidth: availableWidth; clip: true
    ScrollBar.vertical: AppScrollBar { id: pageScrollBar; darkTheme: root.theme.dark }
    ColumnLayout {
        width: root.availableWidth - (pageScrollBar.visible ? 10 : 0); spacing: 16
        WorkbenchControls.SettingRow {
            theme: root.theme; Layout.fillWidth: true; glyph: "device"
            title: qsTr("Device output")
            description: root.controller.outputStatus
            WorkbenchControls.ActionButton { theme: root.theme; text: qsTr("Connection settings →"); onClicked: root.deviceRequested() }
        }
        GridLayout {
            Layout.fillWidth: true; columns: width < 620 ? 1 : 2
            columnSpacing: 16; rowSpacing: 16; uniformCellWidths: true
            Repeater {
                model: 2
                WorkbenchControls.Section {
                    id: group
                    required property int index
                    theme: root.theme; padding: 20
                    Layout.fillWidth: true; Layout.minimumWidth: 0
                    contentItem: ColumnLayout {
                        spacing: 0
                        RowLayout {
                            Layout.fillWidth: true; Layout.bottomMargin: 8
                            WorkbenchControls.TextLabel { theme: root.theme; kind: "heading"; text: group.index===0?qsTr("Linear axes"):qsTr("Rotation axes") }
                            Item { Layout.fillWidth: true }
                            WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Motion signal") }
                        }
                        Repeater {
                            model: 3
                            ColumnLayout {
                                id: row
                                required property int index
                                readonly property int axis: group.index*3+index
                                readonly property real target: Number(root.controller.deviceAxes[axis]??.5)
                                readonly property bool outputEnabled: (root.controller.axisOutputSettings[axis]||{}).axisEnabled!==false
                                Layout.fillWidth: true; spacing: 8
                                RowLayout {
                                    Layout.fillWidth: true; Layout.topMargin: 12; spacing: 10
                                    WorkbenchControls.TextLabel { theme: root.theme; text: root.names[row.axis]; font.weight: Font.DemiBold }
                                    WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: row.outputEnabled?root.descriptions[row.axis]:qsTr("Output off"); Layout.fillWidth: true; elide: Text.ElideRight }
                                    WorkbenchControls.TextLabel { objectName: "motionSignal"+row.axis; theme: root.theme; font.pixelSize: 22; font.weight: Font.DemiBold; text: root.controller.streamConnected?Number((root.controller.rawAxes[row.axis]??.5)*100).toFixed(1)+"%":"—" }
                                }
                                Rectangle {
                                    Layout.fillWidth: true; Layout.preferredHeight: 3; radius: 1.5; color: root.theme.border
                                    Rectangle { width: parent.width*Math.max(0,Math.min(1,row.target)); height: parent.height; radius: 1.5; color: row.outputEnabled?root.theme.accent:root.theme.muted; opacity: root.controller.streamConnected?.95:.28 }
                                }
                                RowLayout {
                                    Layout.fillWidth: true; Layout.bottomMargin: 12
                                    WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Device target") }
                                    Item { Layout.fillWidth: true }
                                    WorkbenchControls.TextLabel { objectName: "deviceTarget"+row.axis; theme: root.theme; kind: "caption"; text: (row.target*100).toFixed(1)+"%" }
                                }
                                WorkbenchControls.Divider { visible: row.index<2; theme: root.theme; Layout.fillWidth: true; opacity: .45 }
                            }
                        }
                    }
                }
            }
        }
        WorkbenchControls.Section {
            id: quickTuning
            theme: root.theme; Layout.fillWidth: true; padding: 20
            readonly property real l0Offset: Number((root.controller.axisOutputSettings[0] || {}).offset ?? 0)
            readonly property real smoothing: Number(root.controller.outputSmoothing ?? 0)
            readonly property string activePreset: {
                const g0 = Number(root.controller.axisGains[0] ?? 1)
                const sp = root.controller.axialSpanOverrideEnabled === true
                const cm = Number(root.controller.axialSpanOverrideCm ?? 18)
                const s0 = (root.controller.axisOutputSettings[0] || {}).speedEnabled === true
                if (Math.abs(smoothing - 0.45) < 0.02 && Math.abs(g0 - 0.90) < 0.02 && sp && Math.abs(cm - 14) < 0.2 && s0) return "gentle"
                if (Math.abs(smoothing - 0.15) < 0.02 && Math.abs(g0 - 1.05) < 0.02 && sp && Math.abs(cm - 10) < 0.2 && !s0) return "balanced"
                if (smoothing < 0.02 && Math.abs(g0 - 1.30) < 0.02 && sp && Math.abs(cm - 8) < 0.2 && !s0) return "responsive"
                return ""
            }
            contentItem: ColumnLayout {
                spacing: 14
                RowLayout {
                    Layout.fillWidth: true; spacing: 8
                    WorkbenchControls.TextLabel { theme: root.theme; kind: "heading"; text: qsTr("Quick tuning") }
                    Item { Layout.fillWidth: true }
                    Repeater {
                        model: [
                            {key: "gentle", label: qsTr("Gentle")},
                            {key: "balanced", label: qsTr("Balanced")},
                            {key: "responsive", label: qsTr("Responsive")}
                        ]
                        WorkbenchControls.ActionButton {
                            required property var modelData
                            objectName: "preset_" + modelData.key
                            theme: root.theme; text: modelData.label
                            selected: quickTuning.activePreset === modelData.key
                            quiet: !selected
                            Layout.preferredWidth: 74
                            onClicked: root.controller.apply_feel_preset(modelData.key)
                        }
                    }
                }
                WorkbenchControls.Divider { theme: root.theme; Layout.fillWidth: true; opacity: .45 }
                GridLayout {
                    Layout.fillWidth: true; columns: width < 560 ? 1 : 2
                    columnSpacing: 24; rowSpacing: 12; uniformCellWidths: true
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Smoothing") }
                            Item { Layout.fillWidth: true }
                            WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: Math.round(quickTuning.smoothing * 100) + "%" }
                        }
                        WorkbenchControls.ValueSlider {
                            objectName: "overviewSmoothing"
                            theme: root.theme; Layout.fillWidth: true
                            from: 0; to: 0.85; stepSize: 0.05; value: quickTuning.smoothing
                            onMoved: root.controller.set_output_smoothing(value)
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 4
                        RowLayout {
                            Layout.fillWidth: true
                            WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("L0 center offset") }
                            Item { Layout.fillWidth: true }
                            WorkbenchControls.TextLabel {
                                theme: root.theme; kind: "caption"
                                text: (quickTuning.l0Offset > 0.004 ? "+" : "") + Math.round(quickTuning.l0Offset * 100) + "%"
                            }
                        }
                        WorkbenchControls.ValueSlider {
                            objectName: "overviewL0Offset"
                            theme: root.theme; Layout.fillWidth: true
                            from: -0.30; to: 0.30; stepSize: 0.01; value: quickTuning.l0Offset
                            onMoved: root.controller.set_axis_offset(0, value)
                        }
                    }
                }
                WorkbenchControls.Divider { theme: root.theme; Layout.fillWidth: true; opacity: .45 }
                RowLayout {
                    Layout.fillWidth: true; spacing: 12
                    WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: qsTr("L0 stroke") }
                    Item { Layout.fillWidth: true }
                    WorkbenchControls.Switch {
                        objectName: "overviewAxialSpanOverride"
                        theme: root.theme
                        text: qsTr("Custom physical span")
                        checked: root.controller.axialSpanOverrideEnabled === true
                        onToggled: root.controller.set_axial_span_override_enabled(checked)
                    }
                }
                GridLayout {
                    Layout.fillWidth: true; columns: width < 560 ? 2 : 4
                    columnSpacing: 16; rowSpacing: 12; uniformCellWidths: true
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 6
                        enabled: root.controller.axialSpanOverrideEnabled === true
                        WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Physical span (cm)") }
                        WorkbenchControls.NumberBox {
                            objectName: "overviewAxialSpanCm"
                            theme: root.theme; Layout.fillWidth: true
                            value: root.controller.axialSpanOverrideCm ?? 18
                            from: 5; to: 50; stepSize: .5; decimals: 1
                            onValueModified: nextValue => root.controller.set_axial_span_override_cm(nextValue)
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 6
                        WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Motion gain") }
                        WorkbenchControls.NumberBox {
                            objectName: "overviewL0Gain"
                            theme: root.theme; Layout.fillWidth: true
                            value: root.controller.axisGains[0] ?? 1
                            from: .25; to: 4; stepSize: .05; decimals: 2
                            onValueModified: nextValue => root.controller.set_axis_gain(0, nextValue)
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 6
                        WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Minimum position (%)") }
                        WorkbenchControls.NumberBox {
                            objectName: "overviewL0Min"
                            theme: root.theme; Layout.fillWidth: true
                            value: (root.controller.axisMinimums[0] ?? 0) * 100
                            from: 0; to: Math.max(0, (root.controller.axisMaximums[0] ?? 1) * 100 - 1); stepSize: .5; decimals: 1
                            onValueModified: nextValue => root.controller.set_axis_range(0, nextValue / 100, root.controller.axisMaximums[0] ?? 1)
                        }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 6
                        WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Maximum position (%)") }
                        WorkbenchControls.NumberBox {
                            objectName: "overviewL0Max"
                            theme: root.theme; Layout.fillWidth: true
                            value: (root.controller.axisMaximums[0] ?? 1) * 100
                            from: Math.min(100, (root.controller.axisMinimums[0] ?? 0) * 100 + 1); to: 100; stepSize: .5; decimals: 1
                            onValueModified: nextValue => root.controller.set_axis_range(0, root.controller.axisMinimums[0] ?? 0, nextValue / 100)
                        }
                    }
                }
            }
        }
        WorkbenchControls.Section {
            theme: root.theme; Layout.fillWidth: true; padding: 20
            contentItem: ColumnLayout {
                spacing: 16
                RowLayout {
                    Layout.fillWidth: true
                    WorkbenchControls.TextLabel { theme: root.theme; kind: "heading"; text: qsTr("Current route") }
                    Item { Layout.fillWidth: true }
                    WorkbenchControls.TextLabel {
                        theme: root.theme; kind: "caption"
                        text: {
                            const cfg = qsTr("") + Texts.modeLabel(root.controller.contactRouting.mode)
                            const cur = qsTr("") + Texts.modeLabel(root.route.mode)
                            return cfg === cur ? cfg : (cfg + " · " + cur)
                        }
                    }
                }
                GridLayout {
                    Layout.fillWidth: true; columns: width<520?1:3
                    columnSpacing: 24; rowSpacing: 14; uniformCellWidths: true
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 6
                        WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Reference participant") }
                        WorkbenchControls.TextLabel { theme: root.theme; text: root.participantLabel(root.route.reference); Layout.fillWidth: true; elide: Text.ElideRight }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 6
                        WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Target participant") }
                        WorkbenchControls.TextLabel { theme: root.theme; text: root.participantLabel(root.route.target); Layout.fillWidth: true; elide: Text.ElideRight }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 6
                        WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Contact status") }
                        WorkbenchControls.TextLabel { theme: root.theme; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: root.route.mode==="DRIVEN"?qsTr("Body following"):root.route.contact===true?(Texts.partLabel(root.route.part)||qsTr("Contact detected")):Texts.reasonLabel(root.route.reason); color: root.route.contact===true?root.theme.good:root.theme.text }
                    }
                }
            }
        }
        WorkbenchControls.Section {
            theme: root.theme; Layout.fillWidth: true; Layout.minimumWidth: 0
            padding: 20; topPadding: 12; bottomPadding: monitor.expanded ? 20 : 12
            contentItem: ColumnLayout {
                spacing: 12
                WorkbenchControls.ExpanderButton {
                    id: monitor
                    objectName: "signalMonitorToggle"
                    theme: root.theme; text: qsTr("Signal monitor"); Layout.fillWidth: true
                    onClicked: expanded = !expanded
                }
                Loader {
                    Layout.fillWidth: true; Layout.minimumWidth: 0
                    active: monitor.expanded && root.visible
                    visible: active
                    onActiveChanged: root.controller.set_runtime_diagnostics_enabled(active)
                    sourceComponent: AxisWaveformChart {
                        theme: root.theme; controller: root.controller; names: root.names
                    }
                }
            }
        }
        Item { Layout.preferredHeight: 4 }
    }
}
