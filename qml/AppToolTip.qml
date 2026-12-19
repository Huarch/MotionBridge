import QtQuick
import QtQuick.Controls

ToolTip {
    id: tip

    property var theme: null
    property bool darkTheme: theme ? theme.dark : true

    delay: 420
    timeout: 5000
    leftPadding: 10
    rightPadding: 10
    topPadding: 6
    bottomPadding: 6

    contentItem: Label {
        text: tip.text
        color: tip.theme ? tip.theme.text : (tip.darkTheme ? "#F3F3F3" : "#1B1B1B")
        font.pixelSize: 12
        font.weight: Font.Normal
    }

    background: Rectangle {
        radius: 6
        color: tip.darkTheme ? "#2C2C2C" : "#F9F9F9"
        border.width: 1
        border.color: tip.theme ? tip.theme.border : (tip.darkTheme ? "#24FFFFFF" : "#20000000")
    }
}
