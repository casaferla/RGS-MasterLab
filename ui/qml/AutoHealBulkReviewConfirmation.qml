import QtQuick
import QtQuick.Controls

// One confirmation for instance/type/family review, using the existing
// DSP Chain modal confirmation grammar. No DSP or history authority.
// The owner provides the exact current snapshot and an opaque receipt key
// that authenticates its full instance set (not just the displayed count).
StudioProductDialog {
    id: root
    accentColor: "#F4A340"
    objectName: "autoHealBulkReviewConfirmation"
    modal: true
    title: "Remove AutoHeal interventions"
    width: 360
    standardButtons: Dialog.Yes | Dialog.No
    anchors.centerIn: Overlay.overlay
    property var currentSelection: null
    property bool reviewBusy: false
    property var captured: null
    readonly property bool canConfirm: !reviewBusy && matches(captured,currentSelection)
    signal removalConfirmed(string ownerKey, string revisionKey, string receiptKey,
                            string scope, string targetKey, int count)

    function valid(s) {
        return !!s && typeof s.ownerKey==="string" && s.ownerKey.length>0
            && typeof s.revisionKey==="string" && s.revisionKey.length>0
            && typeof s.receiptKey==="string" && s.receiptKey.length>0
            && (s.scope==="instance" || s.scope==="type" || s.scope==="family")
            && typeof s.targetKey==="string" && s.targetKey.length>0
            && typeof s.targetName==="string" && s.targetName.trim().length>0
            && typeof s.count==="number" && Number.isSafeInteger(s.count)
            && s.count>0 && s.count<=2147483647
            && (s.scope!=="instance" || s.count===1)
            && s.eligible===true
    }
    function matches(a,b) {
        return valid(a) && valid(b) && a.ownerKey===b.ownerKey
            && a.revisionKey===b.revisionKey && a.receiptKey===b.receiptKey
            && a.scope===b.scope && a.targetKey===b.targetKey
            && a.targetName===b.targetName && a.count===b.count
    }
    function beginConfirmation() {
        if(visible || reviewBusy || !valid(currentSelection))return false
        const s=currentSelection
        // Explicit value copy; never retain a mutable caller JS object.
        captured={ownerKey:s.ownerKey,revisionKey:s.revisionKey,receiptKey:s.receiptKey,
            scope:s.scope,targetKey:s.targetKey,targetName:s.targetName,
            count:s.count,eligible:true}
        open()
        return true
    }
    function dispatchAccepted() {
        if(!canConfirm)return false
        const s=captured
        captured=null // consume before emitting, even on synchronous reentry
        removalConfirmed(s.ownerKey,s.revisionKey,s.receiptKey,s.scope,s.targetKey,s.count)
        return true
    }
    function syncYes() {
        const button=standardButton(Dialog.Yes)
        if (button) {
            button.text = "Remove"
            button.enabled = canConfirm
        }
        const cancel = standardButton(Dialog.No)
        if (cancel) cancel.text = "Cancel"
    }
    onCanConfirmChanged: syncYes()
    onOpened: syncYes()
    onAccepted: dispatchAccepted()
    onClosed: captured=null
    contentItem: Label {
        objectName: "autoHealBulkReviewConfirmationText"
        wrapMode: Text.WordWrap
        color: "#E6EEF0"
        text: !root.captured ? "" :
            "Remove " + root.captured.count +
            (root.captured.count===1 ? " applied intervention" : " applied interventions") +
            " (" + root.captured.targetName + ")?\n\n" +
            "The removal is one review decision. Removed interventions can be recovered individually." +
            (root.canConfirm ? "" : "\n\nThe selection is no longer current. Cancel and select again.")
    }
}
