import QtQuick

QtObject {
    property bool dark: true
    property bool materialsActive: false
    property bool solidPanels: false
    property bool transparencyAllowed: false
    property bool windowActive: true
    property string material: solidPanels ? "none" : "acrylic"
    property Item acrylicSource: null
    readonly property bool layered: materialsActive && !solidPanels
    readonly property bool acrylic: layered && material === "acrylic"

    readonly property color background: dark ? "#202020" : "#F3F3F3"
    readonly property color windowSurface: layered && (!acrylic || windowActive) ? "transparent" : background
    readonly property color paper: solidPanels ? (dark ? "#2B2B2B" : "#FBFBFB")
        : dark ? (acrylic ? "#B8252525" : "#0DFFFFFF") : (acrylic ? "#D9FFFFFF" : "#B3FFFFFF")
    readonly property color field: solidPanels ? (dark ? "#373737" : "#FFFFFF")
        : dark ? (acrylic ? "#C4323232" : "#0FFFFFFF") : (acrylic ? "#E6FFFFFF" : "#B3FFFFFF")
    readonly property color hover: dark ? "#1AFFFFFF" : "#0F000000"
    readonly property color selected: dark ? (acrylic ? "#99323232" : "#0FFFFFFF") : (acrylic ? "#B8FFFFFF" : "#09000000")
    readonly property color border: dark ? "#24FFFFFF" : "#1E000000"
    readonly property color strongBorder: dark ? "#8BFFFFFF" : "#72000000"
    readonly property color divider: dark ? "#1AFFFFFF" : "#16000000"
    readonly property color cardBorder: dark ? (acrylic ? "#16FFFFFF" : "#1A000000") : (acrylic ? "#18000000" : "#0F000000")

    readonly property color text: dark ? "#FFFFFF" : "#1A1A1A"
    readonly property color secondary: dark ? (acrylic ? "#E0E0E0" : "#CFCFCF") : (acrylic ? "#4A4A4A" : "#5C5C5C")
    readonly property color muted: dark ? (acrylic ? "#C2C2C2" : "#ABABAB") : (acrylic ? "#5E5E5E" : "#6B6B6B")
    readonly property color accent: dark ? "#60CDFF" : "#005FB8"
    readonly property color primary: accent
    readonly property color primaryText: dark ? "#000000" : "#FFFFFF"
    readonly property color good: dark ? "#6CCB5F" : "#0F7B0F"
    readonly property color warning: dark ? "#FCE100" : "#9D5D00"
    readonly property color danger: dark ? "#FF99A4" : "#C42B1C"
    readonly property int controlHeight: 36
    readonly property int radius: 4
}
