pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: root
    required property var theme
    required property var controller
    required property var languages
    property bool materialAvailable: false
    contentWidth: availableWidth
    clip: true
    ScrollBar.vertical: AppScrollBar { id: pageScrollBar; darkTheme: root.theme.dark }
    ColumnLayout {
        width: root.availableWidth - (pageScrollBar.visible ? 10 : 0); spacing: 8
        WorkbenchControls.TextLabel { theme: root.theme; kind: "heading"; text: qsTr("Personalization"); Layout.topMargin: 4; Layout.bottomMargin: 4 }
        WorkbenchControls.SettingRow {
            theme: root.theme; Layout.fillWidth: true
            title: qsTr("Appearance")
            WorkbenchControls.ChoiceBox {
                objectName: "themeChoice"; theme: root.theme; Layout.preferredWidth: 216
                model: [qsTr("Dark"),qsTr("Light")]; currentIndex: root.controller.theme==="light"?1:0
                onActivated: root.controller.set_theme(currentIndex===1?"light":"dark")
            }
        }
        WorkbenchControls.SettingRow {
            theme: root.theme; Layout.fillWidth: true
            title: qsTr("Window material")
            description: root.controller.windowMaterial!=="none" && !root.materialAvailable ? qsTr("Transparency is unavailable. A solid background is being used.") : ""
            WorkbenchControls.ChoiceBox {
                objectName: "materialChoice"; theme: root.theme; Layout.preferredWidth: 216
                model: [qsTr("Acrylic"),qsTr("Mica"),qsTr("None")]
                currentIndex: Math.max(0,["acrylic","mica","none"].indexOf(root.controller.windowMaterial))
                onActivated: root.controller.set_window_material(["acrylic","mica","none"][currentIndex])
            }
        }
        WorkbenchControls.TextLabel { theme: root.theme; kind: "heading"; text: qsTr("Language and scale"); Layout.topMargin: 18; Layout.bottomMargin: 4 }
        WorkbenchControls.SettingRow {
            theme: root.theme; Layout.fillWidth: true
            title: qsTr("Language")
            WorkbenchControls.ChoiceBox {
                objectName: "languageChoice"; theme: root.theme; Layout.preferredWidth: 216
                model: [qsTr("Follow system"),"中文","English"]
                currentIndex: Math.max(0,["auto","zh_CN","en"].indexOf(root.languages.language))
                onActivated: root.languages.set_language(["auto","zh_CN","en"][currentIndex])
            }
        }
        WorkbenchControls.SettingRow {
            theme: root.theme; Layout.fillWidth: true
            title: qsTr("Display scale"); description: qsTr("Restart MotionBridge to apply a new scale.")
            WorkbenchControls.ChoiceBox {
                objectName: "scaleChoice"; theme: root.theme; Layout.preferredWidth: 216
                model: [qsTr("Follow system"),"75%","90%","100%","110%","125%"]
                currentIndex: Math.max(0,[0,75,90,100,110,125].indexOf(root.controller.displayScalePercent))
                onActivated: root.controller.set_display_scale_percent([0,75,90,100,110,125][currentIndex])
            }
        }
        WorkbenchControls.TextLabel { theme: root.theme; kind: "heading"; text: qsTr("Development"); Layout.topMargin: 18; Layout.bottomMargin: 4 }
        WorkbenchControls.SettingRow {
            theme: root.theme; Layout.fillWidth: true
            title: qsTr("Record experiments")
            description: qsTr("Keep original motion frames for offline testing. Saved beside the configuration in captures.")
            WorkbenchControls.Switch {
                objectName: "developmentCaptureSwitch"
                theme: root.theme
                checked: root.controller.developmentCaptureEnabled
                onToggled: root.controller.set_development_capture(checked, experimentName.text)
            }
        }
        WorkbenchControls.SettingRow {
            theme: root.theme; Layout.fillWidth: true
            title: qsTr("Experiment name")
            description: qsTr("Leave blank to use the Mod's action name. Changing it starts a new recording.")
            WorkbenchControls.InputField {
                id: experimentName; objectName: "developmentExperimentName"
                theme: root.theme
                Layout.preferredWidth: 216; maximumLength: 120
                text: root.controller.developmentExperimentName
                placeholderText: qsTr("Example: Anya + Ghast + Skorpios")
                onEditingFinished: {
                    if (text !== root.controller.developmentExperimentName)
                        root.controller.set_development_capture(root.controller.developmentCaptureEnabled, text)
                }
            }
        }
        WorkbenchControls.TextLabel {
            theme: root.theme; kind: "caption"; Layout.fillWidth: true; wrapMode: Text.WrapAnywhere
            visible: root.controller.developmentCaptureEnabled
            text: root.controller.developmentCaptureStatus
        }
        WorkbenchControls.TextLabel { theme: root.theme; kind: "heading"; text: qsTr("About"); Layout.topMargin: 18; Layout.bottomMargin: 4 }
        WorkbenchControls.SettingRow {
            theme: root.theme; Layout.fillWidth: true
            title: qsTr("Check for updates on startup")
            WorkbenchControls.Switch {
                objectName: "autoCheckUpdatesSwitch"
                theme: root.theme
                checked: root.controller.autoCheckUpdates
                onToggled: root.controller.set_auto_check_updates(checked)
            }
        }
        WorkbenchControls.SettingRow {
            theme: root.theme; Layout.fillWidth: true
            title: "MotionBridge · "+root.controller.applicationVersion
            description: root.controller.updateStatus
            WorkbenchControls.ActionButton {
                theme: root.theme; Layout.preferredWidth: 216
                text: root.controller.updateAvailable?qsTr("Download update"):root.controller.updateCheckInProgress?qsTr("Checking…"):qsTr("Check for updates")
                enabled: !root.controller.updateCheckInProgress
                onClicked: { if(root.controller.updateAvailable)Qt.openUrlExternally(root.controller.updateUrl);else root.controller.check_for_updates() }
            }
        }
        Item { Layout.preferredHeight: 16 }
    }
}
