import QtQuick
import QtQuick.Controls

Item {
    id: root
    objectName: "auditionSourceSelectorPanel"

    property Item previousTabItem
    // Main coordinates safe terminal Return before target selection.
    property var targetSwitchHandler: null
    property bool masteringWorkspace: true
    property Item nextTabItem
    readonly property Item firstTarget: masteringWorkspace ? preparedButton : rawButton
    readonly property Item lastTarget: masteringWorkspace ? goldButton : preparedButton
    readonly property string currentTarget: String(auditionSelector.activeTarget)
    readonly property bool retainedOutsideWorkspace: masteringWorkspace
        ? currentTarget === "RAW"
        : currentTarget === "PROCESSED" || currentTarget === "GOLD"

    function verifyWorkspaceTargets() {
        return rawButton.visible === !masteringWorkspace
            && preparedButton.visible
            && processedButton.visible === masteringWorkspace
            && goldButton.visible === masteringWorkspace
            && rawButton.enabled === (!masteringWorkspace && auditionSelector.rawAvailable)
            && preparedButton.enabled === auditionSelector.preparedAvailable
            && firstTarget === (masteringWorkspace ? preparedButton : rawButton)
            && lastTarget === (masteringWorkspace ? goldButton : preparedButton)
    }

    implicitWidth: content.implicitWidth
    implicitHeight: 32

    Row {
        id: content
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8

        Label {
            anchors.verticalCenter: parent.verticalCenter
            color: "#A3A7B6"
            font.family: "Segoe UI"
            font.pixelSize: 11
            font.weight: Font.DemiBold
            text: root.retainedOutsideWorkspace
                ? "AUDITION: " + (root.currentTarget === "GOLD" ? "REFERENCE" : root.currentTarget)
                : "AUDITION TARGET"
            Accessible.description: root.retainedOutsideWorkspace
                ? "Retained audition from the other workspace" : "Choose audition target"
        }

        Row {
            spacing: 2
            StudioButton {
                id: rawButton
                objectName: "auditionRawButton"
                text: "RAW"
                minimumControlWidth: 92
                contentPadding: 10
                visible: !root.masteringWorkspace
                enabled: !root.masteringWorkspace && auditionSelector.rawAvailable
                selected: auditionSelector.activeTarget === "RAW"
                accentColor: "#F4A340"
                onClicked: root.targetSwitchHandler ? root.targetSwitchHandler("RAW") : auditionSelector.selectRaw()
                KeyNavigation.backtab: root.previousTabItem
                KeyNavigation.tab: preparedButton
                Accessible.name: "Audition original native RAW audio"
                Accessible.description: enabled ? (selected ? "Selected" : "Available audition target") : "RAW unavailable"
            }
            StudioButton {
                id: preparedButton
                objectName: "auditionPreparedButton"
                text: "PREPARED"
                minimumControlWidth: 92
                contentPadding: 10
                enabled: auditionSelector.preparedAvailable
                selected: auditionSelector.activeTarget === "PREPARED"
                accentColor: root.masteringWorkspace ? "#00C8FF" : "#F4A340"
                onClicked: root.targetSwitchHandler ? root.targetSwitchHandler("PREPARED") : auditionSelector.selectPrepared()
                KeyNavigation.backtab: root.masteringWorkspace ? root.previousTabItem : rawButton
                KeyNavigation.tab: root.masteringWorkspace ? processedButton : root.nextTabItem
                Accessible.name: "Audition Prepared realization"
                Accessible.description: enabled ? (selected ? "Selected" : "Available audition target") : "Unavailable audition target"
            }
            StudioButton {
                id: processedButton
                objectName: "auditionProcessedButton"
                text: "PROCESSED"
                minimumControlWidth: 98
                contentPadding: 10
                visible: root.masteringWorkspace
                enabled: root.masteringWorkspace && auditionSelector.processedAvailable
                selected: auditionSelector.activeTarget === "PROCESSED"
                accentColor: "#9A73FF"
                onClicked: root.targetSwitchHandler ? root.targetSwitchHandler("PROCESSED") : auditionSelector.selectProcessed()
                KeyNavigation.backtab: preparedButton
                KeyNavigation.tab: goldButton
                Accessible.name: "Audition Processed realization"
                Accessible.description: !root.masteringWorkspace && selected
                    ? "Currently retained audition signal; return to Mastering to select again"
                    : enabled ? (selected ? "Selected" : "Available audition target") : "Unavailable audition target"
            }
            StudioButton {
                id: goldButton
                objectName: "auditionGoldButton"
                text: "REFERENCE"
                tone: "gold"
                minimumControlWidth: 112
                contentPadding: 10
                visible: root.masteringWorkspace
                enabled: root.masteringWorkspace && auditionSelector.goldAvailable
                selected: auditionSelector.activeTarget === "GOLD"
                accentColor: "#F2B632"
                onClicked: root.targetSwitchHandler ? root.targetSwitchHandler("GOLD") : auditionSelector.selectGold()
                KeyNavigation.backtab: processedButton
                KeyNavigation.tab: root.nextTabItem
                Accessible.name: "Audition Reference"
                Accessible.description: !root.masteringWorkspace && selected
                    ? "Currently retained audition signal; return to Mastering to select again"
                    : enabled ? (selected ? "Selected" : "Available audition target") : "Unavailable audition target"
            }
        }
    }

    Label {
        objectName: "activeAuditionTargetLabel"
        visible: false
        text: "Active: " + (auditionSelector.activeTarget === "GOLD"
                            ? "REFERENCE" : auditionSelector.activeTarget)
        Accessible.role: Accessible.StaticText
        Accessible.name: text
    }
}
