import QtQuick
import QtQuick.Controls

// Draft-only laboratory presentation. Explicit native model injection;
// no service lookup, grants, automatic actions or audio operations.
Item {
    id: root
    implicitWidth: 350
    implicitHeight: 72
    property var rosterModel: null
    property color accent: "#F4A340"
    property color foreground: "#E6EEF0"
    property color secondary: "#8A97A3"
    readonly property bool available: !!rosterModel && rosterModel.available === true
        && typeof rosterModel.revisionKey === "string" && rosterModel.revisionKey.length > 0
    readonly property var rows: available ? rosterModel.rows : []
    readonly property var families: available ? rosterModel.families : []
    readonly property int visibleCount: rows.length
    property int selectedIndex: 0
    readonly property var selectedRow: visibleCount > 0
        ? rows[Math.max(0, Math.min(selectedIndex, visibleCount-1))] : null
    function allowed(intent,target) {
        if (!available || typeof target !== "string") return false
        if (intent === "undo" || intent === "redo")
            return target === "" && (intent === "undo" ? rosterModel.canUndo === true : rosterModel.canRedo === true)
        const list = intent === "family" ? families
            : intent === "trash" || intent === "swipe" ? rows : []
        for (let i=0; i<list.length; ++i)
            if (list[i].key === target && (intent !== "family" || list[i].canReject === true)) return true
        return false
    }
    function capture(intent,target) {
        if (!visible || !enabled || !allowed(intent,target)) return null
        return { owner: rosterModel, revision: rosterModel.revisionKey, intent: intent, target: target }
    }
    function dispatch(gesture) {
        if (!visible || !enabled || !available || !gesture || gesture.owner !== rosterModel
            || gesture.revision !== rosterModel.revisionKey || !allowed(gesture.intent,gesture.target)) return false
        return rosterModel.submitKey(gesture.intent,gesture.revision,gesture.target,true) === true
    }
    function completeSwipe(gesture,dx,dy) {
        if (!gesture || gesture.intent !== "swipe" || !Number.isFinite(dx) || !Number.isFinite(dy)
            || Math.abs(dx) < 36 || Math.abs(dx) <= 1.5*Math.abs(dy)) return false
        return dispatch(gesture)
    }
}
