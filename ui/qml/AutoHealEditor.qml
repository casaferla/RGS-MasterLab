import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: editor
    property bool detached: false
    signal dockToggleRequested()
    property var waveformModel: null
    property var dcModel: null
    property var h1Model: null
    property color accent: "#F4A340"
    property color foreground: "#E6EEF0"
    property color secondary: "#8A97A3"
    property color panelColor: "#081218"
    property color borderColor: "#2A3947"
    // Same editor shell, fixed header and utility slots as Mastering.
    // The top rule and dock icon use the Restore workspace accent.
    color: "#0F2236"
    border.color: "#27465F"
    border.width: 1
    radius: 8
    gradient: Gradient {
        GradientStop { position: 0.0; color: "#17324D" }
        GradientStop { position: 1.0; color: "#0C1A2A" }
    }
    Rectangle {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 1
        height: 2
        color: editor.accent
    }
    function verifyLayout() {
        return width > 0 && height > 0 && overview.width > 0 && overview.height > 0
            && overview.y + overview.height <= details.y + 0.5
            && !overview.enabled && (!waveformModel || !waveformModel.ready || waveformModel.fullFit)
            && header.height === 40 && utility.width === 44 && utility.height === 40
            && dockIcon.width === 18 && dockIcon.height === 18
            && dockIcon.kind === (editor.detached ? "dock" : "undock")
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 8
        RowLayout {
            id: header
            objectName: "autoHealHeaderRegion"
            Layout.fillWidth: true
            Layout.minimumHeight: 40
            Layout.preferredHeight: 40
            Layout.maximumHeight: 40
            spacing: 12
            // Match DspEditorHost utility square exactly; unsupported
            // Reset/Open/Save slots stay empty, not inert fake actions.
            Item {
                id: utility
                objectName: "autoHealHeaderUtility"
                Layout.preferredWidth: 44
                Layout.minimumWidth: 44
                Layout.maximumWidth: 44
                Layout.preferredHeight: 40
                Layout.minimumHeight: 40
                Layout.maximumHeight: 40
                Row {
                    anchors.top: parent.top
                    anchors.left: parent.left
                    anchors.leftMargin: 1
                    spacing: 2
                    Item {
                        width: 19
                        height: 19
                        StudioIcon {
                            id: dockIcon
                            objectName: "autoHealDockToggleIcon"
                            anchors.centerIn: parent
                            width: 18
                            height: 18
                            kind: editor.detached ? "dock" : "undock"
                            strokeColor: editor.accent
                            strokeWidth: 1.85
                        }
                        MouseArea {
                            objectName: "autoHealDockToggle"
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            hoverEnabled: true
                            onClicked: editor.dockToggleRequested()
                            Accessible.name: editor.detached
                                ? "Dock AutoHeal into workspace"
                                : "Undock AutoHeal to native window"
                        }
                        StudioTooltipDwell {
                            id: dockActionDwell
                            anchors.fill: parent
                        }
                        ToolTip.text: editor.detached ? "Dock this module" : "Undock this module"
                        ToolTip.visible: dockActionDwell.ready
                        ToolTip.delay: 0
                    }
                }
            }
            ColumnLayout {
                spacing: 1
                Text {
                    objectName: "autoHealModuleTitle"
                    text: "AutoHeal"
                    color: "#F5F8FC"
                    font.family: "Segoe UI"
                    font.pixelSize: 18
                    font.weight: Font.DemiBold
                }
                Text {
                    text: "Restore"
                    color: "#A1B5C9"
                    font.family: "Segoe UI"
                    font.pixelSize: 11
                }
            }
            Item { Layout.fillWidth: true }
            Label {
                text: "DIAGNOSTICS"
                color: editor.secondary
                font.pixelSize: 10
            }
        }
        Label {
            text: "SOURCE OVERVIEW · FULL TRACK"
            color: editor.secondary
            font.pixelSize: 10
            Layout.fillWidth: true
        }
        Rectangle {
            id: overview
            objectName: "autoHealStaticWaveform"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 65
            color: editor.panelColor
            border.color: editor.borderColor
            radius: 4
            enabled: false
            clip: true
            WaveformItem {
                anchors.fill: parent
                anchors.margins: 5
                presentation: editor.waveformModel
                waveformColor: editor.accent
                zeroLineColor: "#29414F"
                playheadColor: "transparent"
                durationFrames: 0
                enabled: false
                activeFocusOnTab: false
            }
            Label {
                anchors.centerIn: parent
                width: parent.width - 12
                visible: !editor.waveformModel || !editor.waveformModel.ready
                text: editor.waveformModel ? editor.waveformModel.statusText : "Source overview unavailable"
                color: editor.secondary
                wrapMode: Text.WordWrap
                horizontalAlignment: Text.AlignHCenter
                font.pixelSize: 11
            }
        }
        Label {
            text: "No verified intervention regions to display"
            color: editor.secondary
            font.pixelSize: 10
            Layout.fillWidth: true
        }
        Rectangle {
            id: details
            objectName: "autoHealObservationDetails"
            Layout.fillWidth: true
            Layout.preferredHeight: 82
            color: editor.panelColor
            border.color: editor.borderColor
            radius: 4
            ScrollView {
                id: observationScroll
                anchors.fill: parent
                anchors.margins: 5
                contentWidth: availableWidth
                clip: true
                Column {
                    width: observationScroll.availableWidth
                    spacing: 3
                    Label {
                        width: parent.width
                        text: editor.dcModel ? editor.dcModel.statusText : "DC: unavailable"
                        color: editor.foreground
                        font.pixelSize: 11
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        width: parent.width
                        visible: text.length > 0
                        text: editor.dcModel ? editor.dcModel.measurementText : ""
                        color: editor.secondary
                        font.pixelSize: 10
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        width: parent.width
                        text: editor.h1Model ? editor.h1Model.statusText : "Dehum: diagnostic not enabled"
                        color: editor.foreground
                        font.pixelSize: 11
                        wrapMode: Text.WordWrap
                    }
                    Label {
                        width: parent.width
                        visible: text.length > 0
                        text: editor.h1Model ? editor.h1Model.measurementText : ""
                        color: editor.secondary
                        font.pixelSize: 10
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }
}
