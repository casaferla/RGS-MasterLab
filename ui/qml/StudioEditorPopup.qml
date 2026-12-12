import QtQuick
import QtQuick.Controls

// One editor-local non-modal popover material and geometry.
Popup {
    id: root
    property color panelAccent: "#00C8FF"
    // 12 inset + 40 header + 2 gap + 34 action row + 6 gap.
    property real editorTopOffset: 94
    modal: false
    focus: true
    padding: 0
    width: Math.min(458, Math.max(0, (parent ? parent.width : 458) - 16))
    x: Math.max(8, (parent ? parent.width : 458) - width - 8)
    y: editorTopOffset
    height: Math.max(120, Math.min(345, (parent ? parent.height : 447) - y - 8))
    closePolicy: Popup.CloseOnEscape
    background: Rectangle {
        radius: 7
        color: "#101F30"
        border.color: "#27465F"
        border.width: 1
        Canvas {
            id: accentArc
            anchors.fill: parent
            onPaint: {
                const c = getContext("2d")
                c.clearRect(0, 0, width, height)
                c.beginPath()
                c.moveTo(1, 7)
                c.quadraticCurveTo(1, 1, 7, 1)
                c.lineTo(width - 7, 1)
                c.quadraticCurveTo(width - 1, 1, width - 1, 7)
                c.lineWidth = 2
                c.strokeStyle = root.panelAccent.toString()
                c.stroke()
            }
            Connections {
                target: root
                function onPanelAccentChanged() { accentArc.requestPaint() }
            }
        }
    }
}
