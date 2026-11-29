import QtQuick

QtObject {
    property bool dark: true
    property bool materialsActive: false
    property bool solidPanels: false
    property bool transparencyAllowed: false
    property Item acrylicSource: null
    readonly property color background: dark ? "#202020" : "#F3F3F3"
    readonly property color windowSurface: materialsActive && !solidPanels ? (dark ? "#18202020" : "#1AFFFFFF") : background
    readonly property color contentSurface: "transparent"
    readonly property color cardBorder: dark ? "#0CFFFFFF" : "#0D000000"
    readonly property color paper: solidPanels ? (dark ? "#2B2B2B" : "#FFFFFF") : dark ? "#0DFFFFFF" : "#A6FFFFFF"
    readonly property color field: solidPanels ? (dark ? "#353535" : "#F9F9F9") : dark ? "#12FFFFFF" : "#B3FFFFFF"
    readonly property color hover: solidPanels ? (dark ? "#3A3A3A" : "#E9E9E9") : dark ? "#18FFFFFF" : "#0A000000"
    readonly property color selected: solidPanels ? (dark ? "#353535" : "#E5E5E5") : dark ? "#12FFFFFF" : "#0C000000"
    readonly property color border: dark ? "#24FFFFFF" : "#20000000"
    readonly property color text: dark ? "#F3F3F3" : "#1B1B1B"
    readonly property color secondary: dark ? "#D0D0D0" : "#535353"
    readonly property color muted: dark ? "#A4A4A4" : "#747474"
    readonly property color accent: dark ? "#60CDFF" : "#0067C0"
    readonly property color primary: accent
    readonly property color primaryText: dark ? "#00354D" : "#FFFFFF"
    readonly property color good: dark ? "#6CCB8D" : "#0F7B0F"
    readonly property color warning: dark ? "#FCE100" : "#9D5D00"
    readonly property color danger: dark ? "#FF99A4" : "#C42B1C"
    readonly property int controlHeight: 36
    readonly property int radius: 4
}
