pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import "WorkbenchText.js" as Texts

ColumnLayout {
    id: chart
    objectName: "axisWaveformChart"
    required property var theme
    required property var controller
    required property var names
    readonly property var diagnostics: controller.runtimeDiagnostics
    property int axis: 0
    property bool frozen: false
    spacing: 14

    // One fixed ring for all six traces: switching axes also works while frozen.
    // Each sample stores wall time, six raw values, then six device targets.
    readonly property int capacity: 384
    readonly property int windowMs: 5000
    readonly property int stride: 13
    readonly property var samples: new Float64Array(capacity * stride)
    property int head: 0
    property int count: 0
    property double endTime: 0
    property double lastPaint: 0

    function clearHistory() {
        count = 0
        head = 0
        plot.requestPaint()
    }
    function sample() {
        const now = Date.now()
        if (now < endTime || now - endTime > windowMs) clearHistory()
        const raw = controller.rawAxes, device = controller.deviceAxes
        const start = head * stride
        samples[start] = now
        for (let i = 0; i < 6; ++i) {
            samples[start + 1 + i] = raw[i] ?? 0.5
            samples[start + 7 + i] = device[i] ?? 0.5
        }
        head = (head + 1) % capacity
        count = Math.min(count + 1, capacity)
        endTime = now
        if (now - lastPaint >= 32 || now < lastPaint) {
            lastPaint = now
            plot.requestPaint()
        }
    }
    Timer {
        interval: 16; repeat: true; triggeredOnStart: true
        running: chart.visible && !chart.frozen
        onTriggered: chart.sample()
    }
    onAxisChanged: plot.requestPaint()
    onFrozenChanged: plot.requestPaint()

    GridLayout {
        Layout.fillWidth: true
        columns: chart.width < 520 ? 1 : 2
        rowSpacing: 8; columnSpacing: 16
        RowLayout {
            Layout.fillWidth: true; spacing: 2
            Repeater {
                model: chart.names
                WorkbenchControls.TabButton {
                    required property int index
                    required property string modelData
                    objectName: "monitorAxis" + index
                    theme: chart.theme; text: modelData
                    Layout.fillWidth: true; Layout.maximumWidth: 58; Layout.minimumWidth: 32
                    leftPadding: 4; rightPadding: 4
                    selected: chart.axis === index
                    onClicked: chart.axis = index
                }
            }
            Item { Layout.fillWidth: true; Layout.preferredWidth: 0 }
        }
        RowLayout {
            Layout.alignment: Qt.AlignRight; spacing: 8
            WorkbenchControls.ActionButton {
                objectName: "monitorFreeze"; theme: chart.theme
                text: chart.frozen ? qsTr("Resume") : qsTr("Freeze")
                selected: chart.frozen
                onClicked: chart.frozen = !chart.frozen
            }
            WorkbenchControls.ActionButton {
                objectName: "monitorClear"; theme: chart.theme; text: qsTr("Clear")
                onClicked: chart.clearHistory()
            }
        }
    }
    RowLayout {
        Layout.fillWidth: true; spacing: 8
        Row {
            spacing: 3
            Layout.alignment: Qt.AlignVCenter
            Repeater {
                model: 3
                Rectangle { width: 5; height: 2; color: chart.theme.secondary; opacity: .75 }
            }
        }
        WorkbenchControls.TextLabel { theme: chart.theme; kind: "secondary"; text: qsTr("Raw signal"); Layout.rightMargin: 12 }
        Rectangle { implicitWidth: 22; implicitHeight: 2; color: chart.theme.accent }
        WorkbenchControls.TextLabel { theme: chart.theme; kind: "secondary"; text: qsTr("Device target") }
        Item { Layout.fillWidth: true }
        WorkbenchControls.TextLabel { theme: chart.theme; kind: "caption"; text: chart.names[chart.axis] + "  ·  5 s" }
    }
    Canvas {
        id: plot
        objectName: "signalPlot"
        Layout.fillWidth: true; Layout.preferredHeight: 192
        readonly property bool dark: chart.theme.dark
        onDarkChanged: requestPaint()
        onWidthChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const left = 42, top = 10, w = width - left - 12, h = height - top - 26
            if (w <= 0) return
            ctx.font = "12px 'Segoe UI'"
            ctx.fillStyle = chart.theme.muted
            ctx.strokeStyle = chart.theme.border
            ctx.lineWidth = 1
            ctx.textBaseline = "middle"
            ctx.textAlign = "right"
            ctx.beginPath()
            for (let i = 0; i <= 4; ++i) {
                const y = top + h * i / 4
                ctx.fillText((100 - i * 25) + "%", left - 8, y)
                ctx.moveTo(left, y); ctx.lineTo(left + w, y)
            }
            ctx.textAlign = "center"
            for (let i = 0; i <= 5; ++i) {
                const x = left + w * i / 5
                ctx.fillText((i - 5) + " s", x, top + h + 16)
                ctx.moveTo(x, top); ctx.lineTo(x, top + h)
            }
            ctx.stroke()
            const ring = chart.samples, stride = chart.stride, size = chart.capacity
            const n = chart.count, begin = chart.endTime - chart.windowMs
            const first = (chart.head - n + size) % size
            const scale = w / chart.windowMs
            ctx.lineJoin = "round"
            for (let series = 0; series < 2; ++series) {
                const field = 1 + chart.axis + series * 6
                ctx.strokeStyle = series ? chart.theme.accent : chart.theme.secondary
                ctx.globalAlpha = series ? 1 : .75
                ctx.lineWidth = series ? 2 : 1.5
                ctx.setLineDash(series ? [] : [5, 3])
                ctx.beginPath()
                let previous = 0
                for (let i = 0; i < n; ++i) {
                    const pos = ((first + i) % size) * stride
                    const time = ring[pos]
                    if (time < begin) continue
                    const x = left + (time - begin) * scale
                    const y = top + (1 - Math.max(0, Math.min(1, ring[pos + field]))) * h
                    // Break across pauses, but keep every point, including one-sample spikes.
                    if (time - previous > 150) ctx.moveTo(x, y)
                    else ctx.lineTo(x, y)
                    previous = time
                }
                ctx.stroke()
            }
        }
    }
    WorkbenchControls.Divider { theme: chart.theme; Layout.fillWidth: true }
    component Metric: ColumnLayout {
        property string label
        property string value
        property color ink: chart.theme.text
        Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 4
        WorkbenchControls.TextLabel { theme: chart.theme; kind: "caption"; text: parent.label; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        WorkbenchControls.TextLabel { theme: chart.theme; text: parent.value; color: parent.ink; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere }
    }
    function format(value, unit, digits = 1) {
        return value === undefined ? "—" : Number(value).toFixed(digits) + unit
    }
    GridLayout {
        Layout.fillWidth: true; uniformCellWidths: true
        columns: width < 440 ? 2 : 3; columnSpacing: 16; rowSpacing: 12
        Metric { label: qsTr("Input rate"); value: chart.format(chart.diagnostics.inputRateHz, " Hz") }
        Metric { label: qsTr("Time since input"); value: chart.diagnostics.inputGapMs < 0 ? "—" : chart.format(chart.diagnostics.inputGapMs, " ms", 0) }
        Metric { label: qsTr("Buffer delay"); value: chart.format(chart.diagnostics.timelineDelayMs, " ms") }
        Metric { label: qsTr("Axial distance"); value: chart.format(chart.diagnostics.axialCm, " cm", 2) }
        Metric { label: qsTr("Radial distance"); value: chart.format(chart.diagnostics.radialCm, " cm", 2) }
        Metric {
            label: qsTr("Contact")
            value: chart.diagnostics.contactValid ? qsTr("Contact detected") : (chart.diagnostics.contactReason ? qsTr("") + Texts.reasonLabel(chart.diagnostics.contactReason) : "—")
            ink: chart.diagnostics.contactValid ? chart.theme.good : chart.theme.secondary
        }
    }
    RowLayout {
        Layout.fillWidth: true; spacing: 12
        WorkbenchControls.TextLabel {
            theme: chart.theme; kind: "caption"
            text: chart.diagnostics.rotationValid ? qsTr("Rotation valid") : qsTr("Rotation invalid")
            color: chart.diagnostics.rotationValid ? chart.theme.good : chart.theme.warning
        }
        WorkbenchControls.TextLabel {
            theme: chart.theme; Layout.fillWidth: true; wrapMode: Text.WordWrap
            text: "R0  " + chart.format(chart.diagnostics.twistDeg, "°") + "     R1  " + chart.format(chart.diagnostics.rollDeg, "°")
                + "     R2  " + chart.format(chart.diagnostics.pitchDeg, "°")
        }
    }
    ColumnLayout {
        Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 4
        WorkbenchControls.TextLabel { theme: chart.theme; kind: "caption"; text: qsTr("Last command") }
        WorkbenchControls.TextLabel {
            objectName: "monitorCommand"; theme: chart.theme
            Layout.fillWidth: true; Layout.minimumWidth: 0; wrapMode: Text.WrapAnywhere
            font.family: "Consolas"; textFormat: Text.PlainText
            text: !chart.controller.armed ? qsTr("Output disabled") : chart.diagnostics.lastCommand || qsTr("Waiting for command")
        }
    }
}
