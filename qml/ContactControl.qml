import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

GroupBox {
    id: root
    required property var controller
    property bool darkTheme: true
    property var config: controller.contactRouting
    property var status: controller.contactRoutingStatus
    title: qsTr("Contact selection and driving")
    font.pixelSize: 11
    implicitHeight: content.implicitHeight + topPadding + bottomPadding
    palette.window: darkTheme ? "#111824" : "#FFFFFF"
    palette.windowText: darkTheme ? "#E8EEF7" : "#172133"
    palette.text: palette.windowText
    palette.base: darkTheme ? "#182233" : "#F3F6FA"
    palette.button: darkTheme ? "#202D42" : "#E8EEF5"
    palette.buttonText: palette.windowText
    palette.highlight: "#44B4D8"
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
    function update(key, value) {
        let changes = {}; changes[key] = value
        controller.set_contact_routing(changes)
    }
    function axisUpdate(key, index, value) {
        let values = (config[key] || [0,0,0,0,0,0]).slice()
        values[index] = value; update(key, values)
    }
    ColumnLayout {
        id: content
        anchors.fill: parent
        spacing: 8
        RowLayout {
            Layout.fillWidth: true
            ComboBox {
                objectName: "driveMode"
                model: [qsTr("Standard"), qsTr("Driven"), qsTr("Auto")]
                currentIndex: root.config.mode === "auto" ? 2 : root.config.mode === "driven" ? 1 : 0
                onActivated: root.update("mode", ["standard","driven","auto"][currentIndex])
            }
            Label {
                Layout.fillWidth: true
                wrapMode: Text.Wrap
                text: (root.status.mode || "IDLE") + " · " + (root.partLabel(root.status.part) || root.reasonLabel(root.status.reason))
            }
            Label { text: root.status.distanceCm !== undefined ? root.status.distanceCm.toFixed(1) + " cm" : "" }
        }
        Label {
            Layout.fillWidth: true
            wrapMode: Text.Wrap
            text: qsTr("Preparation, main and special actions share the same contact points. Requires an all-contact Mod stream.")
        }
        Flow {
            Layout.fillWidth: true
            spacing: 5
            Repeater {
                model: [qsTr("Vaginal"),qsTr("Anal"),qsTr("Mouth"),qsTr("Right hand"),qsTr("Left hand"),qsTr("Right foot"),qsTr("Left foot"),qsTr("Right breast"),qsTr("Left breast")]
                CheckBox {
                    required property int index
                    required property string modelData
                    objectName: "contactPart" + index
                    text: modelData
                    checked: root.config.enabledParts ? root.config.enabledParts[index] : true
                    onToggled: {
                        let parts = (root.config.enabledParts || [true,true,true,true,true,true,true,true,true]).slice()
                        parts[index] = checked; root.update("enabledParts",parts)
                    }
                }
            }
        }
        GridLayout {
            columns: root.width > 750 ? 4 : 2
            Layout.fillWidth: true
            Label { text: qsTr("Contact distance (cm)") }
            SpinBox { Layout.preferredWidth: 110; from: 1; to: 50; value: Math.round(root.config.maximumDistanceCm || 10); onValueModified: root.update("maximumDistanceCm",value) }
            Label { text: qsTr("Driven range (cm)") }
            SpinBox { Layout.preferredWidth: 110; from: 1; to: 500; value: Math.round(root.config.drivenDistanceCm || 150); onValueModified: root.update("drivenDistanceCm",value) }
            Label { text: qsTr("No contact before Driven (s)") }
            TextField { Layout.preferredWidth: 100; text: String(root.config.lostSeconds ?? 1); validator: DoubleValidator { bottom: 0; top: 30 } onEditingFinished: root.update("lostSeconds",Number(text)) }
            Label { text: qsTr("Contact confirmation (s)") }
            TextField { Layout.preferredWidth: 100; text: String(root.config.confirmSeconds ?? 0.25); validator: DoubleValidator { bottom: 0; top: 5 } onEditingFinished: root.update("confirmSeconds",Number(text)) }
            Label { text: qsTr("Minimum mode duration (s)") }
            TextField { Layout.preferredWidth: 100; text: String(root.config.minimumHoldSeconds ?? 1); validator: DoubleValidator { bottom: 0; top: 10 } onEditingFinished: root.update("minimumHoldSeconds",Number(text)) }
            CheckBox { Layout.columnSpan: 2; text: qsTr("Prefer entrance contacts"); checked: root.config.preferEntrances ?? true; onToggled: root.update("preferEntrances",checked) }
        }
        CheckBox { id: advanced; objectName: "drivenAdvanced"; text: qsTr("Driven response settings") }
        ColumnLayout {
            visible: advanced.checked
            Layout.fillWidth: true
            GridLayout {
                columns: 5
                Label { text: qsTr("Axis") }
                Label { text: qsTr("Rest (0–1)") }
                Label { text: qsTr("Displacement (0–1)") }
                Label { text: qsTr("Velocity follow (0–1)") }
                Label { text: qsTr("Spring (0–200)") }
                Repeater {
                    model: 6
                    RowLayout {
                        required property int index
                        property int axis: index
                        Layout.columnSpan: 5
                        Label { Layout.preferredWidth: 45; text: ["L0","L1","L2","R0","R1","R2"][parent.axis] }
                        Repeater {
                            model: ["rest","displacement","follow","spring"]
                            TextField {
                                required property string modelData
                                property int axis: parent.axis
                                Layout.preferredWidth: 100
                                text: root.config[modelData] ? String(root.config[modelData][axis]) : ""
                                validator: DoubleValidator { bottom: 0; top: 200 }
                                onEditingFinished: root.axisUpdate(modelData,axis,Number(text))
                            }
                        }
                    }
                }
            }
            GridLayout {
                columns: 4
                Repeater {
                    model: [
                        {key:"dampingPosition", label:qsTr("Position damping")},
                        {key:"dampingRotation", label:qsTr("Rotation damping")},
                        {key:"displacementLimit", label:qsTr("Displacement limit")},
                        {key:"maximumSpeed", label:qsTr("Maximum travel per second")},
                        {key:"boundaryStart", label:qsTr("Boundary start (0–1)")},
                        {key:"boundaryStrength", label:qsTr("Boundary strength")}
                    ]
                    RowLayout {
                        required property var modelData
                        Layout.columnSpan: 2
                        Label { text: parent.modelData.label }
                        TextField {
                            property string key: parent.modelData.key
                            Layout.preferredWidth: 80
                            text: root.config[key] !== undefined ? String(root.config[key]) : ""
                            validator: DoubleValidator { bottom: 0; top: 50 }
                            onEditingFinished: root.update(key,Number(text))
                        }
                    }
                }
            }
        }
    }
}
