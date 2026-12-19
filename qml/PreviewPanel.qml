pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    required property var theme
    property var axes: [.5,.5,.5,.5,.5,.5]
    property bool streamConnected: false
    property bool outputEnabled: false
    property bool gridVisible: true
    readonly property var names: ["L0","L1","L2","R0","R1","R2"]
    function target(index) {
        const value=Number(axes[index])
        return Number.isFinite(value)?Math.max(0,Math.min(1,value)):.5
    }
    ColumnLayout {
        anchors.fill: parent; spacing: 12
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            WorkbenchControls.TextLabel { theme: root.theme; text: "SR6 / OSR"; font.weight: Font.DemiBold }
            Item { Layout.fillWidth: true }
            Rectangle { Layout.preferredWidth: 5; Layout.preferredHeight: 5; radius: 3; color: root.streamConnected?root.theme.good:root.theme.muted }
            WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: root.streamConnected?qsTr("Receiving motion"):qsTr("Waiting for game input") }
        }
        Item {
            objectName: "previewToolbar"
            Layout.fillWidth: true
            implicitHeight: root.width<540?78:36
            RowLayout {
                id: viewButtons
                anchors.left: parent.left; anchors.top: parent.top; spacing: 4
                Repeater {
                    model: [{key:"perspective",label:qsTr("3D"),yaw:54,pitch:24},{key:"front",label:qsTr("Front"),yaw:90,pitch:0},{key:"side",label:qsTr("Side"),yaw:0,pitch:0},{key:"top",label:qsTr("Top"),yaw:54,pitch:89}]
                    WorkbenchControls.ActionButton {
                        required property var modelData
                        objectName: "previewView_"+modelData.key
                        theme: root.theme; text: modelData.label
                        selected: scene.currentView===modelData.key||(modelData.key==="perspective"&&scene.currentView==="custom")
                        quiet: !selected
                        Layout.preferredWidth: 56
                        onClicked: modelData.key==="perspective"?scene.resetCamera():scene.setAxisView(modelData.yaw,modelData.pitch)
                    }
                }
            }
            RowLayout {
                anchors.right: parent.right
                anchors.top: root.width<540?viewButtons.bottom:parent.top
                anchors.topMargin: root.width<540?6:0
                spacing: 4
                WorkbenchControls.ActionButton { id: zoomOutBtn; theme: root.theme; quiet: true; glyph: "zoomOut"; Layout.preferredWidth: 34; leftPadding: 7; rightPadding: 7; onClicked: scene.zoom(1.15); Accessible.name: qsTr("Zoom out"); AppToolTip { theme: root.theme; visible: zoomOutBtn.hovered; text: qsTr("Zoom out") } }
                WorkbenchControls.ActionButton { id: zoomInBtn; theme: root.theme; quiet: true; glyph: "zoomIn"; Layout.preferredWidth: 34; leftPadding: 7; rightPadding: 7; onClicked: scene.zoom(1/1.15); Accessible.name: qsTr("Zoom in"); AppToolTip { theme: root.theme; visible: zoomInBtn.hovered; text: qsTr("Zoom in") } }
                WorkbenchControls.ActionButton { id: resetViewBtn; objectName: "previewResetView"; theme: root.theme; quiet: true; glyph: "reset"; Layout.preferredWidth: 34; leftPadding: 7; rightPadding: 7; onClicked: scene.resetCamera(); Accessible.name: qsTr("Reset view"); AppToolTip { theme: root.theme; visible: resetViewBtn.hovered; text: qsTr("Reset view") } }
                WorkbenchControls.ActionButton { id: gridBtn; objectName: "previewGrid"; theme: root.theme; quiet: !selected; selected: root.gridVisible; glyph: "grid"; Layout.preferredWidth: 34; leftPadding: 7; rightPadding: 7; onClicked: root.gridVisible=!root.gridVisible; Accessible.name: qsTr("Reference grid"); AppToolTip { theme: root.theme; visible: gridBtn.hovered; text: qsTr("Reference grid") } }
            }
        }
        OsrPreview {
            id: scene
            objectName: "previewScene"
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 100
            darkTheme: root.theme.dark; solidSurface: root.theme.solidPanels; showGrid: root.gridVisible
            l0: root.target(0); l1: root.target(1); l2: root.target(2)
            r0: root.target(3); r1: root.target(4); r2: root.target(5)
        }
        GridLayout {
            Layout.fillWidth: true; columns: width<560?3:6
            columnSpacing: 6; rowSpacing: 6; uniformCellWidths: true
            Repeater {
                model: 6
                WorkbenchControls.Section {
                    id: reading
                    required property int index
                    theme: root.theme; padding: 8
                    Layout.fillWidth: true; Layout.minimumWidth: 0
                    contentItem: ColumnLayout {
                        spacing: 6
                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: root.names[reading.index] }
                            Item { Layout.fillWidth: true }
                            WorkbenchControls.TextLabel { objectName: "previewTarget"+reading.index; theme: root.theme; font.pixelSize: 12; text: (root.target(reading.index)*100).toFixed(1)+"%" }
                        }
                        Rectangle {
                            Layout.fillWidth: true; Layout.preferredHeight: 2; radius: 1; color: root.theme.border
                            Rectangle { width: parent.width*root.target(reading.index); height: parent.height; radius: 1; color: root.theme.accent; opacity: root.streamConnected?.85:.35 }
                        }
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Device targets · not physical position feedback"); Layout.fillWidth: true; elide: Text.ElideRight }
            WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: root.outputEnabled?qsTr("Output enabled"):qsTr("Output not enabled") }
        }
        WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; Layout.fillWidth: true; elide: Text.ElideRight; text: width<540?qsTr("Drag to orbit · Wheel to zoom"):qsTr("Drag to orbit · Right drag to pan · Wheel to zoom") }
    }
}
