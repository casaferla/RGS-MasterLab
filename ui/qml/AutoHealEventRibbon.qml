import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Isolated presentation infrastructure. Caller supplies native-admitted
// instance identities and acknowledged outcomes; no DSP or review command.
Item {
    id: root
    property color accent: "#F4A340"
    property real breath: 0.45
    property string selectedId: ""
    // Native owner supplies this independently of the visual list.
    // Selection never starts playback; the explicit listen/cancel action
    // carries the exact opaque run/revision/instance keys.
    property string auditionOwnerKey: ""
    property var auditionSelection: null
    // Optional single-DC receipt projection. Existing synthetic/general
    // event operations remain independent; no catalog-driven seeding.
    property bool useNativeDcSnapshot: false
    property var nativeDcSnapshot: null
    function isArrayLike(value) {
        return value !== null && value !== undefined
            && typeof value === "object"
            && typeof value.length === "number"
            && Number.isInteger(value.length) && value.length >= 0
    }
    function positiveDecimalValue(value) {
        if (typeof value !== "string" || value.length === 0) return false
        let nonzero = false
        for (let i = 0; i < value.length; ++i) {
            const c = value.charCodeAt(i)
            if (c < 48 || c > 57) return false
            if (c !== 48) nonzero = true
        }
        return nonzero
    }
    function validOwnerValue(value) {
        if (typeof value !== "string") return false
        const parts = value.split(":")
        return parts.length === 2 && positiveDecimalValue(parts[0])
            && positiveDecimalValue(parts[1])
    }
    function validNativeDcParameters(snapshot) {
        if (!snapshot || !isArrayLike(snapshot.parameters) || snapshot.parameters.length === 0)
            return false
        for (let i = 0; i < snapshot.parameters.length; ++i) {
            const row = snapshot.parameters[i]
            if (!row || row.name !== "stored_offset" || row.unit !== "FS"
                    || typeof row.value !== "number" || !Number.isFinite(row.value)
                    || row.value === 0 || row.finite === false
                    || ["C", "L", "R"].indexOf(row.channel) < 0) return false
        }
        return true
    }
    readonly property bool nativeDcCurrent: useNativeDcSnapshot && !!nativeDcSnapshot
        && validOwnerValue(auditionOwnerKey) && nativeDcSnapshot.ownerKey===auditionOwnerKey
        && positiveDecimalValue(nativeDcSnapshot.revisionKey)
        && positiveDecimalValue(nativeDcSnapshot.instanceKey)
        && nativeDcSnapshot.schemaId==="DC-02"
        && nativeDcSnapshot.stage==="applied" && nativeDcSnapshot.state==="applied"
        && nativeDcSnapshot.repairApplied===true && nativeDcSnapshot.stale!==true
        && nativeDcSnapshot.revoked!==true
        && nativeDcSnapshot.diagramId==="DC-02"
        && nativeDcSnapshot.interventionCode==="stored-dc"
        && nativeDcSnapshot.visualKey==="dc-stored-offset-v2"
        && nativeDcSnapshot.displayCode==="DSP"
        && validNativeDcParameters(nativeDcSnapshot)
    property string nativePresentedKey: ""
    function reconcileNativeDc() {
        if (!initialized || !useNativeDcSnapshot) return
        if (!nativeDcCurrent) {
            // Keep only the exact existing cancel target during a stale
            // drain; the scene itself is withdrawn immediately.
            if (nativeDcSnapshot && nativeDcSnapshot.busy===true && nativeDcSnapshot.canCancel===true
                    && nativeDcSnapshot.ownerKey===auditionOwnerKey
                    && nativeDcSnapshot.instanceKey===selectedId
                    && nativePresentedKey===nativeDcSnapshot.ownerKey+"/"+nativeDcSnapshot.revisionKey+"/"+nativeDcSnapshot.instanceKey) return
            if (pageCount>0) resetEntries()
            nativePresentedKey=""
            return
        }
        const key=nativeDcSnapshot.ownerKey+"/"+nativeDcSnapshot.revisionKey+"/"+nativeDcSnapshot.instanceKey
        if (nativePresentedKey===key && pageCount===1 && currentId===nativeDcSnapshot.instanceKey) return
        resetEntries()
        if (appendEntry(nativeDcSnapshot.instanceKey,nativeDcSnapshot.diagramId,
                        nativeDcSnapshot.title,false)) nativePresentedKey=key
    }
    onNativeDcSnapshotChanged: reconcileNativeDc()
    onNativeDcCurrentChanged: reconcileNativeDc()
    onAuditionOwnerKeyChanged: reconcileNativeDc()
    onUseNativeDcSnapshotChanged: {
        if (useNativeDcSnapshot) reconcileNativeDc()
        else if (nativePresentedKey.length>0) { resetEntries(); nativePresentedKey="" }
    }
    signal auditionRequested(string ownerKey,string revisionKey,string instanceKey)
    signal auditionCancelRequested(string ownerKey,string revisionKey,string instanceKey)
    readonly property bool auditionSelectionMatches: !!auditionSelection
        && auditionOwnerKey.length>0 && auditionSelection.ownerKey===auditionOwnerKey
        && typeof auditionSelection.revisionKey==="string" && auditionSelection.revisionKey.length>0
        && typeof auditionSelection.instanceKey==="string" && auditionSelection.instanceKey===selectedId
        && indexOf(selectedId)>=0 && !resetting && !expelling && !restoring
    property int entryRevision: 0
    readonly property bool selectedWorking: {
        const revision=entryRevision
        const index=indexOf(selectedId)
        return revision>=0 && index>=0 && pages.get(index).working
    }
    readonly property bool canRequestAudition: visible && auditionSelectionMatches
        && (!useNativeDcSnapshot || (nativeDcCurrent && auditionSelection.revisionKey===nativeDcSnapshot.revisionKey))
        && auditionSelection.canAudition===true && auditionSelection.busy!==true
        && !selectedWorking && !flick.moving && !scroll.running
    readonly property bool canCancelAudition: visible && auditionSelectionMatches
        && (!useNativeDcSnapshot || nativePresentedKey===auditionSelection.ownerKey+"/"+auditionSelection.revisionKey+"/"+auditionSelection.instanceKey)
        && auditionSelection.canCancel===true && auditionSelection.busy===true
    function requestAudition() {
        if (!canRequestAudition) return false
        const selected=auditionSelection
        auditionRequested(selected.ownerKey,selected.revisionKey,selected.instanceKey)
        return true
    }
    function cancelAudition() {
        if (!canCancelAudition) return false
        const selected=auditionSelection
        auditionCancelRequested(selected.ownerKey,selected.revisionKey,selected.instanceKey)
        return true
    }
    function viewportMetrics() {
        const navBudget=navigation.Layout.preferredHeight+ribbonLayout.spacing
        const without=flick.height+(navigation.visible ? navBudget : 0)
        return JSON.stringify({width:flick.width,height:flick.height,
            navigation:navigation.visible,withoutNavigationHeight:without,
            withNavigationHeight:without-navBudget,navigationBudget:navBudget})
    }
    readonly property int pageCount: pages.count
    readonly property string currentId: selectedId
    property string exitingId: ""
    property real exitProgress: 0
    property string enteringId: ""
    property real enterProgress: 1
    readonly property bool restoring: enteringId.length > 0
    // Swipe C: independent elapsed-time fade and InCubic travel.
    function swipeTravel(t) { return t*t*t }
    function swipeOpacity(t) { return t<=0.35 ? 1 : Math.max(0,(1-t)/0.65) }
    property bool animateDisplacement: false
    property bool resetting: false
    property bool initialized: false
    Component.onCompleted: { initialized=true; reconcileNativeDc() }
    readonly property bool expelling: exitingId.length > 0
    // Opaque strings preserve full native 64-bit instance identities.
    function indexOf(instanceId) {
        for (let i=0; i<pages.count; ++i)
            if (pages.get(i).instanceId === instanceId) return i
        return -1
    }
    function appendEntry(instanceId, diagramId, titleText, active) {
        if (!instanceId || !diagramId || indexOf(instanceId)>=0) return false
        pages.append({instanceId:instanceId, diagramId:diagramId,
                      titleText:titleText, working:!!active})
        if (!selectedId) selectIndex(0,false)
        return true
    }
    function completeEntry(instanceId) {
        const i=indexOf(instanceId)
        if (i<0 || instanceId===exitingId) return false
        pages.setProperty(i,"working",false)
        entryRevision=(entryRevision+1)%2147483647
        return true
    }
    function finishEnter() {
        enterAnimation.stop()
        enteringId=""
        enterProgress=1
    }
    // Native acknowledgement only. Position is the authoritative retained
    // projection index, not the reusable diagram ID or a user-supplied rank.
    // Reveal is an explicit presentation choice; hidden recovery is static.
    function restoreConfirmed(instanceId, diagramId, titleText, position, reveal) {
        if (!instanceId || !diagramId || !Number.isInteger(position)) return false
        if (instanceId===exitingId) {
            if (position<0 || position>=pages.count) return false
            finishExit()
        }
        if (indexOf(instanceId)>=0 || position<0 || position>pages.count) return false
        finishEnter()
        const previous=selectedId
        const showRestored=!!reveal || !previous
        const animate=root.visible && showRestored && !expelling && !flick.moving && !scroll.running
        if (animate) {
            enteringId=instanceId
            enterProgress=0
        }
        pages.insert(position,{instanceId:instanceId, diagramId:diagramId,
                               titleText:titleText, working:false})
        selectIndex(showRestored ? position : indexOf(previous),false)
        if (animate && enteringId===instanceId) enterAnimation.start()
        return true
    }
    function selectIndex(index, animate) {
        scroll.stop()
        flick.cancelFlick()
        const i=Math.max(0,Math.min(pages.count-1,index))
        selectedId=pages.count ? pages.get(i).instanceId : ""
        const target=i*flick.width
        if (animate && Math.abs(flick.contentX-target)>0.5) {
            scroll.from=flick.contentX
            scroll.to=target
            scroll.start()
        } else flick.contentX=target
    }
    function resetEntries() {
        resetting=true
        finishEnter()
        exitAnimation.stop()
        scroll.stop()
        flick.cancelFlick()
        exitingId=""
        exitProgress=0
        pages.clear()
        selectedId=""
        flick.contentX=0
        resetting=false
    }
    function removeInstance(instanceId, animated) {
        const i=indexOf(instanceId)
        if (i<0) return false
        const selected=indexOf(selectedId)
        const wasSelected=selectedId===instanceId
        const successor=wasSelected
            ? (i+1<pages.count ? pages.get(i+1).instanceId
               : i>0 ? pages.get(i-1).instanceId : "")
            : selectedId
        // Displace only on-screen cards. Off-screen removals reconcile
        // instantly, preserving the selected identity and viewport.
        animateDisplacement=animated && wasSelected
        if (enteringId===instanceId) finishEnter()
        pages.remove(i)
        animateDisplacement=false
        selectedId=successor
        selectIndex(Math.max(0,indexOf(successor)),animated && wasSelected && selected>=0)
        return true
    }
    function finishExit() {
        const id=exitingId
        if (!id) return
        exitAnimation.stop()
        // Clear animation only after the actual model removal, so no flash.
        removeInstance(id,root.visible)
        exitingId=""
        exitProgress=0
    }
    // Called only for an acknowledged automatic rejection or committed
    // native review veto. No optimistic delete or request authority here.
    function expelConfirmed(instanceId) {
        const i=indexOf(instanceId)
        if (i<0 || instanceId===exitingId) return false
        pages.setProperty(i,"working",false)
        entryRevision=(entryRevision+1)%2147483647
        if (enteringId===instanceId) finishEnter()
        if (!root.visible || instanceId!==selectedId || expelling
                || flick.moving || scroll.running)
            return removeInstance(instanceId,false)
        exitingId=instanceId
        exitProgress=0
        exitAnimation.start()
        return true
    }
    onVisibleChanged: {
        if (!visible) {
            if (restoring) finishEnter()
            if (expelling) finishExit()
        }
    }
    onSelectedIdChanged: {
        if (restoring && selectedId!==enteringId) finishEnter()
        if (!resetting && expelling && selectedId!==exitingId)
            Qt.callLater(function() {
                if (root.expelling && root.selectedId!==root.exitingId) root.finishExit()
            })
    }
    ListModel { id: pages }
    NumberAnimation {
        id: exitAnimation
        target: root
        property: "exitProgress"
        from: 0; to: 1
        duration: 350
        easing.type: Easing.Linear // elapsed fraction; travel itself is InCubic
        onFinished: root.finishExit()
    }
    NumberAnimation {
        id: enterAnimation
        target: root
        property: "enterProgress"
        from: 0; to: 1
        duration: 350
        easing.type: Easing.Linear
        onFinished: root.finishEnter()
    }
    ColumnLayout {
        id: ribbonLayout
        anchors.fill: parent
        spacing: 2
        Flickable {
            id: flick
            objectName: "autoHealEventViewport"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            flickableDirection: Flickable.HorizontalFlick
            interactive: pages.count>1
            contentWidth: Math.max(1,pages.count)*width
            contentHeight: height
            onWidthChanged: if (root.initialized) root.selectIndex(Math.max(0,root.indexOf(root.selectedId)),false)
            onDragStarted: scroll.stop()
            onMovementEnded: {
                if (!scroll.running && width>0)
                    root.selectIndex(Math.round(contentX/width),true)
            }
            WheelHandler {
                target: null
                enabled: pages.count > 1 && !root.resetting && !root.expelling && !root.restoring
                onWheel: function(event) {
                    const d = event.angleDelta.x !== 0 ? event.angleDelta.x : event.angleDelta.y
                    if (d !== 0) root.selectIndex(Math.max(0, Math.min(pages.count-1,root.indexOf(root.selectedId)+(d<0?1:-1))),true)
                    event.accepted = true
                }
            }
            NumberAnimation {
                id: scroll
                target: flick
                property: "contentX"
                duration: 180
                easing.type: Easing.OutCubic
            }
            Repeater {
                model: pages
                delegate: Item {
                    required property int index
                    required property string instanceId
                    required property string diagramId
                    required property string titleText
                    required property bool working
                    objectName: "autoHealEventCard_"+instanceId
                    width: flick.width
                    height: flick.height
                    x: index*width
                    Behavior on x {
                        enabled: root.animateDisplacement && root.visible
                        NumberAnimation { duration: 180; easing.type: Easing.OutCubic }
                    }
                    readonly property bool leaving: root.exitingId===instanceId
                    readonly property bool dynamicActive: working && !leaving
                        && root.visible && root.selectedId===instanceId && !flick.moving && !scroll.running
                    readonly property bool arriving: root.enteringId===instanceId
                    y: leaving ? -(height+1)*root.swipeTravel(root.exitProgress)
                        : arriving ? -(height+1)*root.swipeTravel(1-root.enterProgress) : 0
                    opacity: leaving ? root.swipeOpacity(root.exitProgress)
                        : arriving ? root.swipeOpacity(1-root.enterProgress) : 1
                    AutoHealDiagram {
                        anchors.fill: parent
                        instanceId: parent.instanceId
                        diagramId: root.useNativeDcSnapshot && !root.nativeDcCurrent ? "" : parent.diagramId
                        titleText: root.useNativeDcSnapshot && !root.nativeDcCurrent ? "Returning to source" : parent.titleText
                        interventionCode: root.nativeDcCurrent && root.nativeDcSnapshot.instanceKey===parent.instanceId
                            ? root.nativeDcSnapshot.interventionCode : ""
                        displayCode: root.nativeDcCurrent && root.nativeDcSnapshot.instanceKey===parent.instanceId
                            ? root.nativeDcSnapshot.displayCode : ""
                        visualKey: root.nativeDcCurrent && root.nativeDcSnapshot.instanceKey===parent.instanceId
                            ? root.nativeDcSnapshot.visualKey : ""
                        accent: root.accent
                        breath: root.breath
                        dynamicActive: parent.dynamicActive
                        diagramState: parent.working ? "proposed" : ""
                        // No production eligibility or asset mapping in this lot.
                        reviewEligible: false
                    }
                }
            }
        }
        RowLayout {
            id: navigation
            visible: pages.count>1 || root.canRequestAudition || root.canCancelAudition
            Layout.fillWidth: true
            Layout.preferredHeight: 24
            StudioButton {
                objectName: "autoHealRibbonAuditionAction"
                visible: root.canRequestAudition || root.canCancelAudition
                enabled: visible
                text: root.canCancelAudition ? "Stop A/B" : "Listen A/B"
                Layout.preferredWidth: 86
                Layout.preferredHeight: 24
                minimumControlWidth: 0
                contentPadding: 2
                accentColor: root.accent
                onClicked: {
                    if(root.canCancelAudition) root.cancelAudition()
                    else root.requestAudition()
                }
                Accessible.name: root.canCancelAudition ? "Cancel selected intervention audition" : "Listen to selected intervention with and without correction"
            }
            StudioButton {
                visible: pages.count>1
                text: "‹"
                Layout.preferredWidth: 26
                Layout.preferredHeight: 24
                minimumControlWidth: 0
                contentPadding: 2
                accentColor: root.accent
                enabled: root.indexOf(root.selectedId)>0
                onClicked: root.selectIndex(root.indexOf(root.selectedId)-1,true)
            }
            Item { Layout.fillWidth: true }
            Label {
                visible: pages.count>1
                text: (root.indexOf(root.selectedId)+1)+" / "+pages.count
                color: "#8A97A3"
                font.pixelSize: 10
            }
            Item { Layout.fillWidth: true }
            StudioButton {
                visible: pages.count>1
                text: "›"
                Layout.preferredWidth: 26
                Layout.preferredHeight: 24
                minimumControlWidth: 0
                contentPadding: 2
                accentColor: root.accent
                enabled: root.indexOf(root.selectedId)+1<pages.count
                onClicked: root.selectIndex(root.indexOf(root.selectedId)+1,true)
            }
        }
    }
}
