pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: root
    required property var theme
    required property var controller
    property bool showHeading: true
    contentWidth: availableWidth
    clip: true
    ScrollBar.vertical: AppScrollBar { id: pageScrollBar; darkTheme: root.theme.dark }
    ColumnLayout {
        width: root.availableWidth - (pageScrollBar.visible ? 10 : 0); spacing: 20
        WorkbenchControls.TextLabel { visible: root.showHeading; theme: root.theme; kind: "title"; text: qsTr("Motion source") }
        ContactControl { Layout.fillWidth: true; controller: root.controller; theme: root.theme; darkTheme: root.theme.dark }
    }
}
