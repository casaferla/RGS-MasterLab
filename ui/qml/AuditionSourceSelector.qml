import QtQuick
import QtQuick.Controls

Item {
    id: root
    objectName: "auditionSourceSelectorPanel"
    property Item previousTabItem
    property Item nextTabItem
    property var targetSwitchHandler: null
    property bool masteringWorkspace: true
    property var selectorModel: auditionSelector
    SignalPalette { id: signalPalette }

    // Public roles are not the internal render/transport target identifiers.
    readonly property string currentTarget: String(root.selectorModel.activeTarget)
    readonly property bool restoredAvailable: root.selectorModel.restoredAvailable === true
    readonly property string sourceTarget: !masteringWorkspace && (root.selectorModel.rawAvailable || restoredAvailable)
        ? "RAW" : "PREPARED"
    readonly property bool sourceSelected: (sourceTarget === "RAW" ? root.selectorModel.rawAvailable : root.selectorModel.preparedAvailable) && (masteringWorkspace
        ? currentTarget === "PREPARED" || (currentTarget === "RAW" && !restoredAvailable)
        : currentTarget === "RAW" || (currentTarget === "PREPARED" && !restoredAvailable))
    readonly property bool restoredSelected: !masteringWorkspace && restoredAvailable && currentTarget === "PREPARED"
    readonly property bool retainedOutsideWorkspace: masteringWorkspace
        ? currentTarget === "RAW" && restoredAvailable
        : currentTarget === "PROCESSED" || currentTarget === "GOLD"
    readonly property string publicTarget: currentTarget === "GOLD" ? "REFERENCE"
        : currentTarget === "PROCESSED" ? "PROCESSED"
        : currentTarget === "RAW" ? (masteringWorkspace && restoredAvailable ? "ORIGINAL SOURCE" : "SOURCE")
        : currentTarget === "PREPARED" ? (restoredSelected ? "RESTORED" : "SOURCE") : currentTarget
    readonly property Item firstTarget: sourceButton
    readonly property Item lastTarget: masteringWorkspace ? goldButton : restoredButton

    function choose(target) {
        if (targetSwitchHandler) return targetSwitchHandler(target)
        if (target === "RAW") root.selectorModel.selectRaw()
        else if (target === "PREPARED") root.selectorModel.selectPrepared()
        else if (target === "PROCESSED") root.selectorModel.selectProcessed()
        else if (target === "GOLD") root.selectorModel.selectGold()
    }
    function verifyWorkspaceTargets() {
        return sourceButton.visible && restoredButton.visible && processedButton.visible && goldButton.visible
            && sourceButton.enabled === (sourceTarget === "RAW" ? root.selectorModel.rawAvailable : root.selectorModel.preparedAvailable)
            && restoredButton.enabled === (!masteringWorkspace && restoredAvailable)
            && processedButton.enabled === (masteringWorkspace && root.selectorModel.processedAvailable)
            && goldButton.enabled === (masteringWorkspace && root.selectorModel.goldAvailable)
            && sourceButton.width === restoredButton.width && restoredButton.width === processedButton.width
            && processedButton.width === goldButton.width
            && Math.abs(restoredButton.x-sourceButton.x-sourceButton.width-2)<0.5
            && Math.abs(processedButton.x-restoredButton.x-restoredButton.width-2)<0.5
            && Math.abs(goldButton.x-processedButton.x-processedButton.width-2)<0.5
    }
    implicitWidth: content.implicitWidth
    function geometryWitness() {
        return JSON.stringify({width:width,implicitWidth:implicitWidth,rowWidth:content.width,source:sourceButton.x,restored:restoredButton.x,processed:processedButton.x,reference:goldButton.x,buttonWidth:sourceButton.width,valid:verifyWorkspaceTargets()})
    }
    implicitHeight: 32
    Row {
        id: content
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8
        Label {
            width: 100
            anchors.verticalCenter: parent.verticalCenter
            color: root.retainedOutsideWorkspace && root.currentTarget === "GOLD" ? signalPalette.reference : "#A3A7B6"
            font.family: "Segoe UI"
            font.weight: Font.DemiBold
            elide: Text.ElideRight
            objectName: "auditionRoleHeading"
            text: root.retainedOutsideWorkspace ? "AUDITION\n" + root.publicTarget : "AUDITION TARGET"
            font.pixelSize: root.retainedOutsideWorkspace ? 10 : 11
            ToolTip.text: root.retainedOutsideWorkspace ? "Retained audition: " + root.publicTarget : "Choose audition target"
            ToolTip.visible: roleDwell.ready
            ToolTip.delay: 0
            StudioTooltipDwell { id: roleDwell; anchors.fill: parent }
            Accessible.description: root.retainedOutsideWorkspace ? "Retained audition: " + root.publicTarget : "Choose audition target"
        }
        Row {
            spacing: 2
            StudioButton {
                id: sourceButton
                objectName: "auditionSourceButton"
                text: "SOURCE"
                width: 86
                contentPadding: 8
                emphasizeSelectedText: false
                selectedFamilyAccent: true
                enabled: root.sourceTarget === "RAW" ? root.selectorModel.rawAvailable : root.selectorModel.preparedAvailable
                selected: root.sourceSelected
                accentColor: root.masteringWorkspace ? signalPalette.source : signalPalette.restored
                onClicked: root.choose(root.sourceTarget)
                KeyNavigation.backtab: root.previousTabItem
                KeyNavigation.tab: restoredButton
                Accessible.name: root.masteringWorkspace ? "Audition current mastering source" : "Audition original source"
            }
            StudioButton {
                id: restoredButton
                objectName: "auditionRestoredButton"
                text: "RESTORED"
                width: 86
                contentPadding: 8
                emphasizeSelectedText: false
                selectedFamilyAccent: true
                enabled: !root.masteringWorkspace && root.restoredAvailable
                selected: root.restoredSelected
                accentColor: signalPalette.restored
                onClicked: root.choose("PREPARED")
                KeyNavigation.backtab: sourceButton
                KeyNavigation.tab: processedButton
                Accessible.name: "Audition applied restoration"
                Accessible.description: enabled ? "Applied restoration available" : "No applied restoration or already the mastering source"
            }
            StudioButton {
                id: processedButton
                objectName: "auditionProcessedButton"
                text: "PROCESSED"
                width: 86
                contentPadding: 8
                emphasizeSelectedText: false
                selectedFamilyAccent: true
                enabled: root.masteringWorkspace && root.selectorModel.processedAvailable
                selected: root.masteringWorkspace && root.currentTarget === "PROCESSED"
                accentColor: signalPalette.processed
                onClicked: root.choose("PROCESSED")
                KeyNavigation.backtab: restoredButton
                KeyNavigation.tab: goldButton
                Accessible.name: "Audition processed realization"
            }
            StudioButton {
                id: goldButton
                objectName: "auditionGoldButton"
                text: "REFERENCE"
                width: 86
                contentPadding: 8
                emphasizeSelectedText: false
                selectedFamilyAccent: true
                enabled: root.masteringWorkspace && root.selectorModel.goldAvailable
                selected: root.masteringWorkspace && root.currentTarget === "GOLD"
                accentColor: signalPalette.reference
                useSignalLabelColor: true
                signalLabelColor: selected ? signalPalette.referenceBright : signalPalette.reference
                onClicked: root.choose("GOLD")
                KeyNavigation.backtab: processedButton
                KeyNavigation.tab: root.nextTabItem
                Accessible.name: "Audition Reference"
            }
        }
    }
    Label {
        objectName: "activeAuditionTargetLabel"
        visible: false
        text: "Active: " + root.publicTarget
        Accessible.role: Accessible.StaticText
        Accessible.name: text
    }
}
