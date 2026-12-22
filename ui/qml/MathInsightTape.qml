import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    property real breath: 0.45
    // Actual layout readout; projected alternative uses the same fixed
    // navigation allocation, not an invented observation or motor event.
    function viewportMetrics() {
        const navBudget = navigation.Layout.preferredHeight + tapeLayout.spacing
        const without = flick.height + (navigation.visible ? navBudget : 0)
        return JSON.stringify({ width: flick.width, height: flick.height,
            navigation: navigation.visible, withoutNavigationHeight: without,
            withNavigationHeight: without-navBudget, navigationBudget: navBudget })
    }
    property string primaryKey: ""
    property bool contextAvailable: false
    property color accent: "#F4A340"
    property color secondary: "#8A97A3"
    readonly property int pageCount: primaryKey.length === 0 ? 0 : (contextAvailable ? 2 : 1)
    property int currentPage: 0
    property bool initialized: false
    readonly property string currentKey: pageCount === 0 ? "" : (contextAvailable && currentPage === 0 ? "DC-03" : primaryKey)
    function goToPage(index, animate) {
        const next = Math.max(0, Math.min(pageCount - 1, index))
        currentPage = next
        scrollAnimation.stop()
        flick.cancelFlick()
        const target = next * flick.width
        if (animate && Math.abs(flick.contentX-target)>0.5) {
            scrollAnimation.from = flick.contentX
            scrollAnimation.to = target
            scrollAnimation.start()
        } else flick.contentX = target
    }
    function resetTape() {
        if (initialized) goToPage(0, false)
    }
    onPrimaryKeyChanged: resetTape()
    onContextAvailableChanged: resetTape()
    Component.onCompleted: { initialized = true; resetTape() }
    function verifyLayout() {
        return flick.width > 0 && flick.height > 0
            && currentPage >= 0 && currentPage < Math.max(1,pageCount)
            && Math.abs(primary.width-flick.width)<0.5
            && Math.abs(context.width-flick.width)<0.5
            && navigation.visible === (pageCount > 1)
    }

    ColumnLayout {
        id: tapeLayout
        anchors.fill: parent
        spacing: 2
        Flickable {
            id: flick
            objectName: "autoHealMathInsightViewport"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 18
            clip: true
            flickableDirection: Flickable.HorizontalFlick
            boundsBehavior: Flickable.StopAtBounds
            contentWidth: Math.max(1,root.pageCount)*width
            contentHeight: height
            interactive: root.pageCount > 1
            onWidthChanged: {
                if (root.initialized) root.goToPage(root.currentPage,false)
            }
            onDragStarted: scrollAnimation.stop()
            onMovementEnded: {
                if (width > 0 && !scrollAnimation.running)
                    root.goToPage(Math.round(contentX/width),true)
            }
            NumberAnimation {
                id: scrollAnimation
                target: flick
                property: "contentX"
                duration: 180
                easing.type: Easing.OutCubic
            }
            WheelHandler {
                target: null
                enabled: root.pageCount > 1
                onWheel: function(event) {
                    const d = event.angleDelta.x !== 0 ? event.angleDelta.x : event.angleDelta.y
                    if (d !== 0) root.goToPage(root.currentPage+(d<0?1:-1),true)
                    event.accepted = true
                }
            }
            // Stable native witness object names. A new interpretation enters
            // from the left; the existing measurement slides to the right.
            Image {
                id: primary
                objectName: "autoHealMathInsightDiagram"
                property real slot: root.contextAvailable ? 1 : 0
                Behavior on slot {
                    enabled: root.initialized && root.contextAvailable
                    NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
                }
                x: slot*flick.width
                width: flick.width
                height: flick.height
                fillMode: Image.PreserveAspectFit
                source: root.primaryKey === "DH-01" ? "../resources/autoheal/v1.5/DH-01.svg"
                    : root.primaryKey === "DC-01" ? "../resources/autoheal/v1.5/DC-01.svg" : ""
                visible: root.primaryKey.length > 0 && status === Image.Ready
                Accessible.name: root.primaryKey === "DH-01" ? "Conceptual Hann-weighted diagnostic projection" : "Conceptual arithmetic mean per channel"
            }
            Item {
                id: context
                objectName: "autoHealMathInsightContext"
                property real slot: root.contextAvailable ? 0 : -1
                Behavior on slot {
                    enabled: root.initialized && root.contextAvailable
                    NumberAnimation { duration: 200; easing.type: Easing.OutCubic }
                }
                x: slot*flick.width
                width: flick.width
                height: flick.height
                visible: root.contextAvailable
                Image {
                    id: contextImage
                    objectName: "autoHealMathInsightContextDiagram"
                    anchors.fill: parent
                    fillMode: Image.PreserveAspectFit
                    source: !root.contextAvailable ? "" : Math.min(width/780,height/270)>=0.8
                        ? "../resources/autoheal/v1.5/DC-03.svg"
                        : "../resources/autoheal/v1.5/DC-03-compact.svg"
                    visible: status === Image.Ready
                    Accessible.name: "Conceptual causal ambiguity of measured DC mean"
                }
            }
            Label {
                anchors.centerIn: parent
                width: flick.width
                visible: root.pageCount === 0 || (!primary.visible && !context.visible)
                text: root.pageCount === 0 ? "No current mathematical operation" : "Diagram unavailable"
                color: root.secondary
                font.pixelSize: 10
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
            }
        }
        RowLayout {
            id: navigation
            objectName: "autoHealMathInsightNavigation"
            Layout.fillWidth: true
            Layout.preferredHeight: 24
            visible: root.pageCount > 1
            spacing: 6
            StudioButton {
                objectName: "autoHealInsightPrevious"
                text: "‹"
                Layout.preferredWidth: 26
                Layout.preferredHeight: 24
                minimumControlWidth: 0
                contentPadding: 2
                enabled: root.currentPage > 0
                accentColor: root.accent
                onClicked: root.goToPage(root.currentPage-1,true)
                Accessible.name: "Newer conceptual diagram"
            }
            Item { Layout.fillWidth: true }
            Repeater {
                model: root.pageCount
                delegate: StudioButton {
                    required property int index
                    text: index === root.currentPage ? "●" : "○"
                    Layout.preferredWidth: 24
                    Layout.preferredHeight: 24
                    minimumControlWidth: 0
                    contentPadding: 2
                    selected: index === root.currentPage
                    selectedFamilyAccent: true
                    accentColor: root.accent
                    onClicked: root.goToPage(index,true)
                    Accessible.name: "Conceptual diagram " + (index+1)
                }
            }
            Label {
                text: root.currentKey + " · " + (root.currentPage+1) + "/" + root.pageCount
                color: root.secondary
                font.pixelSize: 9
            }
            Item { Layout.fillWidth: true }
            StudioButton {
                objectName: "autoHealInsightNext"
                text: "›"
                Layout.preferredWidth: 26
                Layout.preferredHeight: 24
                minimumControlWidth: 0
                contentPadding: 2
                enabled: root.currentPage+1 < root.pageCount
                accentColor: root.accent
                onClicked: root.goToPage(root.currentPage+1,true)
                Accessible.name: "Older conceptual diagram"
            }
        }
    }
}
