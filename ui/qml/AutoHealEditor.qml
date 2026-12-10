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
    color: "#0F1820"
    border.color: borderColor
    radius: 6
    function verifyLayout() {
        return width > 0 && height > 0 && overview.width > 0 && overview.height > 0
            && overview.y + overview.height <= details.y + 0.5
            && !overview.enabled && (!waveformModel || !waveformModel.ready || waveformModel.fullFit)
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 10
        spacing: 6
        RowLayout {
            Layout.fillWidth: true
            Label {
                text: "AUTOHEAL"
                color: editor.accent
                font.pixelSize: 14
                font.weight: Font.DemiBold
                Layout.fillWidth: true
            }
            Label {
                text: "DIAGNOSTICS"
                color: editor.secondary
                font.pixelSize: 10
            }
            StudioButton {
                objectName: "autoHealDockToggle"
                text: editor.detached ? "Dock" : "Undock"
                accentColor: editor.accent
                onClicked: editor.dockToggleRequested()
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
