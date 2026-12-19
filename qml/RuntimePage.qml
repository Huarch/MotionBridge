pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "WorkbenchText.js" as Texts

ScrollView {
    id: root
    required property var theme
    required property var controller
    property bool showHeading: true
    signal sourceRequested()
    signal axesRequested()
    signal deviceRequested()
    signal previewRequested()
    readonly property var route: controller.contactRoutingStatus || ({})
    readonly property var names: ["L0","L1","L2","R0","R1","R2"]
    readonly property var descriptions: Texts.axisLabels()
    function participantLabel(key) {
        const choices=(route.participants||[]).concat(controller.referenceParticipants||[],route.drivenTargets||[])
        const found=choices.find(item=>item.key===key && key)
        return found ? found.label : key ? qsTr("Detected participant") : qsTr("Waiting for data")
    }
    contentWidth: availableWidth; clip: true
    ScrollBar.vertical: AppScrollBar { id: pageScrollBar; darkTheme: root.theme.dark }
    ColumnLayout {
        width: root.availableWidth - (pageScrollBar.visible ? 10 : 0); spacing: 16
        WorkbenchControls.TextLabel { visible: root.showHeading; theme: root.theme; kind: "title"; text: qsTr("Overview") }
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
            theme: root.theme; Layout.fillWidth: true; padding: 20
            contentItem: ColumnLayout {
                spacing: 16
                RowLayout {
                    Layout.fillWidth: true
                    WorkbenchControls.TextLabel { theme: root.theme; kind: "heading"; text: qsTr("Current route") }
                    Item { Layout.fillWidth: true }
                    WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: Texts.modeLabel(root.controller.contactRouting.mode)+" · "+Texts.modeLabel(root.route.mode) }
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
                        WorkbenchControls.TextLabel { theme: root.theme; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: root.route.mode==="DRIVEN"?qsTr("Body following · no contact implied"):root.route.contact===true?(Texts.partLabel(root.route.part)||qsTr("Contact detected")):Texts.reasonLabel(root.route.reason); color: root.route.contact===true?root.theme.good:root.theme.text }
                    }
                }
            }
        }
        WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Targets show the commands prepared for the device, not measured hardware positions.") }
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
