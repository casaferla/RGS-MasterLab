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
    enabled: false
    clip: true
    Rectangle {
        objectName: "autoHealOverviewAffectedRegion"
        visible: root.validSelection && root.width>0
        // At least one logical pixel for a subpixel intervention;
        // keep the presentation inside the full-source bounds.
        x: Math.max(0,Math.min(root.firstX,root.width-width))
        width: Math.min(root.width,Math.max(1,root.endX-root.firstX))
        height: parent.height
        color: Qt.rgba(root.accent.r,root.accent.g,root.accent.b,0.22)
        border.color: root.accent
        border.width: 1
    }
}
