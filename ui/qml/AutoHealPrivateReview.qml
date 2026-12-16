import QtQuick
import QtQuick.Controls

// Optional, explicitly injected private review owner. No service lookup,
// timer-driven commands, installation, acceptance or physical-audio claim.
Item {
    id: root
    implicitWidth: 350
    implicitHeight: 72
    property var reviewModel: null
    property color accent: "#F4A340"
    property color foreground: "#E6EEF0"
    property color secondary: "#8A97A3"
    readonly property bool attached: !!reviewModel && reviewModel.attached === true
        && typeof reviewModel.bindingKey === "string" && reviewModel.bindingKey.length > 0
    readonly property bool available: attached && reviewModel.available === true
        && typeof reviewModel.revisionKey === "string" && reviewModel.revisionKey.length > 0
    readonly property string arm: available
        ? (reviewModel.protectedLoop ? reviewModel.consumedArm : reviewModel.selectedArm) : ""
    readonly property string nextArm: arm === "A" ? "b" : arm === "B" ? "a" : ""
    readonly property bool manualAllowed: available && (nextArm === "a" ? reviewModel.canSelectA === true
        : nextArm === "b" && reviewModel.canSelectB === true)
    readonly property bool exactFrames: available && Number.isSafeInteger(reviewModel.sourceFrames)
        && Number.isSafeInteger(reviewModel.cropBegin) && Number.isSafeInteger(reviewModel.cropEnd)
        && Number.isSafeInteger(reviewModel.cursorFrame) && reviewModel.sourceFrames > 0
        && reviewModel.cropBegin >= 0 && reviewModel.cropEnd > reviewModel.cropBegin
        && reviewModel.cropEnd <= reviewModel.sourceFrames
        && reviewModel.cursorFrame >= reviewModel.cropBegin && reviewModel.cursorFrame <= reviewModel.cropEnd
    function allowed(intent) {
        if (!available) return false
        switch (intent) {
        case "play": return reviewModel.canPlay === true
        case "pause": return reviewModel.canPause === true
        case "stop": return reviewModel.canStop === true
        case "a": return reviewModel.canSelectA === true
        case "b": return reviewModel.canSelectB === true
        case "automatic": return reviewModel.canChangeAutomatic === true
        case "seek": return exactFrames && reviewModel.canSeek === true
        default: return false
        }
    }
    function capture(intent) {
        if (!visible || !enabled || !allowed(intent)) return null
        return { owner: reviewModel, key: reviewModel.revisionKey,
            intent: intent, automatic: intent === "automatic" && !reviewModel.automatic }
    }
    function dispatch(gesture, frame) {
        if (!visible || !enabled || !gesture || !available || gesture.owner !== reviewModel
            || gesture.key !== reviewModel.revisionKey || !allowed(gesture.intent)) return false
        if (!Number.isSafeInteger(frame) || frame < 0 || (gesture.intent !== "seek" && frame !== 0))
            return false
        if (gesture.intent === "seek" && (frame < reviewModel.cropBegin || frame >= reviewModel.cropEnd))
            return false
        return reviewModel.submitKey(gesture.intent, gesture.key, frame.toFixed(0),
            gesture.automatic, true) === true
    }
    function captureClose() {
        return visible && enabled && attached ? { owner: reviewModel, key: reviewModel.bindingKey } : null
    }
    function dispatchClose(gesture) {
        if (!visible || !enabled || !gesture || !attached || gesture.owner !== reviewModel
            || gesture.key !== reviewModel.bindingKey) return false
        return reviewModel.closeKey(gesture.key,true) === true
    }
    function seekFrame(fraction) {
        if (!exactFrames || !Number.isFinite(fraction) || fraction < 0 || fraction > 1) return -1
        const frame = Math.floor(fraction*reviewModel.sourceFrames)
        return frame >= reviewModel.cropBegin && frame < reviewModel.cropEnd ? frame : -1
    }
    function timeText(frame) {
        if (!exactFrames || !(reviewModel.sampleRate > 0)) return "—"
        return (frame/reviewModel.sampleRate).toFixed(3) + " s"
    }
    // The host reserves a 72 px inner slot. Explicit bounds avoid a hidden
    // layout retaining style-dependent implicit sizes when the owner attaches.
    Item {
        anchors.fill: parent
        Item {
            id: statusRow
            width: parent.width
            height: 20
            y: 0
            Label {
                objectName: "privateReviewStatus"
                width: Math.max(0, parent.width - closeButton.width - 4)
                height: parent.height
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                font.pixelSize: 11
                color: root.foreground
                text: !root.attached ? "No private review"
                    : !root.available ? "Review unavailable — close / retry"
                    : reviewModel.familyText + " · " + reviewModel.stateText
                        + (reviewModel.qualificationOnly ? " · LAB ONLY" : " · Review")
            }
            Button {
                id: closeButton
                objectName: "privateReviewClose"
                text: "Close"
                anchors.right: parent.right
                width: Math.min(52, parent.width)
                height: parent.height
                padding: 2
                font.pixelSize: 10
                enabled: root.attached
                property var gesture: null
                Accessible.name: "Close or retry retirement of private review"
                onPressed: gesture = root.captureClose()
                onCanceled: gesture = null
                onClicked: { root.dispatchClose(gesture); gesture = null }
            }
        }
        Item {
            id: transportRow
            width: parent.width
            height: 25
            y: statusRow.y + statusRow.height + 2
            readonly property real gap: 3
            readonly property real cellWidth: Math.max(0, (width - 4 * gap) / 5)
            Button {
                objectName: "privateReviewPlay"
                text: "Play"
                padding: 2; font.pixelSize: 10
                x: 0 * (transportRow.cellWidth + transportRow.gap)
                width: transportRow.cellWidth
                height: parent.height
                enabled: root.allowed("play")
                property var gesture: null
                onPressed: gesture = root.capture("play")
                onCanceled: gesture = null
                onClicked: { root.dispatch(gesture,0); gesture = null }
            }
            Button {
                objectName: "privateReviewPause"
                text: "Pause"
                padding: 2; font.pixelSize: 10
                x: 1 * (transportRow.cellWidth + transportRow.gap)
                width: transportRow.cellWidth
                height: parent.height
                enabled: root.allowed("pause")
                property var gesture: null
                onPressed: gesture = root.capture("pause")
                onCanceled: gesture = null
                onClicked: { root.dispatch(gesture,0); gesture = null }
            }
            Button {
                objectName: "privateReviewStop"
                text: "Stop"
                padding: 2; font.pixelSize: 10
                x: 2 * (transportRow.cellWidth + transportRow.gap)
                width: transportRow.cellWidth
                height: parent.height
                enabled: root.allowed("stop")
                property var gesture: null
                onPressed: gesture = root.capture("stop")
                onCanceled: gesture = null
                onClicked: { root.dispatch(gesture,0); gesture = null }
            }
            // One manual A/B control, never two independent selection buttons.
            Button {
                objectName: "privateReviewArm"
                text: "A / B: " + (root.arm || "—")
                padding: 2; font.pixelSize: 10
                x: 3 * (transportRow.cellWidth + transportRow.gap)
                width: transportRow.cellWidth
                height: parent.height
                enabled: root.manualAllowed
                property var gesture: null
                Accessible.name: "Switch intervention arm; A module input, B candidate"
                onPressed: gesture = root.capture(root.nextArm)
                onCanceled: gesture = null
                onClicked: { root.dispatch(gesture,0); gesture = null }
            }
            Button {
                objectName: "privateReviewAutomatic"
                text: root.available && reviewModel.automatic ? "Auto ON" : "Auto OFF"
                padding: 2; font.pixelSize: 10
                x: 4 * (transportRow.cellWidth + transportRow.gap)
                width: transportRow.cellWidth
                height: parent.height
                enabled: root.allowed("automatic")
                property var gesture: null
                Accessible.name: "Toggle automatic A/B comparison"
                onPressed: gesture = root.capture("automatic")
                onCanceled: gesture = null
                onClicked: { root.dispatch(gesture,0); gesture = null }
            }
        }
        Item {
            width: parent.width
            height: 20
            y: transportRow.y + transportRow.height + 2
            Rectangle {
                id: rail
                objectName: "privateReviewSeekRail"
                width: Math.max(0, parent.width - timeLabel.width - 4)
                height: 12
                anchors.verticalCenter: parent.verticalCenter
                radius: 3
                color: "#101D2B"
                border.color: "#516273"
                clip: true
                Rectangle {
                    anchors.verticalCenter: parent.verticalCenter
                    height: 6
                    radius: 2
                    visible: root.exactFrames
                    x: root.exactFrames ? parent.width*reviewModel.cropBegin/reviewModel.sourceFrames : 0
                    width: root.exactFrames
                        ? parent.width*(reviewModel.cropEnd-reviewModel.cropBegin)/reviewModel.sourceFrames : 0
                    color: "#60401F"
                }
                Rectangle {
                    objectName: "privateReviewCursor"
                    visible: root.exactFrames
                    width: 2; height: parent.height
                    x: root.exactFrames ? Math.min(parent.width-width,
                        parent.width*reviewModel.cursorFrame/reviewModel.sourceFrames) : 0
                    color: root.accent
                }
                MouseArea {
                    anchors.fill: parent
                    enabled: root.allowed("seek")
                    property var gesture: null
                    onPressed: gesture = root.capture("seek")
                    onCanceled: gesture = null
                    onReleased: function(mouse) {
                        if (width > 0 && mouse.x >= 0 && mouse.x <= width && root.exactFrames) {
                            root.dispatch(gesture,root.seekFrame(mouse.x/width))
                        }
                        gesture = null
                    }
                    Accessible.name: "Seek within review crop on source timeline"
                }
            }
            Label {
                id: timeLabel
                objectName: "privateReviewTime"
                anchors.right: parent.right
                width: Math.min(implicitWidth, Math.max(0, parent.width - 5))
                height: parent.height
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
                color: root.secondary
                font.pixelSize: 10
                text: root.available ? root.timeText(reviewModel.cursorFrame)
                    + (reviewModel.policyPending ? " · Pending"
                    : " · Consumed " + (reviewModel.consumedArm || "—")) : "—"
            }
        }
    }
}
