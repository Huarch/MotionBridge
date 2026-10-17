pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: panel
    required property var controller
    property bool darkTheme: true
    objectName: "dynamicMotionPanel"
    implicitHeight: content.implicitHeight + 32
    radius: 14
    color: darkTheme ? "#111824" : "#FFFFFF"
    border.color: outline

    readonly property color outline: darkTheme ? "#263144" : "#D7E0EC"
    readonly property color primaryText: darkTheme ? "#EAF0F8" : "#182334"
    readonly property color secondaryText: darkTheme ? "#A0AEC2" : "#536276"
    readonly property color mutedText: darkTheme ? "#7D8BA2" : "#69788F"
    readonly property color accent: darkTheme ? "#91A4FF" : "#4E62C7"
    readonly property color primary: "#667DFF"
    readonly property int selectedCount: {
        let count = 0
        for (let index = 0; index < 6; ++index)
            if (controller.dynamicMotionTemplates & (1 << index)) ++count
        return count
    }

    component TemplateOption: AbstractButton {
        id: option
        required property int templateIndex
        required property string detail
        checkable: true
        hoverEnabled: true
        implicitHeight: 68
        Layout.fillWidth: true
        Layout.minimumWidth: 0
        padding: 12
        Accessible.description: detail

        background: Rectangle {
            radius: 10
            color: option.down ? (panel.darkTheme ? "#243454" : "#DCE5FC")
                : option.checked ? (panel.darkTheme ? "#1A2740" : "#EDF1FF")
                : option.hovered ? (panel.darkTheme ? "#1A2333" : "#F2F5FA")
                : (panel.darkTheme ? "#141D2C" : "#F8FAFD")
            border.width: 1
            border.color: option.activeFocus ? panel.accent
                : option.checked ? (panel.darkTheme ? "#5066AE" : "#A8B5EA")
                : option.hovered ? (panel.darkTheme ? "#3A4963" : "#BCC9DC") : panel.outline
            Behavior on color { ColorAnimation { duration: 110 } }
            Behavior on border.color { ColorAnimation { duration: 110 } }
        }
        contentItem: RowLayout {
            spacing: 11
            Canvas {
                id: motif
                Layout.preferredWidth: 34
                Layout.preferredHeight: 34
                readonly property color ink: option.checked ? panel.accent : panel.mutedText
                onInkChanged: requestPaint()
                onPaint: {
                    const context = getContext("2d")
                    context.clearRect(0, 0, width, height)
                    context.strokeStyle = ink
                    context.lineWidth = 1.65
                    context.lineCap = "round"
                    context.lineJoin = "round"
                    const draw = function(curve, opacity) {
                        context.globalAlpha = opacity
                        context.beginPath()
                        for (let index = 0; index <= 48; ++index) {
                            const point = curve(index / 48)
                            const x = 4 + point[0] * (width - 8)
                            const y = 4 + point[1] * (height - 8)
                            if (index === 0) context.moveTo(x, y)
                            else context.lineTo(x, y)
                        }
                        context.stroke()
                    }
                    switch (option.templateIndex) {
                    case 0:
                        draw(t => [t, 0.5 + 0.38 * Math.sin(t * Math.PI * 2)], 1)
                        draw(t => [t, 0.5 + 0.15 * Math.sin(t * Math.PI * 2)], 0.35)
                        break
                    case 1:
                        draw(t => [0.12 + 0.76 * t, 0.9 - 0.8 * t + 0.12 * Math.sin(t * Math.PI)], 1)
                        break
                    case 2:
                        draw(t => [0.5 - 0.34 * Math.sin(t * Math.PI * 2), 1 - t], 1)
                        break
                    case 3:
                        draw(t => [0.5 + 0.34 * Math.sin(t * Math.PI * 2), 0.5 + 0.46 * Math.cos(t * Math.PI * 2)], 1)
                        break
                    case 4:
                        draw(t => [t, 0.78 - 0.62 * Math.pow(Math.sin(t * Math.PI * 2), 8)], 1)
                        break
                    case 5:
                        draw(t => [t, 0.5 + 0.33 * Math.sin(t * Math.PI * 2)], 1)
                        draw(t => [t, 0.5 - 0.33 * Math.sin(t * Math.PI * 2)], 0.4)
                        break
                    }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                spacing: 4
                Label {
                    Layout.fillWidth: true
                    text: option.text
                    color: panel.primaryText
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Label {
                    Layout.fillWidth: true
                    text: option.detail
                    color: panel.secondaryText
                    font.pixelSize: 10
                    elide: Text.ElideRight
                }
            }
            Rectangle {
                Layout.preferredWidth: 16
                Layout.preferredHeight: 16
                radius: 5
                color: option.checked ? panel.primary : "transparent"
                border.width: option.checked ? 0 : 1
                border.color: panel.darkTheme ? "#56647A" : "#A9B6C9"
                Canvas {
                    anchors.centerIn: parent
                    width: 10; height: 10
                    visible: option.checked
                    onPaint: {
                        const context = getContext("2d")
                        context.clearRect(0, 0, width, height)
                        context.strokeStyle = "#FFFFFF"
                        context.lineWidth = 1.6
                        context.lineCap = "round"
                        context.lineJoin = "round"
                        context.beginPath()
                        context.moveTo(2, 5)
                        context.lineTo(4, 7)
                        context.lineTo(8, 3)
                        context.stroke()
                    }
                }
            }
        }
        AppToolTip {
            visible: option.hovered || option.activeFocus
            text: option.text + " · " + option.detail
            darkTheme: panel.darkTheme
        }
    }

    ColumnLayout {
        id: content
        anchors.fill: parent
        anchors.margins: 16
        spacing: 12
        RowLayout {
            Layout.fillWidth: true
            spacing: 20
            ColumnLayout {
                Layout.fillWidth: true
                spacing: 5
                RowLayout {
                    spacing: 9
                    Label {
                        text: qsTr("DYNAMIC ENHANCEMENT")
                        color: panel.primaryText
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        font.letterSpacing: 0.4
                    }
                    Label {
                        text: (panel.controller.dynamicMotionEnabled
                            ? qsTr("%1 selected · combine freely")
                            : qsTr("%1 selected · ready when enabled")).arg(panel.selectedCount)
                        color: panel.mutedText
                        font.pixelSize: 10
                    }
                }
                Label {
                    Layout.fillWidth: true
                    text: qsTr("More variety, in step with the animation.")
                    color: panel.secondaryText
                    font.pixelSize: 10
                    elide: Text.ElideRight
                }
            }
            ColumnLayout {
                Layout.preferredWidth: panel.width < 740 ? 142 : 196
                Layout.maximumWidth: panel.width < 740 ? 142 : 196
                spacing: 5
                RowLayout {
                    Layout.fillWidth: true
                    Label { text: qsTr("STRENGTH"); color: panel.mutedText; font.pixelSize: 9; font.weight: Font.DemiBold }
                    Item { Layout.fillWidth: true }
                    Label {
                        text: Math.round(strengthSlider.value) + "%"
                        color: panel.controller.dynamicMotionEnabled ? panel.accent : panel.secondaryText
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                    }
                }
                Slider {
                    id: strengthSlider
                    objectName: "dynamicMotionStrength"
                    Layout.fillWidth: true
                    implicitHeight: 18
                    from: 0; to: 100; stepSize: 5
                    enabled: panel.controller.dynamicMotionEnabled
                    value: panel.controller.dynamicMotionStrength
                    leftPadding: 5; rightPadding: 5
                    Accessible.name: qsTr("STRENGTH")
                    onMoved: if (!pressed) panel.controller.set_dynamic_motion_strength(value)
                    onPressedChanged: if (!pressed) panel.controller.set_dynamic_motion_strength(value)
                    background: Rectangle {
                        x: strengthSlider.leftPadding
                        y: (strengthSlider.height - height) / 2
                        width: strengthSlider.availableWidth
                        height: 4; radius: 2
                        color: panel.darkTheme ? "#303C51" : "#DDE4F0"
                        Rectangle {
                            width: parent.width * strengthSlider.visualPosition
                            height: parent.height; radius: 2
                            color: strengthSlider.enabled ? panel.primary : panel.mutedText
                        }
                    }
                    handle: Rectangle {
                        x: strengthSlider.leftPadding + strengthSlider.visualPosition * (strengthSlider.availableWidth - width)
                        y: (strengthSlider.height - height) / 2
                        width: 10; height: 10; radius: 5
                        color: strengthSlider.enabled ? (panel.darkTheme ? "#CFD8FF" : panel.primary) : panel.mutedText
                        border.width: strengthSlider.activeFocus ? 2 : 0
                        border.color: panel.accent
                    }
                }
            }
            AbstractButton {
                id: master
                objectName: "dynamicMotionToggle"
                checkable: true
                hoverEnabled: true
                checked: panel.controller.dynamicMotionEnabled
                onClicked: panel.controller.set_dynamic_motion_enabled(checked)
                Accessible.name: qsTr("DYNAMIC ENHANCEMENT")
                implicitWidth: 42; implicitHeight: 28
                background: Rectangle {
                    y: 4; height: 20; width: 38; radius: 10
                    color: master.checked ? panel.primary : (panel.darkTheme ? "#344057" : "#CAD4E3")
                    border.width: master.activeFocus ? 2 : 1
                    border.color: master.activeFocus ? panel.accent : "transparent"
                    Rectangle {
                        x: master.checked ? 21 : 3
                        y: 3; width: 14; height: 14; radius: 7
                        color: "#FFFFFF"
                        Behavior on x { NumberAnimation { duration: 110; easing.type: Easing.OutCubic } }
                    }
                }
                contentItem: Item {}
                AppToolTip {
                    visible: master.hovered
                    text: master.checked ? qsTr("Enhancement on") : qsTr("Enhancement off · choose templates before enabling")
                    darkTheme: panel.darkTheme
                }
            }
        }
        GridLayout {
            Layout.fillWidth: true
            columns: panel.width >= 900 ? 3 : 2
            columnSpacing: 8; rowSpacing: 8
            Repeater {
                model: [
                    { name: qsTr("Depth variation"), detail: qsTr("Vary depth and feel gradually") },
                    { name: qsTr("Synchronous arc"), detail: qsTr("Surge follows the main stroke") },
                    { name: qsTr("Reverse-S coupling"), detail: qsTr("Bend the path across the midpoint") },
                    { name: qsTr("Phase orbit"), detail: qsTr("Different paths out and back") },
                    { name: qsTr("Turn pulses"), detail: qsTr("A brief accent around each turn") },
                    { name: qsTr("Multi-axis sway"), detail: qsTr("Slow sway and rotation accents") }
                ]
                delegate: TemplateOption {
                    required property int index
                    required property var modelData
                    objectName: "dynamicTemplate" + index
                    templateIndex: index
                    text: modelData.name
                    detail: modelData.detail
                    checked: (panel.controller.dynamicMotionTemplates & (1 << index)) !== 0
                    onClicked: panel.controller.set_dynamic_motion_template(index, checked)
                }
            }
        }
        Label {
            Layout.fillWidth: true
            text: qsTr("Changes blend with movement; pauses hold. Intiface: stroke only. USB / Wi-Fi: enabled axes.")
            color: panel.mutedText
            font.pixelSize: 10
            wrapMode: Text.WordWrap
        }
    }
}
