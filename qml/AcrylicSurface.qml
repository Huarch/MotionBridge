pragma ComponentBehavior: Bound

import QtQuick

Rectangle {
    id: surface
    required property var theme
    radius: 12
    color: theme.dark ? "#2C2C2C" : "#F9F9F9"
    border.color: theme.border
}
