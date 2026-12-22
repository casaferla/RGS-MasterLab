import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "AutoHealV2SceneData.js" as SceneData

Rectangle {
    id: editor
    property bool globalHistoryHosted: false
    function historyAvailable(redo) {
        return privateOfflineRoster.visible && privateOfflineRoster.enabled
            && privateOfflineRoster.allowed(redo ? "redo" : "undo","")
    }
    function changeHistory(redo) {
        return privateOfflineRoster.dispatch(privateOfflineRoster.capture(redo ? "redo" : "undo",""))
    }
    property bool detached: false
    property real breath: 0.45
    function insightViewportMetrics() {
        return nativeRibbon.visible ? nativeRibbon.viewportMetrics() : insightTape.viewportMetrics()
    }
    signal dockToggleRequested()
    property var waveformModel: null
    // Optional future native review projection. Empty in current Product.
    property string reviewOwnerKey: ""
    property var reviewHighlight: null
    // Empty until the real native correction owner is activated.
    property var nativeDcReviewSnapshot: null
    signal dcReviewListenRequested(string ownerKey,string revisionKey,string instanceKey)
    signal dcReviewCancelRequested(string ownerKey,string revisionKey,string instanceKey)
    property var auditionSnapshot: null
    // Explicit private injection only; ordinary Product leaves this null.
    property var privateReviewModel: null
    // Draft-only optional laboratory projection, never attached by ordinary Main.
    property var privateOfflineRosterModel: null
    // Both the left category projection and the right cards use this exact roster.
    readonly property bool offlineRosterVisible: privateOfflineRoster.visible
    readonly property bool offlineRosterObservationOnly: privateOfflineRoster.observationOnly
    readonly property var offlineRosterFamilies: offlineRosterVisible ? privateOfflineRoster.families : []
    readonly property string offlineSelectedFamily: offlineRosterVisible ? privateOfflineRoster.filterFamily : ""
    readonly property bool offlineTrashMode: offlineRosterVisible && privateOfflineRoster.trashMode
    function selectOfflineFamily(key) { return privateOfflineRoster.toggleFamilyFilter(key) }
    property string privateRecoveryKey: ""
    readonly property bool privateRecoveryPending: privateRecoveryKey.length > 0
    signal privateRecoveryCloseRequested(string key)
    signal auditionToggleRequested(string ownerKey,string sessionKey,string arm)
    signal auditionAutomaticRequested(string ownerKey,string sessionKey,bool automatic)
    property var dcModel: null
    property var h1Model: null
    // AH-03R read-only diagnostic/context model wired to the ordinary Product
    // by Main.qml. No repair/applied authority; no PCM or project mutation.
    property var diagnosticModel: null
    readonly property var diagnosticProjection: diagnosticModel
        && diagnosticModel.diagnosticProjection ? diagnosticModel.diagnosticProjection : null
    function isArrayLike(value) {
        return value !== null && value !== undefined
            && typeof value === "object"
            && typeof value.length === "number"
            && Number.isInteger(value.length) && value.length >= 0
    }
    readonly property bool diagnosticProjectionLive: {
        const p = diagnosticProjection
        if (!p || p.live !== true || !isArrayLike(p.entries)) return false
        for (let i = 0; i < p.entries.length; ++i) {
            const row = p.entries[i]
            if (row && row.schemaId === editor.selectedInsightKey
                    && row.stage === "observation_started") return true
        }
        return false
    }
    readonly property var diagnosticSchemaIds: {
        if (!diagnosticModel || !isArrayLike(diagnosticModel.diagnosticCatalog))
            return []
        const ids = []
        for (let i = 0; i < diagnosticModel.diagnosticCatalog.length; ++i) {
            const row = diagnosticModel.diagnosticCatalog[i]
            if (row && typeof row.schemaId === "string") ids.push(row.schemaId)
        }
        return ids
    }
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
    function positiveDecimalText(value) {
        if (typeof value !== "string" || value.length === 0) return false
        let nonzero = false
        for (let i = 0; i < value.length; ++i) {
            const c = value.charCodeAt(i)
            if (c < 48 || c > 57) return false
            if (c !== 48) nonzero = true
        }
        return nonzero
    }
    function validProjectionOwner(value) {
        if (typeof value !== "string") return false
        const parts = value.split(":")
        return parts.length === 2 && positiveDecimalText(parts[0])
            && positiveDecimalText(parts[1])
    }
    function validNativeObservation(map, schema, stateCode) {
        if (!map || typeof map !== "object" || map.schemaId !== schema) return false
        if (map.stale === true || map.revoked === true || map.repairApplied === true) return false
        if (stateCode === 1 && map.state !== "observation_pending") return false
        if (stateCode === 2 && map.state !== "observation_ready") return false
        if ((map.interventionCode !== undefined && map.interventionCode !== "")
                || map.diagramId !== schema)
            return false
        return validProjectionOwner(map.ownerKey)
            && positiveDecimalText(map.instanceKey)
            && positiveDecimalText(map.revisionKey)
    }
    function validAppliedDcProjection(map) {
        if (!map || typeof map !== "object" || map.schemaId !== "DC-02") return false
        if (map.stale === true || map.revoked === true || map.state !== "applied"
                || map.stage !== "applied" || map.repairApplied !== true
                || map.diagramId !== "DC-02" || map.interventionCode !== "stored-dc"
                || map.visualKey !== "dc-stored-offset-v2" || map.displayCode !== "DSP")
            return false
        if (reviewOwnerKey.length > 0 && map.ownerKey !== reviewOwnerKey) return false
        if (!validProjectionOwner(map.ownerKey) || !positiveDecimalText(map.instanceKey)
                || !positiveDecimalText(map.revisionKey)) return false
        return isArrayLike(map.parameters) && map.parameters.length > 0
    }
    function validDiagnosticProjection(map) {
        if (!map || typeof map !== "object" || typeof map.schemaId !== "string"
                || map.schemaId.length === 0 || map.diagramId !== map.schemaId)
            return false
        if (map.stale === true || map.revoked === true || map.repairApplied === true)
            return false
        if (map.state !== "observation_ready"
                && map.state !== "diagnostic_hypothesis"
                && map.state !== "diagnostic_simulation"
                && map.state !== "contextual")
            return false
        if (map.diagnosticOnly !== true || map.originKind === "committed_intervention")
            return false
        if (typeof map.interventionCode === "string" && map.interventionCode.length > 0)
            return false
        return validProjectionOwner(map.ownerKey)
            && positiveDecimalText(map.instanceKey)
            && positiveDecimalText(map.revisionKey)
    }
    readonly property var diagnosticInsightProjection: {
        if (!diagnosticModel || !diagnosticModel.diagnosticSnapshot) return null
        const map = diagnosticModel.diagnosticSnapshot
        return validDiagnosticProjection(map) ? map : null
    }
    // Native validated snapshot for the currently selected owner; empty
    // maps, state mismatches or ownership conflicts withhold rather than
    // invent a mapping or fall back to legacy revoked diagrams.
    readonly property var activeInsightProjection: {
        if (diagnosticInsightProjection !== null) return diagnosticInsightProjection
        if (nativeDcReviewSnapshot && validAppliedDcProjection(nativeDcReviewSnapshot))
            return nativeDcReviewSnapshot
        if (insightKey === "DH-01" && h1Model && h1Model.insightSnapshot
                && validNativeObservation(h1Model.insightSnapshot, "DH-01", editor.humInsight))
            return h1Model.insightSnapshot
        if (insightKey === "DC-01" && dcModel && dcModel.insightSnapshot
                && validNativeObservation(dcModel.insightSnapshot, "DC-01", editor.dcInsight))
            return dcModel.insightSnapshot
        return null
    }
    readonly property bool hasNativeModels: !!dcModel || !!h1Model || !!diagnosticModel
    readonly property string selectedInsightKey: activeInsightProjection
        && typeof activeInsightProjection.schemaId === "string"
        && activeInsightProjection.schemaId.length > 0
        ? activeInsightProjection.schemaId
        : (diagnosticModel && typeof diagnosticModel.diagnosticSchemaId === "string"
            && diagnosticModel.diagnosticSchemaId.length > 0
            ? diagnosticModel.diagnosticSchemaId : insightKey)
    readonly property string appliedDcSummary: {
        if (!nativeRibbon.nativeDcCurrent || !nativeDcReviewSnapshot) return ""
        const text = nativeDcReviewSnapshot.parametersText
        return typeof text === "string" && text.length > 0
            ? " · DC-02 · " + text : " · DC-02"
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
            && !rawOverviewWaveform.enabled && (!waveformModel || !waveformModel.ready || waveformModel.fullFit)
            && (nativeRibbon.visible ? nativeRibbon.width>0 && nativeRibbon.height>0 : insightTape.verifyLayout())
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
            enabled: editor.offlineRosterVisible
            clip: true
            WaveformItem {
                id: rawOverviewWaveform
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
            Item {
                anchors.fill: parent
                anchors.margins: 5
                visible: editor.offlineRosterVisible && !!editor.waveformModel && editor.waveformModel.ready && editor.waveformModel.fullFit
                Repeater {
                    model: editor.offlineRosterVisible ? privateOfflineRoster.rows : []
                    delegate: Rectangle {
                        required property var modelData
                        readonly property bool current: privateOfflineRoster.selectedRow !== null && privateOfflineRoster.selectedRow.key === modelData.key
                        visible: Number.isFinite(modelData.beginFraction) && Number.isFinite(modelData.endFraction)
                        x: Math.min(parent.width-3, Math.max(0,modelData.beginFraction*parent.width))
                        width: Math.min(parent.width-x,Math.max(3,(modelData.endFraction-modelData.beginFraction)*parent.width))
                        y: modelData.channel*parent.height/Math.max(1,modelData.channels)
                        height: parent.height/Math.max(1,modelData.channels)
                        color: Qt.alpha("#EAF4FF",current ? 0.39 : 0.20)
                        border.color: current ? "#FFFFFF" : "#101D32"
                        border.width: current ? 2 : 1
                        z: current ? 1 : 0
                    }
                }
                MouseArea {
                    anchors.fill: parent
                    z: 2
                    onClicked: function(mouse) {
                        if (width > 0 && height > 0)
                            privateOfflineRoster.selectObservationAt(mouse.x/width,mouse.y/height,2/width)
                    }
                }
            }
            AutoHealOverviewHighlight {
                objectName: "autoHealOverviewHighlight"
                anchors.fill: parent
                anchors.margins: 5
                accent: editor.accent
                ownerKey: editor.reviewOwnerKey
                selection: editor.nativeDcReviewSnapshot
                    ? (nativeRibbon.nativeDcCurrent ? editor.nativeDcReviewSnapshot : null)
                    : editor.reviewHighlight
                fullSourceReady: !!editor.waveformModel && editor.waveformModel.ready
                    && editor.waveformModel.fullFit && editor.waveformModel.canNavigate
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
                        text: nativeRibbon.visible ? "APPLIED INTERVENTION" : editor.offlineTrashMode ? "MATH INSIGHT · BIN" : "MATH INSIGHT"
                        color: editor.secondary
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                    RowLayout {
                        id: diagnosticControls
                        objectName: "autoHealDiagnosticControls"
                        visible: !!editor.diagnosticModel && !nativeRibbon.visible
                            && !editor.offlineRosterVisible
                        Layout.fillWidth: true
                        Layout.preferredHeight: visible ? 24 : 0
                        spacing: 4
                        ComboBox {
                            id: diagnosticSchemaSelector
                            objectName: "autoHealDiagnosticSchemaSelector"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 24
                            model: editor.diagnosticSchemaIds
                            currentIndex: {
                                const ids = editor.diagnosticSchemaIds
                                const selected = editor.diagnosticModel
                                    && editor.diagnosticModel.diagnosticSchemaId
                                    ? editor.diagnosticModel.diagnosticSchemaId : ""
                                const idx = ids.indexOf(selected)
                                return idx >= 0 ? idx : 0
                            }
                            onActivated: function(index) {
                                if (editor.diagnosticModel && index >= 0
                                        && index < editor.diagnosticSchemaIds.length)
                                    editor.diagnosticModel.selectSchema(
                                        editor.diagnosticSchemaIds[index])
                            }
                            Accessible.name: "Math Insight diagnostic schema"
                        }
                        StudioButton {
                            objectName: "autoHealDiagnosticRun"
                            Layout.preferredHeight: 24
                            Layout.preferredWidth: 54
                            text: editor.diagnosticModel && editor.diagnosticModel.busy
                                ? "Cancel" : "Run"
                            enabled: !!editor.diagnosticModel
                                && (editor.diagnosticModel.busy
                                    ? editor.diagnosticModel.canCancel
                                    : editor.diagnosticSchemaIds.length > 0)
                            onClicked: {
                                if (!editor.diagnosticModel) return
                                if (editor.diagnosticModel.busy) editor.diagnosticModel.cancel()
                                else editor.diagnosticModel.runSelected()
                            }
                            Accessible.name: "Run selected read-only Math Insight diagnostic"
                        }
                    }
                    Label {
                        objectName: "autoHealMathInsightStatus"
                        Layout.fillWidth: true
                        visible: !nativeRibbon.visible && !editor.offlineRosterVisible
                        text: editor.diagnosticModel
                            && typeof editor.diagnosticModel.statusText === "string"
                            && editor.diagnosticModel.statusText.length > 0
                            ? editor.diagnosticModel.statusText
                            : (editor.insightKey === "DH-01"
                                ? (editor.insightState === 1 ? "HUM · ANALYSIS" : "HUM · OBSERVATION")
                                : editor.insightKey === "DC-01"
                                    ? (editor.insightState === 1 ? "DC · ANALYSIS" : "DC · OBSERVATION")
                                    : "Unavailable")
                        color: editor.insightState === 1 ? editor.accent : editor.secondary
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                    Item {
                        objectName: "autoHealMathInsightProjectionHost"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        Layout.minimumHeight: 18
                        clip: true
                        MathInsightTape {
                            id: insightTape
                            anchors.fill: parent
                            visible: !nativeRibbon.visible && !editor.offlineRosterVisible
                            breath: editor.breath
                            primaryKey: editor.selectedInsightKey
                            contextAvailable: editor.showDcContext
                            projection: editor.activeInsightProjection
                            nativeRequired: editor.hasNativeModels
                            // Real running diagnostic worker drives the sole
                            // shared phase; historical results stay static.
                            dynamicActive: editor.diagnosticProjectionLive
                                || (!!editor.diagnosticModel
                                    && editor.diagnosticModel.busy === true)
                            accent: editor.accent
                            secondary: editor.secondary
                        }
                        ListView {
                            id: observationRibbon
                            anchors.fill: parent
                            visible: editor.offlineRosterVisible && !nativeRibbon.visible
                            orientation: ListView.Horizontal
                            spacing: 5
                            clip: true
                            model: privateOfflineRoster.rows
                            WheelHandler {
                                target: null
                                onWheel: function(event) {
                                    const delta = event.angleDelta.x || event.angleDelta.y
                                    observationRibbon.contentX = Math.max(0, Math.min(
                                        Math.max(0, observationRibbon.contentWidth-observationRibbon.width),
                                        observationRibbon.contentX-delta))
                                    event.accepted = true
                                }
                            }
                            currentIndex: privateOfflineRoster.selectedIndex
                            onCurrentIndexChanged: if (visible && currentIndex >= 0) positionViewAtIndex(currentIndex,ListView.Contain)
                            delegate: Rectangle {
                                required property var modelData
                                required property int index
                                width: Math.max(116,observationRibbon.width*0.68)
                                height: observationRibbon.height
                                radius: 4
                                clip: true
                                color: ListView.isCurrentItem ? "#1A324A" : "#101D27"
                                border.color: ListView.isCurrentItem ? editor.accent : editor.borderColor
                                Column {
                                    anchors.fill: parent
                                    anchors.margins: 5
                                    spacing: 3
                                    Item {
                                        id: offlineInsightAsset
                                        objectName: "autoHealOfflineInsightAsset"
                                        readonly property bool hasDynamicSchema: SceneData.has(modelData.insightSchemaId)
                                        readonly property bool hasLegacyAsset: typeof modelData.insightAsset === "string"
                                            && modelData.insightAsset.length > 0
                                        readonly property var schemaRecord: SceneData.schema(modelData.insightSchemaId)
                                        width: parent.width
                                        visible: hasDynamicSchema || hasLegacyAsset
                                        height: visible ? Math.min(140, Math.max(20,
                                            Math.min(width*168/413, Math.max(20, observationRibbon.height*0.42)))) : 0
                                        clip: true
                                        Accessible.name: visible
                                            ? (modelData.insightSchemaId + " observation diagram") : ""
                                        AutoHealDiagram {
                                            anchors.fill: parent
                                            visible: offlineInsightAsset.hasDynamicSchema
                                            diagramId: modelData.insightSchemaId
                                            titleText: offlineInsightAsset.schemaRecord
                                                ? offlineInsightAsset.schemaRecord.title : ""
                                            codeText: offlineInsightAsset.schemaRecord
                                                ? offlineInsightAsset.schemaRecord.code : ""
                                            breath: editor.breath
                                            dynamicActive: false
                                            reducedMotion: false
                                            reviewEligible: false
                                        }
                                        Image {
                                            anchors.fill: parent
                                            visible: !offlineInsightAsset.hasDynamicSchema
                                                && offlineInsightAsset.hasLegacyAsset
                                            source: visible ? modelData.insightAsset : ""
                                            fillMode: Image.PreserveAspectFit
                                            clip: true
                                        }
                                    }
                                    Text { width: parent.width; text: modelData.family + " · " + modelData.draft; color: editor.accent; elide: Text.ElideRight; font.pixelSize: 11 }
                                    Text { width: parent.width; text: modelData.detail; color: editor.foreground; wrapMode: Text.Wrap; maximumLineCount: 6; elide: Text.ElideRight; font.pixelSize: 10 }
                                }
                                MouseArea {
                                    anchors.fill: parent
                                    property var gesture: null
                                    property real startX: 0
                                    property real startY: 0
                                    onPressed: function(mouse) {
                                        startX = mouse.x; startY = mouse.y
                                        gesture = privateOfflineRoster.capture(editor.offlineTrashMode ? "restore" : "swipe",modelData.key)
                                    }
                                    onCanceled: gesture = null
                                    onReleased: function(mouse) {
                                        const dx = mouse.x-startX, dy = mouse.y-startY
                                        const g = gesture; gesture = null
                                        if (Math.abs(dy) >= 36 && Math.abs(dy)>1.5*Math.abs(dx))
                                            privateOfflineRoster.dispatch(g)
                                        else if (Math.abs(dx)<8 && Math.abs(dy)<8)
                                            privateOfflineRoster.selectedIndex = index
                                    }
                                }
                            }
                            ScrollBar.horizontal: ScrollBar { policy: ScrollBar.AsNeeded }
                        }
                        AutoHealEventRibbon {
                            id: nativeRibbon
                            objectName: "autoHealNativeDcRibbon"
                            anchors.fill: parent
                            visible: pageCount>0
                            useNativeDcSnapshot: true
                            nativeDcSnapshot: editor.nativeDcReviewSnapshot
                            auditionOwnerKey: editor.reviewOwnerKey
                            auditionSelection: editor.nativeDcReviewSnapshot
                            accent: editor.accent
                            breath: editor.breath
                            onAuditionRequested: function(ownerKey,revisionKey,instanceKey) {
                                editor.dcReviewListenRequested(ownerKey,revisionKey,instanceKey)
                            }
                            onAuditionCancelRequested: function(ownerKey,revisionKey,instanceKey) {
                                editor.dcReviewCancelRequested(ownerKey,revisionKey,instanceKey)
                            }
                        }
                    }
                }
            }
        }
        Label {
            text: editor.privateRecoveryPending ? "PRIVATE REVIEW · RETIREMENT REQUIRED"
                : privateReview.visible ? "INTERVENTION A/B · PRIVATE REVIEW"
                : pairedSelector.valid ? "INTERVENTION A/B · MAIN TRANSPORT"
                : privateOfflineRoster.visible ? (privateOfflineRoster.observationOnly
                    ? "OFFLINE NUMERICAL OBSERVATIONS · NO REPAIR" : "OFFLINE INTERVENTION DRAFTS · LAB ONLY")
                : nativeRibbon.nativeDcCurrent
                    ? "VERIFIED APPLIED INTERVENTION" + editor.appliedDcSummary
                : "No verified intervention regions to display"
            objectName: "autoHealAppliedSummary"
            color: editor.secondary
            font.pixelSize: 10
            elide: Text.ElideRight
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
            AutoHealAuditionSelector {
                id: pairedSelector
                objectName: "autoHealNativeAuditionSelector"
                anchors.fill: parent
                anchors.margins: 5
                accent: editor.accent
                nativeSnapshot: editor.auditionSnapshot
                visible: valid && !privateReview.visible && !editor.privateRecoveryPending
                onToggleRequested: function(ownerKey,sessionKey,requestedArm) {
                    editor.auditionToggleRequested(ownerKey,sessionKey,requestedArm)
                }
                onAutomaticRequested: function(ownerKey,sessionKey,automatic) {
                    editor.auditionAutomaticRequested(ownerKey,sessionKey,automatic)
                }
            }
            AutoHealPrivateReview {
                id: privateReview
                objectName: "autoHealPrivateReview"
                anchors.fill: parent
                anchors.margins: 5
                reviewModel: editor.privateReviewModel
                accent: editor.accent
                foreground: editor.foreground
                secondary: editor.secondary
                visible: attached && !editor.privateRecoveryPending
                enabled: visible
            }
            ColumnLayout {
                objectName: "autoHealPrivateRecovery"
                anchors.fill: parent
                anchors.margins: 5
                spacing: 4
                visible: editor.privateRecoveryPending
                Label {
                    Layout.fillWidth: true
                    text: "Review unavailable. Transport ownership retained."
                    color: editor.foreground
                    font.pixelSize: 11
                    wrapMode: Text.WordWrap
                }
                StudioButton {
                    objectName: "autoHealPrivateRecoveryClose"
                    text: "Retry close"
                    accentColor: editor.accent
                    minimumControlWidth: 100
                    property string capturedKey: ""
                    onPressed: capturedKey = editor.privateRecoveryKey
                    onCanceled: capturedKey = ""
                    onClicked: {
                        const key = capturedKey
                        capturedKey = ""
                        if (key.length > 0 && key === editor.privateRecoveryKey)
                            editor.privateRecoveryCloseRequested(key)
                    }
                    Accessible.name: "Retry exact private review retirement"
                }
            }
            AutoHealPrivateOfflineRoster {
                id: privateOfflineRoster
                objectName: "autoHealPrivateOfflineRoster"
                anchors.fill: parent
                anchors.margins: 5
                rosterModel: editor.privateOfflineRosterModel
                globalHistoryHosted: editor.globalHistoryHosted
                presentationDetached: editor.detached
                dcDiagnosticState: editor.dcInsight
                accent: editor.accent
                foreground: editor.foreground
                secondary: editor.secondary
                visible: available && !pairedSelector.visible && !privateReview.visible && !editor.privateRecoveryPending
                enabled: visible
            }
            ScrollView {
                id: observationScroll
                visible: !pairedSelector.visible && !privateReview.visible && !privateOfflineRoster.visible && !editor.privateRecoveryPending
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
