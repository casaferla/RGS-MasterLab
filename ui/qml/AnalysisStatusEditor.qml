import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// M19/M20/M21 real Product navigation surface. No demo/fixture metrics.
// PO approved authentic development numbers; canonical Gate G and release
// certification remain separately tracked, not falsely claimed here.
Item {
    id: root
    objectName: "analysisStatusEditor"
    property var statusViewModel: null
    property int panelIndex: 0
    readonly property string panelId: panelIndex === 0 ? "M19"
        : panelIndex === 1 ? "M20" : "M21"
    readonly property string panelTitle: panelIndex === 0
        ? "Basic Level Analyzer" : panelIndex === 1
        ? "Basic Tonal & Stereo Analyzer" : "Metrics / Delta"
    readonly property var frame: !statusViewModel ? ({})
        : panelIndex === 0 ? statusViewModel.m19
        : panelIndex === 1 ? statusViewModel.m20 : statusViewModel.m21
    readonly property bool authorized: !!statusViewModel
        && statusViewModel.productionAuthorized === true
    // PO authorized genuine analysis values during development. This is
    // deliberately separate from the still-closed official Gate G channel.
    readonly property var observedReadouts: statusViewModel
        ? statusViewModel.analysisReadouts : ({})
    readonly property string selectedRole: frame && frame.sourceRole
        ? String(frame.sourceRole) : "PREPARED"
    readonly property string lifecycle: frame && frame.privateEvidenceStatus
        ? String(frame.privateEvidenceStatus) : "MISSING"
    readonly property var roleStatuses: statusViewModel && statusViewModel.analysisRoleStatuses
        ? statusViewModel.analysisRoleStatuses : ({})
    readonly property string runningRole: statusViewModel && statusViewModel.runningAnalysisRole
        ? String(statusViewModel.runningAnalysisRole) : ""
    readonly property bool refreshingScope: runningRole.length > 0
        && (panelIndex === 2 || runningRole === selectedRole)
    readonly property bool completeComparison: roleStatuses.PREPARED === "CURRENT"
        && roleStatuses.REFERENCE === "CURRENT" && roleStatuses.PROCESSED === "CURRENT"
    readonly property bool comparisonStale: roleStatuses.PREPARED === "STALE"
        || roleStatuses.REFERENCE === "STALE" || roleStatuses.PROCESSED === "STALE"
    implicitWidth: 0
    implicitHeight: 0

    Rectangle {
        anchors.fill: parent
        color: "#0A1C2D"
        border.color: "#31506B"
        radius: 6
    }

    ColumnLayout {
        anchors.fill: parent
        // Fixed insets eliminate former height-based layout jumps.
        anchors.margins: 8
        spacing: 6

        // DspEditorHost owns M19/M20 source choices in its fixed top-right
        // action slot. M21 is a simultaneous three-column comparison and
        // intentionally has no source-selection affordance. Keep only
        // the truthful status and context here, not a second action row.
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 24
            spacing: 8
            Text {
                objectName: "analysisSourceHeading"
                text: root.panelIndex === 2
                    ? "Δ = REFERENCE − CURRENT"
                    : "CURRENT SCOPE · " + (root.selectedRole === "PREPARED" ? "SOURCE" : root.selectedRole === "GOLD" ? "REFERENCE" : root.selectedRole)
                font.family: "Segoe UI"
                font.pixelSize: 11
                font.bold: true
                color: "#A4BBCB"
            }
            Item { Layout.fillWidth: true }
            StudioButton {
                objectName: "amQaSupplementalMetrics"
                visible: root.panelIndex===2
                text: approvedContent.supplementalMetrics ? "Levels / 1 of 2" : "Dynamics & Stereo / 2 of 2"
                Layout.preferredHeight: 24
                minimumControlWidth: 100
                contentPadding: 8
                onClicked: approvedContent.supplementalMetrics=!approvedContent.supplementalMetrics
            }
            // This explicit data-availability status always occupies the
            // same header row, including at 1184x688. Genuine development
            // data remains distinct from formal numerical Gate G release.
            Text {
                objectName: "analysisVerificationStatus"
                Layout.minimumWidth: 0
                Layout.maximumWidth: 240
                text: root.refreshingScope
                    ? (approvedContent.panelHasData ? "MEASUREMENTS · UPDATING" : "MEASUREMENTS PENDING")
                    : approvedContent.panelHasData
                    ? (root.panelIndex === 2 && !root.completeComparison
                       ? "PARTIAL MEASUREMENTS" : "MEASUREMENTS AVAILABLE")
                    : (root.panelIndex === 2 ? root.comparisonStale : root.lifecycle === "STALE")
                    ? "STALE · REANALYZE"
                    : "NO MEASUREMENTS"
                font.family: "Segoe UI"
                font.pixelSize: 10
                font.bold: true
                color: approvedContent.panelHasData ? "#B6D6CA" : "#F0C87D"
                horizontalAlignment: Text.AlignRight
                elide: Text.ElideRight
                ToolTip.text: root.refreshingScope
                    ? "Analysis is running. Only current values are shown; unavailable cells remain empty."
                    : approvedContent.panelHasData
                    ? (root.panelIndex === 2 && !root.completeComparison
                       ? "Only current role measurements and valid deltas are shown."
                       : "Measured values for the selected audio scope.")
                    : "No current measurements for this scope."
                ToolTip.visible: analysisStateDwell.ready
                ToolTip.delay: 0
                StudioTooltipDwell {
                    id: analysisStateDwell
                    anchors.fill: parent
                }
            }
            Text {
                objectName: "analysisProductAuthorityLabel"
                // The exact owner-thread worker informs this status.
                // Playback is unrelated; NEVER invent progress percentages.
                text: root.runningRole.length > 0
                    ? "ANALYZING " + (root.runningRole === "PREPARED" ? "SOURCE" : root.runningRole)
                    : "ANALYSIS"
                font.family: "Segoe UI"
                font.pixelSize: 10
                color: "#A4BBCB"
            }
        }

        // Approved independent Product visuals are strictly NO-SCROLL.
        // Their responsive layout fits the 1184x688 Product minimum.
        // Keep this editor instance permanently alive.
        AnalysisApprovedContent {
            id: approvedContent
            objectName: "analysisApprovedContent"
            panelIndex: root.panelIndex
            selectedRole: root.selectedRole
            lifecycle: root.refreshingScope ? "PENDING"
                : root.panelIndex === 2 && root.comparisonStale ? "STALE" : root.lifecycle
            observedReadouts: root.observedReadouts
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumWidth: 0
            Layout.minimumHeight: 0
            Layout.preferredHeight: 0
        }
        // Preserve the compatibility object, but not the redundant
        // paragraph already explained by the read-only host/authority badges.
        Item {
            objectName: "analysisEvidenceState"
            visible: false
            Layout.preferredHeight: 0
            Layout.minimumHeight: 0
        }
    }
}
