pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls
import QtQuick.Templates as T

T.ComboBox {
    // Keep popup delegates in their own bound component context.
    id: choice
    required property var theme
    implicitWidth: 180
    implicitHeight: theme.controlHeight
    leftPadding: 11; rightPadding: 30
    topPadding: 0; bottomPadding: 0
    focusPolicy: Qt.StrongFocus
    opacity: enabled ? 1 : .5
    contentItem: Label {
        text: choice.displayText; font.pixelSize: 14; color: choice.theme.text
        verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight
    }
    indicator: FluentIcon {
        name: "chevron"
        x: choice.width-width-11; y: (choice.height-height)/2
        width: 16; height: 16
        tint: choice.theme.secondary
    }
    background: Rectangle {
        radius: choice.theme.radius; color: choice.theme.field; border.color: choice.theme.border
        Rectangle {
            anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 1
            height: choice.popup.visible || choice.activeFocus ? 2 : 1; radius: 1
            color: choice.popup.visible || choice.activeFocus ? choice.theme.accent : choice.theme.strongBorder
        }
    }
    delegate: T.ItemDelegate {
        id: option
        required property int index
        width: choice.popup.availableWidth; height: 36
        leftPadding: 10; rightPadding: 10; topPadding: 0; bottomPadding: 0
        highlighted: choice.highlightedIndex===index
        hoverEnabled: true
        contentItem: Label {
            text: choice.textAt(option.index)
            font.pixelSize: 14; color: choice.theme.text
            verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight
        }
        background: Rectangle {
            radius: 6
            color: option.highlighted ? choice.theme.selected : option.hovered ? choice.theme.hover : "transparent"
            Rectangle {
                anchors.left: parent.left; anchors.verticalCenter: parent.verticalCenter
                width: 3; height: 16; radius: 1.5; color: choice.theme.accent
                visible: choice.currentIndex === option.index
            }
        }
    }
    popup: T.Popup {
        y: choice.height+5; width: choice.width
        // Fluent Popup supplies explicit edge padding; setting only `padding`
        // leaves those values active and clips the sole Automatic row.
        topPadding: 6; bottomPadding: 6; leftPadding: 6; rightPadding: 6
        implicitHeight: Math.min(288, Math.max(36, options.contentHeight))+topPadding+bottomPadding
        margins: 8
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 120 } }
        exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: 80 } }
        background: AcrylicSurface { theme: choice.theme; radius: 9 }
        contentItem: ListView {
            id: options
            clip: true; implicitHeight: contentHeight
            boundsBehavior: Flickable.StopAtBounds
            model: choice.popup.visible ? choice.delegateModel : null
            currentIndex: choice.highlightedIndex
            Label {
                anchors.fill: parent; anchors.leftMargin: 10; anchors.rightMargin: 10
                visible: choice.count===0
                text: qsTr("Unavailable"); color: choice.theme.muted; font.pixelSize: 14
                verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight
            }
            ScrollBar.vertical: AppScrollBar { darkTheme: choice.theme.dark }
        }
    }
}
