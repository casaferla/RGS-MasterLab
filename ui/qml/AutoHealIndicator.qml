import QtQuick

// Read-only activity projection. No command, score, or progress authority.
Item {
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
    property real breath: 0.6
    implicitWidth: 54
    implicitHeight: 69
    activeFocusOnTab: false
    Accessible.role: Accessible.StaticText
    Accessible.name: fullName + ": " + (processing ? "processing" : applied ? "applied" : "inactive")
    SequentialAnimation on breath {
        running: root.processing && root.visible
        loops: Animation.Infinite
        NumberAnimation { from: 0.45; to: 0.95; duration: 1550; easing.type: Easing.InOutSine }
        NumberAnimation { from: 0.95; to: 0.45; duration: 1550; easing.type: Easing.InOutSine }
    }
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
