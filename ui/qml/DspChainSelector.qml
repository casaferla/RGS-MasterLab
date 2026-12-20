import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    objectName: "dspChainSelector"

    implicitWidth: 180
    implicitHeight: 300

    property bool globalHistoryHosted: false
    property var adapterModel: null
    property var autoMatchModel: null
    property real breathingPhase: 0.72
    readonly property var evaluatingDspTypes: autoMatchModel && autoMatchModel.evaluatingDspTypes !== undefined
        ? autoMatchModel.evaluatingDspTypes : []
    // Main installs one Product-backed native preset controller. A
    // standalone QML preview has no file mutation affordance.
    property var presetController: typeof dspPresetController !== "undefined"
        ? dspPresetController : null
    property int selectedIndex: adapterModel ? adapterModel.selectedIndex : 0
    property var gainViewModel: null
    property var eqViewModel: null
    // Optional shared Main coordinator; focuses a detached editor instead of
    // accidentally creating another one or silently swapping its content.
    property var moduleActivationHandler: null
    // Shared workspace accent; dialog material stays dark and legible in
    // both AM and RP while the active workspace supplies the accent.
    property color dialogAccentColor: "#00C8FF"
    readonly property color dialogSurfaceColor: "#0F1820"
    readonly property color dialogRaisedColor: "#13222F"
    readonly property color dialogTextColor: "#E6EEF0"
    readonly property color dialogSecondaryTextColor: "#8A97A3"
    // Delegate lifecycle invalidates all original-index row handles.
    property int rowGeneration: 0
    // QML method calls do not provide dependency notifications. The model
    // owns the current removal capability and announces every owner change.
    property int removalCapabilityGeneration: 0
    Connections {
        target: root.adapterModel
        ignoreUnknownSignals: true
        function onChanged() { root.removalCapabilityGeneration += 1 }
        function onOrdinaryRemovalAvailabilityChanged() { root.removalCapabilityGeneration += 1 }
    }

    readonly property bool resetChainVisible: !!root.adapterModel
        && typeof root.adapterModel.canResetOrdinaryChain === "function"
        && root.adapterModel.workflowContext === "Mastering"
    readonly property bool resetChainAvailable: resetChainVisible
        && removalCapabilityGeneration >= 0
        && (!root.autoMatchModel || (!root.autoMatchModel.busy && !root.autoMatchModel.canAdopt))
        && root.adapterModel.canResetOrdinaryChain()
    readonly property bool resetHistory: !!root.adapterModel && removalCapabilityGeneration >= 0
        && typeof root.adapterModel.ordinaryHistoryIsReset === "function"
        && root.adapterModel.ordinaryHistoryIsReset()

    function openResetChainConfirmation() {
        if (!resetChainAvailable) return
        const owner = root.adapterModel
        const token = owner.prepareOrdinaryChainReset()
        if (!token || token.length === 0) return
        resetChainConfirmation.confirmationOwner = owner
        resetChainConfirmation.token = token
        resetChainConfirmation.open()
    }

    Dialog {
        id: resetChainConfirmation
        objectName: "dspChainResetConfirmation"
        property var confirmationOwner: null
        property string token: ""
        title: qsTr("Reset DSP Chain")
        modal: true
        width: 380
        padding: 14
        anchors.centerIn: Overlay.overlay
        background: Rectangle {
            color: root.dialogSurfaceColor
            border.color: Qt.alpha(root.dialogAccentColor, 0.72)
            border.width: 1
            radius: 7
        }
        header: Rectangle {
            implicitHeight: 36
            color: root.dialogRaisedColor
            Label {
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.leftMargin: 14
                text: qsTr("RESET DSP CHAIN")
                color: root.dialogAccentColor
                font.family: "Segoe UI"
                font.pixelSize: 11
                font.weight: Font.DemiBold
            }
        }
        contentItem: Label {
            objectName: "dspChainResetDialogMessage"
            text: qsTr("Restore the ordinary DSP settings to their defaults? Module order and identities are retained. The protected limiter and services are unchanged. You can Undo or Redo this reset.")
            color: root.dialogTextColor
            font.family: "Segoe UI"
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            StudioButton {
                objectName: "dspChainResetCancelButton"
                text: qsTr("Cancel")
                tone: "secondary"
                accentColor: root.dialogAccentColor
                minimumControlWidth: 88
                onClicked: resetChainConfirmation.reject()
            }
            StudioButton {
                objectName: "dspChainResetConfirmButton"
                text: qsTr("Reset")
                tone: "primary"
                accentColor: root.dialogAccentColor
                minimumControlWidth: 88
                enabled: root.resetChainAvailable
                onClicked: resetChainConfirmation.accept()
            }
        }
        onRejected: {
            if (confirmationOwner && token.length > 0) confirmationOwner.cancelOrdinaryChainReset(token)
            token = ""
            confirmationOwner = null
        }
        onAccepted: {
            const owner = confirmationOwner
            const confirmedToken = token
            token = ""
            confirmationOwner = null
            Qt.callLater(function() {
                if (!owner) return
                if (root.adapterModel !== owner) owner.cancelOrdinaryChainReset(confirmedToken)
                else owner.requestResetOrdinaryChain(confirmedToken)
            })
        }
    }

    Dialog {
        id: removeModuleConfirmation
        objectName: "dspChainRemoveConfirmation"
        property string targetInstanceId: ""
        property string targetName: ""
        modal: true
        title: qsTr("Remove DSP module")
        width: 380
        padding: 14
        anchors.centerIn: Overlay.overlay
        background: Rectangle {
            objectName: "dspChainRemoveDialogBackground"
            color: root.dialogSurfaceColor
            border.color: Qt.alpha(root.dialogAccentColor, 0.72)
            border.width: 1
            radius: 7
        }
        header: Rectangle {
            objectName: "dspChainRemoveDialogHeader"
            implicitHeight: 36
            color: root.dialogRaisedColor
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 8
                Rectangle {
                    objectName: "dspChainRemoveDialogAccentRule"
                    Layout.preferredWidth: 3
                    Layout.preferredHeight: 18
                    radius: 1
                    color: root.dialogAccentColor
                }
                Label {
                    text: qsTr("REMOVE DSP MODULE")
                    color: root.dialogAccentColor
                    font.family: "Segoe UI"
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                }
            }
        }
        contentItem: Label {
            objectName: "dspChainRemoveDialogMessage"
            text: qsTr("Remove %1 from the DSP chain? Its settings will be removed. You can undo the last removal from the DSP CHAIN context menu.")
                .arg(removeModuleConfirmation.targetName)
            color: root.dialogTextColor
            font.family: "Segoe UI"
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }
        footer: RowLayout {
            objectName: "dspChainRemoveDialogActions"
            spacing: 8
            Item { Layout.fillWidth: true }
            StudioButton {
                objectName: "dspRemoveCancelButton"
                text: qsTr("Cancel")
                tone: "secondary"
                accentColor: root.dialogAccentColor
                minimumControlWidth: 88
                contentPadding: 12
                onClicked: removeModuleConfirmation.reject()
            }
            StudioButton {
                objectName: "dspRemoveConfirmButton"
                text: qsTr("Remove")
                tone: "primary"
                accentColor: root.dialogAccentColor
                minimumControlWidth: 88
                contentPadding: 12
                onClicked: removeModuleConfirmation.accept()
            }
        }
        onAccepted: {
            const id = targetInstanceId
            Qt.callLater(function() {
                if (root.adapterModel) root.adapterModel.requestRemoveOrdinaryModule(id)
            })
        }
    }

    Dialog {
        id: removalError
        objectName: "dspChainRemovalError"
        property string reason: ""
        modal: true
        title: qsTr("DSP removal unavailable")
        width: 380
        padding: 14
        anchors.centerIn: Overlay.overlay
        background: Rectangle {
            objectName: "dspChainRemovalErrorBackground"
            color: root.dialogSurfaceColor
            border.color: Qt.alpha(root.dialogAccentColor, 0.72)
            border.width: 1
            radius: 7
        }
        header: Rectangle {
            objectName: "dspChainRemovalErrorHeader"
            implicitHeight: 36
            color: root.dialogRaisedColor
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 8
                Rectangle {
                    Layout.preferredWidth: 3
                    Layout.preferredHeight: 18
                    radius: 1
                    color: root.dialogAccentColor
                }
                Label {
                    text: removalError.title.toUpperCase()
                    color: root.dialogAccentColor
                    font.family: "Segoe UI"
                    font.pixelSize: 11
                    font.weight: Font.DemiBold
                }
            }
        }
        contentItem: Label {
            objectName: "dspChainRemovalErrorMessage"
            text: removalError.reason
            color: root.dialogTextColor
            font.family: "Segoe UI"
            font.pixelSize: 12
            wrapMode: Text.WordWrap
        }
        footer: RowLayout {
            objectName: "dspChainRemovalErrorActions"
            Item { Layout.fillWidth: true }
            StudioButton {
                objectName: "dspRemovalErrorOkButton"
                text: qsTr("OK")
                tone: "primary"
                accentColor: root.dialogAccentColor
                minimumControlWidth: 88
                contentPadding: 12
                onClicked: removalError.accept()
            }
        }
    }
    Connections {
        target: root.adapterModel
        ignoreUnknownSignals: true
        function onOrdinaryRemovalRejected(reason) {
            removalError.title = qsTr("DSP removal unavailable")
            removalError.reason = reason
            removalError.open()
        }
        function onOrdinaryResetRejected(reason) {
            removalError.title = qsTr("DSP chain reset unavailable")
            removalError.reason = reason
            removalError.open()
        }
    }

    Menu {
        id: topologyHistoryMenu
        MenuItem {
            objectName: "dspChainResetMenuAction"
            visible: root.resetChainVisible
            enabled: root.resetChainAvailable
            text: qsTr("Reset DSP Chain")
            onTriggered: root.openResetChainConfirmation()
        }
        MenuSeparator { visible: root.resetChainVisible }
        MenuItem {
            visible: !root.globalHistoryHosted
            text: root.resetHistory ? "Undo DSP chain reset" : "Undo DSP removal"
            enabled: !!root.adapterModel && typeof root.adapterModel.canChangeOrdinaryRemovalHistory === "function"
                && root.removalCapabilityGeneration >= 0 && root.adapterModel.canChangeOrdinaryRemovalHistory(false)
            onTriggered: Qt.callLater(function() { root.adapterModel.requestChangeOrdinaryRemovalHistory(false) })
        }
        MenuItem {
            visible: !root.globalHistoryHosted
            text: root.resetHistory ? "Redo DSP chain reset" : "Redo DSP removal"
            enabled: !!root.adapterModel && typeof root.adapterModel.canChangeOrdinaryRemovalHistory === "function"
                && root.removalCapabilityGeneration >= 0 && root.adapterModel.canChangeOrdinaryRemovalHistory(true)
            onTriggered: Qt.callLater(function() { root.adapterModel.requestChangeOrdinaryRemovalHistory(true) })
        }
    }

    // Fit the fixed-width chain row without truncating semantic words.
    // Diagnostic/ownership detail stays in the stationary-hover tooltip;
    // this is presentation only and never changes the real M17 state.
    function readableState(moduleAdapter) {
        if (!moduleAdapter) return ""
        const state = moduleAdapter.stateText || ""
        if (moduleAdapter.editorContentKey !== "TRUE_PEAK_LIMITER")
            return moduleAdapter.bypassSupported && moduleAdapter.bypass
                ? "Bypass · " + state : state
        if (state.startsWith("NEEDS PREPARATION")) return "Needs render"
        if (state.startsWith("READY")) return "Ready · Preview"
        if (state.startsWith("ERROR")) return "Error · Bypass"
        if (state.startsWith("ACTIVE")) return "Limiter active"
        if (state.startsWith("Preparing ·"))
            return "Rendering ·" + state.slice("Preparing ·".length)
        if (state.startsWith("Preparing") || state.startsWith("RENDERING"))
            return "Rendering Master"
        if (state.startsWith("BYPASS")) return "Meter · Bypass"
        return state
    }

    // Compact ONLY removable ordinary rows; retain the full state in
    // stateHint and do not alter any primary/terminal/service label.
    function compactOrdinaryState(moduleAdapter) {
        if (!moduleAdapter) return ""
        let state = moduleAdapter.stateText || ""
        const bypass = moduleAdapter.bypassSupported && moduleAdapter.bypass
        if (state === "Manual Edit") state = "Manual"
        else if (state === "Flat Default") state = "Flat · Default"
        else if (state === "Width 100% Default") state = "Width 100%"
        else if (/^[+-]?[0-9.]+ dB (Manual|Default)$/.test(state))
            state = state.replace(/ (Manual|Default)$/, "")
        if (bypass && state !== "Bypass") state = "Bypass · " + state
        return state
    }

    // Preserve immutable M17 DSP identity. Explain the distinction between
    // ON intent and an authenticated, audible post-limiter installation in
    // the existing stationary-hover tooltip; do not overload the narrow row.
    function stateHint(moduleAdapter) {
        if (!moduleAdapter) return ""
        const state = moduleAdapter.stateText || ""
        if (moduleAdapter.editorContentKey !== "TRUE_PEAK_LIMITER")
            return moduleAdapter.bypassSupported && moduleAdapter.bypass
                ? "Processing bypassed · " + state : state
        if (state.startsWith("Preparing") || state.startsWith("RENDERING"))
            return "Rendering Master · Elapsed render time, not a countdown. "
                + "The current Meter still observes MANUAL PROCESSED audio; "
                + "Ceiling is not yet applied to what you hear."
        if (state.startsWith("ACTIVE"))
            return state + " · Limiter output installed. Live TP "
                + "comes from verified post-limiter audio when available."
        if (state.startsWith("BYPASS"))
            return state + " · Meter observes MANUAL PROCESSED audio; "
                + "no Limiter processing is applied."
        return state
    }

    // Shape identifies the individual module; tint conveys its family.
    // Fixed 16px slot in the space recovered from the old 28px BYP badge;
    // never resized or hidden with bypass / scrolling / DPI.
    function moduleIconKind(moduleAdapter) {
        if(!moduleAdapter)return ""
        // MBEQ shares PEQ's editor, not its module identity or pictogram.
        if(moduleAdapter.typeId === "rgsml.dsp.multiband-eq")
            return "module-multiband-eq"
        switch(moduleAdapter.editorContentKey) {
        case "INPUT_GAIN": return "module-gain"
        case "PARAMETRIC_EQ": return "module-eq"
        case "DYNAMIC_EQ": return "module-dynamic-eq"
        case "TRANSIENT_SHAPER": return "module-transient-shaper"
        case "COMPRESSOR": return "module-compressor"
        case "STEREO_MS": return "module-stereo"
        case "TRUE_PEAK_METER": return "module-peak-meter"
        case "TRUE_PEAK_LIMITER": return "module-limiter"
        case "STREAMING_TRUE_PEAK_LIMITER": return "module-streaming-true-peak-limiter"
        case "M19_ANALYSIS": return "analysis-levels"
        case "M20_ANALYSIS": return "analysis-spectrum"
        case "M21_ANALYSIS": return "analysis-delta"
        case "MASTER_MONITOR": return "module-headphones"
        default: return ""
        }
    }

    function moduleIconColor(moduleAdapter) {
        if(!moduleAdapter)return "#6683A1"
        // Color denotes the frozen family, not current bypass intent.
        // M16's pre-existing cyan meter accent and M17's bypass/active
        // title colors stay unchanged; only their pictograms use family hues.
        if(moduleAdapter.editorContentKey === "TRUE_PEAK_METER")
            return "#6683A1"  // ANALYSIS / METERING
        if(moduleAdapter.editorContentKey === "TRUE_PEAK_LIMITER"
            || moduleAdapter.editorContentKey === "STREAMING_TRUE_PEAK_LIMITER")
            return "#C4774A"  // DYNAMICS
        if(moduleAdapter.editorContentKey === "MASTER_MONITOR")
            return "#718092"  // WORKFLOW / UTILITY
        return moduleAdapter.familyAccent
    }

    // A SINGLE vertical list is authoritative for processing DSPs,
    // analysis M16, terminal M17 and workflow utility MONITOR. One model
    // index is one adapter identity; no separate Finalization fixed dock.
    readonly property var chainModules: adapterModel ? adapterModel.modules : []
    function rowAt(idx) {
        if(idx<0 ||idx>=root.chainModules.length)return null
        return rowRepeater.itemAt(idx)
    }
    function ensureRowVisible(idx) {
        // Selection can precede QtQuick layout polish or delegate creation.
        Qt.callLater(function() {
            const row=root.rowAt(idx)
            const flick=chainScrollView.contentItem
            if(!row || !flick || !chainScrollView.visible)return
            const top=row.y
            const bottom=top+row.height
            const pad=2
            if(top< flick.contentY+pad)
                flick.contentY=Math.max(0,top-pad)
            else if(bottom>flick.contentY+flick.height-pad)
                flick.contentY=Math.min(Math.max(0,flick.contentHeight-flick.height),
                                        bottom-flick.height+pad)
        })
    }
    onSelectedIndexChanged: ensureRowVisible(selectedIndex)
    onRowGenerationChanged: ensureRowVisible(selectedIndex)
    // itemAt() has no reactive notifier. Every delegate-creation/removal
    // advances rowGeneration so offscreen/visible LayoutItemProxy instances
    // cannot retain an initially null handle at unchanged model length.
    readonly property Item activeRow: {
        const generation = root.rowGeneration
        return generation >= 0 ? root.rowAt(
            root.adapterModel ? root.adapterModel.selectedIndex : root.selectedIndex)
            : null
    }
    // Exact original adapter indices are preserved across both Repeaters.
    readonly property Item inputGainRow: {
        const generation = root.rowGeneration
        return generation >= 0 ? root.rowAt(0) : null
    }
    readonly property Item parametricEqRow: {
        const generation = root.rowGeneration
        return generation >= 0 ? root.rowAt(1) : null
    }

    color: "#0B1622"
    border.color: "#1E354A"
    border.width: 1
    radius: 6

    // Header label
    Rectangle {
        id: chainHeader
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        height: 28
        color: "#0F2030"
        border.color: "#1E354A"
        border.width: 1

        TapHandler {
            acceptedButtons: Qt.RightButton
            onTapped: topologyHistoryMenu.popup()
        }

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 8
            anchors.rightMargin: 8
            Text {
                text: "DSP CHAIN"
                color: "#8A9EA8"
                font.family: "Segoe UI"
                font.pixelSize: 10
                font.weight: Font.Bold
            }
            Item { Layout.fillWidth: true }
            StudioIconButton {
                objectName: "dspChainResetButton"
                visible: root.resetChainVisible
                enabled: root.resetChainAvailable
                iconKind: "preset-reset"
                controlSize: 19
                iconSize: 18
                familyHeaderUtility: true
                accentColor: "#6CBCCF"
                Layout.preferredWidth: 19
                Layout.preferredHeight: 22
                Accessible.name: qsTr("Reset DSP Chain")
                ToolTip.text: qsTr("Reset DSP Chain")
                ToolTip.visible: hovered && resetTooltipDwell.ready
                ToolTip.delay: 0
                StudioTooltipDwell { id: resetTooltipDwell; anchors.fill: parent }
                onClicked: root.openResetChainConfirmation()
            }
            DspPresetHeaderActions {
                objectName: "dspChainPresetHeaderActions"
                Layout.preferredWidth: 45
                Layout.minimumWidth: 45
                Layout.maximumWidth: 45
                Layout.preferredHeight: 22
                entireChain: true
                presetController: root.presetController
            }
        }
    }

    ScrollView {
        id: chainScrollView
        objectName: "dspChainUnifiedScroll"
        anchors.top: chainHeader.bottom
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 4
        clip: true
        // Do not use availableWidth: it changes when a platform scrollbar
        // is reserved and makes DSP labels jump at short window heights.
        contentWidth: width
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
            width: 3
            z: 10
            contentItem: Rectangle {
                radius: 2
                color: "#60768A"
                opacity: parent.active ? 0.85 : 0.45
            }
        }
        ColumnLayout {
            width: chainScrollView.width
            spacing: 4
            Repeater {
                id: rowRepeater
                model: root.chainModules.length
                delegate: chainRowDelegate
                onItemAdded: root.rowGeneration += 1
                onItemRemoved: root.rowGeneration += 1
            }
        }
    }

    // Shared renderer for ALL module and service rows.
    Component {
        id: chainRowDelegate
                Rectangle {
                    id: rowItem
                    objectName: "dspChainRow_" + rowItem.modelIndex
                    Layout.fillWidth: true
                    Layout.preferredHeight: 52
                    radius: 4

                    readonly property int modelIndex: index
                    readonly property var moduleAdapter: (rowItem.modelIndex >= 0
                        && rowItem.modelIndex < root.chainModules.length)
                        ? root.chainModules[rowItem.modelIndex] : null
                    readonly property bool isSelected: root.adapterModel ? (root.adapterModel.selectedInstanceId === (moduleAdapter ? moduleAdapter.instanceId : "")) : (root.selectedIndex === rowItem.modelIndex)
                    readonly property bool removalTarget: {
                        const generation = root.removalCapabilityGeneration
                        return generation >= 0 && !!moduleAdapter && !!root.adapterModel
                            && typeof root.adapterModel.isOrdinaryRemovalTarget === "function"
                            && root.adapterModel.isOrdinaryRemovalTarget(moduleAdapter.instanceId)
                    }
                    readonly property bool canRemove: {
                        const generation = root.removalCapabilityGeneration
                        return generation >= 0 && rowItem.removalTarget
                            && root.adapterModel.canRemoveOrdinaryModule(moduleAdapter.instanceId)
                    }
                    readonly property bool isDefaultState: moduleAdapter ? (moduleAdapter.configurationState === "Default") : true
                    // Non-processing analysis/utility services with no
                    // Bypass capability are ALWAYS lit, not fake Manual.
                    readonly property bool permanentlyLit: moduleAdapter
                        ? (!moduleAdapter.bypassSupported
                           && moduleAdapter.nonProcessingService)
                        : false
                    readonly property bool isBypassed: moduleAdapter ? (moduleAdapter.bypassSupported && moduleAdapter.bypass) : false
                    readonly property bool hasError: moduleAdapter ? moduleAdapter.hasError : false
                    readonly property bool candidateEvaluating: !!moduleAdapter && !moduleAdapter.nonProcessingService
                        && !!root.evaluatingDspTypes && root.evaluatingDspTypes.indexOf(moduleAdapter.typeId) >= 0

                    readonly property real candidateGlowOpacity: evaluationGlow.opacity
                    readonly property real candidateBreathOpacity: breathingLight.opacity

                    // Bypass is a ROW treatment, not a positional BYP badge.
                    // Keep title/LED/error at fixed coordinates in every state.
                    color: isSelected
                        ? (isBypassed ? "#172A38" : "#1A324A")
                        : isBypassed ? (rowMouse.containsMouse ? "#0E1C27" : "#091620")
                        : (rowMouse.containsMouse ? "#122538" : "#0D1D2B")
                    border.color: isSelected ? "#00C8FF" : "#1A324A"
                    border.width: 1

                    // Independent, input-transparent role overlay. Until
                    // ordinary-chain migration, this is REF_LINKED candidate
                    // role activity, not a change to the live MANUAL row.
                    Item {
                        id: evaluationGlow
                        objectName: "autoMatchEvaluationGlow_" + rowItem.modelIndex
                        anchors.fill: parent
                        anchors.margins: 1
                        opacity: rowItem.candidateEvaluating ? 1 : 0
                        visible: opacity > 0
                        clip: true
                        // Crossfade between real candidates, without moving
                        // the selection border or any of the row controls.
                        Behavior on opacity {
                            NumberAnimation { duration: 360; easing.type: Easing.InOutSine }
                        }
                        Rectangle {
                            anchors.fill: parent
                            radius: 3
                            color: "#102C3C"
                            border.color: "#3E829A"
                            border.width: 1
                            opacity: 0.60
                        }
                        Item {
                            id: breathingLight
                            objectName: "autoMatchBreathingLight_" + rowItem.modelIndex
                            anchors.fill: parent
                            opacity: root.breathingPhase
                            // Main owns the single shared optical phase;
                            // changing candidates never restarts it.
                            Rectangle {
                                anchors.fill: parent
                                radius: 3
                                gradient: Gradient {
                                    GradientStop { position: 0.0; color: "#0028CFFF" }
                                    GradientStop { position: 0.35; color: "#0D28CFFF" }
                                    GradientStop { position: 0.75; color: "#2928CFFF" }
                                    GradientStop { position: 1.0; color: "#7028CFFF" }
                                }
                            }
                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter
                                anchors.bottom: parent.bottom
                                width: parent.width * 0.88
                                height: 5
                                radius: 2
                                gradient: Gradient {
                                    orientation: Gradient.Horizontal
                                    GradientStop { position: 0; color: "#0024CFFF" }
                                    GradientStop { position: 0.20; color: "#3024CFFF" }
                                    GradientStop { position: 0.50; color: "#6824CFFF" }
                                    GradientStop { position: 0.80; color: "#3024CFFF" }
                                    GradientStop { position: 1; color: "#0024CFFF" }
                                }
                            }
                            Rectangle {
                                objectName: "autoMatchUnderlight_" + rowItem.modelIndex
                                anchors.horizontalCenter: parent.horizontalCenter
                                anchors.bottom: parent.bottom
                                width: parent.width * 0.84
                                height: 2
                                radius: 1
                                gradient: Gradient {
                                    orientation: Gradient.Horizontal
                                    GradientStop { position: 0; color: "#0047DFFF" }
                                    GradientStop { position: 0.22; color: "#7047DFFF" }
                                    GradientStop { position: 0.50; color: "#D5FAFF" }
                                    GradientStop { position: 0.78; color: "#7047DFFF" }
                                    GradientStop { position: 1; color: "#0047DFFF" }
                                }
                            }
                        }
                    }

                    activeFocusOnTab: true

                    MouseArea {
                        id: rowMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: {
                            if (root.moduleActivationHandler && moduleAdapter)
                                root.moduleActivationHandler(moduleAdapter)
                            else if (root.adapterModel && moduleAdapter)
                                root.adapterModel.selectModuleByInstanceId(moduleAdapter.instanceId)
                            else
                                root.selectedIndex = rowItem.modelIndex
                            rowItem.forceActiveFocus()
                        }
                    }

                    Keys.onPressed: function(event) {
                        if (!root.globalHistoryHosted && (event.modifiers & Qt.ControlModifier) &&
                            (event.key === Qt.Key_Z || event.key === Qt.Key_Y) &&
                            root.adapterModel && typeof root.adapterModel.canChangeOrdinaryRemovalHistory === "function") {
                            const redo = event.key === Qt.Key_Y || !!(event.modifiers & Qt.ShiftModifier)
                            if (root.adapterModel.canChangeOrdinaryRemovalHistory(redo)) {
                                Qt.callLater(function() { root.adapterModel.requestChangeOrdinaryRemovalHistory(redo) })
                                event.accepted = true
                            }
                        } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Space) {
                            if (root.moduleActivationHandler && moduleAdapter)
                                root.moduleActivationHandler(moduleAdapter)
                            else if (root.adapterModel && moduleAdapter)
                                root.adapterModel.selectModuleByInstanceId(moduleAdapter.instanceId)
                            else
                                root.selectedIndex = rowItem.modelIndex
                            event.accepted = true
                        } else if (event.key === Qt.Key_Down) {
                            if (rowItem.modelIndex + 1 < root.chainModules.length) {
                                var nextItem = root.rowAt(rowItem.modelIndex + 1)
                                if (nextItem && nextItem.moduleAdapter && root.adapterModel) {
                                    root.adapterModel.selectModuleByInstanceId(nextItem.moduleAdapter.instanceId)
                                } else {
                                    root.selectedIndex = rowItem.modelIndex + 1
                                }
                                if (nextItem) nextItem.forceActiveFocus()
                                event.accepted = true
                            }
                        } else if (event.key === Qt.Key_Up) {
                            if (rowItem.modelIndex > 0) {
                                var prevItem = root.rowAt(rowItem.modelIndex - 1)
                                if (prevItem && prevItem.moduleAdapter && root.adapterModel) {
                                    root.adapterModel.selectModuleByInstanceId(prevItem.moduleAdapter.instanceId)
                                } else {
                                    root.selectedIndex = rowItem.modelIndex - 1
                                }
                                if (prevItem) prevItem.forceActiveFocus()
                                event.accepted = true
                            }
                        }
                    }

                    // Generic Family Accent Strip (Left edge secondary identity)
                    Rectangle {
                        id: accentStrip
                        anchors.left: parent.left
                        anchors.top: parent.top
                        anchors.bottom: parent.bottom
                        width: 3
                        radius: 1
                        color: rowItem.moduleAdapter ? rowItem.moduleAdapter.familyAccent : "#00C8FF"
                        opacity: rowItem.isBypassed ? 0.28 : 1.0
                    }

                    RowLayout {
                        anchors.fill: parent
                        // PO: one 16px semantic icon REPLACES 8px config LED.
                        // Only independent 8px error indicator remains.
                        anchors.leftMargin: 7
                        anchors.rightMargin: 4
                        spacing: 2

                        // One symbol REPLACES the previous configuration LED.
                        // Fixed 16px glyph slot, no extra 8px dot to its right.
                        // Family hue stays constant: DIM = Default, BRIGHT = Manual.
                        // Extra glow intensity is drawn by each glyph renderer.
                        // Bypass separately mutes the ROW while retaining the
                        // true Default/Manual semantic and stable coordinates.
                        StudioIcon {
                            id: moduleSymbol
                            objectName: "dspChainModuleIcon_" + rowItem.modelIndex
                            Layout.minimumWidth: 16
                            Layout.preferredWidth: 16
                            Layout.maximumWidth: 16
                            Layout.minimumHeight: 16
                            Layout.preferredHeight: 16
                            Layout.maximumHeight: 16
                            kind: root.moduleIconKind(rowItem.moduleAdapter)
                            strokeWidth: rowItem.permanentlyLit || !rowItem.isDefaultState
                                ? 2.3 : 1.65
                            strokeColor: root.moduleIconColor(rowItem.moduleAdapter)
                            // Approved LED semantics: Manual=lit, Default=dim.
                            // Analysis/service modules stay lit unless bypassed.
                            // Bypass dims the separate row and extinguishes halo.
                            glowEnabled: (rowItem.permanentlyLit
                                || !rowItem.isDefaultState) && !rowItem.isBypassed
                            // M19/M20/M21 now render directly in this
                            // SAME StudioIcon Canvas as the TP Meter:
                            // one glyph, one phosphor engine, one LED state.
                            opacity: (rowItem.permanentlyLit ? 1.0
                                : rowItem.isDefaultState ? 0.58 : 1.0)
                                * (rowItem.isBypassed ? 0.7 : 1.0)
                            // M16/M19/M20/M21 are permanent observers.
                            // A read-only service must NEVER claim Manual
                            // settings just because it has no Default state.
                            Accessible.name: rowItem.moduleAdapter
                                ? rowItem.moduleAdapter.displayName + " · "
                                    + (rowItem.permanentlyLit
                                        ? "Always on · Read-only"
                                        : rowItem.isDefaultState ? "Default" : "Manual")
                                : "Module icon"
                            ToolTip.text: rowItem.moduleAdapter
                                ? rowItem.moduleAdapter.displayName + " · "
                                    + (rowItem.permanentlyLit
                                        ? "Always on · Read-only analysis / service"
                                        : rowItem.isDefaultState
                                            ? "Default settings" : "Manual non-default settings")
                                    + (rowItem.isBypassed ? " · Bypassed" : "")
                                : "Module"
                            ToolTip.visible: moduleSymbolHover.hovered && moduleSymbolTooltipDwell.ready
                            ToolTip.delay: 0
                            HoverHandler { id: moduleSymbolHover }
                            StudioTooltipDwell {
                                id: moduleSymbolTooltipDwell
                                anchors.fill: parent
                            }
                        }

                        // The shared 52 px chain row owns two independent text
                        // tracks. Status may wrap to two lines without shifting
                        // the module title: this rule applies to EVERY module.
                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.minimumWidth: 0

                            Text {
                                objectName: "dspChainModuleTitle_" + rowItem.modelIndex
                                anchors.left: parent.left
                                anchors.right: parent.right
                                // Stable top baseline: independent from the
                                // status track even when that track wraps.
                                y: 8
                                height: 16
                                text: rowItem.moduleAdapter ? rowItem.moduleAdapter.displayName : ""
                                color: rowItem.isBypassed ? "#9FB1BF"
                                    : rowItem.isSelected ? "#F5F8FC" : "#C4D4E0"
                                font.family: "Segoe UI"
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                                elide: Text.ElideRight
                                wrapMode: Text.NoWrap
                                verticalAlignment: Text.AlignVCenter
                            }

                            Text {
                                objectName: "dspChainStateText_" + rowItem.modelIndex
                                anchors.left: parent.left
                                anchors.right: parent.right
                                // Text layout ends 14px from the tile edge; the 24px corner
                                // hit area ends 1px from the edge, so reserve only the overlap.
                                anchors.rightMargin: rowItem.removalTarget ? 11 : 0
                                // The former 21px well clipped the second
                                // line of Streaming TP Limiter. Keep 52px rows:
                                // title [8,24], status [25,51], 1px bottom.
                                y: 25
                                height: 26
                                // TWO rendered lines fit at 9px without
                                // forcing the title down or touching another
                                // tile. Long diagnostics remain in Tooltip.
                                wrapMode: Text.WordWrap
                                elide: Text.ElideNone
                                maximumLineCount: 2
                                clip: true
                                text: rowItem.removalTarget ? root.compactOrdinaryState(rowItem.moduleAdapter)
                                    : root.readableState(rowItem.moduleAdapter)
                                color: rowItem.isBypassed ? "#8196A8" : "#7A8E9E"
                                font.family: "Segoe UI"
                                font.pixelSize: 9
                                lineHeight: 1.0
                                verticalAlignment: Text.AlignTop
                                ToolTip.text: root.stateHint(rowItem.moduleAdapter)
                                    + (rowItem.candidateEvaluating ? " · AutoMatch candidate DSP role under evaluation" : "")
                                ToolTip.visible: chainStateTooltipDwell.ready
                                ToolTip.delay: 0
                                StudioTooltipDwell {
                                    id: chainStateTooltipDwell
                                    anchors.fill: parent
                                    canShow: !!rowItem.moduleAdapter
                                        && rowItem.moduleAdapter.stateText.length > 0
                                }
                            }


                        }

                                                // Error indicator reserves its slot even when hidden.
                        // FIX-UI-003: state/badge changes cannot move the title.
                        Item {
                            Layout.minimumWidth: 8
                            Layout.preferredWidth: 8
                            Layout.maximumWidth: 8
                            Layout.preferredHeight: 8

                            Rectangle {
                                objectName: "dspChainErrorBadge_" + rowItem.modelIndex
                                anchors.fill: parent
                                visible: rowItem.hasError
                                radius: 4
                                color: "#F27683"
                            }
                        }
                    }
                    // Anchor directly to the tile, not the inner text layout.
                    // Preserve the full hit area and move the glyph into the corner.
                    StudioRemoveButton {
                        id: removeModuleButton
                        objectName: "dspChainRemoveButton_" + rowItem.modelIndex
                        // Keep the 24px reservation even when the
                        // control is hidden. Hover on the button
                        // itself holds visibility when leaving rowMouse.
                        visible: rowItem.removalTarget && (rowItem.isSelected ||
                            rowItem.activeFocus || rowMouse.containsMouse || hovered || activeFocus)
                        enabled: rowItem.canRemove && !rowItem.candidateEvaluating
                        anchors.right: rowItem.right
                        anchors.rightMargin: 1
                        anchors.bottom: rowItem.bottom
                        anchors.bottomMargin: 1
                        z: 2
                        width: 24
                        height: 24
                        hoverEnabled: true
                        activeFocusOnTab: true
                        padding: 0
                        Accessible.name: "Remove DSP module"
                        onClicked: {
                            if (!rowItem.canRemove || !rowItem.moduleAdapter) return
                            removeModuleConfirmation.targetInstanceId = rowItem.moduleAdapter.instanceId
                            removeModuleConfirmation.targetName = rowItem.moduleAdapter.displayName
                            removeModuleConfirmation.open()
                        }
                        removalHint: removeModuleButton.enabled ? "Remove DSP module" : "Stop playback and finish the current operation before removing a DSP"
                    }
                }
    }
}
