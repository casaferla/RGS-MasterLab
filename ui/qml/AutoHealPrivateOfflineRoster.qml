import QtQuick
import QtQuick.Controls

// Draft-only laboratory presentation. Explicit native model injection;
// no service lookup, grants, automatic actions or audio operations.
Item {
    id: root
    implicitWidth: 350
    implicitHeight: 72
    property var rosterModel: null
    property bool presentationDetached: false
    // Existing independent O1 observation only, never a serial DC stage.
    property int dcDiagnosticState: 0
    readonly property string dcDiagnosticDetail: dcDiagnosticState === 1 ? " · RAW scan"
        : dcDiagnosticState === 2 ? " · RAW measured" : ""
    // Captured gestures must not survive a hidden, disabled, reparented
    // or replaced presentation even when the native revision is unchanged.
    property double presentationEpoch: 0
    function retireGestures() { presentationEpoch += 1 }
    onVisibleChanged: retireGestures()
    onEnabledChanged: retireGestures()
    onPresentationDetachedChanged: retireGestures()
    property color accent: "#F4A340"
    property color foreground: "#E6EEF0"
    property color secondary: "#8A97A3"
    readonly property bool partialObservation: !!rosterModel
        && rosterModel.presentationAvailable === true && rosterModel.available !== true
    readonly property bool available: !!rosterModel && (partialObservation ||
        (rosterModel.available === true && typeof rosterModel.revisionKey === "string" && rosterModel.revisionKey.length > 0))
    onPartialObservationChanged: { retireGestures(); selectedIndex = 0 }
    readonly property bool observationOnly: available && typeof rosterModel.observationOnly === "boolean"
        && rosterModel.observationOnly
    readonly property bool supportsTrash: observationOnly && !partialObservation && rosterModel.rejectedRows !== undefined
    property bool trashMode: false
    readonly property var rejectedRows: supportsTrash ? rosterModel.rejectedRows : []
    property string filterFamily: ""
    readonly property var allRows: available ? (trashMode && supportsTrash ? rejectedRows : rosterModel.rows) : []
    readonly property var rows: filterFamily.length ? allRows.filter(row => row.family === filterFamily) : allRows
    onFilterFamilyChanged: { retireGestures(); selectedIndex = 0 }
    function toggleFamilyFilter(key) {
        if (!available || !key.length) return false
        filterFamily = filterFamily === key ? "" : key
        return true
    }
    onSupportsTrashChanged: if (!supportsTrash) trashMode = false
    onTrashModeChanged: { retireGestures(); selectedIndex = 0 }
    readonly property var families: available ? rosterModel.families : []
    readonly property string scopeSummary: available && typeof rosterModel.scopeSummary === "string"
        ? rosterModel.scopeSummary : ""
    readonly property int visibleCount: rows.length
    property int selectedIndex: 0
    readonly property var selectedRow: visibleCount > 0
        ? rows[Math.max(0, Math.min(selectedIndex, visibleCount-1))] : null
    // Navigation only: no family dismissal, decision or processing action.
    property bool globalHistoryHosted: false
    function selectObservationAt(x,y,tolerance) {
        if (!visible || !enabled || !available || !Number.isFinite(x) || !Number.isFinite(y)
            || !Number.isFinite(tolerance) || x<0 || x>1 || y<0 || y>=1 || tolerance<0) return false
        let best = -1, shortest = Infinity
        for (let i=0;i<rows.length;++i) {
            const row = rows[i], channels = Number(row.channels), channel = Number(row.channel)
            const a = Number(row.beginFraction), b = Number(row.endFraction)
            if (!Number.isFinite(a) || !Number.isFinite(b) || a<0 || b>1 || b<a || !Number.isInteger(channels) || !(channels>0)
                || Math.floor(y*channels)!==channel || x<a-tolerance || x>b+tolerance) continue
            if (b-a<shortest) { best=i; shortest=b-a }
        }
        if (best<0) return false
        selectedIndex=best
        return true
    }
    function selectFamily(key) {
        if (!visible || !enabled || !available || typeof key !== "string") return false
        for (let i=0; i<rows.length; ++i) {
            if (rows[i].family === key) { selectedIndex = i; return true }
        }
        return false
    }
    function allowed(intent,target) {
        if (!available || partialObservation || typeof target !== "string") return false
        if (intent === "copy-report")
            return observationOnly && target === ""
        if (intent === "undo" || intent === "redo")
            return target === "" && (intent === "undo" ? rosterModel.canUndo === true : rosterModel.canRedo === true)
        if (intent === "restore-all") return supportsTrash && trashMode && target === "" && rejectedRows.length > 0
        if (intent === "restore") return supportsTrash && trashMode && rejectedRows.some(row => row.key === target)
        if (trashMode) return false
        const list = intent === "family" ? families
            : intent === "trash" || intent === "swipe" || intent === "accept" || intent === "defer" ? rows : []
        for (let i=0; i<list.length; ++i)
            if (list[i].key === target
                && (intent !== "family" || list[i].canReject === true)
                && (intent !== "accept" || list[i].canAccept === true)
                && (intent !== "defer" || list[i].canDefer === true)) return true
        return false
    }
    function capture(intent,target) {
        if (!visible || !enabled || !allowed(intent,target)) return null
        return { owner: rosterModel, revision: rosterModel.revisionKey,
            epoch: presentationEpoch, intent: intent, target: target }
    }
    function dispatch(gesture) {
        if (!visible || !enabled || !available || !gesture || gesture.owner !== rosterModel
            || gesture.epoch !== presentationEpoch || gesture.revision !== rosterModel.revisionKey
            || !allowed(gesture.intent,gesture.target)) return false
        return rosterModel.submitKey(gesture.intent,gesture.revision,gesture.target,true) === true
    }
    onRosterModelChanged: { retireGestures(); selectedIndex = 0; trashMode = false; filterFamily = "" }
    onAvailableChanged: if (!available) filterFamily = ""
    onVisibleCountChanged: selectedIndex = Math.max(0,Math.min(selectedIndex,visibleCount-1))
    function completeSwipe(gesture,dx,dy) {
        if (!gesture || gesture.intent !== "swipe" || !Number.isFinite(dx) || !Number.isFinite(dy)
            || Math.abs(dx) < 36 || Math.abs(dx) <= 1.5*Math.abs(dy)) return false
        return dispatch(gesture)
    }
    Item {
        id: header
        width: parent.width; height: 22
        Label {
            width: Math.max(0,parent.width-undoButton.width-redoButton.width-(copyButton.visible ? copyButton.width : 0)-(trashToggle.visible ? trashToggle.width : 0)-8)
            height: parent.height
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
            color: root.accent; font.pixelSize: 10
            text: (root.trashMode ? "TRASH · " : root.partialObservation ? "SCAN IN PROGRESS · " : root.observationOnly ? "OBSERVATIONS ONLY · " : "DRAFT ONLY · ") + root.visibleCount
                + (root.scopeSummary.length > 0 ? " · " + root.scopeSummary + root.dcDiagnosticDetail : " observations")
            Accessible.description: root.scopeSummary + root.dcDiagnosticDetail
                + (root.observationOnly && typeof root.rosterModel.rawDigest === "string"
                    ? " · RAW SHA256 " + root.rosterModel.rawDigest : "")
            ToolTip.text: Accessible.description
            ToolTip.visible: summaryDwell.ready
            ToolTip.delay: 0
            StudioTooltipDwell { id: summaryDwell; anchors.fill: parent }
        }
        StudioSegmentButton {
            id: trashToggle
            objectName: "offlineRosterTrashToggle"
            accentColor: root.accent; useWorkspaceAccent: true
            minimumControlWidth: 0; contentPadding: 2
            visible: root.supportsTrash
            anchors.right: copyButton.left
            width: 64; height: parent.height
            text: root.trashMode ? "Cards" : "Bin " + root.rejectedRows.length
            labelPixelSize: 10
            Accessible.name: root.trashMode ? "Return to observations" : "Open dismissed observations"
            onClicked: root.trashMode = !root.trashMode
        }
        StudioSegmentButton {
            accentColor: root.accent
            useWorkspaceAccent: true
            minimumControlWidth: 0
            contentPadding: 2
            id: copyButton
            objectName: "offlineRosterCopyReport"
            anchors.right: undoButton.left
            width: 52; height: parent.height
            text: "Copy"; labelPixelSize: 10
            visible: root.observationOnly
            enabled: root.allowed("copy-report","")
            Accessible.name: "Copy complete diagnostic observation report as JSON, no repair"
            property var gesture: null
            onPressed: gesture = root.capture("copy-report","")
            onCanceled: gesture = null
            onClicked: { const g=gesture; gesture=null; root.dispatch(g) }
        }
        StudioSegmentButton {
            accentColor: root.accent
            useWorkspaceAccent: true
            minimumControlWidth: 0
            contentPadding: 2
            id: undoButton
            objectName: "offlineRosterUndo"
            anchors.right: redoButton.left
            visible: !root.globalHistoryHosted
            width: visible ? 48 : 0; height: parent.height
            text: "Undo"; labelPixelSize: 10
            enabled: root.allowed("undo","")
            property var gesture: null
            onPressed: gesture = root.capture("undo","")
            onCanceled: gesture = null
            onClicked: { const g=gesture; gesture=null; root.dispatch(g) }
        }
        StudioSegmentButton {
            accentColor: root.accent
            useWorkspaceAccent: true
            minimumControlWidth: 0
            contentPadding: 2
            id: redoButton
            objectName: "offlineRosterRedo"
            anchors.right: parent.right
            visible: !root.globalHistoryHosted
            width: visible ? 48 : 0; height: parent.height
            text: "Redo"; labelPixelSize: 10
            enabled: root.allowed("redo","")
            property var gesture: null
            onPressed: gesture = root.capture("redo","")
            onCanceled: gesture = null
            onClicked: { const g=gesture; gesture=null; root.dispatch(g) }
        }
    }
    Row {
        id: familyRow
        y: 24; width: parent.width; height: 22
        spacing: 2
        Repeater {
            model: root.families
            delegate: StudioSegmentButton {
                accentColor: root.accent
                useWorkspaceAccent: true
                minimumControlWidth: 0
                contentPadding: 2
                required property var modelData
                objectName: "offlineRosterFamily"+modelData.key
                width: Math.max(0,(familyRow.width-Math.max(0,root.families.length-1)*familyRow.spacing)/Math.max(1,root.families.length))
                height: familyRow.height
                labelPixelSize: 9
                readonly property string displayFamily: root.observationOnly && modelData.key === "Clip" ? "Clip"
                    : root.observationOnly && modelData.key === "Impulse" ? "Click" : modelData.key
                text: modelData.unmeasured === true ? displayFamily+" —" : displayFamily+" "+modelData.visibleCount+" ×"
                Accessible.name: modelData.unmeasured === true ? displayFamily+" not measured"
                    : root.observationOnly ? "Dismiss numerical observation group "+displayFamily : "Dismiss draft family "+displayFamily
                enabled: root.allowed("family",modelData.key)
                property var gesture: null
                onPressed: gesture=root.capture("family",modelData.key)
                onCanceled: gesture=null
                onClicked: { const g=gesture; gesture=null; root.dispatch(g) }
            }
        }
    }
    Item {
        id: rowPanel
        y: 48; width: parent.width; height: 24
        WheelHandler {
            target: null
            enabled: root.visibleCount>1
            onWheel: function(event) {
                const d=event.angleDelta.x!==0 ? event.angleDelta.x : event.angleDelta.y
                if (d!==0) root.selectedIndex=Math.max(0, Math.min(root.visibleCount-1,root.selectedIndex+(d<0?1:-1)))
                event.accepted=true
            }
        }
        StudioSegmentButton {
            accentColor: root.accent
            useWorkspaceAccent: true
            minimumControlWidth: 0
            contentPadding: 2
            id: previous
            objectName: "offlineRosterPrevious"
            width: 24; height: parent.height; padding: 1
            text: "‹"
            enabled: root.visibleCount>0 && root.selectedIndex>0
            onClicked: root.selectedIndex=Math.max(0,Math.min(root.selectedIndex,root.visibleCount-1)-1)
        }
        StudioSegmentButton {
            accentColor: root.accent
            useWorkspaceAccent: true
            minimumControlWidth: 0
            contentPadding: 2
            id: next
            objectName: "offlineRosterNext"
            anchors.right: acceptButton.left
            width: 24; height: parent.height; padding: 1
            text: "›"
            enabled: root.selectedIndex+1<root.visibleCount
            onClicked: root.selectedIndex=Math.min(root.selectedIndex+1,root.visibleCount-1)
        }
        StudioSegmentButton {
            accentColor: root.accent
            useWorkspaceAccent: true
            minimumControlWidth: 0
            contentPadding: 2
            id: acceptButton
            objectName: "offlineRosterAccept"
            anchors.right: deferButton.left
            width: 48; height: parent.height
            text: root.trashMode ? "Restore" : root.observationOnly ? "Review" : "Accept"; labelPixelSize: 10
            enabled: root.selectedRow!==null && root.allowed(root.trashMode ? "restore" : "accept",root.selectedRow.key)
            Accessible.name: root.trashMode ? "Restore selected dismissed observation to pending" : root.observationOnly ? "Mark selected numerical observation reviewed, no repair" : "Accept selected observation as draft only"
            property var gesture: null
            onPressed: gesture=root.selectedRow ? root.capture(root.trashMode ? "restore" : "accept",root.selectedRow.key) : null
            onCanceled: gesture=null
            onClicked: { const g=gesture; gesture=null; root.dispatch(g) }
        }
        StudioSegmentButton {
            accentColor: root.accent
            useWorkspaceAccent: true
            minimumControlWidth: 0
            contentPadding: 2
            id: deferButton
            objectName: "offlineRosterDefer"
            anchors.right: trash.left
            width: 46; height: parent.height
            text: root.trashMode ? "All" : "Defer"; labelPixelSize: 10
            enabled: root.trashMode ? root.allowed("restore-all","") : root.selectedRow!==null && root.allowed("defer",root.selectedRow.key)
            Accessible.name: root.trashMode ? "Restore all dismissed observations to pending" : "Defer selected draft observation"
            property var gesture: null
            onPressed: gesture=root.trashMode ? root.capture("restore-all","") : root.selectedRow ? root.capture("defer",root.selectedRow.key) : null
            onCanceled: gesture=null
            onClicked: { const g=gesture; gesture=null; root.dispatch(g) }
        }
        StudioSegmentButton {
            accentColor: root.accent
            useWorkspaceAccent: true
            minimumControlWidth: 0
            contentPadding: 2
            id: trash
            objectName: "offlineRosterTrash"
            anchors.right: parent.right
            width: 50; height: parent.height
            text: "Trash"; labelPixelSize: 10
            enabled: root.selectedRow!==null && root.allowed("trash",root.selectedRow.key)
            Accessible.name: "Dismiss selected draft observation"
            property var gesture: null
            onPressed: gesture=root.selectedRow ? root.capture("trash",root.selectedRow.key) : null
            onCanceled: gesture=null
            onClicked: { const g=gesture; gesture=null; root.dispatch(g) }
        }
        Rectangle {
            anchors.left: previous.right; anchors.right: next.left
            anchors.leftMargin: 2; anchors.rightMargin: 2
            height: parent.height; radius: 3
            color: "#101D2B"; border.color: "#516273"; clip: true
            Label {
                anchors.fill: parent; anchors.margins: 3
                verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight
                color: root.foreground; font.pixelSize: 10
                text: root.selectedRow ? root.selectedRow.family+" #"+root.selectedRow.key
                    +" · "+root.selectedRow.draft
                    +(root.observationOnly && typeof root.selectedRow.detail === "string"
                        ? " · "+root.selectedRow.detail : "") : (root.observationOnly ? "No visible numerical observations" : "No visible draft observations")
            }
            MouseArea {
                objectName: "offlineRosterSwipe"
                anchors.fill: parent
                enabled: root.selectedRow!==null && root.allowed("swipe",root.selectedRow.key)
                property var gesture: null
                property real originX: 0
                property real originY: 0
                onPressed: function(mouse) {
                    gesture=root.selectedRow ? root.capture("swipe",root.selectedRow.key) : null
                    originX=mouse.x; originY=mouse.y
                }
                onCanceled: gesture=null
                onReleased: function(mouse) {
                    const g=gesture; gesture=null
                    root.completeSwipe(g,mouse.x-originX,mouse.y-originY)
                }
                Accessible.name: "Swipe horizontally to dismiss selected draft"
                Accessible.description: root.observationOnly && root.selectedRow
                    ? root.selectedRow.detail : ""
                ToolTip.text: Accessible.description
                ToolTip.visible: detailDwell.ready && ToolTip.text.length>0
                ToolTip.delay: 0
                StudioTooltipDwell { id: detailDwell; anchors.fill: parent }
            }
        }
    }
}
