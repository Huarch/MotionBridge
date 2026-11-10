pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Pane {
    id: root
    required property var controller
    property bool darkTheme: true
    property var config: controller.contactRouting
    property var status: controller.contactRoutingStatus
    property string title: qsTr("Contact selection and driving")
    font.pixelSize: 11
    padding: 14
    implicitHeight: content.implicitHeight + topPadding + bottomPadding
    readonly property color surface: darkTheme ? "#111824" : "#FFFFFF"
    readonly property color fieldSurface: darkTheme ? "#0C121B" : "#F2F5F9"
    readonly property color hoverSurface: darkTheme ? "#1B2635" : "#E8EEF5"
    readonly property color activeSurface: darkTheme ? "#18243A" : "#E5EBFF"
    readonly property color outline: darkTheme ? "#263247" : "#D5DEE9"
    readonly property color textPrimary: darkTheme ? "#EAF0F8" : "#182334"
    readonly property color textSecondary: darkTheme ? "#98A6B9" : "#536276"
    readonly property color textMuted: darkTheme ? "#637189" : "#7A889A"
    readonly property color accent: "#667DFF"
    readonly property int controlHeight: 32
    readonly property int fieldWidth: 112
    readonly property int formColumns: availableWidth >= 680 ? 2 : 1
    background: Rectangle { color: root.surface; radius: 12; border.color: root.outline }

    component Caption: Label {
        color: root.textSecondary
        font.pixelSize: 11
        verticalAlignment: Text.AlignVCenter
    }
    component ParameterRow: RowLayout {
        property string label
        default property alias editor: fieldHost.data
        Layout.fillWidth: true
        Layout.preferredWidth: 0
        Layout.minimumWidth: 0
        spacing: 12
        Caption {
            text: parent.label
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            Layout.alignment: Qt.AlignVCenter
            wrapMode: Text.Wrap
        }
        Item {
            id: fieldHost
            Layout.preferredWidth: root.fieldWidth
            Layout.minimumWidth: root.fieldWidth
            Layout.maximumWidth: root.fieldWidth
            Layout.preferredHeight: root.controlHeight
            Layout.alignment: Qt.AlignVCenter
        }
    }
    component NumberField: TextField {
        implicitWidth: 110; implicitHeight: 32
        leftPadding: 10; rightPadding: 10
        color: root.textPrimary
        placeholderTextColor: root.textMuted
        selectionColor: root.accent
        selectedTextColor: "white"
        font.pixelSize: 11
        horizontalAlignment: Text.AlignRight
        verticalAlignment: Text.AlignVCenter
        selectByMouse: true
        inputMethodHints: Qt.ImhFormattedNumbersOnly
        background: Rectangle { radius: 8; color: root.fieldSurface; border.color: parent.activeFocus ? root.accent : root.outline }
    }
    component ContactCheck: CheckBox {
        id: check
        implicitHeight: root.controlHeight
        implicitWidth: checkLabel.implicitWidth + leftPadding + rightPadding
        leftPadding: 9; rightPadding: 10
        hoverEnabled: true
        indicator: Rectangle {
            x: check.leftPadding; y: Math.round((check.height - height) / 2)
            width: 14; height: 14; radius: 4
            color: check.checked ? root.accent : root.fieldSurface
            border.color: check.checked ? "#8395FF" : root.outline
            Canvas {
                anchors.fill: parent; visible: check.checked
                onVisibleChanged: requestPaint()
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.clearRect(0,0,width,height); ctx.strokeStyle = "#FFFFFF"
                    ctx.lineWidth = 1.6; ctx.lineCap = "round"; ctx.lineJoin = "round"
                    ctx.beginPath(); ctx.moveTo(3,7); ctx.lineTo(6,10); ctx.lineTo(11,4); ctx.stroke()
                }
            }
        }
        contentItem: Label {
            id: checkLabel
            text: check.text; leftPadding: 22
            color: check.checked ? root.textPrimary : root.textSecondary
            font.pixelSize: 11; verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }
        background: Rectangle {
            radius: 8
            color: check.down || check.checked ? root.activeSurface : check.hovered ? root.hoverSurface : root.fieldSurface
            border.color: check.activeFocus ? root.accent : check.checked ? (root.darkTheme ? "#35466C" : "#BCC8F2") : root.outline
        }
    }
    component NumericSpin: SpinBox {
        id: spin
        implicitWidth: 110; implicitHeight: 32
        editable: true
        leftPadding: 29; rightPadding: 29
        font.pixelSize: 11
        contentItem: TextInput {
            text: spin.textFromValue(spin.value, spin.locale)
            font: spin.font; color: root.textPrimary
            selectionColor: root.accent; selectedTextColor: "white"
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
            validator: spin.validator; inputMethodHints: Qt.ImhFormattedNumbersOnly; selectByMouse: true
        }
        up.indicator: Rectangle {
            x: spin.width - width; width: 27; height: spin.height; radius: 8
            color: spin.up.pressed ? root.activeSurface : spin.up.hovered ? root.hoverSurface : "transparent"
            Label { anchors.centerIn: parent; text: "+"; font.pixelSize: 15; color: spin.up.enabled ? root.textSecondary : root.textMuted }
        }
        down.indicator: Rectangle {
            width: 27; height: spin.height; radius: 8
            color: spin.down.pressed ? root.activeSurface : spin.down.hovered ? root.hoverSurface : "transparent"
            Label { anchors.centerIn: parent; text: "-"; font.pixelSize: 15; color: spin.down.enabled ? root.textSecondary : root.textMuted }
        }
        background: Rectangle { radius: 8; color: root.fieldSurface; border.color: spin.activeFocus ? root.accent : root.outline }
    }
    component ModeSelector: ComboBox {
        id: mode
        implicitWidth: 132; implicitHeight: 32
        leftPadding: 10; rightPadding: 28
        contentItem: Label { text: mode.displayText; color: root.textPrimary; font.pixelSize: 11; verticalAlignment: Text.AlignVCenter }
        indicator: Canvas {
            x: mode.width - width - 9; y: Math.round((mode.height - height) / 2)
            width: 16; height: 16
            property color strokeColor: root.textSecondary
            onStrokeColorChanged: requestPaint()
            onPaint: {
                const ctx=getContext("2d")
                ctx.clearRect(0,0,width,height);ctx.strokeStyle=strokeColor
                ctx.lineWidth=1.5;ctx.lineCap="round";ctx.lineJoin="round"
                ctx.beginPath();ctx.moveTo(4,6);ctx.lineTo(8,10);ctx.lineTo(12,6);ctx.stroke()
            }
        }
        background: Rectangle { radius: 8; color: root.fieldSurface; border.color: mode.activeFocus ? root.accent : root.outline }
        delegate: ItemDelegate {
            id: option
            required property int index
            required property string modelData
            width: mode.width - 12; height: 32
            highlighted: mode.highlightedIndex === index
            contentItem: Label { text: option.modelData; color: root.textPrimary; font.pixelSize: 11; leftPadding: 6; verticalAlignment: Text.AlignVCenter }
            background: Rectangle { radius: 7; color: option.highlighted ? root.activeSurface : option.hovered ? root.hoverSurface : "transparent" }
        }
        popup: Popup {
            y: mode.height + 4; width: mode.width; padding: 6
            implicitHeight: contentItem.implicitHeight + 12
            contentItem: ListView {
                implicitHeight: contentHeight; clip: true
                model: mode.popup.visible ? mode.delegateModel : null
                currentIndex: mode.highlightedIndex
            }
            background: Rectangle { radius: 10; color: root.surface; border.color: root.outline }
        }
    }
    function partLabel(part) {
        if (part === "both_feet") return qsTr("Both feet")
        let keys = ["vaginal_origin","anal_origin","mouth_origin","right_hand","left_hand","right_foot","left_foot","right_breast_contact","left_breast_contact"]
        let labels = [qsTr("Vaginal"),qsTr("Anal"),qsTr("Mouth"),qsTr("Right hand"),qsTr("Left hand"),qsTr("Right foot"),qsTr("Left foot"),qsTr("Right breast"),qsTr("Left breast")]
        let index = keys.indexOf(part)
        return index >= 0 ? labels[index] : ""
    }
    function reasonLabel(reason) {
        if (reason && (reason.indexOf("scene_") >= 0 || reason.indexOf("performer_") >= 0 || reason.indexOf("client_room_") >= 0 || reason.indexOf("room_") === 0)) return qsTr("Waiting for local participants")
        if (reason === "action_mapped_stream") return qsTr("Action-mapped stream")
        if (reason === "incomplete_contacts" || reason === "geometry_unavailable" || reason === "candidate_limit") return qsTr("Contact data incomplete")
        if (reason === "outside_distance") return qsTr("Outside distance limit")
        if (reason === "waiting_for_contact") return qsTr("Waiting for contact")
        return qsTr("Waiting for data")
    }
    function modeLabel(mode) {
        if (mode === "STANDARD") return qsTr("Standard")
        if (mode === "DRIVEN") return qsTr("Driven")
        if (mode === "LEGACY") return qsTr("Action-mapped stream")
        return reasonLabel(status.reason)
    }
    function update(key, value) {
        if (typeof value === "number" && !Number.isFinite(value)) return
        let changes = {}; changes[key] = value
        controller.set_contact_routing(changes)
    }
    function axisUpdate(key, index, value) {
        if (!Number.isFinite(value)) return
        let values = (config[key] || [0,0,0,0,0,0]).slice()
        values[index] = value; update(key, values)
    }
    ColumnLayout {
        id: content
        anchors.fill: parent
        spacing: 10
        Caption {
            Layout.fillWidth: true
            Layout.minimumWidth: 0
            text: root.title
            color: root.textPrimary
            font.pixelSize: 12
            font.weight: Font.DemiBold
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            ModeSelector {
                objectName: "driveMode"
                model: [qsTr("Standard"), qsTr("Driven"), qsTr("Auto")]
                currentIndex: root.config.mode === "auto" ? 2 : root.config.mode === "driven" ? 1 : 0
                onActivated: root.update("mode", ["standard","driven","auto"][currentIndex])
            }
            Caption {
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                elide: Text.ElideRight
                text: root.modeLabel(root.status.mode) + (root.partLabel(root.status.part) ? " · " + root.partLabel(root.status.part) : "")
            }
            Caption {
                Layout.minimumWidth: 56
                horizontalAlignment: Text.AlignRight
                text: root.status.distanceCm !== undefined ? root.status.distanceCm.toFixed(1) + " cm" : ""
            }
        }
        Caption {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: qsTr("All experiment stages share the same contact points. Requires an all-contact Mod stream.")
        }
        GridLayout {
            id: contactParts
            objectName: "contactPartsGrid"
            Layout.fillWidth: true
            columns: root.availableWidth >= 390 ? 3 : 2
            uniformCellWidths: true
            columnSpacing: 8
            rowSpacing: 8
            Repeater {
                model: [
                    {part:0, label:qsTr("Vaginal")}, {part:1, label:qsTr("Anal")}, {part:2, label:qsTr("Mouth")},
                    {part:3, label:qsTr("Right hand")}, {part:5, label:qsTr("Right foot")}, {part:7, label:qsTr("Right breast")},
                    {part:4, label:qsTr("Left hand")}, {part:6, label:qsTr("Left foot")}, {part:8, label:qsTr("Left breast")}
                ]
                ContactCheck {
                    required property var modelData
                    readonly property int partIndex: modelData.part
                    Layout.fillWidth: true
                    Layout.preferredWidth: 0
                    Layout.minimumWidth: 0
                    Layout.preferredHeight: root.controlHeight
                    objectName: "contactPart" + partIndex
                    text: modelData.label
                    checked: root.config.enabledParts ? root.config.enabledParts[partIndex] : true
                    onToggled: {
                        let parts = (root.config.enabledParts || [true,true,true,true,true,true,true,true,true]).slice()
                        parts[partIndex] = checked; root.update("enabledParts",parts)
                    }
                }
            }
        }
        GridLayout {
            objectName: "contactParametersGrid"
            columns: root.formColumns
            Layout.fillWidth: true
            uniformCellWidths: true
            columnSpacing: 24
            rowSpacing: 8
            ParameterRow {
                label: qsTr("Contact distance (cm)")
                NumericSpin { objectName: "contactDistanceField"; anchors.fill: parent; from: 1; to: 50; value: Math.round(root.config.maximumDistanceCm || 10); onValueModified: root.update("maximumDistanceCm",value) }
            }
            ParameterRow {
                label: qsTr("Driven range (cm)")
                NumericSpin { objectName: "drivenDistanceField"; anchors.fill: parent; from: 1; to: 500; value: Math.round(root.config.drivenDistanceCm || 150); onValueModified: root.update("drivenDistanceCm",value) }
            }
            ParameterRow {
                label: qsTr("No contact before Driven (s)")
                NumberField { objectName: "lostSecondsField"; anchors.fill: parent; text: String(root.config.lostSeconds ?? 1); validator: DoubleValidator { bottom: 0; top: 30 } onEditingFinished: if (acceptableInput) root.update("lostSeconds",Number(text)) }
            }
            ParameterRow {
                label: qsTr("Contact confirmation (s)")
                NumberField { objectName: "confirmSecondsField"; anchors.fill: parent; text: String(root.config.confirmSeconds ?? 0.25); validator: DoubleValidator { bottom: 0; top: 5 } onEditingFinished: if (acceptableInput) root.update("confirmSeconds",Number(text)) }
            }
            ParameterRow {
                label: qsTr("Minimum mode duration (s)")
                NumberField { objectName: "minimumHoldField"; anchors.fill: parent; text: String(root.config.minimumHoldSeconds ?? 1); validator: DoubleValidator { bottom: 0; top: 10 } onEditingFinished: if (acceptableInput) root.update("minimumHoldSeconds",Number(text)) }
            }
            ContactCheck { Layout.fillWidth: true; Layout.preferredWidth: 0; Layout.minimumWidth: 0; text: qsTr("Prefer entrance contacts"); checked: root.config.preferEntrances ?? true; onToggled: root.update("preferEntrances",checked) }
        }
        ContactCheck { id: advanced; objectName: "drivenAdvanced"; Layout.fillWidth: true; text: qsTr("Driven response settings") }
        ColumnLayout {
            visible: advanced.checked
            Layout.fillWidth: true
            GridLayout {
                Layout.fillWidth: true
                columns: 5
                columnSpacing: 8
                rowSpacing: 8
                Repeater {
                    model: 35
                    Item {
                        id: axisCell
                        required property int index
                        readonly property int row: Math.floor(index / 5)
                        readonly property int column: index % 5
                        readonly property string field: ["", "rest", "displacement", "follow", "spring"][column]
                        Layout.fillWidth: column > 0
                        Layout.preferredWidth: column === 0 ? 36 : 0
                        Layout.minimumWidth: 0
                        Layout.preferredHeight: row === 0 ? Math.max(root.controlHeight, axisCaption.implicitHeight) : root.controlHeight
                        Caption {
                            id: axisCaption
                            anchors.fill: parent
                            visible: axisCell.row === 0 || axisCell.column === 0
                            text: axisCell.row === 0
                                ? [qsTr("Axis"),qsTr("Rest (0–1)"),qsTr("Displacement (0–1)"),qsTr("Velocity follow (0–1)"),qsTr("Spring (0–200)")][axisCell.column]
                                : ["L0","L1","L2","R0","R1","R2"][axisCell.row - 1]
                            wrapMode: Text.Wrap
                            horizontalAlignment: axisCell.column === 0 ? Text.AlignLeft : Text.AlignRight
                            rightPadding: axisCell.column === 0 ? 0 : 10
                        }
                        Loader {
                            anchors.fill: parent
                            active: axisCell.row > 0 && axisCell.column > 0
                            sourceComponent: NumberField {
                                objectName: "driven_" + axisCell.field + "_" + (axisCell.row - 1)
                                text: root.config[axisCell.field] ? String(root.config[axisCell.field][axisCell.row - 1]) : ""
                                validator: DoubleValidator { bottom: 0; top: axisCell.field === "spring" ? 200 : 1 }
                                onEditingFinished: if (acceptableInput) root.axisUpdate(axisCell.field,axisCell.row - 1,Number(text))
                            }
                        }
                    }
                }
            }
            GridLayout {
                Layout.fillWidth: true
                columns: root.formColumns
                uniformCellWidths: true
                columnSpacing: 24
                rowSpacing: 8
                Repeater {
                    model: [
                        {key:"dampingPosition", label:qsTr("Position damping")},
                        {key:"dampingRotation", label:qsTr("Rotation damping")},
                        {key:"displacementLimit", label:qsTr("Displacement limit")},
                        {key:"maximumSpeed", label:qsTr("Maximum travel per second")},
                        {key:"boundaryStart", label:qsTr("Boundary start (0–1)")},
                        {key:"boundaryStrength", label:qsTr("Boundary strength")}
                    ]
                    ParameterRow {
                        id: responseParameter
                        required property var modelData
                        label: modelData.label
                        NumberField {
                            property string key: responseParameter.modelData.key
                            objectName: key + "Field"
                            anchors.fill: parent
                            text: root.config[key] !== undefined ? String(root.config[key]) : ""
                            validator: DoubleValidator { bottom: 0; top: 50 }
                            onEditingFinished: if (acceptableInput) root.update(key,Number(text))
                        }
                    }
                }
            }
        }
    }
}
