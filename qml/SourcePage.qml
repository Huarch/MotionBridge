pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ScrollView {
    id: root
    required property var theme
    required property var controller
    contentWidth: availableWidth
    clip: true
    ScrollBar.vertical: AppScrollBar { id: pageScrollBar; darkTheme: root.theme.dark }
    ColumnLayout {
        width: root.availableWidth - (pageScrollBar.visible ? 10 : 0); spacing: 20
        ContactControl { Layout.fillWidth: true; controller: root.controller; theme: root.theme }
    }
}
