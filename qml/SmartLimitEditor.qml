pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root
    required property var theme
    required property var controller
    required property int axisIndex
    required property var settings
    spacing: 14
    readonly property real lowerInput: settings.smartLimitLowerInput ?? .25
    readonly property real lowerFactor: settings.smartLimitLowerFactor ?? 1
    readonly property real upperInput: settings.smartLimitUpperInput ?? .9
    readonly property real upperFactor: settings.smartLimitUpperFactor ?? 0
    function changeCurve(li,lf,ui,uf) { controller.set_axis_smart_limit_curve(axisIndex, li,lf,ui,uf) }
    onSettingsChanged: if(graph)graph.requestPaint()
    WorkbenchControls.Check { objectName: "smartLimitEnabled"; theme: root.theme; text: qsTr("Axis-linked limit"); checked: root.settings.smartLimitEnabled === true; onToggled: root.controller.set_axis_smart_limit_enabled(root.axisIndex, checked) }
    ColumnLayout {
        Layout.fillWidth: true; enabled: root.settings.smartLimitEnabled === true; spacing: 14
        GridLayout {
            Layout.fillWidth: true; columns: width >= 350 ? 2 : 1; uniformCellWidths: true; columnSpacing: 18; rowSpacing: 14
            ColumnLayout {
                Layout.fillWidth: true; spacing: 7
                WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: qsTr("Driver axis") }
                WorkbenchControls.ChoiceBox { objectName: "smartLimitInput"; Layout.fillWidth: true; theme: root.theme; model: ["L0","L1","L2","R0","R1","R2"]; currentIndex: root.settings.smartLimitInputAxis ?? 0; onActivated: index => root.controller.set_axis_smart_limit_input(root.axisIndex,index) }
            }
            ColumnLayout {
                Layout.fillWidth: true; spacing: 7
                WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: qsTr("Limit mode") }
                WorkbenchControls.ChoiceBox { objectName: "smartLimitMode"; Layout.fillWidth: true; theme: root.theme; model: [qsTr("Target value"),qsTr("Speed")]; currentIndex: root.settings.smartLimitMode === "speed" ? 1 : 0; onActivated: index => root.controller.set_axis_smart_limit_mode(root.axisIndex,index===1?"speed":"value") }
            }
        }
        RowLayout {
            visible: root.settings.smartLimitMode !== "speed"; Layout.fillWidth: true
            WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: qsTr("Target position (%)"); Layout.fillWidth: true }
            WorkbenchControls.NumberBox { objectName: "smartLimitTarget"; theme: root.theme; value: (root.settings.smartLimitTargetValue ?? .5)*100; Layout.preferredWidth: 132; onValueModified: nextValue => root.controller.set_axis_smart_limit_target(root.axisIndex,nextValue/100) }
        }
        WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Driver position → allowed motion. Drag either point or edit its values."); Layout.fillWidth: true; wrapMode: Text.WordWrap }
        Item {
            id: plot
            Layout.fillWidth: true; Layout.preferredHeight: 165
            readonly property real plotLeft: 32
            readonly property real plotRight: Math.max(plotLeft+1,width-22)
            readonly property real plotTop: 12
            readonly property real plotBottom: height-27
            readonly property real plotWidth: plotRight-plotLeft
            readonly property real plotHeight: plotBottom-plotTop
            Canvas {
                id: graph
                anchors.fill: parent
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                onPaint: {
                    const c=getContext("2d"); c.clearRect(0,0,width,height)
                    c.strokeStyle=root.theme.border; c.lineWidth=1
                    c.beginPath(); c.moveTo(plot.plotLeft,plot.plotTop); c.lineTo(plot.plotLeft,plot.plotBottom); c.lineTo(plot.plotRight,plot.plotBottom); c.stroke()
                    c.strokeStyle=root.theme.accent; c.lineWidth=2
                    c.beginPath(); c.moveTo(plot.plotLeft,plot.plotBottom-root.lowerFactor*plot.plotHeight)
                    c.lineTo(plot.plotLeft+root.lowerInput*plot.plotWidth,plot.plotBottom-root.lowerFactor*plot.plotHeight)
                    c.lineTo(plot.plotLeft+root.upperInput*plot.plotWidth,plot.plotBottom-root.upperFactor*plot.plotHeight)
                    c.lineTo(plot.plotRight,plot.plotBottom-root.upperFactor*plot.plotHeight); c.stroke()
                }
                Connections { target: root.theme; function onDarkChanged() { graph.requestPaint() } }
            }
            Repeater {
                model: 2
                Rectangle {
                    id: point
                    required property int index
                    x: plot.plotLeft+(index===0?root.lowerInput:root.upperInput)*plot.plotWidth-width/2
                    y: plot.plotBottom-(index===0?root.lowerFactor:root.upperFactor)*plot.plotHeight-height/2
                    width: 16; height: 16; radius: 8
                    color: pointMouse.pressed ? root.theme.accent : (root.theme.dark ? "#2B2B2B" : "#FFFFFF")
                    border.color: root.theme.accent; border.width: 2
                    scale: pointMouse.pressed ? 1.12 : pointMouse.containsMouse ? 1.08 : 1
                    Behavior on scale { NumberAnimation { duration: 100 } }
                    MouseArea {
                        id: pointMouse
                        anchors.fill: parent; anchors.margins: -7
                        hoverEnabled: true
                        cursorShape: Qt.SizeAllCursor
                        function movePoint(mouse) {
                            const pos=mapToItem(plot,mouse.x,mouse.y)
                            let input=Math.max(0,Math.min(1,(pos.x-plot.plotLeft)/plot.plotWidth))
                            const factor=Math.max(0,Math.min(1,(plot.plotBottom-pos.y)/plot.plotHeight))
                            if(point.index===0) root.changeCurve(Math.min(input,root.upperInput-.01),factor,root.upperInput,root.upperFactor)
                            else root.changeCurve(root.lowerInput,root.lowerFactor,Math.max(input,root.lowerInput+.01),factor)
                        }
                        onPositionChanged: mouse => { if(pressed) movePoint(mouse) }
                    }
                }
            }
            WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: "100%"; x: 0; y: plot.plotTop-6 }
            WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: "0%"; x: 10; y: plot.plotBottom-9 }
            WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: "0%"; x: plot.plotLeft; anchors.bottom: parent.bottom }
            WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: "100%"; x: Math.min(parent.width - width, Math.max(plot.plotLeft, plot.plotRight - width)); anchors.bottom: parent.bottom }
        }
        GridLayout {
            Layout.fillWidth: true; columns: width >= 350 ? 2 : 1; uniformCellWidths: true; columnSpacing: 18; rowSpacing: 14
            Repeater {
                model: [qsTr("Start input (%)"),qsTr("Start allowance (%)"),qsTr("End input (%)"),qsTr("End allowance (%)")]
                ColumnLayout {
                    id: curveField
                    required property int index
                    required property string modelData
                    Layout.fillWidth: true; spacing: 7
                    WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: curveField.modelData; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    WorkbenchControls.NumberBox {
                        objectName: "smartCurve"+curveField.index
                        theme: root.theme; Layout.fillWidth: true; decimals: 1; stepSize: 1
                        value: [root.lowerInput,root.lowerFactor,root.upperInput,root.upperFactor][curveField.index]*100
                        from: curveField.index===2?(root.lowerInput+.01)*100:0
                        to: curveField.index===0?(root.upperInput-.01)*100:100
                        onValueModified: nextValue => {
                            const values=[root.lowerInput,root.lowerFactor,root.upperInput,root.upperFactor]
                            values[curveField.index]=nextValue/100
                            root.changeCurve(values[0],values[1],values[2],values[3])
                        }
                    }
                }
            }
        }
    }
}
