import QtQuick

// Read-only activity projection. Optional family review request only;
// no command, score, progress or DSP authority.
FocusScope {
    id: root
    property string glyph: ""
    property string label: ""
    property string fullName: label
    property string centerText: ""
    property color moduleTint: "#83B5DA"
    property string activity: "inactive"
    readonly property bool processing: activity === "processing"
    readonly property bool applied: activity === "applied"
    property int requestedDiameter: 52
    readonly property real diameter: Math.max(0, Math.min(requestedDiameter,width,height-14))
    readonly property bool visualValid: face.directReliefValid() && face.indicatorInputValid()
        && !face.editable && !face.endpointAvailable && face.indicatorLit === (processing || applied)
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
        reviewFamilyKey.length>0 && reviewCount>0 &&
        !processing && !reviewBusy && !reviewPending
    readonly property bool familyReviewVisible: familyTrash.visible
    signal familyReviewRequested(string ownerKey, string familyKey, int count)
    function requestFamilyReview() {
        if (!visible || !familyReviewEligible || !familyTrash.visible) return false
        familyReviewRequested(reviewOwnerKey,reviewFamilyKey,reviewCount)
        return true
    }
    property real breath: 0.6
    implicitWidth: 54
    implicitHeight: 69
    activeFocusOnTab: familyReviewEligible
    Accessible.role: Accessible.StaticText
    Accessible.name: fullName + ": " + (processing ? "processing" : applied ? "applied" : "inactive")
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
        indicatorLit: root.processing || root.applied
        indicatorGlyph: root.glyph
        indicatorText: root.centerText
        accentColor: root.moduleTint
        prominent: root.centerText.length > 0
        editable: false
        endpointAvailable: false
        breathingEnabled: root.processing
        breathingPhase: root.breath
    }
    HoverHandler {
        id: familyHover
        enabled: root.familyReviewEligible
    }
    StudioRemoveButton {
        id: familyTrash
        objectName: "autoHealFamilyReviewTrash"
        // Inside existing indicator bounds, above the caption; no layout
        // change, no independent animation and no added slot at rest.
        x: Math.max(0,root.width-width)
        y: Math.max(0,face.y+face.height-height)
        z: 2
        visible: root.familyReviewEligible &&
            (familyHover.hovered || root.activeFocus || hovered || activeFocus)
        enabled: root.familyReviewEligible
        Accessible.name: "Review removal of all " + root.fullName + " interventions"
        removalHint: Accessible.name + " (" + root.reviewCount + ")"
        onClicked: root.requestFamilyReview()
    }
    Text {
        id: caption
        anchors.top: face.bottom
        anchors.topMargin: 2
        height: 12
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width
        text: root.label
        color: root.processing || root.applied ? root.moduleTint : Qt.lighter(root.moduleTint,1.08)
        opacity: root.processing || root.applied ? 1.0 : 0.82
        font.family: "Segoe UI"
        font.pixelSize: 10
        font.weight: Font.DemiBold
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
    }
}
