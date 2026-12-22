import QtQuick
import QtQuick.Controls
import "AutoHealV2SceneData.js" as SceneData

// Shared presentation shell. The reviewed v2 registry supplies the dynamic
// layered scene; this shell owns layout, plate chrome and the sole shared phase.
Item {
    id: root
    property string instanceId: ""
    property string diagramId: ""
    property string interventionCode: ""
    property string titleText: ""
    property string codeText: ""
    property string diagramState: ""
    // Native presentation capability, never inferred from diagramId alone.
    property string visualKey: ""
    property string displayCode: ""
    readonly property bool appliedDc02: visualKey==="dc-stored-offset-v2"
        && diagramId==="DC-02" && interventionCode==="stored-dc" && displayCode==="DSP" && instanceId.length>0
    readonly property bool approvedBodyReady: appliedDc02 && sceneLoader.item!==null && sceneLoader.item.ready===true
    readonly property bool hasDynamicV2Scene: SceneData.has(diagramId)
        && sceneLoader.item !== null && sceneLoader.item.hasSchema === true
    readonly property var sceneItem: sceneLoader.item
    property color accent: "#F4A340"
    property color foreground: "#E5EDF5"
    // Semantic colors are independent of module identity and authority.
    readonly property color signalColor: "#67CFFF"
    readonly property color analysisColor: "#FFB54D"
    readonly property color verifiedColor: "#66E5AD"
    readonly property color defectColor: "#FF657C"
    readonly property color hypothesisColor: "#B49BFA"
    readonly property color contextColor: "#8194A8"
    property bool reducedMotion: false
    // Existing AH clock ranges 0.45..0.95. Normalize, without a second oscillator.
    readonly property real glowOpacity: dynamicActive && visible
        ? (reducedMotion ? 0.12 : 0.12+0.88*Math.max(0,Math.min(1,(breath-0.45)/0.50))) : 0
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
            && code.x+code.width <= width-36+0.5
            && scene.x === 10 && scene.y === 40
            && scene.y+scene.height <= height+0.5
            && title.font.pixelSize===16 && code.font.pixelSize===10
    }
    clip: true
    // Fixed v2.0 plate chrome: immutable gradient, border and header divider.
    // The body remains a separate dynamic vector scene without duplicate frame.
    Rectangle {
        id: plateBackground
        objectName: "autoHealDiagramBackground"
        anchors.fill: parent
        radius: 7
        border.color: "#354653"
        border.width: 1
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#17232D" }
            GradientStop { position: 1.0; color: "#0C131B" }
        }
    }
    Item {
        id: header
        width: parent.width
        height: 40
        Text {
            id: title
            objectName: "autoHealDiagramTitle"
            anchors.left: parent.left
            anchors.leftMargin: 12
            anchors.right: code.left
            anchors.rightMargin: 8
            y: 21-baselineOffset
            text: root.titleText
            elide: Text.ElideRight
            font.family: "Segoe UI"
            font.weight: Font.DemiBold
            font.pixelSize: 16
            color: root.foreground
        }
        Text {
            id: code
            objectName: "autoHealDiagramCode"
            anchors.right: parent.right
            anchors.rightMargin: 36
            y: 21-baselineOffset
            width: Math.min(implicitWidth,Math.max(1,parent.width*0.40))
            text: root.codeText.length > 0 ? root.codeText
                : root.appliedDc02 ? root.diagramId + " · " + root.displayCode
                : root.interventionCode ? root.diagramId + " · " + root.interventionCode
                : SceneData.has(root.diagramId) ? SceneData.schema(root.diagramId).code
                : root.diagramId
            elide: Text.ElideRight
            font.family: "Segoe UI"
            font.pixelSize: 10
            color: "#A3B4C4"
        }
        StudioRemoveButton {
            id: trash
            objectName: "autoHealDiagramReviewTrash"
            anchors.right: parent.right
            anchors.rightMargin: 6
            y: 3
            width: 24
            height: 24
            padding: 0
            hoverEnabled: true
            visible: root.reviewEligible
            enabled: visible && !root.reviewPending && root.instanceId.length>0
            Accessible.name: "Reject this intervention instance"
            onClicked: root.requestReview()
        }
        Rectangle {
            objectName: "autoHealDiagramDivider"
            x: 12
            y: 30
            width: Math.max(0, parent.width - 24)
            height: 1
            color: "#354653"
        }
    }
    Item {
        id: scene
        objectName: "autoHealDiagramScene"
        anchors.top: header.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 10
        anchors.rightMargin: 10
        anchors.bottomMargin: 10
        clip: true
        // Scene component uses native available geometry; no whole-SVG scaling.
        // Explicit context for the future scene adapter.
        Loader {
            id: sceneLoader
            anchors.fill: parent
            sourceComponent: root.diagramScene ? root.diagramScene
                : root.appliedDc02 ? dc02Scene
                : SceneData.has(root.diagramId) ? v2Scene : null
            readonly property real protagonistPhase: root.protagonistPhase
            readonly property bool compactLayout: root.compact
            readonly property real focusGlowOpacity: root.glowOpacity
        }
        // Already applied DC is a static historical scene; do not
        // animate a committed correction or assert an executing worker.
        Component { id: dc02Scene; AutoHealDc02Scene {} }
        // All 80 reviewed v2 schemas render dynamically from their verified
        // vector layers. Glow B opens only for a real active visible entry.
        Component {
            id: v2Scene
            AutoHealV2Scene {
                objectName: "autoHealDiagramV2Scene"
                schemaId: root.diagramId
                diagramState: root.diagramState
                active: root.dynamicActive && root.visible
                reducedMotion: root.reducedMotion
                glowOpacity: root.glowOpacity
            }
        }
    }
}
