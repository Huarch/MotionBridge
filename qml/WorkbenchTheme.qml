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
    readonly property color contentSurface: !layered || (acrylic && !windowActive)
        ? (dark ? "#262628" : "#F9F9F9")
        : acrylic
            ? (dark ? "#8A141416" : "#80F5F5F5")
            : (dark ? "#3818181A" : "#48FFFFFF")
    readonly property color paper: solidPanels ? (dark ? "#2F2F32" : "#FFFFFF")
        : dark ? (acrylic ? "#10FFFFFF" : "#0EFFFFFF") : (acrylic ? "#C4FFFFFF" : "#B3FFFFFF")
    readonly property color field: solidPanels ? (dark ? "#3A3A3E" : "#FFFFFF")
        : dark ? (acrylic ? "#14FFFFFF" : "#10FFFFFF") : (acrylic ? "#D4FFFFFF" : "#B3FFFFFF")
    readonly property color hover: dark ? "#1CFFFFFF" : "#0E000000"
    readonly property color selected: dark ? "#14FFFFFF" : "#0A000000"
    readonly property color border: dark ? "#1FFFFFFF" : "#1A000000"
    readonly property color strongBorder: dark ? "#8BFFFFFF" : "#72000000"
    readonly property color divider: dark ? "#18FFFFFF" : "#14000000"
    readonly property color cardBorder: dark ? "#16FFFFFF" : (acrylic ? "#14000000" : "#0F000000")

    readonly property color text: dark ? "#FFFFFF" : "#1A1A1A"
    readonly property color secondary: dark ? (acrylic ? "#D8D8D8" : "#CFCFCF") : (acrylic ? "#4E4E4E" : "#5C5C5C")
    readonly property color muted: dark ? (acrylic ? "#B4B4B4" : "#ABABAB") : (acrylic ? "#646464" : "#6B6B6B")
    readonly property color accent: dark ? "#60CDFF" : "#005FB8"
    readonly property color primary: accent
    readonly property color primaryText: dark ? "#000000" : "#FFFFFF"
    readonly property color good: dark ? "#6CCB5F" : "#0F7B0F"
    readonly property color warning: dark ? "#FCE100" : "#9D5D00"
    readonly property color danger: dark ? "#FF99A4" : "#C42B1C"
    readonly property int controlHeight: 36
    readonly property int radius: 4
}
