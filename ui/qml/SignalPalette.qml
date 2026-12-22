import QtQuick

// Signal identity palette. Not a success/warning/status palette.
// Every consumer uses the same reference family irrespective of workspace.
QtObject {
    readonly property color source: "#00C8FF"
    readonly property color restored: "#F4A340"
    readonly property color processed: "#9A73FF"
    readonly property color reference: "#48D89B"
    readonly property color referenceBright: "#B0F6D6"
    readonly property color referenceDark: "#12382A"
}
