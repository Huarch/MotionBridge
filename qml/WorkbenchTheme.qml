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

    readonly property color background: dark ? "#222326" : "#ECEEF1"
    readonly property color windowSurface: !layered || (acrylic && !windowActive)
        ? background
        : acrylic
            ? (dark ? "#52242529" : "#52EAECEF")
            : "transparent"
    readonly property color paper: solidPanels ? (dark ? "#2B2C30" : "#F6F7F9")
        : dark ? (acrylic ? "#12FFFFFF" : "#0DFFFFFF") : (acrylic ? "#A8F7F8FA" : "#B3FFFFFF")
    readonly property color field: solidPanels ? (dark ? "#34363B" : "#FFFFFF")
        : dark ? (acrylic ? "#16FFFFFF" : "#0FFFFFFF") : (acrylic ? "#B8FFFFFF" : "#B3FFFFFF")
    readonly property color hover: dark ? "#1EFFFFFF" : "#0E000000"
    readonly property color selected: dark ? "#14FFFFFF" : "#0A000000"
    readonly property color border: dark ? "#1FFFFFFF" : "#1A000000"
    readonly property color strongBorder: dark ? "#8BFFFFFF" : "#72000000"
    readonly property color divider: dark ? "#16FFFFFF" : "#14000000"
    readonly property color cardBorder: dark ? "#14FFFFFF" : (acrylic ? "#14000000" : "#0F000000")

    readonly property color text: dark ? "#FFFFFF" : "#1A1A1A"
    readonly property color secondary: dark ? (acrylic ? "#DCDCDC" : "#CFCFCF") : (acrylic ? "#4E4E4E" : "#5C5C5C")
    readonly property color muted: dark ? (acrylic ? "#B8B8B8" : "#ABABAB") : (acrylic ? "#646464" : "#6B6B6B")
    readonly property color accent: dark ? "#60CDFF" : "#005FB8"
    readonly property color primary: accent
    readonly property color primaryText: dark ? "#000000" : "#FFFFFF"
    readonly property color good: dark ? "#6CCB5F" : "#0F7B0F"
    readonly property color warning: dark ? "#FCE100" : "#9D5D00"
    readonly property color danger: dark ? "#FF99A4" : "#C42B1C"
    readonly property int controlHeight: 36
    readonly property int radius: 4
}
