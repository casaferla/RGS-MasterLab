import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Isolated review presentation. Snapshot and capabilities must come from
// the authoritative native owner; this component performs no audio mutation.
Item {
    id: root
    property color accent: "#F4A340"
    property var snapshot: ({owner:"", entries:[]})
    property string selectedId: ""
    readonly property string ownerKey: snapshot.owner
    readonly property int entryCount: snapshot.entries.length
    readonly property int selectedIndex: indexOf(selectedId)
    readonly property var selectedEntry: selectedIndex>=0 ? snapshot.entries[selectedIndex] : null
    readonly property var selectedHighlight: selectedEntry && selectedEntry.highlight
        ? ({owner:ownerKey,instanceId:selectedId,scope:selectedEntry.highlight.scope,
            first:selectedEntry.highlight.first,end:selectedEntry.highlight.end}) : null
    signal selectionRequested(string owner, string instanceId)
    signal restoreRequested(string owner, string instanceId)
    signal auditionRequested(string owner, string instanceId)

    function indexOf(instanceId) {
        for(let i=0;i<snapshot.entries.length;++i)
            if(snapshot.entries[i].instanceId===instanceId) return i
        return -1
    }
    function setSnapshot(owner, rows) {
        if(typeof owner!=="string" || !owner || !Array.isArray(rows)) return false
        const seen=new Set()
        const entries=[]
        for(const row of rows) {
            if(!row || typeof row.instanceId!=="string" || !row.instanceId
                || seen.has(row.instanceId) || typeof row.diagramId!=="string"
                || !row.diagramId || typeof row.moduleText!=="string"
                || typeof row.scopeText!=="string") return false
            let highlight=null
            const m=row.highlight
            if(m && (m.scope==="local" || m.scope==="whole")
                && typeof m.first==="number" && Number.isFinite(m.first)
                && typeof m.end==="number" && Number.isFinite(m.end)
                && m.first>=0 && m.first<m.end && m.end<=1
                && (m.scope!=="whole" || (m.first===0 && m.end===1)))
                highlight={scope:m.scope,first:m.first,end:m.end}
            seen.add(row.instanceId)
            entries.push({instanceId:row.instanceId,diagramId:row.diagramId,
                          titleText:typeof row.titleText==="string" ? row.titleText : "",
                          moduleText:row.moduleText,scopeText:row.scopeText,
                          restoreAllowed:row.restoreAllowed===true,
                          auditionAllowed:row.auditionAllowed===true,
                          pending:row.pending===true,scene:row.scene || null,
                          highlight:highlight})
        }
        if(owner!==ownerKey || !seen.has(selectedId)) selectedId=""
        snapshot={owner:owner,entries:entries}
        return true
    }
    function resetSnapshot() {
        selectedId=""
        snapshot={owner:"",entries:[]}
    }
    function selectInstance(instanceId) {
        if(!visible || !ownerKey || indexOf(instanceId)<0) return false
        selectedId=instanceId
        selectionRequested(ownerKey,instanceId)
        return true
    }
    function requestRestore() {
        const row=selectedEntry
        if(!visible || !ownerKey || !row || row.pending || !row.restoreAllowed) return false
        restoreRequested(ownerKey,row.instanceId)
        return true
    }
    function requestAudition() {
        const row=selectedEntry
        if(!visible || !ownerKey || !row || row.pending || !row.auditionAllowed) return false
        auditionRequested(ownerKey,row.instanceId)
        return true
    }
    ColumnLayout {
        anchors.fill: parent
        spacing: 6
        Label {
            text: "RECOVERABLE INTERVENTIONS · "+root.entryCount
            font.pixelSize: 11
            color: root.accent
            Layout.fillWidth: true
        }
        ListView {
            id: entriesList
            objectName: "autoHealReviewTrashList"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 40
            clip: true
            model: root.snapshot.entries
            delegate: ItemDelegate {
                required property var modelData
                width: ListView.view.width
                text: modelData.moduleText+" · "+modelData.scopeText+" · "+modelData.diagramId
                highlighted: root.selectedId===modelData.instanceId
                onClicked: root.selectInstance(modelData.instanceId)
            }
        }
        Label {
            visible: root.entryCount===0
            text: "No recoverable interventions"
            color: "#8A97A3"
            font.pixelSize: 11
            Layout.fillWidth: true
        }
        AutoHealDiagram {
            objectName: "autoHealReviewTrashPreview"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 100
            visible: root.selectedEntry!==null
            instanceId: root.selectedEntry ? root.selectedEntry.instanceId : ""
            diagramId: root.selectedEntry ? root.selectedEntry.diagramId : ""
            titleText: root.selectedEntry ? root.selectedEntry.titleText : ""
            diagramScene: root.selectedEntry ? root.selectedEntry.scene : null
            dynamicActive: false
            reviewEligible: false
            accent: root.accent
            Label {
                anchors.centerIn: parent
                visible: parent.visible && !parent.diagramScene
                text: "Verified diagram preview unavailable"
                font.pixelSize: 10
                color: "#8A97A3"
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Button {
                objectName: "autoHealReviewTrashAudition"
                text: "A/B audition"
                enabled: root.visible && root.selectedEntry!==null
                    && root.selectedEntry.auditionAllowed && !root.selectedEntry.pending
                onClicked: root.requestAudition()
            }
            Item { Layout.fillWidth: true }
            Button {
                objectName: "autoHealReviewTrashRestore"
                text: "Restore"
                enabled: root.visible && root.selectedEntry!==null
                    && root.selectedEntry.restoreAllowed && !root.selectedEntry.pending
                onClicked: root.requestRestore()
            }
        }
    }
}
