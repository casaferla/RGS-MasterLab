import QtQuick

// Presentation only: no MouseArea, TapHandler, key action or toggle.
// State must be supplied by an authenticated owner in future integration.
// Default inactive, no mock or diagnostic result mapped to applied.
Item {
    id: root
    property string glyph: ""
    property string label: ""
    property string fullName: label
    property color moduleTint: "#83B5DA"
    property string activity: "inactive"
    readonly property bool processing: activity === "processing"
    readonly property bool applied: activity === "applied"
    readonly property real diameter: Math.max(0, Math.min(width-8,height-19))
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
    Item {
        id: face
        width: root.diameter
        height: width
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 3
        Repeater {
            model: 3
            Rectangle {
                required property int index
                anchors.centerIn: parent
                width: face.width + (index+1)*3
                height: width
                radius: width/2
                color: "transparent"
                border.width: 1
                border.color: root.moduleTint
                visible: root.processing || root.applied
                opacity: (root.processing ? root.breath : 0.38) * (0.25-index*0.06)
            }
        }
        Rectangle {
            anchors.fill: parent
            radius: width/2
            border.width: 1
            border.color: root.processing || root.applied ? root.moduleTint : "#46505C"
            gradient: Gradient {
                GradientStop { position: 0; color: "#39434F" }
                GradientStop { position: 0.40; color: "#232B35" }
                GradientStop { position: 1; color: "#171C23" }
            }
        }
        Rectangle {
            anchors.centerIn: parent
            width: parent.width-5
            height: width
            radius: width/2
            color: "transparent"
            border.width: 1
            border.color: "#65707B"
            opacity: 0.20
        }
        StudioIcon {
            anchors.centerIn: parent
            width: face.width*0.58
            height: width
            kind: root.glyph
            strokeColor: root.processing || root.applied ? root.moduleTint : "#79838E"
            fillColor: strokeColor
            strokeWidth: 1.1
            glowEnabled: root.processing
            opacity: root.processing ? 0.8+0.2*root.breath : root.applied ? 0.82 : 0.65
        }
    }
    Text {
        anchors.top: face.bottom
        anchors.topMargin: 5
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width
        text: root.label
        color: root.processing || root.applied ? root.moduleTint : "#9AA4B0"
        font.pixelSize: 8
        font.weight: Font.Medium
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
    }
}
