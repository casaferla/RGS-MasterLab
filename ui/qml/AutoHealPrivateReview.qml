import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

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
        const n = reviewModel.cropEnd - reviewModel.cropBegin
        return reviewModel.cropBegin + Math.min(n-1,Math.floor(fraction*n))
    }
    function timeText(frame) {
        if (!exactFrames || !(reviewModel.sampleRate > 0)) return "—"
        return (frame/reviewModel.sampleRate).toFixed(3) + " s"
    }
}
