import QtQuick

// Read-only full-source marker; no seek, zoom, loop or playback authority.
// Coordinates are normalized by the native owner from exact source frames.
Item {
    id: root
    property color accent: "#F4A340"
    property string ownerKey: ""
    property var selection: null
    property bool fullSourceReady: false
    readonly property bool validSelection: fullSourceReady && ownerKey.length>0
        && selection!==null && selection.owner===ownerKey
        && typeof selection.instanceId==="string" && selection.instanceId.length>0
        && (selection.scope==="local" || selection.scope==="whole")
        && typeof selection.first==="number" && Number.isFinite(selection.first)
        && typeof selection.end==="number" && Number.isFinite(selection.end)
        && selection.first>=0 && selection.first<selection.end && selection.end<=1
        && (selection.scope!=="whole" || (selection.first===0 && selection.end===1))
    readonly property real firstX: validSelection ? width*selection.first : 0
    readonly property real endX: validSelection ? width*selection.end : 0
    // Extended/whole observations must not wash the waveform: show clear
    // boundaries and withhold the interior fill instead of dimming all PCM.
    readonly property bool extendedSpan: validSelection && width>0
        && (selection.scope==="whole" || (endX-firstX) >= width*0.85)
    readonly property bool showInteriorFill: validSelection && width>0 && !extendedSpan
    readonly property real boundaryStartX: validSelection && width>0
        ? Math.max(0, Math.min(width-2, firstX)) : 0
    readonly property real boundaryEndX: validSelection && width>0
        ? Math.max(0, Math.min(width-2, endX-2)) : 0
    enabled: false
    clip: true
    Rectangle {
        objectName: "autoHealOverviewAffectedRegion"
        visible: root.showInteriorFill && root.width>0
        // At least one logical pixel for a subpixel intervention;
        // keep the presentation inside the full-source bounds.
        x: Math.max(0,Math.min(root.firstX,root.width-width))
        width: Math.min(root.width,Math.max(3,root.endX-root.firstX))
        height: parent.height
        color: "#66E7FAFF"
        border.color: "#10324A"
        border.width: 1
        z: 1
    }
    Rectangle {
        objectName: "autoHealOverviewBoundaryStart"
        visible: root.validSelection && root.width>0
        x: root.boundaryStartX
        width: 2
        height: parent.height
        color: "#67CFFF"
        z: 2
    }
    Rectangle {
        objectName: "autoHealOverviewBoundaryEnd"
        visible: root.validSelection && root.width>0
        x: root.boundaryEndX
        width: 2
        height: parent.height
        color: "#67CFFF"
        z: 2
    }
}
