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
    flags: Qt.Window | Qt.FramelessWindowHint | (alwaysOnTop ? Qt.WindowStaysOnTopHint : 0)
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
    WorkbenchTheme { id: previewTheme; objectName: "previewTheme"; dark: root.controller.theme!=="light"; materialsActive: material.active; solidPanels: root.controller.windowMaterial==="none"; transparencyAllowed: material.transparencyAllowed; acrylicSource: frame }
    Rectangle {
        id: frame
        anchors.fill: parent; radius: 8; color: previewTheme.windowSurface; border.color: previewTheme.cardBorder; clip: true
        ColumnLayout {
            anchors.fill: parent; spacing: 0
            Item {
                Layout.fillWidth: true; Layout.preferredHeight: 40
                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 16; spacing: 0
                    Image { source: "qrc:/qt/qml/MotionBridge/App/assets/icons/motion-bridge.svg"; Layout.preferredWidth: 18; Layout.preferredHeight: 18; sourceSize.width: 36; sourceSize.height: 36; fillMode: Image.PreserveAspectFit }
                    WorkbenchControls.TextLabel { theme: previewTheme; text: qsTr("3D preview"); font.pixelSize: 12; Layout.leftMargin: 10 }
                    Item { Layout.fillWidth: true }
                    WorkbenchControls.CaptionButton {
                        id: pinButton
                        objectName: "previewPin"; theme: previewTheme; glyph: "pin"; selected: root.alwaysOnTop; quiet: !selected
                        Layout.preferredWidth: 46; Layout.preferredHeight: 40
                        Accessible.name: qsTr("Always on top")
                        AppToolTip { theme: previewTheme; visible: pinButton.hovered; text: qsTr("Always on top") }
                        onClicked: {
                            const oldX=root.x, oldY=root.y
                            root.alwaysOnTop=!root.alwaysOnTop
                            Qt.callLater(function(){root.show();root.x=oldX;root.y=oldY;root.keepOnScreen(false);root.raise()})
                        }
                    }
                    WorkbenchControls.CaptionButton { theme: previewTheme; glyph: "close"; closeAction: true; roundedCorner: true; Layout.preferredWidth: 46; Layout.preferredHeight: 40; onClicked: root.hide(); Accessible.name: qsTr("Close preview") }
                }
                MouseArea { anchors.fill: parent; anchors.rightMargin: 92; onPressed: root.startSystemMove() }
            }
            PreviewPanel {
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 16
                theme: previewTheme; axes: root.controller.deviceAxes
                streamConnected: root.controller.streamConnected; outputEnabled: root.controller.armed
            }
        }
    }
    MouseArea { z: 20; anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 5; cursorShape: Qt.SizeHorCursor; onPressed: root.startSystemResize(Qt.LeftEdge) }
    MouseArea { z: 20; anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 5; cursorShape: Qt.SizeHorCursor; onPressed: root.startSystemResize(Qt.RightEdge) }
    MouseArea { z: 20; anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 5; cursorShape: Qt.SizeVerCursor; onPressed: root.startSystemResize(Qt.TopEdge) }
    MouseArea { z: 20; anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 5; cursorShape: Qt.SizeVerCursor; onPressed: root.startSystemResize(Qt.BottomEdge) }
    MouseArea { z: 21; anchors.left: parent.left; anchors.top: parent.top; width: 8; height: 8; cursorShape: Qt.SizeFDiagCursor; onPressed: root.startSystemResize(Qt.TopEdge | Qt.LeftEdge) }
    MouseArea { z: 21; anchors.right: parent.right; anchors.top: parent.top; width: 8; height: 8; cursorShape: Qt.SizeBDiagCursor; onPressed: root.startSystemResize(Qt.TopEdge | Qt.RightEdge) }
    MouseArea { z: 21; anchors.left: parent.left; anchors.bottom: parent.bottom; width: 8; height: 8; cursorShape: Qt.SizeBDiagCursor; onPressed: root.startSystemResize(Qt.BottomEdge | Qt.LeftEdge) }
    MouseArea { z: 21; anchors.right: parent.right; anchors.bottom: parent.bottom; width: 8; height: 8; cursorShape: Qt.SizeFDiagCursor; onPressed: root.startSystemResize(Qt.BottomEdge | Qt.RightEdge) }
}
