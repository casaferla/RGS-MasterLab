import QtQuick
import QtQuick.Controls

Item {
    id: root
    objectName: "auditionSourceSelectorPanel"
    property Item previousTabItem
    property Item nextTabItem
    property var targetSwitchHandler: null
    property bool masteringWorkspace: true
    SignalPalette { id: signalPalette }

    // Public roles are not the internal render/transport target identifiers.
    readonly property string currentTarget: String(auditionSelector.activeTarget)
    readonly property bool restoredAvailable: auditionSelector.restoredAvailable === true
    readonly property string sourceTarget: !masteringWorkspace && (auditionSelector.rawAvailable || restoredAvailable)
        ? "RAW" : "PREPARED"
    readonly property bool sourceSelected: masteringWorkspace
        ? currentTarget === "PREPARED" || (currentTarget === "RAW" && !restoredAvailable)
        : currentTarget === "RAW" || (currentTarget === "PREPARED" && !restoredAvailable)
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
        if (target === "RAW") auditionSelector.selectRaw()
        else if (target === "PREPARED") auditionSelector.selectPrepared()
        else if (target === "PROCESSED") auditionSelector.selectProcessed()
        else if (target === "GOLD") auditionSelector.selectGold()
    }
    function verifyWorkspaceTargets() {
        return sourceButton.visible && restoredButton.visible && processedButton.visible && goldButton.visible
            && sourceButton.enabled === (sourceTarget === "RAW" ? auditionSelector.rawAvailable : auditionSelector.preparedAvailable)
            && restoredButton.enabled === (!masteringWorkspace && restoredAvailable)
            && processedButton.enabled === (masteringWorkspace && auditionSelector.processedAvailable)
            && goldButton.enabled === (masteringWorkspace && auditionSelector.goldAvailable)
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
            font.pixelSize: 11
            font.weight: Font.DemiBold
            elide: Text.ElideRight
            text: root.retainedOutsideWorkspace ? "AUDITION: " + root.publicTarget : "AUDITION TARGET"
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
                enabled: root.sourceTarget === "RAW" ? auditionSelector.rawAvailable : auditionSelector.preparedAvailable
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
                enabled: root.masteringWorkspace && auditionSelector.processedAvailable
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
                enabled: root.masteringWorkspace && auditionSelector.goldAvailable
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
