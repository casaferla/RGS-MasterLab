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
    property alias firstTarget: preparedButton
    property alias lastTarget: goldButton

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
            text: "AUDITION TARGET"
        }

        Row {
            spacing: 2
            StudioButton {
                id: preparedButton
                objectName: "auditionPreparedButton"
                text: "PREPARED"
                minimumControlWidth: 92
                contentPadding: 10
                enabled: auditionSelector.preparedAvailable
                selected: auditionSelector.activeTarget === "PREPARED"
                accentColor: "#00C8FF"
                onClicked: root.targetSwitchHandler ? root.targetSwitchHandler("PREPARED") : auditionSelector.selectPrepared()
                KeyNavigation.backtab: root.previousTabItem
                KeyNavigation.tab: processedButton
                Accessible.name: "Audition Prepared realization"
                Accessible.description: enabled ? (selected ? "Selected" : "Available audition target") : "Unavailable audition target"
            }
            StudioButton {
                id: processedButton
                objectName: "auditionProcessedButton"
                text: "PROCESSED"
                minimumControlWidth: 98
                contentPadding: 10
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
