import QtQuick
import QtQuick.Controls

ScrollBar {
    id: bar

    property bool darkTheme: true

    policy: ScrollBar.AsNeeded
    visible: policy === ScrollBar.AlwaysOn || (policy === ScrollBar.AsNeeded && size < 1)
    hoverEnabled: true
    padding: 2
    minimumSize: 0.08
    implicitWidth: orientation === Qt.Vertical ? 8 : 0
    implicitHeight: orientation === Qt.Horizontal ? 8 : 0

    contentItem: Rectangle {
        implicitWidth: 4
        implicitHeight: 4
        radius: 2
        color: bar.darkTheme ? "#A0A0A0" : "#8A8A8A"
        opacity: bar.active || bar.hovered || bar.pressed ? 0.9 : 0.3

        Behavior on opacity {
            NumberAnimation { duration: 120 }
        }
    }

    background: Item {}
}
