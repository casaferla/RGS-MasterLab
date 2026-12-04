import QtQuick

// One interaction policy for every RGS hover hint in every DSP editor.
// This transparent item observes pointer hover without handling clicks.
Item {
    id: guard

    property bool canShow: true
    // Also suppress hints while selecting/editing a TextInput.
    property bool interacting: parent !== null
        && (parent.pressed === true
            || (parent.activeFocus === true && parent.selectByMouse === true))
    property bool dwellComplete: false
    property point lastHoverPosition: Qt.point(-1, -1)
    readonly property bool ready: dwellComplete && pointer.hovered
        && canShow && !interacting && enabled && visible

    function resetDwell() {
        dwellComplete = false
        stationaryTimer.stop()
        if (pointer.hovered && canShow && !interacting && enabled && visible)
            stationaryTimer.start()
    }

    onCanShowChanged: resetDwell()
    onInteractingChanged: resetDwell()
    onEnabledChanged: resetDwell()
    onVisibleChanged: resetDwell()

    HoverHandler {
        id: pointer
        onHoveredChanged: {
            guard.lastHoverPosition = point.position
            guard.resetDwell()
        }
        // HandlerPoint can update without actual pointer displacement
        // (e.g. scene refresh). Do not starve a stationary tooltip.
        onPointChanged: {
            const next = point.position
            if (next.x !== guard.lastHoverPosition.x || next.y !== guard.lastHoverPosition.y) {
                guard.lastHoverPosition = next
                guard.resetDwell()
            }
        }
    }

    Timer {
        id: stationaryTimer
        interval: 1000
        repeat: false
        onTriggered: guard.dwellComplete = pointer.hovered
            && guard.canShow && !guard.interacting
    }
}
