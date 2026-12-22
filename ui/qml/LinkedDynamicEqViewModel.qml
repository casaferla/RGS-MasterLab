import QtQuick

// Shared C01 presentation. Only native MANUAL adapters may commit edits.
// Local drafts never become audio parameters until accepted by that owner.
QtObject {
    id: root
    property var module: null
    readonly property var parameters: module ? module.linkedParameters : ({})
    readonly property var committedBands: parameters.bands || []
    property string draftBandId: ""
    property string draftField: ""
    property string draftText: ""
    property var graphDraft: null
    readonly property var bandSummaries: {
        if (!graphDraft && !draftField.length) return committedBands
        return committedBands.map(function(b) {
            if (graphDraft && b.bandId === graphDraft.id)
                return Object.assign({}, b, {frequency: graphDraft.hz, gain: graphDraft.gain})
            if (b.bandId !== draftBandId || !["frequency","gain","q","shelfSlope"].includes(draftField))
                return b
            const n = Number(draftText.replace(",", "."))
            if (!draftText.trim().length || !Number.isFinite(n)) return b
            const lo = draftField === "frequency" ? 20 : draftField === "gain" ? -18 : 0.1
            const hi = draftField === "frequency" ? maximumFrequencyHz : draftField === "gain" ? 18 : draftField === "q" ? 12 : 1
            if (n < lo || n > hi) return b
            const patch = {}; patch[draftField] = n
            return Object.assign({}, b, patch)
        })
    }
    readonly property int bandCount: bandSummaries.length
    property var selectionOwner: null
    property string localSelectionId: ""
    readonly property string instanceKey: parameters.instanceId || ""
    readonly property string requestedBandId: selectionOwner
        ? (selectionOwner.dynamicBandSelection[instanceKey] || "") : localSelectionId
    readonly property int selectedIndex: {
        const found = committedBands.findIndex(b => b.bandId === requestedBandId)
        return found >= 0 ? found : 0
    }
    function rememberBand(id) {
        if (!id || !instanceKey) return
        if (selectionOwner) {
            const next = Object.assign({}, selectionOwner.dynamicBandSelection)
            next[instanceKey] = id
            selectionOwner.dynamicBandSelection = next
        } else localSelectionId = id
    }
    function finishPendingAppend() {
        if (!selectionOwner || !instanceKey) return
        const prior = selectionOwner.dynamicPendingAppend[instanceKey]
        if (!prior) return
        const added = committedBands.find(b => !prior.includes(b.bandId))
        if (!added) return
        rememberBand(added.bandId)
        const next = Object.assign({}, selectionOwner.dynamicPendingAppend)
        delete next[instanceKey]
        selectionOwner.dynamicPendingAppend = next
    }
    readonly property var band: bandCount > 0
        ? bandSummaries[Math.min(selectedIndex, bandCount-1)] : ({})
    readonly property bool loaded: bandCount > 0
    readonly property bool manualEditable: !!module && !module.linkedReadOnly
        && module.manualEditable === true
    readonly property bool enabled: loaded && band.enabled
    readonly property string selectedBandId: band.bandId || ""
    readonly property string filter: band.filter || ""
    readonly property string routing: band.routing || ""
    readonly property real frequency: band.frequency === undefined ? 0 : band.frequency
    readonly property real maximumFrequencyHz: parameters.maximumFrequencyHz || 20000
    readonly property real gain: band.gain === undefined ? 0 : band.gain
    readonly property real q: band.q === undefined ? 0 : band.q
    readonly property real shelfSlope: band.shelfSlope === undefined ? 0 : band.shelfSlope
    readonly property string frequencyText: displayText("frequency", loaded ? formatNumber("frequency", frequency) : "—")
    readonly property string gainText: displayText("gain", loaded ? formatNumber("gain", gain) : "—")
    readonly property string qText: displayText("q", qApplicable ? formatNumber("q", q) : "—")
    readonly property string shelfSlopeText: displayText("shelfSlope", shelfSlopeApplicable ? formatNumber("shelfSlope", shelfSlope) : "—")
    readonly property bool gainApplicable: loaded && band.gainApplicable
    readonly property bool qApplicable: loaded && band.qApplicable
    readonly property bool shelfSlopeApplicable: loaded && band.shelfSlopeApplicable
    readonly property bool slopeApplicable: false
    readonly property int slopeDbPerOct: 0
    readonly property bool addAvailable: manualEditable && bandCount < 6
    readonly property bool removeAvailable: manualEditable && bandCount > 1
    readonly property bool canUndo: manualEditable && module.canUndo
    readonly property bool canRedo: manualEditable && module.canRedo
    readonly property bool routeAvailable: manualEditable ? module.routeAvailable : loaded
    readonly property bool mixedRouting: {
        for (let i=1;i<bandCount;++i)
            if (bandSummaries[i].routing !== bandSummaries[0].routing) return true
        return false
    }
    readonly property bool bypass: !module || module.bypass
    readonly property string validationField: manualEditable ? module.validationField : ""
    readonly property string validationMessage: manualEditable ? module.validationMessage : ""
    readonly property string previewStatus: module ? module.previewStatus : "UNAVAILABLE"
    readonly property string previewError: module ? module.previewError : ""
    readonly property string responseSemantics: "C01 BASE GAIN RESPONSE, NOT APPLIED ACTIVITY"
    readonly property var selectedBandResponsePoints: {
        // Depend on the exact projected snapshot, not only loaded's bool.
        const snapshot = parameters
        if (!snapshot.instanceId || !loaded || !module) return []
        if (manualEditable && graphDraft) {
            const result = module.draftBandResponse(graphDraft.id, "graph", graphDraft.hz, graphDraft.gain)
            if (result.length) return result
        }
        if (manualEditable && draftBandId === selectedBandId
            && ["frequency","gain","q","shelfSlope"].includes(draftField)) {
            const n = Number(draftText.replace(",", "."))
            if (draftText.trim().length && Number.isFinite(n)) {
                const result = module.draftBandResponse(draftBandId, draftField, n, 0)
                if (result.length) return result
            }
        }
        return module.linkedBandResponse(selectedIndex)
    }
    readonly property var values: band.dynamics || ({})
    readonly property var texts: {
        let t={}
        for (let key in values) t[key]=displayText(key, formatNumber(key, values[key]))
        return t
    }
    signal changed()
    onSelectedBandResponsePointsChanged: changed()
    onBandSummariesChanged: changed()
    onCommittedBandsChanged: finishPendingAppend()
    onSelectionOwnerChanged: finishPendingAppend()
    Component.onCompleted: finishPendingAppend()
    onModuleChanged: {
        clearLocalDraft()
        finishPendingAppend()
    }
    onManualEditableChanged: if (!manualEditable) clearLocalDraft()
    function clearLocalDraft() {
        draftBandId=""
        draftField=""
        draftText=""
        graphDraft=null
    }
    // Presentation precision only; never round stored native parameters.
    function formatNumber(field, value) {
        const n = Number(value)
        if (!Number.isFinite(n)) return "—"
        const digits = field === "frequency" || field === "rmsTime" || field === "release" ? 0
            : field === "q" ? 3 : field === "shelfSlope" ? 2 : 1
        const rounded = Number(n.toFixed(digits))
        return (rounded === 0 ? 0 : n).toFixed(digits)
    }
    function displayText(field, canonical) {
        return draftBandId === selectedBandId && draftField === field ? draftText : canonical
    }
    function selectBand(index) {
        if (index < 0 || index >= bandCount || index === selectedIndex) return
        if (manualEditable && draftField.length && !commitDraft()) return
        graphDraft=null
        rememberBand(committedBands[index].bandId)
    }
    function setDraftFieldText(field, text) {
        if (!manualEditable || !loaded) return false
        if (draftField.length && (draftField !== field || draftBandId !== selectedBandId)
            && !commitDraft()) return false
        graphDraft=null
        draftBandId=selectedBandId
        draftField=field
        draftText=String(text)
        return true
    }
    function setDraftFieldValue(field, value) { setDraftFieldText(field, formatNumber(field, value)) }
    function commitDraft() {
        if (!manualEditable) return false
        if (graphDraft) return graphRelease()
        if (!draftField.length) return true
        if (!module.editBandText(draftBandId, draftField, draftText)) return false
        clearLocalDraft()
        return true
    }
    function cancelDraft() {
        clearLocalDraft()
        if (manualEditable) module.clearValidation()
    }
    function setEnabled(value) { if (manualEditable && commitDraft()) module.editBandEnabled(selectedBandId,value) }
    function setFilter(value) { if (manualEditable && commitDraft()) module.editBandFilter(selectedBandId,value) }
    function setRouting(value) { if (manualEditable && commitDraft()) module.editBandRouting(selectedBandId,value) }
    function resetToFlat() { if (manualEditable) { cancelDraft(); module.resetToDefault() } }
    function addBand() {
        if (!addAvailable || !commitDraft()) return
        const prior = committedBands.map(b => b.bandId)
        const key = instanceKey
        if (selectionOwner) {
            const pending = Object.assign({}, selectionOwner.dynamicPendingAppend)
            pending[key] = prior
            selectionOwner.dynamicPendingAppend = pending
        }
        if (module.appendBand()) {
            const added = committedBands.find(b => !prior.includes(b.bandId))
            if (added) rememberBand(added.bandId)
            finishPendingAppend()
        } else if (selectionOwner) {
            const pending = Object.assign({}, selectionOwner.dynamicPendingAppend)
            delete pending[key]
            selectionOwner.dynamicPendingAppend = pending
        }
    }
    function removeSelectedBand() {
        if (removeAvailable && commitDraft()) module.deleteBand(selectedBandId)
    }
    function undo() { if (manualEditable) { cancelDraft(); module.undo() } }
    function redo() { if (manualEditable) { cancelDraft(); module.redo() } }
    function graphDrag(hz, db) {
        if (!manualEditable || !loaded || draftField.length) return
        graphDraft={id: selectedBandId, hz: hz, gain: db}
    }
    function graphRelease() {
        if (!manualEditable || !graphDraft) return false
        const next=graphDraft
        graphDraft=null
        return module.editBandGraph(next.id,next.hz,next.gain)
    }
    function adjustSecondaryParameter(steps, fine) {
        if (!manualEditable || !loaded) return
        const field=qApplicable ? "q" : "shelfSlope"
        if (!qApplicable && !shelfSlopeApplicable) return
        const previous=draftField===field && draftBandId===selectedBandId
            ? Number(draftText.replace(",", ".")) : (qApplicable ? q : shelfSlope)
        if (!Number.isFinite(previous)) return
        const next=Math.max(0.1,Math.min(qApplicable?12:1,previous+steps*(fine?0.01:0.1)))
        setDraftFieldValue(field,Math.round(next*100)/100)
    }
    // The frozen C01 filter family has no cut-slope parameter.
    function setDraftSlopeDbPerOct(value) {}
}
