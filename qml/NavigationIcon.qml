import QtQuick

FluentIcon {
    property int kind: 0
    property color strokeColor: "#8B9AFF"
    name: ["overview", "source", "axes", "device", "settings"][Math.max(0, Math.min(4, kind))]
    tint: strokeColor
}
