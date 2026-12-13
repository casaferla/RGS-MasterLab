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
    readonly property int pageCount: pages.count
    readonly property string currentId: selectedId
    property string exitingId: ""
    property real exitProgress: 0
    property bool animateDisplacement: false
    property bool resetting: false
    property bool initialized: false
    Component.onCompleted: initialized=true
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
        if (!root.visible || instanceId!==selectedId || expelling
                || flick.moving || scroll.running)
            return removeInstance(instanceId,false)
        exitingId=instanceId
        exitProgress=0
        exitAnimation.start()
        return true
    }
    onVisibleChanged: if (!visible && expelling) finishExit()
    onSelectedIdChanged: {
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
        easing.type: Easing.InCubic
        onFinished: root.finishExit()
    }
    ColumnLayout {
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
                    y: leaving ? -height*root.exitProgress : 0
                    opacity: leaving ? 1-root.exitProgress : 1
                    // Renderer placeholder: no mathematical content or fake
                    // intervention. v2 assets enter via a later verified registry.
                    Label {
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.margins: 5
                        text: titleText
                        font.pixelSize: 11
                        color: "#E6EEF0"
                    }
                    Label {
                        anchors.right: parent.right
                        anchors.top: parent.top
                        anchors.margins: 5
                        text: diagramId
                        font.pixelSize: 10
                        color: root.accent
                    }
                    Rectangle {
                        anchors.centerIn: parent
                        width: 14; height: 14; radius: 7
                        color: root.accent
                        opacity: parent.dynamicActive ? root.breath : 0.25
                    }
                }
            }
        }
        RowLayout {
            visible: pages.count>1
            Layout.fillWidth: true
            Layout.preferredHeight: 24
            StudioButton {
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
                text: (root.indexOf(root.selectedId)+1)+" / "+pages.count
                color: "#8A97A3"
                font.pixelSize: 10
            }
            Item { Layout.fillWidth: true }
            StudioButton {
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
