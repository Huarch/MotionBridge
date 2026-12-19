pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import MotionBridge.Native 1.0

ApplicationWindow {
    id: root
    required property var controller
    objectName: "previewWindow"
    // A nested QML Window otherwise becomes owned by the main native window.
    transientParent: null
    width: 720; height: 700
    minimumWidth: 480; minimumHeight: 500
    visible: false; color: "transparent"
    title: qsTr("3D preview")
    property bool alwaysOnTop: false
    flags: Qt.Window | (alwaysOnTop ? Qt.WindowStaysOnTopHint : 0)
    onClosing: function(close) { close.accepted = false; root.hide() }
    font.family: typeof languageController !== "undefined" && languageController.effectiveLanguage === "zh_CN" ? "Microsoft YaHei UI" : "Segoe UI Variable"
    font.pixelSize: 14
    function availableArea() {
        const area=controller.primary_screen_available_geometry()
        return area && area.width>0 && area.height>0 ? area : null
    }
    function keepOnScreen(center) {
        const area=availableArea(); if(!area)return
        const pad=16
        minimumWidth=Math.min(480,Math.max(320,area.width-pad*2))
        minimumHeight=Math.min(500,Math.max(320,area.height-pad*2))
        width=Math.min(width,Math.max(minimumWidth,area.width-pad*2))
        height=Math.min(height,Math.max(minimumHeight,area.height-pad*2))
        if(center) { x=area.x+Math.round((area.width-width)/2); y=area.y+Math.round((area.height-height)/2) }
        x=Math.max(area.x+pad,Math.min(x,Math.max(area.x+pad,area.x+area.width-width-pad)))
        y=Math.max(area.y+pad,Math.min(y,Math.max(area.y+pad,area.y+area.height-height-pad)))
    }
    function toggle() {
        if(visible)hide()
        else { keepOnScreen(true); show(); raise(); requestActivate() }
    }
    onVisibleChanged: if(visible)Qt.callLater(function(){root.keepOnScreen(false)})
    onWidthChanged: if(visible)keepOnScreen(false)
    onHeightChanged: if(visible)keepOnScreen(false)
    onScreenChanged: if(visible)keepOnScreen(false)
    WindowMaterial { id: material; objectName: "previewMaterial"; target: root; dark: previewTheme.dark; material: root.controller.windowMaterial }
    WorkbenchTheme { id: previewTheme; objectName: "previewTheme"; dark: root.controller.theme!=="light"; materialsActive: material.active; solidPanels: root.controller.windowMaterial==="none"; material: root.controller.windowMaterial; transparencyAllowed: material.transparencyAllowed; windowActive: root.active; acrylicSource: frame }
    Rectangle {
        id: frame
        anchors.fill: parent; color: previewTheme.windowSurface; clip: true
        Rectangle {
            anchors.fill: parent
            anchors.margins: 8
            radius: 8
            color: previewTheme.contentSurface
            border.color: previewTheme.divider; border.width: 1
        }
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 20; spacing: 10
            RowLayout {
                Layout.fillWidth: true; spacing: 8
                Item { Layout.fillWidth: true }
                WorkbenchControls.ActionButton {
                    id: pinButton
                    objectName: "previewPin"; theme: previewTheme; glyph: "pin"; selected: root.alwaysOnTop; quiet: !selected
                    text: qsTr("Always on top")
                    Accessible.name: qsTr("Always on top")
                    onClicked: {
                        const oldX=root.x, oldY=root.y
                        root.alwaysOnTop=!root.alwaysOnTop
                        Qt.callLater(function(){root.show();root.x=oldX;root.y=oldY;root.keepOnScreen(false);root.raise()})
                    }
                }
            }
            PreviewPanel {
                Layout.fillWidth: true; Layout.fillHeight: true
                theme: previewTheme; axes: root.controller.deviceAxes
                streamConnected: root.controller.streamConnected; outputEnabled: root.controller.armed
            }
        }
    }
}
