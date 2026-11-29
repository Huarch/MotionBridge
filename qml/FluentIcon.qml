import QtQuick
import "../assets/icons/fluent/FluentIcons.js" as Icons

Item {
    id: root
    objectName: "fluentIcon"
    required property string name
    property color tint: "#B1B9C8"
    readonly property string vector: Icons.vectors[name] || ""
    implicitWidth: 20
    implicitHeight: 20
    Accessible.ignored: true
    Image {
        objectName: "iconImage"
        anchors.centerIn: parent
        width: Math.max(0, Math.min(parent.width, parent.height))
        height: width
        sourceSize.width: Math.max(1, width * 2)
        sourceSize.height: Math.max(1, height * 2)
        fillMode: Image.PreserveAspectFit
        source: root.vector ? "data:image/svg+xml;utf8," + encodeURIComponent(root.vector.replace(/#212121/g, root.tint.toString())) : ""
    }
}
