pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import MotionBridge.Native 1.0
import "WorkbenchText.js" as Texts

ApplicationWindow {
    id: window
    width: 1080; height: 780
    minimumWidth: 760; minimumHeight: 540
    visible: true; color: "transparent"
    title: qsTr("MotionBridge")
    flags: Qt.Window | Qt.FramelessWindowHint
    font.family: languageController.effectiveLanguage === "zh_CN" ? "Microsoft YaHei UI" : "Segoe UI Variable"
    font.pixelSize: 14
    property int currentPage: 0
    property bool navigationExpanded: false
    readonly property bool narrowToolbar: (width - (navigationExpanded ? 172 : 56)) < 620
    readonly property var pageTitles: [qsTr("Overview"),qsTr("Motion source"),qsTr("Axis tuning"),qsTr("Device connection"),qsTr("Settings")]
    readonly property var pageSubtitles: [qsTr("Live motion and output status"),qsTr("Choose participants and how motion is generated"),qsTr("Tune one axis while keeping all six in view"),qsTr("Connect a device and manage output timing"),qsTr("Personalize MotionBridge")]
    WindowMaterial { id: windowMaterial; target: window; dark: palette.dark; material: companion.windowMaterial }
    WorkbenchTheme { id: palette; dark: companion.theme!=="light"; materialsActive: windowMaterial.active; solidPanels: companion.windowMaterial==="none"; transparencyAllowed: windowMaterial.transparencyAllowed; acrylicSource: shellSurface }

    function navigate(index) { workspace.forceActiveFocus(Qt.OtherFocusReason); currentPage=index }
    function fitToScreen() {
        const area=companion.primary_screen_available_geometry()
        if(!area || !Number.isFinite(area.width) || !Number.isFinite(area.height) || area.width<=0 || area.height<=0)return
        minimumWidth=Math.min(760,Math.max(580,area.width-20))
        minimumHeight=Math.min(540,Math.max(380,area.height-20))
        width=Math.min(width,Math.max(minimumWidth,area.width-20))
        height=Math.min(height,Math.max(minimumHeight,area.height-20))
        x=area.x+Math.round((area.width-width)/2)
        y=area.y+Math.round((area.height-height)/2)
    }
    Component.onCompleted: Qt.callLater(fitToScreen)
    onClosing: Qt.quit()

    component NavButton: WorkbenchControls.ActionButton {
        id: nav
        required property int page
        theme: palette; selected: window.currentPage===page; quiet: true
        text: window.pageTitles[page]; Accessible.name: text
        objectName: "navigate"+page
        leftPadding: 10; rightPadding: 10
        Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.preferredHeight: 40
        background: Rectangle {
            radius: 4; color: nav.selected?palette.selected:nav.hovered?palette.hover:"transparent"
            Rectangle { anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter; width: 3; height: 16; radius: 1.5; color: palette.accent; visible: nav.selected }
            border.width: 0
            Behavior on color { ColorAnimation { duration: 120 } }
        }
        contentItem: RowLayout {
            spacing: 12
            NavigationIcon { kind: nav.page; strokeColor: palette.text; Layout.minimumWidth: 20; Layout.maximumWidth: 20; Layout.preferredWidth: 20; Layout.minimumHeight: 20; Layout.maximumHeight: 20; Layout.preferredHeight: 20; Layout.alignment: Qt.AlignVCenter }
            WorkbenchControls.TextLabel { visible: window.navigationExpanded; theme: palette; text: nav.text; Layout.fillWidth: true; elide: Text.ElideRight }
        }
        AppToolTip { theme: palette; visible: nav.hovered && !window.navigationExpanded; text: nav.text }
        onClicked: window.navigate(page)
    }
    component CaptionButton: WorkbenchControls.CaptionButton {
        theme: palette
        roundedCorner: window.visibility!==Window.Maximized
        Layout.preferredWidth: 46; Layout.preferredHeight: 40
    }
    component StatusText: RowLayout {
        required property string caption
        required property string value
        property color accent: palette.muted
        spacing: 6
        Rectangle { Layout.preferredWidth: 5; Layout.preferredHeight: 5; radius: 3; color: parent.accent }
        WorkbenchControls.TextLabel { theme: palette; kind: "caption"; text: parent.caption+" "+parent.value }
    }

    Rectangle {
        id: shellSurface
        anchors.fill: parent; color: palette.windowSurface
        radius: window.visibility===Window.Maximized?0:8
        border.color: palette.cardBorder; clip: true
        ColumnLayout {
            anchors.fill: parent; spacing: 0
            Item {
                Layout.fillWidth: true; Layout.preferredHeight: 40
                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 16; spacing: 0
                    Image { source: "qrc:/qt/qml/MotionBridge/App/assets/icons/motion-bridge.svg"; Layout.preferredWidth: 18; Layout.preferredHeight: 18; sourceSize.width: 36; sourceSize.height: 36; fillMode: Image.PreserveAspectFit }
                    WorkbenchControls.TextLabel { theme: palette; text: "MotionBridge"; font.pixelSize: 12; Layout.leftMargin: 10 }
                    Item { Layout.fillWidth: true }
                    CaptionButton { glyph: "minimize"; onClicked: window.showMinimized(); Accessible.name: qsTr("Minimize") }
                    CaptionButton { glyph: window.visibility===Window.Maximized?"restore":"maximize"; onClicked: window.visibility===Window.Maximized?window.showNormal():window.showMaximized(); Accessible.name: qsTr("Maximize or restore") }
                    CaptionButton { glyph: "close"; closeAction: true; onClicked: window.close(); Accessible.name: qsTr("Close") }
                }
                MouseArea {
                    anchors.fill: parent; anchors.rightMargin: 138
                    onPressed: window.startSystemMove()
                    onDoubleClicked: window.visibility===Window.Maximized?window.showNormal():window.showMaximized()
                }
            }
            RowLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; spacing: 0
                Item {
                    Layout.preferredWidth: window.navigationExpanded?172:56; Layout.fillHeight: true
                    Behavior on Layout.preferredWidth { NumberAnimation { duration: 150; easing.type: Easing.OutCubic } }
                    ColumnLayout {
                        anchors.fill: parent; anchors.leftMargin: 8; anchors.rightMargin: 8; anchors.bottomMargin: 14; spacing: 4
                        WorkbenchControls.ActionButton {
                            objectName: "toggleNavigation"; theme: palette; quiet: true; Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.preferredHeight: 40; leftPadding: 10; rightPadding: 10
                            Accessible.name: qsTr("Toggle navigation")
                            contentItem: RowLayout {
                                spacing: 0
                                FluentIcon { name: "navigation"; tint: palette.text; Layout.minimumWidth: 20; Layout.maximumWidth: 20; Layout.preferredWidth: 20; Layout.minimumHeight: 20; Layout.maximumHeight: 20; Layout.preferredHeight: 20; Layout.alignment: Qt.AlignVCenter }
                                Item { Layout.fillWidth: true }
                            }
                            onClicked: { workspace.forceActiveFocus();window.navigationExpanded=!window.navigationExpanded }
                        }
                        Item { Layout.preferredHeight: 8 }
                        NavButton { page: 0 }
                        NavButton { page: 1 }
                        NavButton { page: 2 }
                        NavButton { page: 3 }
                        Item { Layout.fillHeight: true }
                        WorkbenchControls.ActionButton {
                            id: previewNavButton
                            objectName: "previewNavigationButton"; theme: palette; quiet: true; Layout.fillWidth: true; Layout.minimumWidth: 0; Layout.preferredHeight: 40; leftPadding: 10; rightPadding: 10
                            Accessible.name: qsTr("3D preview")
                            contentItem: RowLayout {
                                spacing: 12
                                FluentIcon { name: "preview"; tint: palette.text; Layout.minimumWidth: 20; Layout.maximumWidth: 20; Layout.preferredWidth: 20; Layout.minimumHeight: 20; Layout.maximumHeight: 20; Layout.preferredHeight: 20; Layout.alignment: Qt.AlignVCenter }
                                WorkbenchControls.TextLabel { visible: window.navigationExpanded; theme: palette; text: qsTr("3D preview"); Layout.fillWidth: true; elide: Text.ElideRight }
                            }
                            AppToolTip { theme: palette; visible: previewNavButton.hovered && !window.navigationExpanded; text: qsTr("3D preview") }
                            onClicked: preview.toggle()
                        }
                        NavButton { objectName: "displaySettingsButton"; page: 4 }
                    }
                }
                Item {
                    Layout.fillWidth: true; Layout.fillHeight: true
                    Rectangle { anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; anchors.topMargin: 10; anchors.bottomMargin: 14; width: 1; color: palette.cardBorder }
                    ColumnLayout {
                        anchors.fill: parent; anchors.leftMargin: window.width<850?24:36; anchors.rightMargin: window.width<850?24:36; anchors.topMargin: 24; anchors.bottomMargin: 12; spacing: 24
                        GridLayout {
                            Layout.fillWidth: true; columns: window.narrowToolbar?1:2; rowSpacing: 12; columnSpacing: 20
                            ColumnLayout {
                                Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 4
                                WorkbenchControls.TextLabel { theme: palette; kind: "title"; text: window.pageTitles[window.currentPage]; Layout.fillWidth: true; Layout.minimumWidth: 0; elide: Text.ElideRight }
                                WorkbenchControls.TextLabel { theme: palette; kind: "caption"; text: window.pageSubtitles[window.currentPage]; Layout.fillWidth: true; elide: Text.ElideRight }
                            }
                            RowLayout {
                                Layout.alignment: Qt.AlignRight; spacing: 8
                                WorkbenchControls.ActionButton { objectName: "emergencyStopButton"; theme: palette; glyph: "reset"; text: qsTr("Center & disarm"); onClicked: companion.emergency_stop() }
                                WorkbenchControls.ActionButton { objectName: "armOutputButton"; theme: palette; primary: !companion.armed&&!companion.outputConnecting; destructive: companion.armed||companion.outputConnecting; glyph: companion.armed||companion.outputConnecting?"stop":"play"; text: companion.armed||companion.outputConnecting?qsTr("Stop output"):qsTr("Enable output"); enabled: companion.outputMode!=="none"||companion.armed||companion.outputConnecting; onClicked: companion.set_armed(!(companion.armed||companion.outputConnecting)) }
                            }
                        }
                        Item {
                            id: workspace
                            Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 0
                            StackLayout {
                                objectName: "workbenchPages"
                                anchors.fill: parent; currentIndex: window.currentPage
                                RuntimePage { objectName: "overviewPage"; theme: palette; controller: companion; showHeading: false; onSourceRequested: window.navigate(1); onAxesRequested: window.navigate(2); onDeviceRequested: window.navigate(3); onPreviewRequested: preview.toggle() }
                                SourcePage { objectName: "sourcePage"; theme: palette; controller: companion; showHeading: false }
                                AxesPage { objectName: "axesPage"; theme: palette; controller: companion; showHeading: false }
                                DevicePage { objectName: "devicePage"; theme: palette; controller: companion; showHeading: false }
                                SettingsPage { objectName: "settingsPage"; theme: palette; controller: companion; languages: languageController; materialAvailable: windowMaterial.active }
                            }
                        }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 16
                            WorkbenchControls.TextLabel { theme: palette; kind: "caption"; text: companion.streamConnected?(companion.actionName||qsTr("Game input online")):qsTr("Waiting for game input"); Layout.fillWidth: true; elide: Text.ElideRight }
                            StatusText { visible: window.width>=720; caption: qsTr("Motion"); value: Texts.motionLabel(companion.motionState); accent: companion.motionState==="active"||companion.motionState==="holding"?palette.good:companion.motionState==="fault"?palette.danger:palette.muted }
                            StatusText { caption: companion.outputMode==="none"?qsTr("Output"):companion.outputMode==="wifi"?"Wi-Fi":companion.outputMode==="usb"?"USB":"Intiface"; value: companion.armed?qsTr("Enabled"):companion.outputConnecting?qsTr("Connecting"):qsTr("Not enabled"); accent: companion.armed?palette.good:companion.outputConnecting?palette.warning:palette.muted }
                        }
                    }
                }
            }
        }
    }
    PreviewWindow { id: preview; controller: companion }
    MouseArea { z: 20; anchors.left: parent.left; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 5; cursorShape: Qt.SizeHorCursor; onPressed: window.startSystemResize(Qt.LeftEdge) }
    MouseArea { z: 20; anchors.right: parent.right; anchors.top: parent.top; anchors.bottom: parent.bottom; width: 5; cursorShape: Qt.SizeHorCursor; onPressed: window.startSystemResize(Qt.RightEdge) }
    MouseArea { z: 20; anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; height: 5; cursorShape: Qt.SizeVerCursor; onPressed: window.startSystemResize(Qt.TopEdge) }
    MouseArea { z: 20; anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; height: 5; cursorShape: Qt.SizeVerCursor; onPressed: window.startSystemResize(Qt.BottomEdge) }
    MouseArea { z: 21; anchors.left: parent.left; anchors.top: parent.top; width: 8; height: 8; cursorShape: Qt.SizeFDiagCursor; onPressed: window.startSystemResize(Qt.TopEdge | Qt.LeftEdge) }
    MouseArea { z: 21; anchors.right: parent.right; anchors.top: parent.top; width: 8; height: 8; cursorShape: Qt.SizeBDiagCursor; onPressed: window.startSystemResize(Qt.TopEdge | Qt.RightEdge) }
    MouseArea { z: 21; anchors.left: parent.left; anchors.bottom: parent.bottom; width: 8; height: 8; cursorShape: Qt.SizeBDiagCursor; onPressed: window.startSystemResize(Qt.BottomEdge | Qt.LeftEdge) }
    MouseArea { z: 21; anchors.right: parent.right; anchors.bottom: parent.bottom; width: 8; height: 8; cursorShape: Qt.SizeFDiagCursor; onPressed: window.startSystemResize(Qt.BottomEdge | Qt.RightEdge) }
}
