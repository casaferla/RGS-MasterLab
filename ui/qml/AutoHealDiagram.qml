import QtQuick
import QtQuick.Controls

// Shared presentation shell. The eventual reviewed registry supplies the
// mathematical scene; this shell owns layout and the sole shared phase.
Item {
    id: root
    property string instanceId: ""
    property string diagramId: ""
    property string interventionCode: ""
    property string titleText: ""
    property color accent: "#F4A340"
    property color foreground: "#E6EEF0"
    property real breath: 0.45
    property bool dynamicActive: false
    property bool reviewEligible: false
    property bool reviewPending: false
    property Component diagramScene: null
    signal reviewRequested(string instanceId)
    readonly property real protagonistPhase: dynamicActive && visible ? breath : 0
    readonly property bool compact: width < 500 || height < 250
    readonly property real sceneWidth: scene.width
    readonly property real sceneHeight: scene.height
    readonly property int titlePixelSize: title.font.pixelSize
    readonly property int codePixelSize: code.font.pixelSize
    readonly property bool reviewVisible: trash.visible
    readonly property bool reviewEnabled: trash.enabled
    function requestReview() {
        if (!reviewEligible || reviewPending || !visible || !instanceId) return false
        reviewRequested(instanceId)
        return true
    }
    function verifyGeometry() {
        return scene.width > 0 && scene.height > 0
            && title.width >= 0 && code.width > 0
            && title.x+title.width <= code.x+0.5
            && code.x+code.width <= (trash.visible ? trash.x : width)+0.5
            && scene.y >= header.height
            && scene.y+scene.height <= height+0.5
            && title.font.pixelSize===11 && code.font.pixelSize===10
    }
    clip: true
    Item {
        id: header
        width: parent.width
        height: 26
        Text {
            id: title
            objectName: "autoHealDiagramTitle"
            anchors.left: parent.left
            anchors.leftMargin: 5
            anchors.right: code.left
            anchors.rightMargin: 8
            anchors.verticalCenter: parent.verticalCenter
            text: root.titleText
            elide: Text.ElideRight
            font.pixelSize: 11
            color: root.foreground
        }
        Text {
            id: code
            objectName: "autoHealDiagramCode"
            anchors.right: trash.visible ? trash.left : parent.right
            anchors.rightMargin: 5
            anchors.verticalCenter: parent.verticalCenter
            width: Math.min(implicitWidth,Math.max(1,parent.width*0.40))
            text: root.diagramId+(root.interventionCode ? " · "+root.interventionCode : "")
            elide: Text.ElideRight
            font.pixelSize: 10
            color: root.accent
        }
        StudioButton {
            id: trash
            objectName: "autoHealDiagramReviewTrash"
            anchors.right: parent.right
            anchors.rightMargin: 3
            anchors.verticalCenter: parent.verticalCenter
            width: 24
            height: 24
            minimumControlWidth: 0
            contentPadding: 2
            iconKind: "remove-dsp"
            accentColor: root.accent
            visible: root.reviewEligible
            enabled: visible && !root.reviewPending && root.instanceId.length>0
            Accessible.name: "Reject this intervention instance"
            onClicked: root.requestReview()
        }
    }
    Item {
        id: scene
        objectName: "autoHealDiagramScene"
        anchors.top: header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 5
        anchors.rightMargin: 5
        anchors.bottomMargin: 4
        clip: true
        // Scene component uses native available geometry; no whole-SVG scaling.
        // Explicit context for the future scene adapter.
        Loader {
            id: sceneLoader
            anchors.fill: parent
            sourceComponent: root.diagramScene
            readonly property real protagonistPhase: root.protagonistPhase
            readonly property bool compactLayout: root.compact
        }
    }
}
