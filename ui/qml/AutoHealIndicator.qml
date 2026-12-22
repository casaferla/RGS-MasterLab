import QtQuick

// Read-only activity projection by default. Explicit family review or
// independent diagnostic launch is forwarded only; no DSP authority.
FocusScope {
    id: root
    property string glyph: ""
    property real glyphAspect: 1
    property string label: ""
    property string fullName: label
    property string centerText: ""
    property color moduleTint: "#83B5DA"
    property string activity: "inactive"
    readonly property bool processing: activity === "processing"
    readonly property bool applied: activity === "applied"
    readonly property bool reviewReady: activity === "review"
    property bool actionAvailable: false
    property string actionHint: ""
    signal actionRequested()
    function requestAction() {
        if (!visible || !actionAvailable || !face.inputAdmitted) return false
        actionRequested()
        return true
    }
    property int requestedDiameter: 52
    readonly property real diameter: Math.max(0, Math.min(requestedDiameter,width,height-14))
    readonly property bool visualValid: face.directReliefValid() && face.indicatorInputValid()
        && !face.editable && !face.endpointAvailable && face.indicatorLit === (processing || applied || reviewReady)
        && face.breathingArcActive === processing && face.identityGlowVisible
        && Qt.colorEqual(face.accentColor,moduleTint)
        && Math.abs(face.width-requestedDiameter)<0.5
        && caption.y>=face.y+face.height+2-0.5 && caption.y+caption.height<=height+0.5
        && !caption.truncated
    // Native owner must supply all inputs. Defaults retain the current
    // read-only indicator, including TOTAL, with no focus or trash.
    property string reviewOwnerKey: ""
    property string reviewFamilyKey: ""
    property int reviewCount: 0
    property bool reviewBusy: false
    property bool reviewPending: false
    readonly property bool familyReviewEligible: reviewOwnerKey.length>0 &&
        reviewFamilyKey.length>0 && reviewCount>0 && applied &&
        !processing && !reviewBusy && !reviewPending
    readonly property bool familyReviewVisible: face.indicatorReviewGlyphVisible
    signal familyReviewRequested(string ownerKey, string familyKey, int count)
    function requestFamilyReview() {
        if (!visible || !familyReviewEligible || !face.inputAdmitted) return false
        familyReviewRequested(reviewOwnerKey,reviewFamilyKey,reviewCount)
        return true
    }
    property real breath: 0.6
    implicitWidth: 54
    implicitHeight: 69
    activeFocusOnTab: false
    Accessible.role: familyReviewEligible || actionAvailable ? Accessible.Button : Accessible.StaticText
    Accessible.name: fullName + ": " + (processing ? "processing" : applied ? "applied" : reviewReady ? "diagnostic review available" : "inactive")
        + (familyReviewEligible ? " · Review removal of " + reviewCount + " applied interventions" : "")
    Accessible.onPressAction: root.actionAvailable ? root.requestAction() : root.requestFamilyReview()
    // Phase supplied by the owning workspace; no independent oscillator.
    StudioMatchKnob {
        id: face
        width: root.diameter
        height: width
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: Math.max(0,(root.height-root.diameter-14)/2)
        directEndpoint: true
        indicatorMode: true
        indicatorLit: root.processing || root.applied || root.reviewReady
        indicatorGlyph: root.glyph
        glyphAspect: root.glyphAspect
        indicatorText: root.centerText
        indicatorReviewEnabled: root.familyReviewEligible
        indicatorActionEnabled: root.actionAvailable
        interactionHint: root.actionAvailable ? root.actionHint : root.familyReviewEligible
            ? "Review removal of all " + root.fullName + " interventions (" + root.reviewCount + ")" : ""
        onDirectActivated: if (root.actionAvailable) root.requestAction(); else root.requestFamilyReview()
        accentColor: root.moduleTint
        prominent: root.glyph === "adaptive-brain" || root.centerText.length > 0
        editable: false
        endpointAvailable: false
        breathingEnabled: root.processing
        breathingPhase: root.breath
    }
    Text {
        id: caption
        anchors.top: face.bottom
        anchors.topMargin: 2
        height: 12
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width
        text: root.label
        color: root.processing || root.applied || root.reviewReady ? root.moduleTint : Qt.lighter(root.moduleTint,1.08)
        opacity: root.processing || root.applied || root.reviewReady ? 1.0 : 0.82
        font.family: "Segoe UI"
        font.pixelSize: 10
        font.weight: Font.DemiBold
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
    }
}
