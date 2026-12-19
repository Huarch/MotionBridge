pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Effects
import QtQuick.Window

Rectangle {
    id: surface
    required property var theme
    property int captureEpoch: 0
    readonly property bool blurred: visible && !theme.solidPanels && theme.transparencyAllowed && theme.acrylicSource
        && GraphicsInfo.api !== GraphicsInfo.Software
    radius: 12
    color: theme.dark ? "#2C2C2C" : "#F9F9F9"
    border.color: theme.border
    layer.enabled: visible && GraphicsInfo.api !== GraphicsInfo.Software
    layer.effect: MultiEffect {
        shadowEnabled: true
        shadowColor: surface.theme.dark ? "#58000000" : "#26000000"
        shadowBlur: .35
        shadowVerticalOffset: 4
    }
    onVisibleChanged: if (visible) Qt.callLater(() => { surface.captureEpoch += 1 })
    ShaderEffectSource {
        id: capture
        visible: false
        sourceItem: surface.blurred ? surface.theme.acrylicSource : null
        sourceRect: {
            surface.visible
            surface.captureEpoch
            if (surface.parent) { surface.parent.x; surface.parent.y }
            if (surface.Window.window) { surface.Window.window.width; surface.Window.window.height }
            if (!sourceItem) return Qt.rect(0, 0, surface.width, surface.height)
            const origin = surface.mapToItem(sourceItem, 0, 0)
            return Qt.rect(origin.x, origin.y, surface.width, surface.height)
        }
        textureSize: Qt.size(Math.max(1, surface.width), Math.max(1, surface.height))
        live: surface.blurred
    }
    Item {
        id: mask
        width: surface.width; height: surface.height
        visible: false; layer.enabled: surface.blurred
        Rectangle { anchors.fill: parent; radius: surface.radius; color: "white" }
    }
    MultiEffect {
        anchors.fill: parent
        visible: surface.blurred
        source: capture
        autoPaddingEnabled: false
        blurEnabled: true; blurMax: 48; blur: .8
        saturation: -.15
        maskEnabled: true; maskSource: mask
    }
    Rectangle {
        anchors.fill: parent; radius: surface.radius
        color: surface.blurred ? (surface.theme.dark ? "#B82C2C2C" : "#C4FCFCFC") : "transparent"
        border.width: 0
    }
}
