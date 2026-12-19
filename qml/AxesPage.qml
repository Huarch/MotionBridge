pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "WorkbenchText.js" as Texts

Item {
    id: root
    required property var theme
    required property var controller
    property bool showHeading: true
    property int selectedAxis: 0
    readonly property var names: ["L0","L1","L2","R0","R1","R2"]
    readonly property var descriptions: Texts.axisLabels()
    readonly property bool shortWindow: height < 440
    clip: true
    ColumnLayout {
        anchors.fill: parent; spacing: 16
        WorkbenchControls.TextLabel { visible: root.showHeading; theme: root.theme; kind: "title"; text: qsTr("Axis tuning") }
        GridLayout {
            Layout.fillWidth: true
            columns: width < 540 ? 3 : 6
            uniformCellWidths: true
            columnSpacing: 8; rowSpacing: 8
            Repeater {
                model: 6
                WorkbenchControls.ActionButton {
                    id: axisButton
                    required property int index
                    objectName: "selectAxis"+index
                    theme: root.theme; selected: root.selectedAxis===index; quiet: true
                    Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.preferredWidth: 1
                    Layout.preferredHeight: root.shortWindow ? 44 : 68
                    background: Rectangle {
                        radius: 6
                        color: axisButton.selected ? root.theme.paper : axisButton.hovered ? root.theme.hover : "transparent"
                        border.color: axisButton.selected ? root.theme.cardBorder : "transparent"
                        Rectangle { anchors.bottom: parent.bottom; anchors.horizontalCenter: parent.horizontalCenter; width: 24; height: 3; radius: 1.5; color: root.theme.accent; visible: axisButton.selected }
                    }
                    contentItem: ColumnLayout {
                        spacing: 4
                        RowLayout {
                            Layout.fillWidth: true; spacing: 6
                            WorkbenchControls.TextLabel { theme: root.theme; text: root.names[axisButton.index]; font.weight: Font.DemiBold }
                            WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: root.descriptions[axisButton.index]; Layout.fillWidth: true; elide: Text.ElideRight }
                        }
                        WorkbenchControls.TextLabel {
                            theme: root.theme; kind: "caption"; visible: !root.shortWindow
                            Layout.fillWidth: true; elide: Text.ElideRight
                            text: (root.controller.axisOutputSettings[axisButton.index] || {}).axisEnabled===false ? qsTr("Off") : qsTr("Gain %1×").arg(Number(root.controller.axisGains[axisButton.index]??1).toFixed(2))
                        }
                    }
                    onClicked: { editor.finishEditing(); root.selectedAxis=index; details.contentItem.contentY=0 }
                }
            }
        }
        ScrollView {
            id: details
            objectName: "axisDetailsScroll"
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumWidth: 0; Layout.minimumHeight: 0
            contentWidth: availableWidth; clip: true
            ScrollBar.vertical: AppScrollBar { id: detailsScrollBar; darkTheme: root.theme.dark }
            AxisEditor { id: editor; objectName: "axisEditor"; width: details.availableWidth - (detailsScrollBar.visible ? 10 : 0); theme: root.theme; controller: root.controller; axisIndex: root.selectedAxis }
        }
    }
}
