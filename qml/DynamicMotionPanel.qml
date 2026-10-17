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
    readonly property var templates: [
        { bit: 9, name: qsTr("Paired-cycle sway"), detail: qsTr("0:00 · six-axis pattern over two cycles"), curve: [[0.0,0.9],[0.049303,0.87],[0.199357,0.53],[0.249732,0.5],[0.300107,0.53],[0.449089,0.87],[0.499464,0.9],[0.549839,0.87],[0.698821,0.53],[0.750268,0.5],[0.799571,0.53],[0.949625,0.87],[1.0,0.9]], auxiliaryCurve: [[0.0,0.8],[0.098607,0.75],[0.399786,0.25],[0.499464,0.2],[0.599143,0.25],[0.89925,0.75],[1.0,0.8]] },
        { bit: 1, name: qsTr("Synchronous flow"), detail: qsTr("1:20 · stroke and surge rise together"), curve: [[0.0,0.5],[0.131429,0.53],[0.532857,0.87],[0.665714,0.9],[0.732857,0.87],[0.931429,0.53],[1.0,0.5]], auxiliaryCurve: [[0.0,0.4],[0.131429,0.43],[0.532857,0.77],[0.665714,0.8],[0.732857,0.77],[0.931429,0.43],[1.0,0.4]] },
        { bit: 3, name: qsTr("Phase-shifted flow"), detail: qsTr("2:00 · delayed surge with pitch"), curve: [[0.0,0.0],[0.050375,0.06],[0.200429,0.74],[0.250804,0.8],[0.300107,0.74],[0.449089,0.06],[0.500536,0.0],[0.549839,0.06],[0.699893,0.74],[0.750268,0.8],[0.799571,0.74],[0.949625,0.06],[1.0,0.0]], auxiliaryCurve: [[0.0,0.566667],[0.021436,0.66],[0.053591,0.7],[0.093248,0.66],[0.210075,0.24],[0.250804,0.2],[0.393355,0.2],[0.424437,0.24],[0.521972,0.66],[0.554126,0.7],[0.593783,0.66],[0.710611,0.24],[0.750268,0.2],[0.893891,0.2],[0.924973,0.24],[1.0,0.566667]] },
        { bit: 4, name: qsTr("Hold and press"), detail: qsTr("2:30 · hold, press and return"), curve: [[0.0,0.8],[0.098712,0.74],[0.399142,0.06],[0.5,0.0],[0.600858,0.06],[0.899142,0.74],[1.0,0.8]], auxiliaryCurve: [[0.0,0.3],[0.356223,0.3],[0.420601,0.34],[0.613734,0.76],[0.678112,0.8],[0.742489,0.76],[0.935622,0.34],[1.0,0.3]] },
        { bit: 6, name: qsTr("Compound double stroke"), detail: qsTr("2:46 · full stroke with a short return"), curve: [[0.0,0.3],[0.085837,0.34],[0.343348,0.76],[0.429185,0.8],[0.714592,0.3],[0.858369,0.5],[1.0,0.3]], auxiliaryCurve: [[0.0,0.45725],[0.313305,0.22],[0.429185,0.2],[0.512876,0.22],[0.770386,0.48],[0.858369,0.5],[0.969957,0.48],[1.0,0.45725]] },
        { bit: 2, name: qsTr("Rotating flow"), detail: qsTr("3:01 · linked twist, roll and pitch"), curve: [[0.0,0.2],[0.110855,0.25],[0.444573,0.75],[0.557737,0.8],[0.645497,0.75],[0.911085,0.25],[1.0,0.2]], auxiliaryCurve: [[0.0,0.334783],[0.045035,0.25],[0.133949,0.2],[0.245958,0.25],[0.579677,0.75],[0.692841,0.8],[0.7806,0.75],[1.0,0.334783]] },
        { bit: 12, name: qsTr("Pitch flow"), detail: qsTr("3:11 · wider stroke with pitch"), curve: [[0.0,0.0],[0.110727,0.06],[0.445213,0.74],[0.557093,0.8],[0.645905,0.74],[0.910035,0.06],[1.0,0.0]], auxiliaryCurve: [[0.0,0.552703],[0.177624,0.85],[0.27797,0.9],[0.378316,0.85],[0.677047,0.35],[0.778547,0.3],[0.877739,0.35],[1.0,0.552703]] },
        { bit: 14, name: qsTr("Short deep stroke"), detail: qsTr("3:14 · short stroke, surge and pitch"), curve: [[0.0,0.96],[0.5,0.66],[1.0,0.96]], auxiliaryCurve: [[0.0,0.7],[0.5,0.5],[1.0,0.7]] },
        { bit: 10, name: qsTr("Held twist and sway"), detail: qsTr("3:15 · held twist with surge and sway"), curve: [[0.0,0.0],[0.100642,0.06],[0.398287,0.64],[0.498929,0.7],[0.599572,0.64],[0.897216,0.06],[1.0,0.0]], auxiliaryCurve: [[0.0,0.5],[0.100642,0.54],[0.398287,0.96],[0.498929,1.0],[0.599572,0.96],[0.897216,0.54],[1.0,0.5]] },
        { bit: 11, name: qsTr("Combined press"), detail: qsTr("3:30 · surge and pitch after a hold"), curve: [[0.0,0.86],[0.100642,0.79],[0.398287,0.07],[0.498929,0.0],[0.599572,0.07],[0.897216,0.79],[1.0,0.86]], auxiliaryCurve: [[0.0,0.5],[0.394004,0.5],[0.449679,0.48],[0.620985,0.32],[0.678801,0.3],[0.743041,0.32],[0.933619,0.48],[1.0,0.5]] },
        { bit: 13, name: qsTr("Opposing surge"), detail: qsTr("4:28 · surge opposes the main stroke"), curve: [[0.0,0.0],[0.117949,0.08],[0.471795,0.88],[0.589744,0.96],[0.671795,0.88],[0.917436,0.08],[1.0,0.0]], auxiliaryCurve: [[0.0,0.5],[0.117949,0.47],[0.471795,0.13],[0.589744,0.1],[0.671795,0.13],[0.917436,0.47],[1.0,0.5]] }
    ]
    readonly property int selectedCount: {
        let count = 0
        for (const entry of templates)
            if (controller.dynamicMotionTemplates & (1 << entry.bit)) ++count
        return count
    }

    component ScheduleButton: AbstractButton {
        id: scheduleButton
        hoverEnabled: true
        implicitWidth: Math.max(28, implicitContentWidth + 22)
        implicitHeight: 30
        padding: 6
        background: Rectangle {
            radius: 7
            color: scheduleButton.checked ? (panel.darkTheme ? "#273755" : "#E1E8FF")
                : scheduleButton.hovered ? (panel.darkTheme ? "#1E2A3D" : "#F0F3FA") : "transparent"
            border.width: scheduleButton.activeFocus ? 1 : 0
            border.color: panel.accent
        }
        contentItem: Label {
            text: scheduleButton.text
            color: !scheduleButton.enabled ? panel.mutedText : scheduleButton.checked ? panel.accent : panel.secondaryText
            font.pixelSize: 11
            font.weight: scheduleButton.checked ? Font.DemiBold : Font.Normal
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
    }

    component CycleCounter: RowLayout {
        id: counter
        required property string title
        required property int value
        required property int maximum
        signal edited(int value)
        spacing: 4
        Label { text: counter.title; color: panel.secondaryText; font.pixelSize: 10 }
        ScheduleButton {
            text: "−"
            enabled: counter.value > 1
            Accessible.name: qsTr("Reduce %1").arg(counter.title)
            onClicked: counter.edited(counter.value - 1)
        }
        Label {
            text: counter.value
            color: panel.primaryText; font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
            Layout.preferredWidth: 18
        }
        ScheduleButton {
            text: "+"
            enabled: counter.value < counter.maximum
            Accessible.name: qsTr("Increase %1").arg(counter.title)
            onClicked: counter.edited(counter.value + 1)
        }
    }

    component TemplateOption: AbstractButton {
        id: option
        required property int templateIndex
        required property string detail
        required property var curve
        required property var auxiliaryCurve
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
                    const drawProfile = function(points) {
                        draw(t => {
                            for (let index = 1; index < points.length; ++index) {
                                if (t > points[index][0]) continue
                                let u = (t - points[index-1][0]) / (points[index][0] - points[index-1][0])
                                u = u * u * (3 - 2 * u)
                                const value = points[index-1][1] + (points[index][1] - points[index-1][1]) * u
                                return [t, 0.9 - 0.8 * value]
                            }
                            return [t, 0.9 - 0.8 * points[points.length-1][1]]
                        }, 1)
                    }
                    drawProfile(option.curve)
                    context.globalAlpha = 0.45
                    // The secondary trace is another axis from the same sample.
                    context.beginPath()
                    for (let i = 0; i < option.auxiliaryCurve.length; ++i) {
                        const point = option.auxiliaryCurve[i]
                        const x = 4 + point[0] * (width - 8)
                        const y = 4 + (0.9 - 0.8 * point[1]) * (height - 8)
                        if (i === 0) context.moveTo(x, y)
                        else context.lineTo(x, y)
                    }
                    context.stroke()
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

    component TemplateGrid: GridLayout {
        id: templateGrid
        required property var options
        Layout.fillWidth: true
        columns: panel.width >= 900 ? 3 : 2
        columnSpacing: 8; rowSpacing: 8
        Repeater {
            model: templateGrid.options
            delegate: TemplateOption {
                required property var modelData
                objectName: "dynamicTemplate" + modelData.bit
                templateIndex: modelData.bit
                text: modelData.name
                detail: modelData.detail
                curve: modelData.curve
                auxiliaryCurve: modelData.auxiliaryCurve
                checked: (panel.controller.dynamicMotionTemplates & (1 << templateIndex)) !== 0
                onClicked: panel.controller.set_dynamic_motion_template(templateIndex, checked)
            }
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
                            ? qsTr("%1 selected · random pool")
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
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: scheduleContent.implicitHeight + 20
            radius: 10
            color: panel.darkTheme ? "#141D2C" : "#F8FAFD"
            border.color: panel.outline
            ColumnLayout {
                id: scheduleContent
                anchors.fill: parent; anchors.margins: 10
                spacing: 7
                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12
                    RowLayout {
                        spacing: 2
                        Repeater {
                            model: [qsTr("Continuous random"), qsTr("Intermittent random")]
                            delegate: ScheduleButton {
                                required property int index
                                required property string modelData
                                objectName: "dynamicMode" + index
                                text: modelData
                                checked: panel.controller.dynamicMotionMode === index
                                onClicked: panel.controller.set_dynamic_motion_schedule(index,
                                    panel.controller.dynamicMotionRestCycles, panel.controller.dynamicMotionActiveCycles)
                            }
                        }
                    }
                    Item { Layout.fillWidth: true }
                    RowLayout {
                        spacing: 12
                        CycleCounter {
                            visible: panel.controller.dynamicMotionMode !== 0
                            title: qsTr("Normal cycles")
                            value: panel.controller.dynamicMotionRestCycles; maximum: 16
                            onEdited: value => panel.controller.set_dynamic_motion_schedule(panel.controller.dynamicMotionMode,
                                value, panel.controller.dynamicMotionActiveCycles)
                        }
                        CycleCounter {
                            title: qsTr("Cycles per pattern")
                            value: panel.controller.dynamicMotionActiveCycles; maximum: 8
                            onEdited: value => panel.controller.set_dynamic_motion_schedule(panel.controller.dynamicMotionMode,
                                panel.controller.dynamicMotionRestCycles, value)
                        }
                    }
                }
                Label {
                    Layout.fillWidth: true
                    text: panel.controller.dynamicMotionMode === 0
                        ? qsTr("Randomly choose one complete pattern per block; avoid repeats. Two-cycle patterns finish both cycles.")
                        : qsTr("Alternate normal cycles and one randomly selected pattern. Pauses hold position and cycle count.")
                    color: panel.mutedText; font.pixelSize: 10
                    wrapMode: Text.WordWrap
                }
            }
        }
        Label {
            text: qsTr("SCRIPT SAMPLES · choose a random pool")
            color: panel.secondaryText; font.pixelSize: 10; font.weight: Font.DemiBold
        }
        TemplateGrid { options: panel.templates }
        Label {
            Layout.fillWidth: true
            text: qsTr("Each sample replaces the whole pose; strength scales travel. All six axes share the original timing.")
            color: panel.mutedText; font.pixelSize: 10
            wrapMode: Text.WordWrap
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
