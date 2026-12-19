pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: root
    required property var theme
    required property var controller
    property bool showHeading: true
    property bool advancedExpanded: false
    readonly property string mode: controller.outputMode
    readonly property int formColumns: availableWidth >= 560 ? 2 : 1
    contentWidth: availableWidth
    clip: true
    ScrollBar.vertical: AppScrollBar { id: pageScrollBar; darkTheme: root.theme.dark }
    ColumnLayout {
        width: root.availableWidth - (pageScrollBar.visible ? 10 : 0); spacing: 20
        WorkbenchControls.TextLabel { visible: root.showHeading; theme: root.theme; kind: "title"; text: qsTr("Device connection") }
        WorkbenchControls.Section {
            Layout.fillWidth: true; theme: root.theme
            contentItem: ColumnLayout {
                spacing: 18
                WorkbenchControls.TextLabel { theme: root.theme; kind: "heading"; text: qsTr("Connection method") }
                GridLayout {
                    Layout.fillWidth: true; columns: width>=480?4:2; columnSpacing: 6; rowSpacing: 6; uniformCellWidths: true
                    Repeater {
                        model: [{key:"none",label:qsTr("Off")},{key:"usb",label:"USB"},{key:"wifi",label:"Wi-Fi"},{key:"intiface",label:"Intiface"}]
                        WorkbenchControls.TabButton {
                            required property var modelData
                            objectName: "transport_"+modelData.key
                            theme: root.theme; text: modelData.label; selected: root.mode===modelData.key; Layout.fillWidth: true
                            onClicked: { root.controller.set_output_mode(modelData.key); if(modelData.key==="usb") root.controller.refresh_usb_ports() }
                        }
                    }
                }
                WorkbenchControls.TextLabel { Layout.fillWidth: true; theme: root.theme; kind: "secondary"; wrapMode: Text.WordWrap; text: root.controller.outputStatus }
                ColumnLayout {
                    objectName: "usbFields"; visible: root.mode==="usb"; Layout.fillWidth: true; spacing: 8
                    WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: qsTr("Serial port") }
                    RowLayout {
                        Layout.fillWidth: true; spacing: 8
                        WorkbenchControls.ChoiceBox {
                            objectName: "usbPort"
                            theme: root.theme; Layout.fillWidth: true
                            model: root.controller.usbPort.length && root.controller.usbPorts.indexOf(root.controller.usbPort)<0
                                ? [root.controller.usbPort].concat(root.controller.usbPorts) : root.controller.usbPorts
                            currentIndex: model.indexOf(root.controller.usbPort)
                            displayText: currentIndex>=0?currentText:qsTr("Select a serial port")
                            onActivated: root.controller.set_usb_port(currentText)
                        }
                        WorkbenchControls.ActionButton { theme: root.theme; text: qsTr("Refresh"); onClicked: root.controller.refresh_usb_ports() }
                    }
                }
                GridLayout {
                    objectName: "wifiFields"; visible: root.mode==="wifi"
                    Layout.fillWidth: true; columns: root.formColumns; columnSpacing: 22; rowSpacing: 14; uniformCellWidths: true
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 7
                        WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: qsTr("Device address") }
                        WorkbenchControls.InputField { objectName: "wifiHost"; theme: root.theme; Layout.fillWidth: true; text: root.controller.wifiHost; placeholderText: "tcode.local"; onEditingFinished: root.controller.set_wifi_endpoint(text.trim(),root.controller.wifiPort) }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 7
                        WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: qsTr("Port") }
                        WorkbenchControls.InputField {
                            objectName: "wifiPort"; theme: root.theme; Layout.fillWidth: true; text: String(root.controller.wifiPort)
                            wheelStepSize: 1; wheelMinimum: 1; wheelMaximum: 65535
                            inputMethodHints: Qt.ImhDigitsOnly; validator: IntValidator { bottom: 1; top: 65535 }
                            onEditingFinished: {
                                if(acceptableInput) root.controller.set_wifi_endpoint(root.controller.wifiHost,Number(text))
                                text=Qt.binding(function(){return String(root.controller.wifiPort)})
                            }
                        }
                    }
                }
                WorkbenchControls.TextLabel { visible: root.mode==="wifi"; theme: root.theme; kind: "caption"; text: qsTr("UDP can send commands but cannot confirm whether the remote device is online."); Layout.fillWidth: true; wrapMode: Text.WordWrap }
                ColumnLayout {
                    objectName: "intifaceFields"; visible: root.mode==="intiface"; Layout.fillWidth: true; spacing: 8
                    WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: qsTr("Intiface server") }
                    WorkbenchControls.InputField { objectName: "intifaceUrl"; theme: root.theme; Layout.fillWidth: true; text: root.controller.intifaceUrl; onEditingFinished: root.controller.set_intiface_url(text.trim()) }
                    WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Connect your devices in Intiface Central first, then enable output here.") }
                }
                WorkbenchControls.Check { objectName: "autoReconnect"; visible: root.mode!=="none"; theme: root.theme; text: qsTr("Reconnect after an unexpected disconnect"); checked: root.controller.autoReconnect; onToggled: root.controller.set_auto_reconnect(checked) }
                WorkbenchControls.TextLabel { visible: root.mode!=="none"; theme: root.theme; kind: "caption"; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("Only resumes output you already enabled. Stopping output cancels reconnection.") }
            }
        }
        WorkbenchControls.Section {
            Layout.fillWidth: true; theme: root.theme
            contentItem: ColumnLayout {
                spacing: 16
                WorkbenchControls.ExpanderButton { objectName: "deviceAdvanced"; Layout.fillWidth: true; theme: root.theme; expanded: root.advancedExpanded; text: qsTr("Output timing and startup protection"); onClicked: root.advancedExpanded=!root.advancedExpanded }
                ColumnLayout {
                    visible: root.advancedExpanded; Layout.fillWidth: true; spacing: 18
                    RowLayout {
                        Layout.fillWidth: true
                        WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: qsTr("Output rate (Hz)"); Layout.fillWidth: true }
                        WorkbenchControls.NumberBox { objectName: "outputRate"; theme: root.theme; value: root.controller.outputRateHz; from: 20; to: 100; stepSize: 5; Layout.preferredWidth: 132; onValueModified: nextValue=>root.controller.set_output_rate_hz(nextValue) }
                    }
                    WorkbenchControls.Divider { theme: root.theme; Layout.fillWidth: true }
                    WorkbenchControls.Check { objectName: "softStartEnabled"; theme: root.theme; text: qsTr("Soft start"); checked: root.controller.softStartEnabled; onToggled: root.controller.set_soft_start_enabled(checked) }
                    RowLayout {
                        Layout.fillWidth: true; enabled: root.controller.softStartEnabled
                        WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: qsTr("Soft start duration (ms)"); Layout.fillWidth: true; wrapMode: Text.WordWrap }
                        WorkbenchControls.NumberBox { objectName: "softStartDuration"; theme: root.theme; value: root.controller.softStartDurationMs; from: 0; to: 3000; stepSize: 100; Layout.preferredWidth: 132; onValueModified: nextValue=>root.controller.set_soft_start_duration_ms(nextValue) }
                    }
                    ColumnLayout {
                        visible: root.mode==="intiface"; Layout.fillWidth: true; spacing: 14
                        WorkbenchControls.Divider { theme: root.theme; Layout.fillWidth: true }
                        WorkbenchControls.Check { objectName: "intifaceTimeAutomatic"; theme: root.theme; text: qsTr("Automatic target arrival time"); checked: root.controller.intifaceTargetTimeAutomatic; onToggled: root.controller.set_intiface_target_time_automatic(checked) }
                        RowLayout {
                            Layout.fillWidth: true; enabled: !root.controller.intifaceTargetTimeAutomatic
                            WorkbenchControls.TextLabel { theme: root.theme; kind: "secondary"; text: qsTr("Target arrival time (ms)"); Layout.fillWidth: true; wrapMode: Text.WordWrap }
                            WorkbenchControls.NumberBox { objectName: "intifaceTargetTime"; theme: root.theme; value: root.controller.intifaceTargetTimeMs; from: 50; to: 100; stepSize: 5; Layout.preferredWidth: 132; onValueModified: nextValue=>root.controller.set_intiface_target_time_ms(nextValue) }
                        }
                        WorkbenchControls.TextLabel { theme: root.theme; kind: "caption"; Layout.fillWidth: true; wrapMode: Text.WordWrap; text: qsTr("For timed-position linear devices through Intiface. Automatic follows the dedicated output clock; manual timing can soften movement but adds delay.") }
                    }
                }
            }
        }
    }
}
