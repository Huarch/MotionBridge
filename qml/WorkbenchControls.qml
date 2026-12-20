import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T
import QtQuick.Layouts

QtObject {
    component NumericWheel: WheelHandler {
        target: null
        acceptedDevices: PointerDevice.Mouse
        property real remainder: 0
        signal stepped(int ticks)
        onWheel: event => {
            if (!event.angleDelta.y) { event.accepted=false; return }
            remainder += event.angleDelta.y/120
            const ticks=Math.trunc(remainder)
            if (ticks) { remainder-=ticks; stepped(ticks) }
            event.accepted=true
        }
    }

    component TextLabel: Label {
        required property var theme
        property string kind: "body"
        color: kind === "caption" ? theme.muted : kind === "secondary" ? theme.secondary : theme.text
        font.pixelSize: kind === "title" ? 28 : kind === "heading" ? 14 : kind === "caption" ? 12 : 14
        font.weight: kind === "title" || kind === "heading" ? Font.DemiBold : Font.Normal
        verticalAlignment: Text.AlignVCenter
    }

    component ActionButton: T.Button {
        id: button
        required property var theme
        property bool primary: false
        property bool selected: false
        property bool quiet: false
        property bool destructive: false
        property string glyph: ""
        property int glyphSize: 20
        property real iconSpacing: 8
        implicitHeight: theme.controlHeight
        implicitWidth: Math.max(36, implicitContentWidth + leftPadding + rightPadding)
        leftPadding: 12; rightPadding: 12
        topPadding: 6; bottomPadding: 6
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        opacity: enabled ? 1 : .45
        background: Rectangle {
            radius: button.theme.radius
            color: button.primary ? (button.down ? Qt.darker(button.theme.primary,1.12) : button.hovered ? Qt.lighter(button.theme.primary,1.08) : button.theme.primary) : button.down || button.hovered ? button.theme.hover : button.selected ? button.theme.selected : button.quiet ? "transparent" : button.theme.field
            Behavior on color { ColorAnimation { duration: 100 } }
            border.width: !button.quiet && !button.primary && !button.selected ? 1 : 0
            border.color: button.theme.border
        }
        contentItem: Item {
            implicitWidth: label.implicitWidth + (button.glyph ? button.glyphSize + (button.text ? button.iconSpacing : 0) : 0)
            implicitHeight: Math.max(label.implicitHeight, button.glyph ? button.glyphSize : 0)
            readonly property color ink: button.primary ? button.theme.primaryText : button.destructive ? button.theme.danger
                : button.selected ? button.theme.accent : button.quiet ? button.theme.secondary : button.theme.text
            RowLayout {
                anchors.verticalCenter: parent.verticalCenter
                x: (parent.width-width)/2
                width: Math.max(0, Math.min(parent.width, implicitWidth))
                spacing: button.glyph && button.text ? button.iconSpacing : 0
                FluentIcon {
                    name: button.glyph; visible: button.glyph.length > 0; tint: parent.parent.ink
                    Layout.minimumWidth: button.glyphSize; Layout.maximumWidth: button.glyphSize; Layout.preferredWidth: button.glyphSize
                    Layout.minimumHeight: button.glyphSize; Layout.maximumHeight: button.glyphSize; Layout.preferredHeight: button.glyphSize
                    Layout.alignment: Qt.AlignVCenter
                }
                Label {
                    id: label
                    text: button.text; visible: button.text.length > 0
                    Layout.fillWidth: true
                    font.pixelSize: 14
                    font.weight: button.primary || button.selected || button.destructive ? Font.DemiBold : Font.Normal
                    color: parent.parent.ink
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                }
            }
        }
    }

    component InputField: T.TextField {
        id: field
        required property var theme
        property real wheelStepSize: 0
        property real wheelMinimum: 0
        property real wheelMaximum: 100
        implicitHeight: theme.controlHeight
        implicitWidth: 160
        leftPadding: 11; rightPadding: 11
        color: theme.text
        placeholderTextColor: theme.muted
        selectedTextColor: theme.primaryText
        selectionColor: theme.primary
        font.pixelSize: 14
        selectByMouse: true
        verticalAlignment: Text.AlignVCenter
        opacity: enabled ? 1 : .5
        NumericWheel {
            enabled: field.enabled && field.wheelStepSize>0
            onStepped: ticks => {
                const base=Number(field.text)
                if (!Number.isFinite(base)) return
                const next=Math.max(field.wheelMinimum,Math.min(field.wheelMaximum,base+ticks*field.wheelStepSize))
                if (next!==base) { field.text=String(next); field.editingFinished() }
            }
        }
        background: Rectangle {
            radius: field.theme.radius
            color: field.theme.field
            border.color: field.activeFocus ? field.theme.accent : field.theme.border
            Rectangle {
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 1
                height: field.activeFocus ? 2 : 1; radius: 1
                color: field.activeFocus ? field.theme.accent : field.theme.strongBorder
            }
        }
    }

    component NumberBox: Control {
        id: number
        required property var theme
        property real value: 0
        property real from: 0
        property real to: 100
        property real stepSize: 1
        property int decimals: 0
        signal valueModified(real nextValue)
        implicitWidth: 128
        implicitHeight: theme.controlHeight
        opacity: enabled ? 1 : .5
        function submit(next) {
            if (Number.isFinite(next)) valueModified(Math.max(from, Math.min(to, next)))
        }
        NumericWheel {
            enabled: number.enabled
            onStepped: ticks => {
                const base=edit.activeFocus && edit.acceptableInput ? Number(edit.text) : number.value
                number.submit(Number((base+ticks*number.stepSize).toFixed(number.decimals)))
                edit.text=Qt.binding(function(){return number.value.toFixed(number.decimals)})
            }
        }
        background: Rectangle {
            radius: number.theme.radius; color: number.theme.field
            border.color: edit.activeFocus ? number.theme.accent : number.theme.border
            Rectangle {
                anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 1
                height: edit.activeFocus ? 2 : 1; radius: 1
                color: edit.activeFocus ? number.theme.accent : number.theme.strongBorder
            }
        }
        contentItem: RowLayout {
            spacing: 0
            ActionButton { theme: number.theme; quiet: true; text: "−"; Layout.preferredWidth: 30; leftPadding: 0; rightPadding: 0; enabled: number.value > number.from; onClicked: number.submit(number.value - number.stepSize) }
            T.TextField {
                id: edit
                objectName: "numberInput"
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumWidth: 26
                leftPadding: 0; rightPadding: 0
                text: number.value.toFixed(number.decimals)
                color: number.theme.text; font.pixelSize: 14
                selectionColor: number.theme.primary; selectedTextColor: number.theme.primaryText
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                selectByMouse: true
                validator: DoubleValidator { bottom: number.from; top: number.to; decimals: number.decimals; locale: "C" }
                inputMethodHints: Qt.ImhFormattedNumbersOnly
                background: Item {}
                onEditingFinished: {
                    if (acceptableInput) number.submit(Number(text))
                    text = Qt.binding(function() { return number.value.toFixed(number.decimals) })
                }
            }
            ActionButton { theme: number.theme; quiet: true; text: "+"; Layout.preferredWidth: 30; leftPadding: 0; rightPadding: 0; enabled: number.value < number.to; onClicked: number.submit(number.value + number.stepSize) }
        }
    }

    component ChoiceBox: WorkbenchChoiceBox {}

    component Check: T.CheckBox {
        id: check
        required property var theme
        focusPolicy: Qt.StrongFocus
        hoverEnabled: true
        implicitWidth: text.length > 0 ? implicitContentWidth : theme.controlHeight
        implicitHeight: Math.max(theme.controlHeight, implicitContentHeight)
        spacing: 9
        leftPadding: 0; rightPadding: 0; topPadding: 0; bottomPadding: 0
        leftInset: 0; rightInset: 0; topInset: 0; bottomInset: 0
        opacity: enabled ? 1 : .5
        indicator: Rectangle {
            implicitWidth: 18; implicitHeight: 18
            x: check.text.length > 0 ? (check.mirrored ? check.width-width : 0) : (check.width-width)/2
            y: (check.height-height)/2; width: 18; height: 18; radius: 4
            color: check.checked ? check.theme.primary : check.hovered ? check.theme.hover : check.theme.field
            border.color: check.checked ? check.theme.primary : check.hovered ? check.theme.secondary : check.theme.border
            Canvas {
                anchors.fill: parent; visible: check.checked
                property color markColor: check.theme.primaryText
                onMarkColorChanged: requestPaint()
                onVisibleChanged: requestPaint()
                onPaint: {
                    const c=getContext("2d");c.clearRect(0,0,width,height)
                    c.strokeStyle=markColor;c.lineWidth=1.7;c.lineCap="round";c.lineJoin="round"
                    c.beginPath();c.moveTo(4,9);c.lineTo(7.5,12.5);c.lineTo(14,5.5);c.stroke()
                }
            }
        }
        contentItem: Label {
            text: check.text
            leftPadding: check.text.length > 0 && !check.mirrored ? check.indicator.width+check.spacing : 0
            rightPadding: check.text.length > 0 && check.mirrored ? check.indicator.width+check.spacing : 0
            color: check.theme.text; font.pixelSize: 14
            horizontalAlignment: check.mirrored ? Text.AlignRight : Text.AlignLeft
            verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap
        }
        background: Item {}
    }

    component Switch: T.Switch {
        id: toggle
        required property var theme
        focusPolicy: Qt.StrongFocus
        hoverEnabled: true
        implicitWidth: text.length > 0 ? implicitContentWidth : 40
        implicitHeight: Math.max(theme.controlHeight, implicitContentHeight)
        spacing: 10
        leftPadding: 0; rightPadding: 0; topPadding: 0; bottomPadding: 0
        leftInset: 0; rightInset: 0; topInset: 0; bottomInset: 0
        opacity: enabled ? 1 : .45
        indicator: Rectangle {
            implicitWidth: 40; implicitHeight: 20
            x: toggle.text.length > 0 ? (toggle.mirrored ? toggle.width - width : 0) : (toggle.width - width) / 2
            y: (toggle.height - height) / 2
            width: 40; height: 20; radius: 10
            color: toggle.checked
                ? (toggle.down ? Qt.darker(toggle.theme.primary, 1.12) : toggle.hovered ? Qt.lighter(toggle.theme.primary, 1.08) : toggle.theme.primary)
                : (toggle.down || toggle.hovered ? toggle.theme.hover : "transparent")
            border.width: toggle.checked ? 0 : 1
            border.color: toggle.hovered ? toggle.theme.text : toggle.theme.strongBorder
            Behavior on color { ColorAnimation { duration: 120 } }
            Rectangle {
                readonly property real thumbSize: toggle.hovered || toggle.down ? 14 : 12
                width: toggle.down ? 16 : thumbSize
                height: thumbSize
                radius: height / 2
                anchors.verticalCenter: parent.verticalCenter
                x: toggle.checked ? parent.width - width - (20 - thumbSize) / 2 : (20 - thumbSize) / 2
                color: toggle.checked ? toggle.theme.primaryText : (toggle.hovered ? toggle.theme.text : toggle.theme.secondary)
                Behavior on x { NumberAnimation { duration: 140; easing.type: Easing.OutCubic } }
                Behavior on width { NumberAnimation { duration: 100 } }
                Behavior on height { NumberAnimation { duration: 100 } }
            }
        }
        contentItem: Label {
            text: toggle.text
            leftPadding: toggle.text.length > 0 && !toggle.mirrored ? toggle.indicator.width + toggle.spacing : 0
            rightPadding: toggle.text.length > 0 && toggle.mirrored ? toggle.indicator.width + toggle.spacing : 0
            color: toggle.theme.text; font.pixelSize: 14
            horizontalAlignment: toggle.mirrored ? Text.AlignRight : Text.AlignLeft
            verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap
        }
        background: Item {}
    }

    component ValueSlider: T.Slider {
        id: slider
        required property var theme
        focusPolicy: Qt.StrongFocus
        hoverEnabled: true
        wheelEnabled: true
        implicitHeight: theme.controlHeight
        implicitWidth: 180
        opacity: enabled ? 1 : .45
        background: Rectangle {
            x: slider.leftPadding; y: (slider.height-height)/2
            width: slider.availableWidth; height: 3; radius: 2; color: slider.theme.border
            Rectangle { width: slider.visualPosition*parent.width; height: parent.height; radius: 3; color: slider.theme.primary }
        }
        handle: Rectangle {
            x: slider.leftPadding + slider.visualPosition*(slider.availableWidth-width)
            y: (slider.height-height)/2; width: 20; height: 20; radius: 10
            color: slider.theme.dark ? "#454545" : "#FFFFFF"
            border.color: slider.theme.cardBorder
            Rectangle {
                anchors.centerIn: parent
                width: slider.pressed ? 7 : slider.hovered ? 12 : 10
                height: width; radius: width/2; color: slider.theme.primary
                Behavior on width { NumberAnimation { duration: 100 } }
            }
        }
    }

    component TabButton: ActionButton {
        id: tab
        quiet: true
        background: Rectangle {
            color: tab.hovered ? tab.theme.hover : "transparent"
            radius: 4
            Rectangle {
                anchors.bottom: parent.bottom; anchors.horizontalCenter: parent.horizontalCenter
                width: 24; height: 3; radius: 1.5
                color: tab.theme.accent; visible: tab.selected
            }
            border.width: 0
        }
    }

    component SettingRow: Section {
        id: setting
        property string title: ""
        property string description: ""
        property string glyph: ""
        readonly property bool stacked: width < 580
        default property alias trailing: controls.data
        padding: 16
        contentItem: GridLayout {
            columns: setting.stacked ? 1 : 2
            rowSpacing: 14; columnSpacing: 24
            RowLayout {
                Layout.fillWidth: true; spacing: 16
                FluentIcon { name: setting.glyph; tint: setting.theme.secondary; visible: setting.glyph.length>0; Layout.minimumWidth: 24; Layout.maximumWidth: 24; Layout.preferredWidth: 24; Layout.minimumHeight: 24; Layout.maximumHeight: 24; Layout.preferredHeight: 24; Layout.alignment: Qt.AlignVCenter }
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 4
                    TextLabel { theme: setting.theme; text: setting.title; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    TextLabel { theme: setting.theme; kind: "caption"; text: setting.description; visible: text.length>0; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                }
            }
            RowLayout {
                id: controls
                spacing: 8
                Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                Layout.fillWidth: setting.stacked
            }
        }
    }

    component ExpanderButton: ActionButton {
        id: expander
        property bool expanded: false
        quiet: true
        leftPadding: 0; rightPadding: 0
        background: Rectangle {
            radius: expander.theme.radius
            color: "transparent"
            border.width: 0
        }
        contentItem: RowLayout {
            spacing: 12
            TextLabel { theme: expander.theme; text: expander.text; Layout.fillWidth: true }
            Rectangle {
                Layout.minimumWidth: 28; Layout.maximumWidth: 28; Layout.preferredWidth: 28
                Layout.minimumHeight: 28; Layout.maximumHeight: 28; Layout.preferredHeight: 28
                Layout.alignment: Qt.AlignVCenter
                radius: 6
                color: expander.theme.hover
                opacity: expander.down ? 1 : expander.hovered ? .65 : 0
                Behavior on opacity { NumberAnimation { duration: 100 } }
            }
        }
        FluentIcon {
            anchors.right: parent.right; anchors.rightMargin: 6; anchors.verticalCenter: parent.verticalCenter
            width: 16; height: 16
            name: "chevron"; tint: expander.hovered ? expander.theme.text : expander.theme.secondary
            rotation: expander.expanded ? 180 : 0
            Behavior on rotation { NumberAnimation { duration: 140 } }
        }
    }

    component Section: Pane {
        id: section
        required property var theme
        padding: 20
        background: Rectangle { color: section.theme.paper; radius: 10; border.color: section.theme.cardBorder }
    }

    component Divider: Rectangle {
        required property var theme
        implicitHeight: 1
        color: theme.border
    }
}
