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
    // Typed read-only owner projections, never status-text parsing.
    readonly property int dcInsight: dcModel && dcModel.insightState !== undefined ? dcModel.insightState : 0
    readonly property int humInsight: h1Model && h1Model.insightState !== undefined ? h1Model.insightState : 0
    // Active work takes precedence. If both observations remain current,
    // HUM is the initial diagnostic focus, not a claim of recency.
    // Conflicting pending owners withhold rather than invent a sequence.
    readonly property string insightKey: dcInsight === 1 && humInsight === 1 ? ""
        : humInsight === 1 ? "DH-01" : dcInsight === 1 ? "DC-01"
        : humInsight === 2 ? "DH-01" : dcInsight === 2 ? "DC-01" : ""
    readonly property int insightState: insightKey === "DH-01" ? humInsight
        : insightKey === "DC-01" ? dcInsight : 0
    // O1's causal ambiguity is a contextual interpretation limit,
    // not a second executed step, a detected defect or a repair.
    readonly property bool showDcContext: insightKey === "DC-01" && insightState === 2
    // Canonical wide SVGs are 780x270. Only stack when both can be
    // rendered at sufficient scale; otherwise give each a full viewport.
    readonly property bool compactDcInsight: showDcContext
        && Math.min((insightPanel.width - 10) / 780,
                    (insightPanel.height - 64) * 0.45 / 270) < 0.8
    property bool contextPage: false
    onInsightKeyChanged: contextPage = false
    onInsightStateChanged: contextPage = false
    readonly property bool compactContextPage: compactDcInsight && contextPage
    function selectDcContextPage(context) {
        if (!compactDcInsight) return false
        contextPage = context
        return true
    }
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
            && diagnosticRow.y + diagnosticRow.height <= details.y + 0.5
            && insightPanel.width > 0 && insightPanel.height > 0
            && overview.x + overview.width <= insightPanel.x + 0.5
            && (editor.insightKey.length > 0 || insightImage.source.toString().length === 0)
            && !overview.enabled && (!waveformModel || !waveformModel.ready || waveformModel.fullFit)
            && (!editor.compactDcInsight || (insightPageTabs.visible && !dcContext.visible
                && primaryInsight.height > 0 && insightImage.width <= insightPanel.width))
            && (!dcContext.visible || (primaryInsight.height >= dcContext.height - 1
                && primaryInsight.y + primaryInsight.height <= dcContext.y + 0.5
                && dcContext.y + dcContext.height <= insightPanel.height - 4))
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
        RowLayout {
            id: diagnosticRow
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 65
            spacing: 8
        Rectangle {
            id: overview
            objectName: "autoHealStaticWaveform"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 70
            Layout.preferredWidth: 160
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
            Rectangle {
                id: insightPanel
                objectName: "autoHealMathInsightPanel"
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 90
                Layout.preferredWidth: 240
                Layout.minimumHeight: 65
                color: editor.panelColor
                border.color: editor.borderColor
                radius: 4
                clip: true
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 5
                    spacing: 2
                    Label {
                        Layout.fillWidth: true
                        text: "MATH INSIGHT"
                        color: editor.secondary
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                    Label {
                        objectName: "autoHealMathInsightStatus"
                        Layout.fillWidth: true
                        text: editor.insightKey === "DH-01"
                            ? (editor.insightState === 1 ? "HUM · ANALYSIS" : "HUM · OBSERVATION")
                            : editor.insightKey === "DC-01"
                                ? (editor.insightState === 1 ? "DC · ANALYSIS" : "DC · OBSERVATION")
                                : "Unavailable"
                        color: editor.insightState === 1 ? editor.accent : editor.secondary
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                    RowLayout {
                        id: insightPageTabs
                        objectName: "autoHealMathInsightPageTabs"
                        Layout.fillWidth: true
                        visible: editor.compactDcInsight
                        spacing: 4
                        StudioButton {
                            objectName: "autoHealInsightMeasurementPage"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 26
                            minimumControlWidth: 0
                            contentPadding: 4
                            text: "MEASUREMENT"
                            selected: !editor.contextPage
                            selectedFamilyAccent: true
                            accentColor: editor.accent
                            onClicked: editor.selectDcContextPage(false)
                            Accessible.name: "DC measurement conceptual diagram"
                        }
                        StudioButton {
                            objectName: "autoHealInsightInterpretationPage"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 26
                            minimumControlWidth: 0
                            contentPadding: 4
                            text: "INTERPRETATION"
                            selected: editor.contextPage
                            selectedFamilyAccent: true
                            accentColor: editor.accent
                            onClicked: editor.selectDcContextPage(true)
                            Accessible.name: "DC interpretation limit conceptual diagram"
                        }
                    }
                    Item {
                        id: primaryInsight
                        objectName: "autoHealMathInsightViewport"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 18
                        Image {
                            id: insightImage
                            objectName: "autoHealMathInsightDiagram"
                            anchors.fill: parent
                            fillMode: Image.PreserveAspectFit
                            source: editor.compactContextPage ? "../resources/autoheal/v1.5/DC-03-compact.svg"
                                : editor.insightKey === "DH-01" ? "../resources/autoheal/v1.5/DH-01.svg"
                                : editor.insightKey === "DC-01" ? "../resources/autoheal/v1.5/DC-01.svg" : ""
                            visible: editor.insightKey.length > 0 && status === Image.Ready
                            Accessible.name: editor.compactContextPage
                                ? "Conceptual causal ambiguity of measured DC mean"
                                : editor.insightKey === "DH-01"
                                ? "Conceptual Hann-weighted diagnostic projection"
                                : "Conceptual arithmetic mean per channel"
                        }
                        Label {
                            anchors.centerIn: parent
                            width: parent.width
                            visible: !insightImage.visible
                            text: editor.insightKey.length > 0 ? "Diagram unavailable" : "No current mathematical operation"
                            color: editor.secondary
                            font.pixelSize: 10
                            wrapMode: Text.WordWrap
                            horizontalAlignment: Text.AlignHCenter
                        }
                    }
                    ColumnLayout {
                        id: dcContext
                        objectName: "autoHealMathInsightContext"
                        visible: editor.showDcContext && !editor.compactDcInsight && insightImage.visible
                        Layout.fillWidth: true
                        // Reserve the majority of the usable height for the
                        // actual operation; SVG implicit size must not dominate.
                        readonly property int allocatedHeight: Math.floor(Math.max(0, insightPanel.height - 46) * 0.45)
                        Layout.minimumHeight: allocatedHeight
                        Layout.preferredHeight: allocatedHeight
                        Layout.maximumHeight: allocatedHeight
                        Layout.fillHeight: false
                        spacing: 2
                        Label {
                            Layout.fillWidth: true
                            text: "CONTEXT · INTERPRETATION LIMIT"
                            color: editor.secondary
                            font.pixelSize: 9
                            elide: Text.ElideRight
                        }
                        Image {
                            objectName: "autoHealMathInsightContextDiagram"
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.minimumHeight: 0
                            Layout.preferredHeight: 0
                            fillMode: Image.PreserveAspectFit
                            source: editor.showDcContext && !editor.compactDcInsight ? "../resources/autoheal/v1.5/DC-03.svg" : ""
                            visible: status === Image.Ready
                            Accessible.name: "Conceptual causal ambiguity of measured DC mean"
                        }
                    }
                }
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
