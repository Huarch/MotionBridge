pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import "WorkbenchText.js" as Texts

ColumnLayout {
    id: root
    required property var controller
    property bool darkTheme: true
    property var theme: localTheme
    property string title: qsTr("Driving strategy")
    readonly property var config: controller.contactRouting || ({})
    readonly property var status: controller.contactRoutingStatus || ({})
    readonly property string mode: config.mode || "standard"
    readonly property bool physicalVisible: mode !== "driven"
    readonly property bool drivenVisible: mode !== "standard"
    readonly property var drivenTargets: [{key:"",label:qsTr("Automatic lock")}].concat(status.drivenTargets || [])
    readonly property var references: controller.referenceParticipants || [{key:"",label:qsTr("Automatic lock")}]
    property bool advancedExpanded: false
    property bool responseExpanded: false
    property int responseAxis: 0
    readonly property int formColumns: width >= 560 ? 2 : 1
    spacing: 8
    WorkbenchTheme { id: localTheme; dark: root.darkTheme }
    function update(key,value) {
        if (typeof value === "number" && !Number.isFinite(value)) return
        let changes={};changes[key]=value;controller.set_contact_routing(changes)
    }
    function axisUpdate(key,index,value) {
        if (!Number.isFinite(value)) return
        let values=(config[key] || [0,0,0,0,0,0]).slice()
        values[index]=value;update(key,values)
    }
    WorkbenchControls.Section {
        Layout.fillWidth: true; theme: root.theme
        contentItem: GridLayout {
            columns: width>=650?2:1; columnSpacing: 24; rowSpacing: 14
            ColumnLayout {
                Layout.fillWidth: true; spacing: 6
                WorkbenchControls.TextLabel { theme: root.theme; text: root.title }
                WorkbenchControls.TextLabel {
                    theme: root.theme; kind: "caption"; Layout.fillWidth: true; wrapMode: Text.WordWrap
                    text: root.mode==="standard"?qsTr("Use physical contact to produce motion."):root.mode==="driven"?qsTr("Follow body movement using a virtual reference. This does not indicate physical contact."):qsTr("Use contact motion when available, then switch to body following after the configured delay.")
                }
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight; spacing: 4
                Repeater {
                    model: [{key:"standard",label:qsTr("Standard")},{key:"driven",label:qsTr("Driven")},{key:"auto",label:qsTr("Auto")}]
                    WorkbenchControls.ActionButton {
                        required property var modelData
                        objectName: "driveMode_"+modelData.key
                        theme: root.theme; text: modelData.label; selected: root.mode===modelData.key
                        Layout.preferredWidth: 90
                        onClicked: root.update("mode",modelData.key)
                    }
                }
            }
        }
    }
    WorkbenchControls.SettingRow {
        visible: root.physicalVisible
        theme: root.theme; Layout.fillWidth: true; title: qsTr("Standard reference participant")
        WorkbenchControls.ChoiceBox {
            objectName: "referenceParticipantField"
            theme: root.theme; Layout.preferredWidth: 240; model: root.references; textRole: "label"
            currentIndex: root.references.findIndex(item=>item.key===(root.controller.referenceParticipant||""))
            displayText: currentIndex>=0?currentText:qsTr("Unavailable")
            onActivated: root.controller.set_reference_participant(root.references[currentIndex].key)
        }
    }
    WorkbenchControls.SettingRow {
        visible: root.drivenVisible
        theme: root.theme; Layout.fillWidth: true; title: qsTr("Driven character")
        WorkbenchControls.ChoiceBox {
            objectName: "drivenCharacterField"
            theme: root.theme; Layout.preferredWidth: 240; model: root.drivenTargets; textRole: "label"
            currentIndex: root.drivenTargets.findIndex(item=>item.key===(root.config.drivenTargetParticipant||""))
            displayText: currentIndex>=0?currentText:qsTr("Unavailable")
            onActivated: root.update("drivenTargetParticipant",root.drivenTargets[currentIndex].key)
        }
    }
    RowLayout {
        Layout.fillWidth: true
        WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("Current route") }
        WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; Layout.fillWidth: true; elide: Text.ElideRight; text: Texts.modeLabel(root.status.mode)+(Texts.partLabel(root.status.part)?" · "+Texts.partLabel(root.status.part):"") }
        WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: root.status.distanceCm!==undefined?Number(root.status.distanceCm).toFixed(1)+" cm":"" }
    }
    WorkbenchControls.Section {
        visible: root.physicalVisible
        Layout.fillWidth: true; theme: root.theme
        contentItem: ColumnLayout {
            spacing: 14
            WorkbenchControls.TextLabel { theme: root.theme; kind: "heading"; text: qsTr("Contact recognition") }
            ColumnLayout {
                objectName: "contactPartsGrid"
                Layout.fillWidth: true; spacing: 3
                Repeater {
                    model: [
                        {label:qsTr("Entrances"),parts:[{part:0,label:qsTr("Vaginal")},{part:1,label:qsTr("Anal")},{part:2,label:qsTr("Mouth")}]},
                        {label:qsTr("Hands"),parts:[{part:4,label:qsTr("Left hand")},{part:3,label:qsTr("Right hand")}]},
                        {label:qsTr("Feet"),parts:[{part:6,label:qsTr("Left foot")},{part:5,label:qsTr("Right foot")}]},
                        {label:qsTr("Breasts"),parts:[{part:8,label:qsTr("Left breast")},{part:7,label:qsTr("Right breast")}]}
                    ]
                    GridLayout {
                        id: partGroup
                        required property var modelData
                        Layout.fillWidth: true; columns: width>=380?2:1; columnSpacing: 18; rowSpacing: 0
                        WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: partGroup.modelData.label; Layout.minimumWidth: 68; Layout.preferredWidth: 68; Layout.maximumWidth: 68 }
                        GridLayout {
                            id: partChecks
                            Layout.fillWidth: true; columns: width>=420?3:width>=260?2:1
                            uniformCellWidths: true; columnSpacing: 20; rowSpacing: 0
                            Repeater {
                                model: partGroup.modelData.parts
                                WorkbenchControls.Check {
                                    required property var modelData
                                    objectName: "contactPart"+modelData.part
                                    Layout.fillWidth: true
                                    theme: root.theme; text: modelData.label
                                    checked: root.config.enabledParts ? root.config.enabledParts[modelData.part] : true
                                    onToggled: {
                                        let parts=(root.config.enabledParts || [true,true,true,true,true,true,true,true,true]).slice()
                                        parts[modelData.part]=checked;root.update("enabledParts",parts)
                                    }
                                }
                            }
                            Item {
                                visible: partChecks.columns===3 && partGroup.modelData.parts.length===2
                                Layout.fillWidth: true
                            }
                        }
                    }
                }
            }
            WorkbenchControls.Divider { Layout.fillWidth: true; theme: root.theme }
            GridLayout {
                Layout.fillWidth: true; columns: root.formColumns; uniformCellWidths: true; columnSpacing: 22; rowSpacing: 14
                ColumnLayout {
                    Layout.fillWidth: true; spacing: 7
                    WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: qsTr("Contact distance (cm)") }
                    WorkbenchControls.NumberBox { objectName: "contactDistanceField"; Layout.preferredWidth: 180; theme: root.theme; value: root.config.maximumDistanceCm ?? 10; from: 1; to: 50; onValueModified: nextValue=>root.update("maximumDistanceCm",nextValue) }
                }
                WorkbenchControls.Check { Layout.fillWidth: true; Layout.alignment: Qt.AlignBottom; theme: root.theme; text: qsTr("Prefer entrance contacts"); checked: root.config.preferEntrances ?? true; onToggled: root.update("preferEntrances",checked) }
            }
        }
    }
    WorkbenchControls.Section {
        Layout.fillWidth: true; theme: root.theme
        contentItem: ColumnLayout {
            spacing: 14
            WorkbenchControls.ExpanderButton { objectName: "sourceAdvanced"; Layout.fillWidth: true; theme: root.theme; expanded: root.advancedExpanded; text: qsTr("Advanced source settings"); onClicked: root.advancedExpanded=!root.advancedExpanded }
            ColumnLayout {
                visible: root.advancedExpanded; Layout.fillWidth: true; spacing: 18
                GridLayout {
                    Layout.fillWidth: true; columns: root.formColumns; uniformCellWidths: true; columnSpacing: 22; rowSpacing: 14
                    ColumnLayout {
                        visible: root.drivenVisible; Layout.fillWidth: true; spacing: 7
                        WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: qsTr("Virtual reference length (cm)"); Layout.fillWidth: true; wrapMode: Text.WordWrap }
                        WorkbenchControls.NumberBox { objectName: "virtualReferenceLengthField"; theme: root.theme; Layout.fillWidth: true; value: root.config.virtualReferenceLengthCm ?? 14; from: 3; to: 100; onValueModified: nextValue=>root.update("virtualReferenceLengthCm",nextValue) }
                    }
                    ColumnLayout {
                        visible: root.drivenVisible; Layout.fillWidth: true; spacing: 7
                        WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: qsTr("Driven range (cm)") }
                        WorkbenchControls.NumberBox { objectName: "drivenDistanceField"; theme: root.theme; Layout.fillWidth: true; value: root.config.drivenDistanceCm ?? 150; from: 1; to: 500; onValueModified: nextValue=>root.update("drivenDistanceCm",nextValue) }
                    }
                    Repeater {
                        model: [
                            {key:"lostSeconds",label:qsTr("No contact before Driven (s)"),maximum:30,defaultValue:1},
                            {key:"confirmSeconds",label:qsTr("Contact confirmation (s)"),maximum:5,defaultValue:.25},
                            {key:"minimumHoldSeconds",label:qsTr("Minimum mode duration (s)"),maximum:10,defaultValue:1}
                        ]
                        ColumnLayout {
                            id: timerField
                            required property var modelData
                            visible: root.mode==="auto"; Layout.fillWidth: true; spacing: 7
                            WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: timerField.modelData.label; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                            WorkbenchControls.NumberBox { objectName: timerField.modelData.key+"Field"; theme: root.theme; Layout.fillWidth: true; value: root.config[timerField.modelData.key] ?? timerField.modelData.defaultValue; from: 0; to: timerField.modelData.maximum; decimals: 2; stepSize: .05; onValueModified: nextValue=>root.update(timerField.modelData.key,nextValue) }
                        }
                    }
                }
                ColumnLayout {
                    visible: root.physicalVisible; Layout.fillWidth: true; spacing: 10
                    WorkbenchControls.Divider { theme: root.theme; Layout.fillWidth: true }
                    WorkbenchControls.Check { objectName: "safetyDistanceEnabled"; theme: root.theme; text: qsTr("Additional start-distance limit"); checked: root.controller.safetyDistanceEnabled === true; onToggled: root.controller.set_safety_distance_enabled(checked) }
                    RowLayout {
                        Layout.fillWidth: true; enabled: root.controller.safetyDistanceEnabled === true
                        WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: qsTr("Start distance (cm)"); Layout.fillWidth: true }
                        WorkbenchControls.NumberBox { objectName: "safetyDistance"; theme: root.theme; Layout.preferredWidth: 132; value: root.controller.safetyDistanceCm ?? 10; from: 2; to: 50; onValueModified: nextValue=>root.controller.set_safety_distance_cm(nextValue) }
                    }
                    WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; text: qsTr("This extra output gate is separate from contact recognition distance."); Layout.fillWidth: true; wrapMode: Text.WordWrap }
                }
                WorkbenchControls.ExpanderButton { visible: root.drivenVisible; objectName: "drivenAdvanced"; Layout.fillWidth: true; theme: root.theme; expanded: root.responseExpanded; text: qsTr("Driven response settings"); onClicked: root.responseExpanded=!root.responseExpanded }
                ColumnLayout {
                    visible: root.drivenVisible && root.responseExpanded; Layout.fillWidth: true; spacing: 16
                    WorkbenchControls.ChoiceBox { theme: root.theme; model: ["L0","L1","L2","R0","R1","R2"]; currentIndex: root.responseAxis; onActivated: index=>root.responseAxis=index; Layout.preferredWidth: 160 }
                    GridLayout {
                        Layout.fillWidth: true; columns: root.formColumns; uniformCellWidths: true; columnSpacing: 22; rowSpacing: 14
                        Repeater {
                            model: [{key:"rest",label:qsTr("Rest (0–1)"),maximum:1},{key:"displacement",label:qsTr("Displacement (0–1)"),maximum:1},{key:"follow",label:qsTr("Velocity follow (0–1)"),maximum:1},{key:"spring",label:qsTr("Spring (0–200)"),maximum:200}]
                            ColumnLayout {
                                id: responseField
                                required property var modelData
                                Layout.fillWidth: true; spacing: 7
                                WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: responseField.modelData.label; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                                WorkbenchControls.NumberBox { objectName: "driven_"+responseField.modelData.key; theme: root.theme; Layout.fillWidth: true; value: root.config[responseField.modelData.key] ? root.config[responseField.modelData.key][root.responseAxis] : 0; from: 0; to: responseField.modelData.maximum; decimals: 2; stepSize: .05; onValueModified: nextValue=>root.axisUpdate(responseField.modelData.key,root.responseAxis,nextValue) }
                            }
                        }
                    }
                    WorkbenchControls.Divider { theme: root.theme; Layout.fillWidth: true }
                    GridLayout {
                        Layout.fillWidth: true; columns: root.formColumns; uniformCellWidths: true; columnSpacing: 22; rowSpacing: 14
                        Repeater {
                            model: [
                                {key:"dampingPosition",label:qsTr("Position damping")},{key:"dampingRotation",label:qsTr("Rotation damping")},
                                {key:"displacementLimit",label:qsTr("Displacement limit")},{key:"maximumSpeed",label:qsTr("Maximum travel per second")},
                                {key:"boundaryStart",label:qsTr("Boundary start (0–1)")},{key:"boundaryStrength",label:qsTr("Boundary strength")}
                            ]
                            ColumnLayout {
                                id: globalField
                                required property var modelData
                                Layout.fillWidth: true; spacing: 7
                                WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: globalField.modelData.label; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                                WorkbenchControls.NumberBox { objectName: globalField.modelData.key+"Field"; theme: root.theme; Layout.fillWidth: true; value: root.config[globalField.modelData.key] ?? 0; from: 0; to: 50; decimals: 2; stepSize: .05; onValueModified: nextValue=>root.update(globalField.modelData.key,nextValue) }
                            }
                        }
                    }
                }
            }
        }
    }
}
