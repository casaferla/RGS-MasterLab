import QtQuick
import QtQuick.Window
import QtQuick.Controls
import QtQuick.Dialogs
import QtQuick.Layouts
import QtQml.Models

ApplicationWindow {
    id: root
    objectName: "mainWindow"
    width: 1440
    height: 900
    minimumWidth: 1184
    minimumHeight: 688
    visible: true
    title: "RGS MasterLab"
    color: "#071117"
    flags: Qt.Window

    readonly property color surface: "#0F1820"
    readonly property color surfaceRaised: "#13222F"
    readonly property color panel: "#081218"
    readonly property color border: "#2A3947"
    readonly property color textPrimary: "#E6EEF0"
    readonly property color textSecondary: "#8A97A3"
    // G1: central workspace accent, preserving the existing Mastering hue.
    // Semantic warning/error, channel and domain colors are not theme tokens.
    QtObject {
        id: workspaceAccentTheme
        readonly property color amPrimary: "#00C8FF"
        readonly property color amBright: "#65E4FF"
        readonly property color amDark: "#106079"
        readonly property color rpPrimary: "#F4A340"
        readonly property color rpBright: "#FFD18A"
        readonly property color rpDark: "#80501C"
        readonly property bool mastering: adaptiveContextWorkspace.matching
        readonly property color primary: mastering ? amPrimary : rpPrimary
        readonly property color bright: mastering ? amBright : rpBright
        readonly property color dark: mastering ? amDark : rpDark
        readonly property color glow: primary
    }
    SignalPalette { id: signalPalette }
    readonly property color referenceAccent: signalPalette.reference
    readonly property color accent: workspaceAccentTheme.primary
    readonly property bool masteringWorkspace: workspaceAccentTheme.mastering
    // Private host injection, null in ordinary Product. No context lookup,
    // construction, installation, permission or auto-start from QML.
    AutoHealPrivateReviewHost {
        id: privateReviewHost
        masteringWorkspace: root.masteringWorkspace
        monitorExclusive: root.monitorExclusive
        pairedAuditionActive: root.pairedAuditionActive
    }
    readonly property var privateAutoHealReviewModel: privateReviewHost.model
    readonly property bool privateAutoHealReviewAttached: privateReviewHost.attached
    readonly property bool privateAutoHealReviewBlocked: privateAutoHealReviewAttached
        || (typeof privateReviewProductPort !== "undefined" && !!privateReviewProductPort
            && privateReviewProductPort.retained === true)
    readonly property string privateReviewRecoveryKey:
        typeof privateReviewProductPort !== "undefined" && !!privateReviewProductPort
            && typeof privateReviewProductPort.recoveryKey === "string"
            ? privateReviewProductPort.recoveryKey : ""
    function closePrivateReviewRecovery(key) {
        if (typeof privateReviewProductPort === "undefined" || !privateReviewProductPort
            || typeof key !== "string" || key.length === 0
            || key !== root.privateReviewRecoveryKey) return false
        return privateReviewProductPort.closeRetainedKey(key,true)
    }
    function setPrivateAutoHealReview(model) {
        return privateReviewHost.setReview(model)
    }
    // Explicit, non-owning draft presentation. No transport exclusion or
    // service lookup. A conflict retires the presentation, never the PCM.
    QtObject { id: privateOfflineStorage; property var model: null }
    readonly property var privateAutoHealOfflineRosterModel: privateOfflineStorage.model
    readonly property bool privateAutoHealOfflineRosterBlocked: root.masteringWorkspace
        || root.monitorExclusive || root.pairedAuditionActive || root.privateAutoHealReviewBlocked
    readonly property bool privateAutoHealOfflineRosterReady: !privateAutoHealOfflineRosterBlocked
        && !!privateAutoHealOfflineRosterModel && privateAutoHealOfflineRosterModel.available === true
        && typeof privateAutoHealOfflineRosterModel.revisionKey === "string"
        && privateAutoHealOfflineRosterModel.revisionKey.length > 0
    onPrivateAutoHealOfflineRosterBlockedChanged: {
        if (privateAutoHealOfflineRosterBlocked) privateOfflineStorage.model = null
    }
    onPrivateAutoHealOfflineRosterReadyChanged: {
        if (!privateAutoHealOfflineRosterReady && privateOfflineStorage.model)
            privateOfflineStorage.model = null
    }
    function setPrivateAutoHealOfflineRoster(candidate) {
        if (candidate === null) { privateOfflineStorage.model = null; return true }
        if (privateAutoHealOfflineRosterBlocked || candidate.available !== true
            || typeof candidate.revisionKey !== "string" || candidate.revisionKey.length === 0
            || (privateAutoHealOfflineRosterModel && candidate !== privateAutoHealOfflineRosterModel)) return false
        privateOfflineStorage.model = candidate
        return privateAutoHealOfflineRosterReady && privateAutoHealOfflineRosterModel === candidate
    }
    // Identity palette, not outcome; AI violet is reserved for Overtone.
    readonly property color neuralAiAccent: "#B69AFF"
    readonly property var autoHealModuleColors: Object.freeze({
        dc_offset: "#83B5DA", dehum: "#C59A70", declip: "#E5BC72",
        denoise: "#86BFA5", dehiss: "#8FC5D0", declick: "#D9949F", decrackle: "#C1C9D0", overtone: root.neuralAiAccent
    })
    // Single presentation clock for actual AutoHeal diagnostic activity.
    readonly property bool autoHealBreathing: !masteringWorkspace && visible
        && ((!!appRpDcModel && appRpDcModel.insightState === 1)
            || (!!appRpH1Readout && appRpH1Readout.insightState === 1)
            || (!!appRpOfflineScan && appRpOfflineScan.busy)
            || (!!appRpMathInsightDiagnostic && appRpMathInsightDiagnostic.busy)
            || (!!appOvertoneModel && appOvertoneModel.busy))
    property real autoHealBreath: 0.12
    SequentialAnimation on autoHealBreath {
        running: root.autoHealBreathing
        loops: Animation.Infinite
        NumberAnimation { from: 0.12; to: 1.0; duration: 900; easing.type: Easing.InOutSine }
        NumberAnimation { from: 1.0; to: 0.12; duration: 900; easing.type: Easing.InOutSine }
    }
    // The main AH control and Scan AH share the same native start authority.
    readonly property bool autoHealScanStartAvailable: !!appRpOfflineScan && appRpOfflineScan.canStart
        && !privateAutoHealOfflineRosterBlocked && !(appOvertoneModel && appOvertoneModel.busy)
    readonly property bool overtoneActionAvailable: sourceSelection.hasSource && auditionSelector.rawAvailable
        && !!appOvertoneModel && appOvertoneModel.available && !privateAutoHealOfflineRosterBlocked
        && !(appRpOfflineScan && appRpOfflineScan.busy)
    function startAutoHealScan() {
        if (!autoHealScanStartAvailable) return false
        appRpOfflineScan.start()
        return true
    }
    property bool autoHealDetached: false
    property real autoHealDockReferenceWidth: 0
    property real autoHealDockReferenceHeight: 0
    function requestWorkspaceMode(mode) {
        if (mode !== "PREPARE_RESTORATION" && mode !== "GOLD_AUTOMATCH") return false
        if (mode === "GOLD_AUTOMATCH" && root.privateAutoHealReviewBlocked) return false
        adaptiveContextWorkspace.activeContextMode = mode
        return true
    }
    function detachAutoHealEditor() {
        if (root.masteringWorkspace || root.autoHealDetached) return
        root.autoHealDockReferenceWidth = Math.max(0, Math.ceil(rpUnifiedEditor.width))
        root.autoHealDockReferenceHeight = Math.max(0, Math.ceil(rpUnifiedEditor.height))
        root.autoHealDetached = true
        Qt.callLater(function() { rpFloatingWindow.focusExisting() })
    }
    function dockAutoHealEditor() {
        root.autoHealDetached = false
    }
    // Presentation only. This never invokes an audio or project mutation.
    readonly property string retainedAuditionTarget:
        auditionTargetSelector.publicTarget
    function workspacePresentationWitness() {
        return JSON.stringify({
            audition: auditionSelector.activeTarget,
            selectedDsp: root.selectedDspInstanceId,
            detached: root.detachedModuleInstanceId,
            amounts: autoMatchAmounts.amountValues.slice(),
            source: sourceSelection.displayName,
            reference: goldSelection.displayName,
            loop: root.activeAuditionRegion.loopEnabled,
            monitorExclusive: root.monitorExclusive
        })
    }
    readonly property int fixedContextColumnWidth: 245
    readonly property int fixedChainWidth: 164
    readonly property int fixedContextHeight: 290
    readonly property int fixedLeftColumnWidth: fixedContextColumnWidth + fixedChainWidth + 6
    readonly property color warning: "#F2B632"
    // The reference waveform is an independently cached WAV summary.
    readonly property bool pairedAuditionActive: !!playbackTransport.pairedAuditionActive
    readonly property bool referenceWaveformActive:
        !root.monitorExclusive && !root.pairedAuditionActive && auditionSelector.goldActive
    readonly property var displayedWaveform:
        root.referenceWaveformActive ? referenceWaveform : sourceWaveform
    readonly property var activeAuditionRegion:
        root.referenceWaveformActive ? referenceRegion : auditionRegion
    readonly property color error: "#F27683"

    // CI-only visual proof: created explicitly by the native screenshot
    // harness. Not a live profile selector or a production overlay.
    function createProcessingProfileIconProof() {
        return processingProfileIconProof.createObject(root.contentItem) !== null
    }
    Component {
        id: processingProfileIconProof
        Rectangle {
            objectName: "processingProfileIconProof"
            anchors.centerIn: parent
            width: 580
            height: 306
            z: 10000
            radius: 5
            color: "#0A161F"
            border.color: root.border
            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 8
                Text {
                    text: "PROCESSING PROFILE GLYPHS — VECTOR PROOF"
                    color: root.textPrimary
                    font.pixelSize: 14
                    font.bold: true
                }
                Repeater {
                    model: [
                        { key: "profile-background", title: "Background" },
                        { key: "profile-balanced", title: "Balanced" },
                        { key: "profile-high-performance", title: "High Performance" }
                    ]
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 16
                        Rectangle {
                            color: "#000000"
                            Layout.preferredWidth: 76
                            Layout.fillHeight: true
                            StudioIcon {
                                anchors.centerIn: parent
                                kind: modelData.key
                                width: 64; height: 64
                            }
                        }
                        Rectangle {
                            color: root.surface
                            Layout.preferredWidth: 76
                            Layout.fillHeight: true
                            Row {
                                anchors.centerIn: parent
                                spacing: 8
                                StudioIcon { kind: modelData.key; width: 18; height: 18; anchors.verticalCenter: parent.verticalCenter }
                                StudioIcon { kind: modelData.key; width: 24; height: 24; anchors.verticalCenter: parent.verticalCenter }
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: modelData.title
                            color: root.textPrimary
                            font.pixelSize: 16
                            font.bold: true
                        }
                    }
                }
            }
        }
    }
    // Explicitly confirmed in-RAM MASTER loss alone permits exiting a
    // recovery state without reinstalling the original Windows DEVICE.
    property bool m17ConfirmedDiscardExit: false
    readonly property bool m17RecoveryExitRequired: root.monitorExclusive
        && !!root.appTerminalMonitorViewModel
        && (String(root.appTerminalMonitorViewModel.returnTargetText)
                .indexOf("Retry") === 0
            || String(root.appTerminalMonitorViewModel.statusText)
                .indexOf("RECOVERY REQUIRED") !== -1)

    // Minimum-first desktop composition: the supported 1184 x 688 geometry is
    // already complete and readable. Larger windows expand elastic content
    // continuously; width/height thresholds must not switch control density.
    readonly property bool useAdaptiveDspComposition: true
    readonly property int sourceTransportPanelHeight: 168
    readonly property int transportStripHeight: 60
    readonly property int sourceCommandHeight: 44
    readonly property int auditionRegionStripHeight: 44
    readonly property int upperStripHorizontalPadding: 12
    readonly property int functionalPanelRightMargin: 24 + upperStripHorizontalPadding
    readonly property int auditionRegionVerticalPadding: 2

    // Capture application context objects under unambiguous names before
    // passing them into components that expose same-named properties.
    readonly property var appGainViewModel: typeof gainViewModel !== "undefined" ? gainViewModel : null
    readonly property var appRpDcModel: typeof rpDcAnalysisViewModel !== "undefined" ? rpDcAnalysisViewModel : null
    readonly property var appRpH1Readout: typeof rpDehumH1ReadoutViewModel !== "undefined" ? rpDehumH1ReadoutViewModel : null
    readonly property var appRpOfflineScan: typeof rpOfflineScanViewModel !== "undefined" ? rpOfflineScanViewModel : null
    readonly property var appRpMathInsightDiagnostic: typeof rpMathInsightDiagnosticViewModel !== "undefined" ? rpMathInsightDiagnosticViewModel : null
    readonly property var appOvertoneModel: typeof overtoneDiagnosticViewModel !== "undefined" ? overtoneDiagnosticViewModel : null
    readonly property var appEqViewModel: typeof eqViewModel !== "undefined" ? eqViewModel : null
    readonly property var appTerminalLimiterViewModel: typeof terminalLimiterViewModel !== "undefined"
        ? terminalLimiterViewModel : null
    readonly property var appTerminalMonitorViewModel: typeof terminalMonitorViewModel !== "undefined"
        ? terminalMonitorViewModel : null
    readonly property var appTerminalProductActivation: typeof terminalProductActivation !== "undefined"
        ? terminalProductActivation : null
    readonly property var appMasterRateState: typeof masterOutputRateState !== "undefined"
        ? masterOutputRateState : null
    // M18 Export becomes available only when the native Product owner
    // has installed all epoch guards and retained an exact verified M17 Master.
    readonly property var appAutoMatchModel: typeof autoMatchViewModel !== "undefined"
        ? autoMatchViewModel : null
    // Deliberate process-local prototype; ordinary Amount projects remain unchanged.
    readonly property bool endpointButtonMode: !!appAutoMatchModel && appAutoMatchModel.endpointButtonMode === true
    readonly property bool endpointDirectMode: endpointButtonMode && appAutoMatchModel.endpointDirectMode === true
    // One phase for every AutoMatch light; the candidate controls only
    // visibility, never the oscillator phase or the achieved numbers.
    readonly property bool autoMatchBreathing: !!appAutoMatchModel && appAutoMatchModel.breathingActive === true
    readonly property int autoMatchDomainMask: appAutoMatchModel && appAutoMatchModel.evaluatingDomainMask !== undefined
        ? appAutoMatchModel.evaluatingDomainMask : 0
    // Direct endpoint activity is a request-level indicator. The
    // separate candidateActivity mask still drives the DSP row glow.
    function directEndpointBreath(requestedIndex, buttonIndex) {
        return requestedIndex >= 0 && requestedIndex <= 4 && buttonIndex >= 0 && buttonIndex <= 4
            && (requestedIndex === 0 || requestedIndex === buttonIndex)
    }
    property real autoMatchBreath: 0.42
    SequentialAnimation on autoMatchBreath {
        running: root.autoMatchBreathing
        loops: Animation.Infinite
        NumberAnimation { from: 0.42; to: 1.0; duration: 1400; easing.type: Easing.InOutSine }
        NumberAnimation { from: 1.0; to: 0.42; duration: 1400; easing.type: Easing.InOutSine }
    }
    readonly property var appM18ExportModel: typeof m18ProductExportViewModel !== "undefined"
        ? m18ProductExportViewModel : null
    // Native Project owns the current explicit WAV encoding preference.
    // Loading another project restores the combo without a sticky
    // QML-only choice; TPDF uint64 seed never traverses QML Number.
    readonly property var appM18ProjectSession: typeof projectSession !== "undefined"
        ? projectSession : null
    readonly property int m18ExportFormatIndex: root.appM18ProjectSession
        ? root.appM18ProjectSession.m18WavEncodingIndex : 0
    // Transport-only convenience, NOT M18 authorization: on a verified
    // M17 preview/listen, an Export click may first return the original
    // MANUAL SOURCE. Recovery, unqualified audition, in-flight export
    // and unacknowledged receipts cannot invoke this shortcut.
    readonly property bool m18AutoReturnForExportAvailable:
        !!root.appM18ExportModel
        && !root.appM18ExportModel.exportInProgress
        && !root.appM18ExportModel.canAcknowledge
        && ((root.directM17ReturnAvailable
             && root.appTerminalLimiterViewModel
             && root.appTerminalLimiterViewModel.audioStatus
                 === "ACTIVE · AUDITION UNQUALIFIED")
            || (root.monitorExclusive
                // The recovery-only guard must stay distinct from
                // monitorExclusive. A monitor with RECOVERY REQUIRED must
                // use explicit DEVICE-owner recovery, never the ordinary
                // return-for-export convenience path.
                && !root.m17RecoveryExitRequired
                && root.appTerminalMonitorViewModel
                && root.appTerminalMonitorViewModel.monitorInstalled
                && !root.appTerminalMonitorViewModel.monitorPreparing
                && !root.appTerminalMonitorViewModel.monitorCancelling
                && root.appTerminalLimiterViewModel
                && root.appTerminalLimiterViewModel.audioStatus
                    === "MONITOR · PRIVATE PCM (NOT LIVE)"))
    // QML never mints an export Ticket. Exact Return must succeed, and
    // native M18 canExport must become true BEFORE opening OS SaveFile.
    // The real worker gate checks it again after the filename is chosen.
    property int m18PendingExportFormatIndex: -1
    function requestVerifiedWavExport(formatIndex) {
        if ((formatIndex !== 0 && formatIndex !== 1)
            || !root.appM18ExportModel) return false
        if (!root.appM18ExportModel.canExport) {
            if (!root.m18AutoReturnForExportAvailable) return false
            if (!root.returnFromM17Audition()) return false
            root.appM18ExportModel.refresh()
            if (!root.appM18ExportModel.canExport) return false
        }
        root.m18PendingExportFormatIndex = formatIndex
        m18ExportFileDialog.open()
        return true
    }
    readonly property var appMemoryAdvisor: typeof prepareRateAdvisor !== "undefined"
        ? prepareRateAdvisor : null
    readonly property var appPrivateFirLibrary:
        typeof privateOriginalFirLibrary !== "undefined"
        ? privateOriginalFirLibrary : null
    readonly property bool monitorExclusive: root.appTerminalMonitorViewModel
        ? root.appTerminalMonitorViewModel.monitorExclusive : false
    // A read-only navigation clock shared with the main full-track waveform.
    // MASTER during anonymous Master Audition; SOURCE when its playhead is
    // visible. This is NOT a Windows-consumed GR witness or second timer.
    readonly property real m17GrTimelineFraction:
        waveformOverview.visible
        && (root.monitorExclusive || auditionSelector.sourcePlayheadVisible)
        && waveformOverview.durationFrames > 0
        ? Math.max(0, Math.min(1,
            waveformOverview.positionFrames / waveformOverview.durationFrames))
        : -1
    readonly property string m17GrTimelineScope:
        root.monitorExclusive ? "MASTER"
        : auditionSelector.sourcePlayheadVisible ? "SOURCE" : ""
    // PO 2026-10-27 §12: Master listening belongs to MAIN transport.
    // The historic service editor remains temporarily for PO parity/FQ,
    // not as a second DSP or a second MASTER Prepare authority.
    readonly property bool canListenMaster: !root.monitorExclusive && !root.pairedAuditionActive
        && !!root.appTerminalMonitorViewModel
        && root.appTerminalMonitorViewModel.canInstall
    readonly property bool directM17ReturnAvailable: !root.monitorExclusive
        && !!root.appTerminalProductActivation
        && root.appTerminalProductActivation.directReturnAvailable
    readonly property bool m17ReturnAvailable: root.monitorExclusive
        || root.directM17ReturnAvailable
    // The user may A/B a verified M17 Preview with independent
    // REFERENCE/PREPARED, then restore that same PCM without a new render.
    property bool restorePreviewAfterComparison: false
    function requestAuditionTarget(target) {
        if (root.privateAutoHealReviewBlocked || root.pairedAuditionActive) return false
        // Workspace changes remain presentation-only: retain the exact
        // active signal until an explicit, available target is selected.
        if (!root.masteringWorkspace && target !== "PREPARED" && target !== "RAW") return false
        if (root.masteringWorkspace && target === "RAW") return false
        if (target === "RAW" && !auditionSelector.rawAvailable) return false
        if (root.monitorExclusive) {
            // An anonymous Master monitor is a DIFFERENT device owner;
            // never carry a pending direct-Preview A/B restore across it.
            root.restorePreviewAfterComparison=false
            if (!root.returnFromM17Audition() || root.monitorExclusive)
                return false
        }
        const original=auditionSelector.activeTarget
        if(original==="PROCESSED" &&target!=="PROCESSED"
           &&root.directM17ReturnAvailable
           &&root.appTerminalLimiterViewModel
           &&root.appTerminalLimiterViewModel.audioStatus
                ==="ACTIVE · AUDITION UNQUALIFIED")
            root.restorePreviewAfterComparison=true
        if(target==="RAW") auditionSelector.selectRaw()
        else if(target==="PREPARED") auditionSelector.selectPrepared()
        else if(target==="PROCESSED") auditionSelector.selectProcessed()
        else if(target==="GOLD") auditionSelector.selectGold()
        else return false
        if(auditionSelector.activeTarget!==target) {
            // A refused target switch must never arm a later unrelated
            // auto-install, even if the original Preview PCM still exists.
            root.restorePreviewAfterComparison=false
            return false
        }
        if(target==="PROCESSED" &&root.restorePreviewAfterComparison) {
            root.restorePreviewAfterComparison=false
            // Reinstall only an exact already-cached, verified M17 Master.
            // The native method checks DEVICE ID and comparison epoch.
            if(root.appTerminalProductActivation)
                root.appTerminalProductActivation.resumeParkedPreview()
        }
        return true
    }
    function returnFromM17Audition() {
        // The monitor owns anonymous MASTER->DEVICE PCM. Direct M17
        // (including measured NON-CONFORMING Preview Anyway) owns a
        // separate terminal RealizationId and must never be retired via
        // the anonymous monitor's generic cancel path.
        if (root.monitorExclusive && root.appTerminalMonitorViewModel)
            return root.appTerminalMonitorViewModel.cancel()
        if (root.directM17ReturnAvailable && root.appTerminalProductActivation)
            return root.appTerminalProductActivation.returnToSource()
        return false
    }
    readonly property bool masterTransportPlaying: root.monitorExclusive
        && !!root.appTerminalMonitorViewModel
        && root.appTerminalMonitorViewModel.transportState === "PLAYING"
    function listenToPreparedMaster(explicitlyAllowCaution) {
        if (!root.canListenMaster || !root.appTerminalMonitorViewModel)
            return false
        // Listen to Master plays an already verified ACTIVE M17 Master.
        // If the UI is in BYPASS, restore the actual native M17 Active
        // state BEFORE taking a separate anonymous DEVICE-monitor lease.
        // The native BYPASS->ON path preserves the exact cross-rate Master
        // and rejects stale SOURCE/owner/parameter revisions. A refused
        // mutation must not leave blue BYPASS controls while monitoring.
        if (root.appTerminalLimiterViewModel
                && root.appTerminalLimiterViewModel.bypass) {
            root.appTerminalLimiterViewModel.setBypass(false)
            if (root.appTerminalLimiterViewModel.bypass)
                return false
        }
        // The accepted ON transition must still expose the SAME verified
        // Master. Never use Play or an empty status to bypass owner gates.
        if (!root.canListenMaster)
            return false
        const approvedCaution = explicitlyAllowCaution === true
        const success = root.appTerminalMonitorViewModel.installMonitor(approvedCaution)
        if (!success && !approvedCaution
                && root.appTerminalMonitorViewModel.errorText.indexOf(
                "MONITOR_MEMORY_NOT_APPROVED_OR_UNAVAILABLE") !== -1)
            limitedMemoryConfirmation.open()
        return success
    }
    // Frame conversion is used only for explicit MASTER preview navigation;
    // the main transport always shows time and never exposes raw frames.
    function masterFrameFromTime(text) {
        if (!root.appTerminalMonitorViewModel
                || root.appTerminalMonitorViewModel.masterRateHz <= 0)
            return -1
        const match = /^([0-9]+):([0-5][0-9])\.([0-9]{3})$/.exec(text.trim())
        if (!match) return -1
        const milliseconds = Number(match[1]) * 60000
            + Number(match[2]) * 1000 + Number(match[3])
        const frames = Math.floor(milliseconds
            * root.appTerminalMonitorViewModel.masterRateHz / 1000)
        return Number.isSafeInteger(frames)
            && frames >= 0
            && frames <= root.appTerminalMonitorViewModel.masterDurationFrames
            ? frames : -1
    }
    function formattedMasterTime(frames) {
        if (!root.appTerminalMonitorViewModel
                || root.appTerminalMonitorViewModel.masterRateHz <= 0)
            return "0:00.000"
        const ms = Math.floor(Math.max(0, frames) * 1000
            / root.appTerminalMonitorViewModel.masterRateHz)
        const minutes = Math.floor(ms / 60000)
        const seconds = Math.floor(ms / 1000) % 60
        const fraction = ms % 1000
        return minutes + ":" + String(seconds).padStart(2, "0")
            + "." + String(fraction).padStart(3, "0")
    }
    // One permanently visible SOURCE/MASTER Region strip. The underlying
    // SOURCE coordinates are never edited while a distinct MASTER PCM owns
    // the DEVICE. The displayed region uses MASTER frame coordinates.
    function masterRegionSegments(frames) {
        const hz = root.appTerminalMonitorViewModel
            ? root.appTerminalMonitorViewModel.masterRateHz : 0
        if (hz <= 0 || frames < 0) return ["00", "00", "00", "000000000"]
        const sec = Math.floor(frames / hz)
        const remainder = frames % hz
        const frac = Math.floor(remainder * 1000000000 / hz)
        return [String(Math.floor(sec / 3600)).padStart(2, "0"),
            String(Math.floor(sec / 60) % 60).padStart(2, "0"),
            String(sec % 60).padStart(2, "0"),
            String(frac).padStart(9, "0")]
    }
    function masterRegionFrameFromSegments(h, m, sec, frac) {
        const hz = root.appTerminalMonitorViewModel
            ? root.appTerminalMonitorViewModel.masterRateHz : 0
        const digits = /^[0-9]+$/
        if(hz <= 0 || !digits.test(h) || !digits.test(m)
                || !digits.test(sec) || !digits.test(frac)
                || Number(m) > 59 || Number(sec) > 59
                || String(frac).length > 9)
            return -1
        const whole = (Number(h) * 3600 + Number(m) * 60 + Number(sec)) * hz
        const fractional = Math.round(Number("0." + String(frac)) * hz)
        const frame = whole + fractional
        return Number.isSafeInteger(frame) && frame >= 0
            && frame <= root.appTerminalMonitorViewModel.masterDurationFrames
            ? frame : -1
    }
    function updateSharedMasterRegion(which, h, m, sec, frac) {
        const vm = root.appTerminalMonitorViewModel
        if (!root.monitorExclusive || !vm || !vm.monitorControllable) return
        const frame = root.masterRegionFrameFromSegments(h,m,sec,frac)
        if (frame < 0) return
        const begin = which === "start" ? frame : vm.masterRegionStartFrames
        const end = which === "end" ? frame : vm.masterRegionEndFrames
        vm.setMasterRegion(begin,end)
    }
    function nudgeSharedMasterRegion(which, direction) {
        const vm=root.appTerminalMonitorViewModel
        if (!root.monitorExclusive || !vm || !vm.monitorControllable) return
        const step=Math.max(1,Math.round(vm.masterRateHz/1000))
        const start=vm.masterRegionStartFrames
        const end=vm.masterRegionEndFrames
        vm.setMasterRegion(which==="start" ? start+direction*step : start,
            which==="end" ? end+direction*step : end)
    }
    function stopCurrentTransport() {
        if (root.privateAutoHealReviewBlocked) return false
        if (root.monitorExclusive) {
            if (root.appTerminalMonitorViewModel
                    && root.appTerminalMonitorViewModel.monitorControllable)
                root.appTerminalMonitorViewModel.stop()
        } else if (playbackTransport.canStop) {
            playbackTransport.stop()
        }
    }
    function toggleCurrentTransport() {
        if (root.privateAutoHealReviewBlocked) return false
        if (root.monitorExclusive) {
            if (!root.appTerminalMonitorViewModel
                    || !root.appTerminalMonitorViewModel.monitorControllable)
                return
            if (root.masterTransportPlaying)
                root.appTerminalMonitorViewModel.pause()
            else
                root.appTerminalMonitorViewModel.play()
        } else if (playbackTransport.isPlaying) {
            playbackTransport.pause()
        } else {
            playbackTransport.playOrResume()
        }
    }
    readonly property var appTerminalPostLimiterMeter: typeof terminalPostLimiterTruePeak !== "undefined"
        ? terminalPostLimiterTruePeak : null
    readonly property var appSpectrumViewModel: typeof liveSpectrumViewModel !== "undefined" ? liveSpectrumViewModel : null

    // Selected module identity remains available for editor routing and tests.
    // The active status register below is independent of selection.
    readonly property var statusDspModule: typeof dspChainAdapterModel !== "undefined"
        && dspChainAdapterModel ? dspChainAdapterModel.activeModule : null
    // The original host remains a persistent QObject and is transferred,
    // never cloned, to the first native floating window. Later Undock
    // freezes the current shared host and replaces only the MAIN dock
    // host. One native window and one QML editor own each floating instance.
    property bool editorDetached: false
    property bool dockDropCandidate: false
    property string detachedModuleInstanceId: ""
    property bool primaryDetached: false
    property string primaryDetachedInstanceId: ""
    property var primaryDetachedModule: null
    property real primaryDockReferenceWidth: 0
    property real primaryDockReferenceHeight: 0
    property var additionalFloatingSessions: ({})
    property var dockedEditorHost: null

    readonly property string selectedDspInstanceId: root.statusDspModule
        ? root.statusDspModule.instanceId : ""

    function floatingWindowFor(instanceId) {
        if (!instanceId) return null
        if (root.primaryDetached && instanceId===root.primaryDetachedInstanceId)
            return floatingModuleWindow
        const entry=root.additionalFloatingSessions[instanceId]
        return entry ? entry.window : null
    }
    function editorHostIsFloating(host) {
        if (root.primaryDetached && host===realDspWorkspace.editorHost)
            return true
        const sessions=root.additionalFloatingSessions
        for (const key in sessions) {
            if (sessions[key].host===host) return true
        }
        return false
    }
    function updateSelectedDockState() {
        const floating=!!root.floatingWindowFor(root.selectedDspInstanceId)
        root.editorDetached=floating
        root.detachedModuleInstanceId=floating ? root.selectedDspInstanceId : ""
        if (root.dockedEditorHost)
            root.dockedEditorHost.suppressActiveModule=floating
    }
    function activeDockSlot() {
        return root.useAdaptiveDspComposition
            ? compactEditorSlot : standardEditorSlot
    }
    // Legacy drag/drop entrypoints are inert by PO decision. Windows title
    // bars move natively; only explicit Dock/Undock buttons change state.
    function pointInsideEditorDock(globalX,globalY) { return false }
    function beginDockDrag(globalX,globalY) { root.dockDropCandidate=false }
    function finishDockDrag(globalX,globalY) { root.dockDropCandidate=false }
    function detachByGrip(globalX,globalY) { }

    function detachSelectedModule() {
        if (!root.masteringWorkspace) return
        const module=root.statusDspModule
        if (!module || !module.instanceId || !root.dockedEditorHost) return
        const existing=root.floatingWindowFor(module.instanceId)
        if (existing) { existing.focusExisting(); return }
        // Allocate the successor dock BEFORE transferring this live editor.
        const spare=realDspWorkspace.createExtraEditorHost()
        if (!spare) return
        const host=root.dockedEditorHost
        const id=module.instanceId
        // Capture while still docked. Never derive minima from an already
        // reparented/zero-sized floating proxy.
        const dockW=Math.max(0, Math.ceil(host.width))
        const dockH=Math.max(0, Math.ceil(host.height))
        root.editorDetached=true // no two simultaneously visible proxies
        host.activeModuleOverride=module
        host.suppressActiveModule=false
        if (host===realDspWorkspace.editorHost && !root.primaryDetached) {
            root.primaryDetachedModule=module
            root.primaryDetachedInstanceId=id
            root.primaryDockReferenceWidth=dockW
            root.primaryDockReferenceHeight=dockH
            root.primaryDetached=true
        } else {
            host.detachedWindow=true
            const floatingWin=additionalFloatingWindowFactory.createObject(root,{
                editorTarget:host,
                moduleInstanceId:id,
                moduleTitle:module.displayName,
                familyAccent:module.familyAccent,
                editorKind:module.editorContentKey,
                dockReferenceWidth:dockW,
                dockReferenceHeight:dockH,
                detached:true,
                workspaceVisible: Qt.binding(function() { return root.masteringWorkspace })
            })
            if (!floatingWin) {
                host.detachedWindow=false
                host.activeModuleOverride=null
                root.editorDetached=false
                spare.destroy()
                return
            }
            const next={}
            for (const key in root.additionalFloatingSessions)
                next[key]=root.additionalFloatingSessions[key]
            next[id]={window:floatingWin,host:host,module:module}
            root.additionalFloatingSessions=next
        }
        root.dockedEditorHost=spare
        root.updateSelectedDockState()
        const floating=root.floatingWindowFor(id)
        Qt.callLater(function() { if(floating)floating.focusExisting() })
    }
    function dockFloatingById(instanceId) {
        const floatingWin=root.floatingWindowFor(instanceId)
        if (!floatingWin) return
        const wasPrimary=root.primaryDetached
            && instanceId===root.primaryDetachedInstanceId
        let returningHost=null
        if (wasPrimary) {
            returningHost=realDspWorkspace.editorHost
            root.primaryDetached=false // first hide native proxy
            root.primaryDetachedInstanceId=""
            root.primaryDetachedModule=null
        } else {
            const entry=root.additionalFloatingSessions[instanceId]
            if (!entry) return
            returningHost=entry.host
            const next={}
            for (const key in root.additionalFloatingSessions)
                if (key!==instanceId) next[key]=root.additionalFloatingSessions[key]
            root.additionalFloatingSessions=next
            floatingWin.detached=false
            floatingWin.destroy()
        }
        const previousDock=root.dockedEditorHost
        root.editorDetached=true
        // The original Main host has an authored binding to
        // workspace.hostDetached (= primaryDetached). Writing false here
        // SEVERS that binding: the next Undock still draws an outward
        // arrow and its header button cannot redock. Let the binding
        // handle the primary host; only dynamic hosts need an assignment.
        if (!wasPrimary)
            returningHost.detachedWindow=false
        returningHost.activeModuleOverride=null
        returningHost.suppressActiveModule=false
        root.dockedEditorHost=returningHost
        if (dspChainAdapterModel)
            dspChainAdapterModel.selectModuleByInstanceId(instanceId)
        root.updateSelectedDockState()
        // The original shared host may be idle after an additional
        // floating instance is redocked. Suspend its module binding so
        // there is never a second active QML editor for the same instance.
        if (previousDock===realDspWorkspace.editorHost
                && previousDock!==returningHost
                && !root.primaryDetached)
            previousDock.suppressActiveModule=true
        if (previousDock && previousDock!==returningHost
                && previousDock!==realDspWorkspace.editorHost
                && !root.editorHostIsFloating(previousDock))
            previousDock.destroy()
        Qt.callLater(function() { returningHost.forceActiveFocus() })
    }
    function returnCurrentEditorToDock() {
        root.dockFloatingById(root.selectedDspInstanceId)
    }
    function activateOrFocusModule(module) {
        if (!root.masteringWorkspace) return
        if (!module || !dspChainAdapterModel) return
        dspChainAdapterModel.selectModuleByInstanceId(module.instanceId)
        root.updateSelectedDockState()
        const floating=root.floatingWindowFor(module.instanceId)
        if (floating) floating.focusExisting()
        else if (root.dockedEditorHost) root.dockedEditorHost.forceActiveFocus()
    }
    onSelectedDspInstanceIdChanged: {
        // View-menu and programmatic selection must also preserve windows.
        root.updateSelectedDockState()
        const floating=root.floatingWindowFor(root.selectedDspInstanceId)
        if (floating) Qt.callLater(function() { floating.focusExisting() })
    }
    Component.onCompleted: {
        root.dockedEditorHost=realDspWorkspace.editorHost
        root.updateSelectedDockState()
    }
    readonly property string statusDspKey: statusDspModule
        ? statusDspModule.editorContentKey : ""
    readonly property var statusDspViewModel: {
        const module = root.statusDspModule
        if (!module) return null
        if (root.statusDspKey === "INPUT_GAIN") return module.gainViewModel
        if (root.statusDspKey === "PARAMETRIC_EQ") return module.eqViewModel
        if (root.statusDspKey === "COMPRESSOR") return module.compressorViewModel
        if (root.statusDspKey === "STEREO_MS") return module.stereoMsViewModel
        // Only the SELECTED M17 typed Ceiling VM supplies validation errors.
        // Existing application > degraded-project > DSP severity stays intact.
        if (root.statusDspKey === "TRUE_PEAK_LIMITER")
            return root.appTerminalLimiterViewModel
        return null
    }
    readonly property string statusDspErrorText: {
        const vm = root.statusDspViewModel
        if (!vm) return ""
        let message = root.statusDspKey === "INPUT_GAIN"
            ? vm.validationError : vm.validationMessage
        if ((!message || message.length === 0)
                && vm.previewStatus === "ERROR") {
            message = vm.previewError
        }
        if (!message || message.length === 0) return ""
        return (root.statusDspModule.displayName || "DSP") + ": " + message
    }
    // Keep the established application-failure priority; do not allow a
    // field typo to mask a transport, project, Source or Gold failure.
    readonly property string applicationErrorText: {
        if (root.appTerminalMonitorViewModel
                && root.appTerminalMonitorViewModel.errorText.length > 0)
            return root.appTerminalMonitorViewModel.errorText
        if (projectSession.errorMessage.length > 0) return projectSession.errorMessage
        if (sourceSelection.errorMessage.length > 0) return sourceSelection.errorMessage
        if (goldSelection.errorMessage.length > 0) return goldSelection.errorMessage
        if (auditionSelector.statusText.length > 0) return auditionSelector.statusText
        if (playbackTransport.errorMessage.length > 0) return playbackTransport.errorMessage
        if (root.activeAuditionRegion.errorMessage.length > 0)
            return root.activeAuditionRegion.errorMessage
        return ""
    }
    // Active register, derived from live owner state rather than a log.
    // One stable key per operation/validation; reading never mutates owners.
    readonly property var statusMessages: {
        const entries = []
        const seen = ({})
        function add(key, kind, message) {
            if (message === undefined || message === null || String(message).trim() === "" || seen[key]) return
            seen[key] = true
            const ranks = { ERROR: 0, VALIDATION: 1, WARNING: 2, BUSY: 3, SUCCESS: 4, INFO: 5 }
            entries.push({ key: key, kind: kind, message: String(message), rank: ranks[kind], order: entries.length })
        }
        function report(key, name, model) {
            if (model && model.errorText) add(key, "ERROR", name + ": " + model.errorText)
        }
        const monitor = root.appTerminalMonitorViewModel
        const match = root.appAutoMatchModel
        const exporter = root.appM18ExportModel
        const terminal = root.appTerminalLimiterViewModel
        report("monitor", "Master Monitor", monitor)
        add("project", "ERROR", projectSession.errorMessage)
        add("source", "ERROR", sourceSelection.errorMessage)
        add("reference", "ERROR", goldSelection.errorMessage)
        add("routing", "ERROR", auditionSelector.statusText)
        add("transport", "ERROR", playbackTransport.errorMessage)
        add("sourceRegion", "ERROR", auditionRegion.errorMessage)
        add("referenceRegion", "ERROR", referenceRegion.errorMessage)
        // AutoMatch severity belongs to its lifecycle below. A technical
        // stale reason must not preempt the recoverable warning as ERROR.
        report("export", "WAV Export", exporter)
        if (!root.masteringWorkspace && root.appRpOfflineScan && (root.appRpOfflineScan.busy || root.appRpOfflineScan.available))
            add("autoHealScan", root.appRpOfflineScan.busy ? "BUSY" : "SUCCESS", "AutoHeal: " + root.appRpOfflineScan.statusText)
        if (root.appOvertoneModel && (root.appOvertoneModel.busy || root.appOvertoneModel.resultAvailable))
            add("overtone", root.appOvertoneModel.busy ? "BUSY" : "INFO", root.appOvertoneModel.statusText)
        if (typeof dspPresetController !== "undefined") report("preset", "DSP Preset", dspPresetController)
        if (projectSession.degraded) add("projectWarning", "WARNING", projectSession.statusText)
        // Visit every live adapter, not just the currently selected editor.
        // The shared chain preview is one operation, not N copies of it.
        const modules = typeof dspChainAdapterModel !== "undefined" && dspChainAdapterModel
            ? dspChainAdapterModel.modules : []
        let chainRendering = false
        for (let index = 0; index < modules.length; ++index) {
            const module = modules[index]
            if (!module) continue
            const name = module.displayName || "DSP"
            const key = "dsp:" + module.instanceId
            const vm = module.gainViewModel || module.eqViewModel || module.compressorViewModel
                || module.stereoMsViewModel
            if (vm) {
                const message = module.editorContentKey === "INPUT_GAIN" ? vm.validationError : vm.validationMessage
                if (message) add(key + ":validation", "VALIDATION", name + ": " + message)
            }
            if (module.editorContentKey === "STREAMING_TRUE_PEAK_LIMITER" && !module.linkedReadOnly) {
                if (module.ceilingValidationMessage)
                    add(key + ":ceiling", "VALIDATION", name + ": " + module.ceilingValidationMessage)
                if (module.driveValidationMessage)
                    add(key + ":drive", "VALIDATION", name + ": " + module.driveValidationMessage)
            }
            if (module.editorContentKey === "DYNAMIC_EQ" && !module.linkedReadOnly
                    && module.validationMessage)
                add(key + ":validation", "VALIDATION", name + ": " + module.validationMessage)
            if (module.editorContentKey === "TRANSIENT_SHAPER" && !module.linkedReadOnly) {
                if (module.attackValidationMessage)
                    add(key + ":attack", "VALIDATION", name + ": " + module.attackValidationMessage)
                if (module.sustainValidationMessage)
                    add(key + ":sustain", "VALIDATION", name + ": " + module.sustainValidationMessage)
            }
            if (module.editorContentKey === "MASTER_MONITOR") continue
            if (module.previewStatus === "ERROR" && module.previewError)
                add("chain:" + module.previewError, "ERROR", "DSP Chain: " + module.previewError)
            else if (module.hasError && module.previewError)
                add(key + ":error", "ERROR", name + ": " + module.previewError)
            if (module.previewStatus === "RENDERING") {
                chainRendering = true
                add("chainRender", "BUSY", "DSP Chain: Rendering")
            }
        }
        if (terminal) {
            if (terminal.validationMessage)
                add("terminalValidation", terminal.validationField === "audio" ? "ERROR" : "VALIDATION",
                    "Export TP Limiter: " + terminal.validationMessage)
            const state = String(terminal.audioStatus)
            if (state.startsWith("Preparing") || terminal.nonconformingDevicePreparing)
                add("terminalRender", "BUSY", "Export TP Limiter: Rendering Master")
            else if (state.startsWith("NON-CONFORMING"))
                add("terminalRender", "WARNING", "Export TP Limiter: " + state)
        }
        if (match && (root.masteringWorkspace || match.busy)) {
            for (let i = 0; i < 5; ++i) {
                const problem = autoMatchAmounts.amountError(i)
                if (problem) add("matchAmount:" + i, "VALIDATION",
                    "AutoMatch · " + ["Total", "Tonal", "Dynamics", "Stereo", "Loudness"][i] + ": " + problem)
            }
            const state = String(match.statusText)
            const staleStates = ["INPUT CHANGED", "SEARCH CONTEXT CHANGED", "CANDIDATE STALE",
                "DSP CHAIN CHANGED", "SOURCE REALIZATION CHANGED", "REFERENCE CHANGED", "RESULT OUTDATED"]
            if (match.busy && state === "CANCELLING" && match.errorText)
                add("automatch", "WARNING", "AutoMatch: context changed · stopping worker — " + match.errorText)
            else if (match.busy) add("automatch", "BUSY", "AutoMatch: " + state
                + (match.elapsedTimeText ? " · " + match.elapsedTimeText : ""))
            else if (match.canAdopt) add("automatch", "INFO", "AutoMatch: " + state
                + (match.elapsedTimeText ? " · " + match.elapsedTimeText : ""))
            else if (state === "NO ADMISSIBLE CANDIDATE" || state === "NO IMPROVING CANDIDATE" || state === "NO FINAL CANDIDATE")
                add("automatch", "WARNING", "AutoMatch: " + state.toLowerCase() + "; ordinary DSP chain unchanged")
            else if (state === "CANCELLED")
                add("automatch", "INFO", "AutoMatch: cancelled")
            else if (staleStates.indexOf(state) >= 0)
                add("automatch", "WARNING", "AutoMatch: " + state + " · run a new match to verify"
                    + (match.errorText ? " — " + match.errorText : ""))
            else if (state === "CHECK INCOMPLETE")
                add("automatch", "WARNING", "AutoMatch: " + state
                    + (match.errorText ? " — " + match.errorText : ""))
            else if (state === "SEARCH FAILED")
                add("automatch", "ERROR", "AutoMatch: " + state
                    + (match.errorText ? " — " + match.errorText : ""))
            else if (state === "OBJECTIVE UNAVAILABLE")
                add("automatch", "WARNING", "AutoMatch: objective unavailable"
                    + (match.errorText ? " — " + match.errorText : ""))
            else if (match.errorText)
                add("automatch", "ERROR", "AutoMatch: " + match.errorText)
            else if (match.historyEvidenceAvailable === true && match.historyStatusText)
                add("automatchHistory", "INFO", "AutoMatch: " + match.historyStatusText)
            else if (state === "APPLIED" || state === "NUMERICAL CHECK PASSED" || state === "NO CORRECTION REQUIRED")
                add("automatch", "SUCCESS", "AutoMatch: " + state
                    + (match.elapsedTimeText ? " · " + match.elapsedTimeText : ""))

        }
        if (exporter) {
            if (exporter.exportInProgress) add("export", "BUSY", "WAV Export: " + exporter.statusText)
            else if (exporter.canAcknowledge && exporter.statusText === "VERIFIED DELIVERED")
                add("export", "SUCCESS", "WAV Export: " + exporter.statusText)
        }
        if (monitor && (monitor.monitorPreparing || monitor.monitorCancelling))
            add("monitor", "BUSY", "Master Monitor: " + monitor.statusText)
        if (sourceWaveform.state === "BUILDING") add("sourceWaveform", "BUSY", "Analyzing Source waveform")
        else if (sourceWaveform.state === "FAILED") add("sourceWaveform", "ERROR", "Source waveform: " + sourceWaveform.statusText)
        if (referenceWaveform.state === "BUILDING") add("referenceWaveform", "BUSY", "Analyzing Reference waveform")
        else if (referenceWaveform.state === "FAILED") add("referenceWaveform", "ERROR", "Reference waveform: " + referenceWaveform.statusText)
        const analysis = typeof m21ProductStatusViewModel !== "undefined" ? m21ProductStatusViewModel : null
        const runningRole = analysis && analysis.runningAnalysisRole
            ? String(analysis.runningAnalysisRole) : ""
        if (runningRole)
            add("analysis", "BUSY", "Analyzing " + (runningRole === "PREPARED" ? "SOURCE" : runningRole))
        // Per-role lifecycle, independent of editor selection. An active
        // worker suppresses only the obsolete warning for its own role;
        // it does not authorize or expose the previous measurements.
        if (analysis && analysis.analysisRoleStatuses && sourceSelection.hasSource) {
            const roles = ["PREPARED", "REFERENCE", "PROCESSED"]
            for (const role of roles) {
                if (role === "REFERENCE" && !goldSelection.hasGold) continue
                const lifecycle = String(analysis.analysisRoleStatuses[role] || "MISSING")
                const label = role === "PREPARED" ? "SOURCE" : role
                if (lifecycle === "CURRENT" || role === runningRole) continue
                if (role === "PROCESSED" && chainRendering) {
                    add("analysisPending:" + role, "BUSY", label + ": awaiting current render")
                    continue
                }
                if (lifecycle === "STALE")
                    add("analysisStale:" + role, "WARNING", label + ": Measurements stale")
                else if (lifecycle === "INVALID")
                    add("analysisInvalid:" + role, "WARNING", label + ": Measurements invalid")
            }
        }
        entries.sort(function(a, b) { return a.rank - b.rank || a.order - b.order })
        return entries
    }
    // Search failure belongs to the global status surface. It must not
    // take ownership of the DSP editor. Review/transfer remain separate.
    function autoMatchFailedSearch(model) {
        return !!model && model.statusText === "SEARCH FAILED"
            && !model.transferBusy && !model.transferReady
    }
    readonly property bool autoMatchSearchFailed: autoMatchFailedSearch(root.appAutoMatchModel)
    readonly property bool autoMatchCurrentDiagnosticsAvailable: !!root.appAutoMatchModel
        && typeof root.appAutoMatchModel.failureDiagnosticsText === "string"
        && root.appAutoMatchModel.failureDiagnosticsText.length > 0
    readonly property var ordinaryTopologyModel: typeof dspChainAdapterModel !== "undefined" ? dspChainAdapterModel : null
    property int ordinaryTopologyGeneration: 0
    Connections {
        target: root.ordinaryTopologyModel
        ignoreUnknownSignals: true
        function onChanged() { root.ordinaryTopologyGeneration += 1 }
        function onOrdinaryRemovalAvailabilityChanged() { root.ordinaryTopologyGeneration += 1 }
    }
    function canChangeChainHistory(redo) {
        const owner = root.ordinaryTopologyModel
        return root.masteringWorkspace && !root.monitorExclusive && !!owner
            && (!root.appAutoMatchModel || (!root.appAutoMatchModel.busy && !root.appAutoMatchModel.canAdopt))
            && root.ordinaryTopologyGeneration >= 0
            && typeof owner.canChangeOrdinaryRemovalHistory === "function"
            && owner.canChangeOrdinaryRemovalHistory(redo)
    }
    // One fixed history surface; never guess between competing native owners.
    function historyOwner(redo) {
        if (root.monitorExclusive) return ""
        if (!root.masteringWorkspace)
            return rpUnifiedEditor.historyAvailable(redo) ? "AutoHeal" : ""
        const am = root.appAutoMatchModel
        if (am && (am.busy || am.canAdopt)) return ""
        const match = !!am && (redo ? am.canRedo : am.canUndo)
        const chain = root.canChangeChainHistory(redo)
        const module = root.statusDspModule
        const edit = !!module && module.historySupported && !module.linkedReadOnly
            && (redo ? module.canRedo : module.canUndo)
        // Do not guess among concurrent owner histories. Selected module
        // history is available only when it is the sole current authority.
        if (Number(match)+Number(chain)+Number(edit)!==1) return ""
        return match ? "AutoMatch" : chain ? "DSP chain" : "DSP edit"
    }
    function historyLabel(redo) {
        const owner = historyOwner(redo)
        return (redo ? "Redo" : "Undo") + (owner.length ? " · " + (owner === "DSP edit" && root.statusDspModule ? root.statusDspModule.displayName : owner) : " · no unambiguous action available")
    }
    function changeGlobalHistory(redo) {
        const owner = root.historyOwner(redo)
        if (owner === "AutoHeal") rpUnifiedEditor.changeHistory(redo)
        else if (owner === "AutoMatch") {
            if (redo) root.appAutoMatchModel.redo()
            else root.appAutoMatchModel.undo()
        } else if (owner === "DSP chain") root.ordinaryTopologyModel.requestChangeOrdinaryRemovalHistory(redo)
        else if (owner === "DSP edit" && root.statusDspModule) {
            if (redo) root.statusDspModule.redo()
            else root.statusDspModule.undo()
        }
    }
    function historyShortcutAllowed(redo) {
        return root.historyOwner(redo).length > 0
            && (!root.activeFocusItem || typeof root.activeFocusItem.cursorPosition !== "number")
    }
    Shortcut { sequence: "Ctrl+Z"; enabled: root.historyShortcutAllowed(false); onActivated: root.changeGlobalHistory(false) }
    Shortcut { sequence: "Ctrl+Y"; enabled: root.historyShortcutAllowed(true); onActivated: root.changeGlobalHistory(true) }
    Shortcut { sequence: "Ctrl+Shift+Z"; enabled: root.historyShortcutAllowed(true); onActivated: root.changeGlobalHistory(true) }
    readonly property bool ordinaryTopologyReset: !!root.ordinaryTopologyModel && ordinaryTopologyGeneration >= 0
        && typeof root.ordinaryTopologyModel.ordinaryHistoryIsReset === "function"
        && root.ordinaryTopologyModel.ordinaryHistoryIsReset()
    readonly property bool autoMatchCurrentVerificationAvailable: !!root.appAutoMatchModel
        && root.appAutoMatchModel.canCopyVerificationDiagnostics === true
    readonly property bool autoMatchRestoredMeasurementAvailable: !!root.appAutoMatchModel
        && root.appAutoMatchModel.canCopyRestoredMeasurement === true
    readonly property bool autoMatchHistoryDiagnosticsAvailable: !!root.appAutoMatchModel
        && root.appAutoMatchModel.canCopyHistoryDiagnostics === true
    readonly property bool autoMatchHistoryVerificationAvailable: !!root.appAutoMatchModel
        && root.appAutoMatchModel.canCopyHistoryVerification === true
    readonly property bool autoMatchDiagnosticsAvailable: autoMatchCurrentDiagnosticsAvailable || autoMatchHistoryDiagnosticsAvailable
    readonly property bool autoMatchVerificationAvailable: autoMatchCurrentVerificationAvailable || autoMatchHistoryVerificationAvailable
    readonly property string autoMatchVerificationCopyLabel: !autoMatchCurrentVerificationAvailable && autoMatchHistoryVerificationAvailable
        ? "Copy history verification" : "Copy verification"
    readonly property string autoMatchDiagnosticsCopyLabel: !autoMatchCurrentDiagnosticsAvailable && autoMatchHistoryDiagnosticsAvailable
        ? "Copy history diagnostics" : "Copy diagnostics"
    function copyAutoMatchVerification() {
        if (autoMatchCurrentVerificationAvailable) return root.appAutoMatchModel.copyVerificationDiagnostics()
        if (autoMatchHistoryVerificationAvailable) return root.appAutoMatchModel.copyHistoryVerification()
        return false
    }
    function copyAutoMatchDiagnostics() {
        if (autoMatchCurrentDiagnosticsAvailable) return root.appAutoMatchModel.copyFailureDiagnostics()
        if (autoMatchHistoryDiagnosticsAvailable) return root.appAutoMatchModel.copyHistoryDiagnostics()
        return false
    }
    // Complete session history of observed notification transitions.
    // Keep the active register separate: stale errors do not stay active.
    property var notificationHistory: []
    property var lastNotificationStates: ({})
    property bool notificationHistoryMode: false
    function recordNotificationTransitions() {
        const next = ({})
        const additions = []
        for (const entry of statusMessages) {
            // Search elapsed time is a continuously changing presentation,
            // not a new notification every timer tick.
            const stable = entry.kind === "BUSY" && entry.key === "automatch"
                ? entry.message.replace(/ · [0-9:.]+$/, "") : entry.message
            const signature = entry.kind + "|" + stable
            next[entry.key] = signature
            if (!lastNotificationStates || lastNotificationStates[entry.key] !== signature)
                additions.push({key: entry.key, kind: entry.kind, message: entry.message,
                    time: new Date().toLocaleTimeString()})
        }
        if (additions.length) notificationHistory = (notificationHistory || []).concat(additions)
        lastNotificationStates = next
    }
    onStatusMessagesChanged: recordNotificationTransitions()
    readonly property int statusMessageCount: statusMessages.length
    readonly property string statusKind: statusMessageCount ? statusMessages[0].kind : "INFO"
    // Keep the existing public ERROR severity contract for typed validation.
    readonly property string statusSeverity: statusKind === "VALIDATION" ? "ERROR" : statusKind
    readonly property bool hasError: root.statusSeverity === "ERROR"
    function statusColor(kind) {
        if (kind === "ERROR" || kind === "VALIDATION") return root.error
        if (kind === "WARNING") return root.warning
        if (kind === "BUSY") return "#66AEEC"
        if (kind === "SUCCESS") return "#00D47A"
        return "#00E6E6"
    }
    property string statusText: {
        if (statusMessageCount) return statusMessages[0].message
        if (!sourceSelection.hasSource) return "Ready | Open a Source WAV"
        return "Ready | " + sourceSelection.sampleRateHz + " Hz | "
            + sourceSelection.sampleFormatLabel + " | " + sourceSelection.channelLayoutLabel
    }

    component StudioMenuItem: MenuItem {
        id: menuItem
        implicitWidth: 230
        implicitHeight: 30
        contentItem: Text { leftPadding: 10; rightPadding: menuItem.subMenu ? 24 : 10; text: menuItem.text; color: menuItem.enabled ? root.textPrimary : "#586773"; font.family: "Segoe UI"; font.pixelSize: 12; verticalAlignment: Text.AlignVCenter }
        arrow: Text { visible: !!menuItem.subMenu; text: "›"; color: menuItem.enabled ? root.textPrimary : "#586773"; font.pixelSize: 16; x: menuItem.width-width-10; y: (menuItem.height-height)/2 }
        background: Rectangle { color: menuItem.highlighted && menuItem.enabled ? "#173043" : "transparent" }
    }

    readonly property var mbeqReviewBands: root.appAutoMatchModel && root.appAutoMatchModel.canAdopt
        ? root.appAutoMatchModel.reviewText.split("\n").filter(function(line) {
            return /^\s*[0-9.]+ Hz \| -?[0-9.]+ dB \| Q [0-9.]+$/.test(line)
          }) : []
    StudioProductDialog {
        id: mbeqBandDialog
        objectName: "autoMatchMbeqBandDialog"
        title: "MBEQ · proposed band settings"
        accentColor: root.accent
        modal: true
        anchors.centerIn: Overlay.overlay
        width: Math.min(650, root.width - 36)
        height: Math.min(540, root.height - 36)
        contentItem: ColumnLayout {
            spacing: 6
            Text {
                Layout.fillWidth: true
                text: root.mbeqReviewBands.length + " active bands · pending review, not applied"
                color: root.textSecondary
            }
            GridLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                columns: 2
                flow: GridLayout.TopToBottom
                rows: Math.max(1,Math.ceil(root.mbeqReviewBands.length/2))
                columnSpacing: 12
                rowSpacing: 0
                Repeater {
                    model: root.mbeqReviewBands
                    delegate: Label {
                        required property string modelData
                        Layout.fillWidth: true
                        text: modelData.trim()
                        color: root.textPrimary
                        font.family: "Segoe UI"
                        font.pixelSize: 12
                    }
                }
            }
        }
        footer: RowLayout {
            Item { Layout.fillWidth: true }
            StudioButton { text: "Close"; accentColor: root.accent; onClicked: mbeqBandDialog.close() }
        }
    }
    StudioProductDialog {
        id: overtoneDialog
        objectName: "overtoneDiagnosticDialog"
        title: "Overtone · Spectral reconstruction"
        accentColor: root.autoHealModuleColors.overtone
        modal: false
        anchors.centerIn: parent
        width: Math.min(590, root.width - 36)
        height: 224
        contentItem: ColumnLayout {
            spacing: 10
            Text {
                Layout.fillWidth: true
                color: root.textPrimary
                text: root.appOvertoneModel ? root.appOvertoneModel.statusText + (root.appOvertoneModel.elapsedText ? "\nElapsed: " + root.appOvertoneModel.elapsedText : "") : "Local runtime unavailable"
                wrapMode: Text.WordWrap
                font.pixelSize: 13
            }
            Text {
                Layout.fillWidth: true
                color: root.textSecondary
                text: "Offline only · stereo WAV at supported native rates; local FFmpeg for format adaptation.\nREVIEW_ONLY is diagnostic, not an applied repair."
                wrapMode: Text.WordWrap
                font.pixelSize: 12
            }
            Item { Layout.fillHeight: true }
        }
        footer: RowLayout {
            spacing: 6
            StudioButton {
                text: "Analyze Source"
                accentColor: root.autoHealModuleColors.overtone
                enabled: root.overtoneActionAvailable && !root.appOvertoneModel.busy
                onClicked: root.appOvertoneModel.start(sourceSelection.localSourceUrl)
            }
            StudioButton {
                text: "Cancel run"
                accentColor: root.autoHealModuleColors.overtone
                enabled: !!root.appOvertoneModel && root.appOvertoneModel.busy
                onClicked: root.appOvertoneModel.cancel()
            }
            StudioButton {
                text: "Result folder"
                accentColor: root.autoHealModuleColors.overtone
                enabled: !!root.appOvertoneModel && root.appOvertoneModel.resultAvailable
                onClicked: root.appOvertoneModel.openResultFolder()
            }
            Item { Layout.fillWidth: true }
            StudioButton {
                text: "Close"
                accentColor: root.autoHealModuleColors.overtone
                onClicked: overtoneDialog.close()
            }
        }
    }
    FileDialog {
        id: sourceDialog
        objectName: "sourceFileDialog"
        title: sourceSelection.hasSource ? "Replace Source WAV" : "Open Source WAV"
        fileMode: FileDialog.OpenFile
        nameFilters: ["WAV audio (*.wav *.wave)"]
        onAccepted: {
            if (!root.monitorExclusive && !root.privateAutoHealReviewBlocked) {
                sourceSelection.selectSource(selectedFile)
            }
        }
        onRejected: sourceSelection.cancelSourceSelection()
    }
    FileDialog {
        id: goldDialog
        objectName: "goldFileDialog"
        title: goldSelection.hasGold ? "Replace Reference WAV" : "Open Reference WAV"
        fileMode: FileDialog.OpenFile
        nameFilters: ["WAV audio (*.wav *.wave)"]
        onAccepted: {
            if (!root.monitorExclusive) {
                goldSelection.selectGold(selectedFile)
            }
        }
        onRejected: goldSelection.cancelGoldSelection()
    }
    FileDialog {
        id: projectOpenDialog
        objectName: "projectOpenFileDialog"
        title: "Open RGS MasterLab Project"
        fileMode: FileDialog.OpenFile
        nameFilters: ["RGS MasterLab Project (*.rgsml)"]
        onAccepted: {
            if (!root.monitorExclusive) {
                projectSession.openProject(selectedFile)
            }
        }
        onRejected: projectSession.cancelProjectOpen()
    }
    FileDialog {
        id: projectSaveDialog
        objectName: "projectSaveFileDialog"
        title: "Save RGS MasterLab Project As"
        fileMode: FileDialog.SaveFile
        nameFilters: ["RGS MasterLab Project (*.rgsml)"]
        onAccepted: {
            if (!root.monitorExclusive) {
                projectSession.saveProjectAs(selectedFile)
            }
        }
        onRejected: projectSession.cancelProjectSave()
    }

    // A single shared editor adapter implements the DSP field's
    // draft/commit/cancel interface for one authoritative amount.
    component AmountControl: Item {
        id: amountControl
        required property int amountIndex
        property string knobName: ""
        property string amountLabel: ""
        property color hue: "#00C8FF"
        required property var amountStore
        required property bool matching
        property color primaryText: "#E6EEF0"
        property color secondaryText: "#8A97A3"
        property int dialSize: 52
        property real boxWidth: 52
        // Same compact three-digit field for Total and every domain;
        // label and dial retain independent layout widths.
        readonly property int amountFieldWidth: 36
        property bool labelAbove: !directMode || amountIndex === 0
        readonly property bool labelBelow: directMode
        readonly property bool live: amountControl.matching
            && !!amountControl.amountStore && amountControl.amountStore.amountsEditable
            && (!amountControl.directMode || (!!root.appAutoMatchModel && root.appAutoMatchModel.canStart))
        readonly property bool buttonMode: root.endpointButtonMode && matching
        readonly property bool endpointOn: buttonMode && !!amountStore && amountStore.endpointSelected(amountIndex)
        readonly property bool directMode: root.endpointDirectMode && matching
        readonly property bool endpointMixed: !directMode && buttonMode && amountIndex === 0 && endpointOn && !amountStore.allEndpointsSelected
        readonly property var endpointReport: {
            if (!buttonMode || !amountStore || !root.appAutoMatchModel || (!directMode && !endpointOn)) return null
            const vm = root.appAutoMatchModel
            const actual = directMode ? vm.globalActualMatch : vm.achievedMatch
            const review = directMode ? vm.globalReviewMatch : vm.reviewPreviewMatch
            function measuredRows(rows, stage) {
                if (!rows || rows.length !== 5) return null
                if (!directMode)
                    for (let i = 0; i < 5; ++i)
                        if (Math.abs(rows[i].requested - amountStore.amountValue(i)) > 0.00001) return null
                const row = rows[amountIndex]
                if (directMode && amountIndex === 0 && row.requestedDomainCount !== 4)
                    return {stage: "Global Total unavailable", available: false}
                return {stage: stage, available: row.available === true && Number.isFinite(row.achieved),
                        raw: row.achieved}
            }
            const measured = vm.busy || vm.canAdopt ? null : measuredRows(actual, directMode ? "Actual (M13 measured, all domains)" : "Actual (M13 verified)")
            if (measured) return measured
            const candidate = vm.canAdopt ? measuredRows(review, "Candidate (fresh replay, not applied)") : null
            if (candidate) return candidate
            if (directMode && !vm.busy && !vm.canAdopt) {
                const unchanged = measuredRows(vm.globalUnchangedMatch, "Current Fixed (measured, unchanged)")
                if (unchanged) return unchanged
            }
            if (vm.statusText === "SEARCHING") {
                const rows = vm.searchPreviewMatch
                if (rows && rows.length === 5) {
                    const row = rows[amountIndex]
                    if (directMode && amountIndex === 0 && amountStore.lastEndpointIndex !== 0)
                        return {stage: "Global Total unavailable during single-domain search", available: false}
                    return {stage: "Provisional candidate (" + row.phase + ")",
                            available: row.available === true && Number.isFinite(row.rawPercentage),
                            raw: row.rawPercentage}
                }
                return {stage: "Searching", available: false}
            }
            if (vm.statusText === "CHECKING RESULT" || vm.statusText === "APPLIED / RENDERING")
                return {stage: "Awaiting independent measurement", available: false}
            if (directMode && vm.historyEvidenceAvailable === true && !vm.busy && !vm.canAdopt) {
                const restored = measuredRows(vm.restoredGlobalMatch, "Current restored PCM (measured, not M13 verified)")
                if (restored) return restored
                const historical = measuredRows(vm.historyGlobalMatch, "Historical measurement — not current PCM")
                if (historical) return {stage: historical.stage, available: historical.available,
                    raw: historical.raw, historical: true}
                return {stage: "History restored — current measurement unavailable", available: false}
            }
            return null
        }
        readonly property var achievedReport: {
            const reports = root.appAutoMatchModel ? root.appAutoMatchModel.achievedMatch : []
            if (!matching || !amountStore || !reports || reports.length !== 5) return null
            for (let i = 0; i < 5; ++i)
                if (Math.abs(reports[i].requested - amountStore.amountValue(i)) > 0.00001)
                    return null
            const report = reports[amountIndex]
            return report && report.available !== false && Number.isFinite(report.achieved) ? report : null
        }
        implicitWidth: boxWidth
        implicitHeight: ((labelAbove || labelBelow) ? 12 : 0) + dialSize + (directMode ? 2 : 28)
        readonly property real numericTop: amountStack.y + numericItem.y
        readonly property real numericHeight: numericItem.height
        readonly property real knobCenterY: amountStack.y + knobItem.y + knobItem.height / 2
        property alias numericField: numericItem
        readonly property real actualDialDiameter: knobItem.width

        // Used only by the Product screenshot qualification, never by DSP.
        function geometryValid(panel) {
            const k = knobItem.mapToItem(panel, 0, 0)
            if (directMode) {
                const l = lowerDomainLabel.mapToItem(panel,0,0)
                return (lowerDomainLabel.visible && !labelAbove && l.y >= k.y + knobItem.height - 0.5
                        && l.y + lowerDomainLabel.height <= panel.height + 0.5
                        && lowerDomainLabel.text === amountLabel
                        && Math.abs(l.x+lowerDomainLabel.width/2-k.x-knobItem.width/2)<=0.5)
                    && knobItem.visible && !numericItem.visible && !numericItem.enabled
                    && knobItem.directEndpoint && knobItem.selectionMode
                    && knobItem.directReliefValid()
                    && knobItem.editable === amountControl.live
                    && knobItem.formatEndpointDisplay(false, 0) === "—"
                    && knobItem.formatEndpointDisplay(true, 0) === "0%"
                    && knobItem.formatEndpointDisplay(true, 37.2) === "37%"
                    && knobItem.formatEndpointDisplay(true, -4.7) === "-5%"
                    && knobItem.formatEndpointDisplay(true, 100) === "100%"
                    && knobItem.formatEndpointDisplay(true, -100) === "-100%"
                    && knobItem.formatEndpointDisplay(true, 99.7) === "100%"
                    && knobItem.formatEndpointDisplay(true, 0.4) === "0%"
                    && knobItem.resolveDirectState(true, false, false, false) === "rest"
                    && knobItem.resolveDirectState(true, false, false, true) === "hover"
                    && knobItem.resolveDirectState(true, true, false, true) === "pressed"
                    && knobItem.resolveDirectState(false, false, true, false) === "active"
                    && knobItem.resolveDirectState(false, false, false, true) === "disabled"
                    && Math.abs(knobItem.width - dialSize) < 0.5
                    && Math.abs(knobItem.height - dialSize) < 0.5
                    && k.x >= -0.5 && k.y >= -0.5
                    && k.x + knobItem.width <= panel.width + 0.5
                    && k.y + knobItem.height <= panel.height + 0.5
            }
            const n = numericItem.mapToItem(panel, 0, 0)
            const e = numericItem.mapToItem(panel, numericItem.width, numericItem.height)
            return knobItem.visible && numericItem.visible
                && Math.abs(knobItem.width - dialSize) < 0.5
                && Math.abs(knobItem.height - dialSize) < 0.5
                && Math.abs(numericItem.width - amountFieldWidth) < 0.5
                && Math.abs(numericItem.height - 24) < 0.5
                && n.y >= k.y + knobItem.height - 0.5
                && Math.abs(k.x + knobItem.width / 2 - n.x - numericItem.width / 2) < 0.5
                && k.x >= -0.5 && k.y >= -0.5 && n.x >= -0.5
                && e.x <= panel.width + 0.5 && e.y <= panel.height + 0.5
                && knobItem.editable === amountControl.live
                && numericItem.enabled === (amountControl.live && !amountControl.buttonMode)
                && (amountControl.matching || (knobItem.value === 0 && numericItem.rawText === "—"))
        }
        function verifyDirectPushOnly() {
            if (!directMode || !knobItem.directReliefValid() || knobItem.rotaryPointerVisible
                || numericItem.visible || numericItem.enabled) return false
            const before = amountStore.amountValues.slice()
            knobItem.submit(0)
            knobItem.submit(43)
            knobItem.submit(100)
            return before.every((n,i) => n === amountStore.amountValues[i])
        }
        function exerciseEndpointToggle() {
            if (!live || !buttonMode || numericItem.enabled || !knobItem.selectionMode) return false
            const before = amountStore.amountValues.slice()
            knobItem.submit(43)
            if (!before.every((n,i) => n === amountStore.amountValues[i])) return false
            knobItem.selectionToggled()
            return true
        }
        function exerciseDraftContract() {
            if (!live || buttonMode) return false
            const vm = numericItem.viewModel
            const field = numericItem.fieldName
            for (const valid of ["0", "100", "43"]) {
                vm.setDraftFieldText(field, valid)
                if (!vm.commitDraft() || amountStore.amountValue(amountIndex) !== Number(valid))
                    return false
            }
            for (const invalid of ["43,7", "43.7", "101", "-1", ""]) {
                vm.setDraftFieldText(field, invalid)
                if (vm.commitDraft() || amountStore.amountValue(amountIndex) !== 43
                    || vm.validationField !== field) return false
            }
            vm.cancelDraft()
            if (numericItem.rawText !== "43" || vm.validationField !== "") return false
            vm.setDraftFieldText(field, "57")
            if (!numericItem.commitFromKeyboard() || amountStore.amountValue(amountIndex) !== 57
                    || !knobItem.activeFocus) return false
            vm.setDraftFieldText(field, "101")
            if (numericItem.commitFromKeyboard() || amountStore.amountValue(amountIndex) !== 57)
                return false
            vm.cancelDraft()
            return numericItem.rawText === "57" && vm.validationField === ""
        }

        QtObject {
            id: draftAdapter
            readonly property string validationField: amountControl.matching
                && !!amountControl.amountStore && amountControl.amountStore.amountError(amountControl.amountIndex).length > 0
                ? "matchAmount" + amountControl.amountIndex : ""
            readonly property string validationMessage: amountControl.amountStore
                ? amountControl.amountStore.amountError(amountControl.amountIndex) : ""
            function setDraftFieldText(field, raw) {
                if (amountControl.live)
                    amountControl.amountStore.setAmountDraft(amountControl.amountIndex, raw)
            }
            function commitDraft() {
                if (amountControl.live)
                    return amountControl.amountStore.commitAmount(amountControl.amountIndex)
                return false
            }
            function cancelDraft() {
                if (amountControl.live)
                    amountControl.amountStore.cancelAmountDraft(amountControl.amountIndex)
            }
        }
        Column {
            id: amountStack
            anchors.horizontalCenter: parent.horizontalCenter
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2
            Text {
                visible: amountControl.labelAbove
                width: amountControl.boxWidth
                height: 12
                horizontalAlignment: Text.AlignHCenter
                text: amountControl.amountLabel + (amountControl.buttonMode ? "" : " %")
                color: amountControl.directMode ? amountControl.hue : (amountControl.matching ? amountControl.primaryText : amountControl.secondaryText)
                font.family: "Segoe UI"
                font.pixelSize: 10
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 8
                font.weight: Font.DemiBold
            }
            StudioMatchKnob {
                id: knobItem
                objectName: amountControl.knobName
                width: amountControl.dialSize
                height: width
                anchors.horizontalCenter: parent.horizontalCenter
                prominent: amountControl.amountIndex === 0
                stepSize: 1
                selectionMode: amountControl.buttonMode
                directEndpoint: amountControl.directMode
                endpointGlyph: amountControl.amountIndex === 0 ? "adaptive-brain"
                    : amountControl.amountIndex >= 1 && amountControl.amountIndex <= 4
                    ? ["am-tonal","am-dynamics","am-stereo","am-loudness"][amountControl.amountIndex-1] : ""
                selectionOn: amountControl.endpointOn
                selectionMixed: amountControl.endpointMixed
                endpointAvailable: amountControl.endpointReport !== null && amountControl.endpointReport.available
                endpointValue: endpointAvailable ? amountControl.endpointReport.raw : 0
                endpointStage: amountControl.endpointReport ? amountControl.endpointReport.stage : ""
                endpointHistorical: !!amountControl.endpointReport && amountControl.endpointReport.historical === true
                readonly property var previousRow: {
                    const vm = root.appAutoMatchModel
                    const rows = vm && vm.previousGlobalMatch
                    return amountControl.directMode && rows && rows.length === 5
                        ? rows[amountControl.amountIndex] : null
                }
                previousScoreAvailable: !!previousRow && previousRow.available === true && Number.isFinite(previousRow.achieved)
                previousScore: previousScoreAvailable ? previousRow.achieved : 0
                onDirectActivated: {
                    if (amountControl.directMode)
                        amountControl.amountStore.startEndpoint(amountControl.amountIndex)
                }
                onSelectionToggled: {
                    if (!amountControl.directMode && amountControl.buttonMode)
                        amountControl.amountStore.toggleEndpoint(amountControl.amountIndex)
                }
                interactionHint: amountControl.buttonMode
                    ? (root.endpointDirectMode
                       ? (amountControl.amountIndex === 0 ? "Start Joint AutoMatch on all domains."
                           : "Start " + amountControl.amountLabel + " AutoMatch on the current ordinary chain.")
                       : (amountControl.amountIndex === 0 ? "Select all / clear all matching domains."
                           : "Enable or exclude " + amountControl.amountLabel + " matching."))
                      + "\nClick or press Space / Enter. H means historical; no current-result arc is shown."
                    : (amountControl.amountIndex === 0
                    ? "Overall strength of the reference match."
                    : "Strength of matching in the " + amountControl.amountLabel + " domain.")
                    + "\nDrag vertically or use the wheel / arrow keys in 1% steps."
                accentColor: amountControl.hue
                breathingPhase: root.autoMatchBreath
                // The selected endpoint is the work request, not the
                // currently evaluated DSP family. TOTAL remains idle on
                // single-domain requests, including zero/absent preview.
                breathingEnabled: amountControl.matching && root.autoMatchBreathing
                    && (amountControl.directMode
                        ? (!amountControl.amountStore.lastRequestBalance && root.directEndpointBreath(amountControl.amountStore.lastEndpointIndex, amountControl.amountIndex))
                        : amountControl.amountIndex === 0 || (root.autoMatchDomainMask & (1 << (amountControl.amountIndex - 1))) !== 0)
                achievedAvailable: !amountControl.buttonMode && amountControl.achievedReport !== null
                achievedScope: amountControl.amountIndex === 0 && achievedAvailable
                    && amountControl.achievedReport.requestedDomainCount !== undefined
                    && amountControl.achievedReport.requestedDomainCount < 4
                    ? "Requested domains only (" + amountControl.achievedReport.requestedDomainCount + "/4)" : ""
                achievedValue: achievedAvailable ? amountControl.achievedReport.achieved : 0
                effectiveTargetValue: achievedAvailable ? amountControl.achievedReport.target : value
                value: amountControl.matching && amountControl.amountStore
                    ? amountControl.amountStore.amountValue(amountControl.amountIndex) : 0
                editable: amountControl.live
                opacity: amountControl.matching ? 1.0 : 0.50
                onValueEdited: function(nextValue) {
                    amountControl.amountStore.setAmountValue(amountControl.amountIndex, nextValue)
                }
                Accessible.name: amountControl.directMode
                    ? (amountControl.amountIndex === 0 ? "AutoMatch" : amountControl.amountLabel + " AutoMatch") + ", " + knobItem.endpointDisplayText
                    : amountControl.amountLabel + (amountControl.buttonMode
                    ? (amountControl.endpointMixed ? " partially selected" : amountControl.endpointOn ? " selected" : " not selected")
                    : " match amount")
            }
            Text {
                id: lowerDomainLabel
                visible: amountControl.labelBelow
                width: amountControl.boxWidth
                height: 12
                horizontalAlignment: Text.AlignHCenter
                text: amountControl.amountLabel
                color: amountControl.directMode ? amountControl.hue : (amountControl.matching ? amountControl.primaryText : amountControl.secondaryText)
                font.family: "Segoe UI"
                font.pixelSize: 10
                fontSizeMode: Text.HorizontalFit
                minimumPixelSize: 8
                font.weight: Font.DemiBold
            }
            StudioNumericField {
                id: numericItem
                visible: !amountControl.directMode
                objectName: "autoMatchPanelAmount_" + amountControl.amountIndex
                anchors.horizontalCenter: parent.horizontalCenter
                width: implicitWidth
                height: implicitHeight
                compact: true
                compactFieldWidth: amountControl.amountFieldWidth
                showLabel: false
                inputHorizontalMargin: 4
                inputPixelSize: 13
                labelText: amountControl.amountLabel + " %"
                fieldName: "matchAmount" + amountControl.amountIndex
                rawText: amountControl.buttonMode
                    ? (amountControl.endpointMixed ? "MIX" : amountControl.endpointOn ? "ON" : "OFF")
                    : amountControl.matching && amountControl.amountStore
                    ? amountControl.amountStore.amountDrafts[amountControl.amountIndex] : "—"
                viewModel: draftAdapter
                commitFocusTarget: knobItem
                enabled: amountControl.live && !amountControl.buttonMode
                opacity: amountControl.matching ? 1.0 : 0.45
                interactionHint: amountControl.buttonMode ? "Selection state. Use the circular button." : "0–100% in 1% steps · Enter or click away to apply · Esc to cancel"
            }
        }
    }

    // M18 Product-authorized output choice. The File menu remains
    // disabled until the application owns the complete M18 gate bundle.
    // No QML surface can mint a Ticket or invoke a detached worker.
    // The native Product action remains authoritative. Five compact
    // Canvas knobs and fields share session amounts; direct search and the
    // docked review preserve explicit consent without a second dialog.
    QtObject {
        id: autoMatchAmounts
        property var amountValues: [100, 100, 100, 100, 100]
        property var amountDrafts: ["100", "100", "100", "100", "100"]
        readonly property var amountProject: typeof projectSession !== "undefined" ? projectSession : null
        function restoreProjectAmounts() {
            if (!amountProject || amountProject.autoMatchAmounts === undefined) return
            const restored = Array.from(amountProject.autoMatchAmounts)
            if (restored.length !== 5) return
            amountValues = restored
            amountDrafts = restored.map(n => String(n))
        }
        function persistAmountValues(next) {
            // Direct commands must never write the historical preference,
            // even through a hidden control or a legacy signal.
            if (root.endpointDirectMode) return false
            if (amountProject && amountProject.setAutoMatchAmounts !== undefined
                && !amountProject.setAutoMatchAmounts(next)) return false
            amountValues = next
            return true
        }
        Component.onCompleted: restoreProjectAmounts()
        property Connections amountRestoreConnection: Connections {
            target: autoMatchAmounts.amountProject
            ignoreUnknownSignals: true
            function onAutoMatchAmountsRestored() {
                autoMatchAmounts.restoreProjectAmounts()
                autoMatchAmounts.resultsRequested = false
                autoMatchAmounts.historyRequested = false
                autoMatchAmounts.lastEndpointIndex = -1
                autoMatchAmounts.lastRequestBalance = false
            }
        }
        readonly property bool amountsEditable: !!root.appAutoMatchModel
            && !root.appAutoMatchModel.busy && !root.appAutoMatchModel.canAdopt
            && !root.appAutoMatchModel.transferReady && !root.monitorExclusive

        // Historical Amount/toggle preferences remain compatible. Direct
        // command buttons no longer edit Amount; their invocation owns its
        // parameters in the native operation rather than in saved fields.
        readonly property bool allEndpointsSelected: amountValues[0] > 0
            && amountValues.slice(1).every(n => n > 0)
        readonly property bool anyEndpointSelected: amountValues[0] > 0
            && amountValues.slice(1).some(n => n > 0)
        readonly property bool canDispatchAmounts: amountsEditable && !root.endpointDirectMode
            && (!root.endpointButtonMode || anyEndpointSelected)
        function endpointInvocationValues(index) {
            if (!Number.isInteger(index) || index < 0 || index > 4) return null
            if (index === 0) return [100,100,100,100,100]
            const result = [100,0,0,0,0]
            result[index] = 100
            return result
        }
        function endpointInvocationIndex(values) {
            if (!values || values.length !== 5 || values[0] !== 100) return -1
            if (values.slice(1).every(n => n === 100)) return 0
            let index = -1
            for (let i = 1; i < 5; ++i) {
                if (values[i] === 100 && index === -1) index = i
                else if (values[i] !== 0) return -1
            }
            return index
        }
        function startEndpoint(index) {
            const match = root.appAutoMatchModel
            if (!root.endpointDirectMode || !amountsEditable || !match || !match.canStart) return false
            if (!endpointInvocationValues(index)) return false
            // No Amount write before dispatch (and no stale mutation on
            // failure). Native Joint/Domain commands own their captured mask.
            const started = index === 0 ? match.startJoint() : match.startDomain(index - 1)
            if (started !== true) return false
            lastEndpointIndex = index
            lastRequestBalance = false
            historyRequested = false
            resultsRequested = true
            return true
        }
        function startBalance() {
            const match = root.appAutoMatchModel
            if (!root.endpointDirectMode || !amountsEditable || !match || !match.canBalance
                || typeof match.startBalance !== "function") return false
            if (match.startBalance() !== true) return false
            lastEndpointIndex = 0
            lastRequestBalance = true
            historyRequested = false
            resultsRequested = true
            return true
        }
        function endpointSelected(index) {
            if (root.endpointDirectMode)
                return lastEndpointIndex === 0 || lastEndpointIndex === index
            return index === 0 ? anyEndpointSelected : amountValues[0] > 0 && amountValues[index] > 0
        }
        function endpointValues() {
            const domains = amountValues.slice(1).map(n => amountValues[0] > 0 && n > 0 ? 100 : 0)
            return [domains.some(n => n > 0) ? 100 : 0].concat(domains)
        }
        function toggleEndpoint(index) {
            if (root.endpointDirectMode || !root.endpointButtonMode || !amountsEditable || index < 0 || index > 4) return false
            let next = endpointValues()
            if (index === 0) {
                next = allEndpointsSelected ? [0,0,0,0,0] : [100,100,100,100,100]
            } else {
                next[index] = next[index] > 0 ? 0 : 100
                next[0] = next.slice(1).some(n => n > 0) ? 100 : 0
            }
            if (!persistAmountValues(next)) return false
            amountDrafts = next.map(n => String(n))
            resultsRequested = false
            return true
        }
        function amountValue(index) { return amountValues[index] }
        function amountText(index) { return String(amountValues[index]) + "%" }
        function amountError(index) {
            if (root.endpointDirectMode) return ""
            const raw = String(amountDrafts[index]).trim()
            if (!/^[+-]?[0-9]+$/.test(raw))
                return "Enter a whole percentage (0–100)."
            const n = Number(raw)
            if (!Number.isInteger(n) || n < 0 || n > 100)
                return "Match amount must be between 0 and 100%."
            return ""
        }
        function setAmountDraft(index, raw) {
            if (root.endpointDirectMode || !amountsEditable || index < 0 || index > 4) return
            const next = amountDrafts.slice()
            next[index] = String(raw)
            amountDrafts = next
        }
        function cancelAmountDraft(index) {
            if (!amountsEditable) return
            setAmountDraft(index, String(amountValue(index)))
        }
        function commitAmount(index) {
            if (root.endpointDirectMode || !amountsEditable || index < 0 || index > 4 || amountError(index).length > 0) return false
            const n = Number(String(amountDrafts[index]).trim())
            const next = amountValues.slice()
            next[index] = n
            if (!persistAmountValues(next)) return false
            setAmountDraft(index, String(n))
            return true
        }
        function setAmountValue(index, next) {
            if (root.endpointDirectMode || !amountsEditable || index < 0 || index > 4
                || !Number.isFinite(next) || next < 0 || next > 100) return
            setAmountDraft(index, String(Math.round(next)))
            commitAmount(index)
        }

        property bool resultsRequested: false
        property bool historyRequested: false
        readonly property bool historyAvailable: !!root.appAutoMatchModel && (root.appAutoMatchModel.canUndo || root.appAutoMatchModel.canRedo || root.appAutoMatchModel.canResume
            || root.appAutoMatchModel.historyEvidenceAvailable === true)
        function toggleResults() {
            if (autoMatchResultsPanel.visible) closeResults()
            else openResults()
        }
        function openResults() {
            historyRequested = historyAvailable
            resultsRequested = true
        }
        property int lastEndpointIndex: -1
        property bool lastRequestBalance: false
        function closeResults() {
            historyRequested = false
            resultsRequested = false
            if (root.appAutoMatchModel && root.appAutoMatchModel.transferListening)
                root.appAutoMatchModel.stopTransferListening()
        }
        function startSearch() {
            const match = root.appAutoMatchModel
            if (!match || !match.canStart || match.canAdopt || !canDispatchAmounts) return false
            if (root.endpointDirectMode) return false
            // The prototype supplies only enabled/full or excluded/zero.
            // Legacy Amount mode retains exact validation and persistence.
            if (!root.endpointButtonMode)
                for (let i = 0; i < 5; ++i)
                    if (amountError(i).length > 0) return false
            const committed = root.endpointButtonMode ? endpointValues()
                : amountDrafts.map(raw => Number(String(raw).trim()))
            if (!persistAmountValues(committed)) return false
            amountDrafts = committed.map(n => String(n))
            const started = match.startProduct(amountValues[0]/100, amountValues[1]/100,
                amountValues[2]/100, amountValues[3]/100, amountValues[4]/100)
            // Start refusal is reported in the global status register.
            // Only an accepted operation requests the review surface.
            historyRequested = false
            resultsRequested = started === true
            return started === true
        }
    }

    // The real, read-only RAM advisor remains available without taking
    // the permanent AutoMatch/Prepare control surface.
    StudioProductDialog {
        id: prepareAdviceDialog
        accentColor: root.accent
        objectName: "prepareAdviceDialog"
        title: "Prepare · Sample rate / RAM"
        modal: false
        anchors.centerIn: parent
        width: Math.min(400, root.width - 36)
        height: Math.min(300, root.height - 36)
        onOpened: if (root.appMemoryAdvisor) root.appMemoryAdvisor.refresh()
        footer: RowLayout {
            Item { Layout.fillWidth: true }
            StudioButton {
                objectName: "prepareAdviceCloseButton"
                text: "Close"
                accentColor: root.accent
                Layout.rightMargin: 14; Layout.bottomMargin: 8
                onClicked: prepareAdviceDialog.close()
            }
        }
        contentItem: Rectangle {
                                    id: prepareRestorationView
                                    objectName: "prepareRestorationView"
                                    color: "#0F2030"
                                    border.color: "#1E354A"
                                    radius: 4

                                    ColumnLayout {
                                        anchors.fill: parent
                                        anchors.margins: 6
                                        spacing: 4

                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 6

                                            Rectangle {
                                                objectName: "sourceHealthCard"
                                                Layout.fillWidth: true
                                                Layout.preferredHeight: 28
                                                color: "#142838"; border.color: "#233A4E"; radius: 4
                                                Text { anchors.centerIn: parent; text: "ORIGINAL SOURCE"; color: root.textSecondary; font.pixelSize: 9; font.weight: Font.Bold }
                                            }

                                            Rectangle {
                                                objectName: "restorationPlanCard"
                                                Layout.fillWidth: true
                                                Layout.preferredHeight: 28
                                                color: "#142838"; border.color: "#233A4E"; radius: 4
                                                Text { anchors.centerIn: parent; text: "RESTORE · MOCKUP"; color: root.textSecondary; font.pixelSize: 9; font.weight: Font.Bold }
                                            }
                                        }

                                        // Read-only, actual Windows headroom guidance. This panel
                                        // never changes MASTER OUTPUT_RATE or starts SRC/Render.
                                        Rectangle {
                                            id: restorationControlsGroup
                                            objectName: "restorationControlsGroup"
                                            Layout.fillWidth: true
                                            Layout.fillHeight: true
                                            color: "#142838"
                                            border.color: "#233A4E"
                                            radius: 4

                                            onVisibleChanged: {
                                                if (visible && root.appMemoryAdvisor)
                                                    root.appMemoryAdvisor.refresh()
                                            }
                                            Connections {
                                                target: sourceSelection
                                                function onSourceChanged() {
                                                    if (restorationControlsGroup.visible
                                                            && prepareRestorationView.visible
                                                            && root.appMemoryAdvisor)
                                                        root.appMemoryAdvisor.refresh()
                                                }
                                            }
                                            ColumnLayout {
                                                anchors.fill: parent
                                                anchors.margins: 4
                                                spacing: 2
                                                RowLayout {
                                                    Layout.fillWidth: true
                                                    Layout.preferredHeight: 18
                                                    spacing: 4
                                                    Text {
                                                        text: "SAMPLE RATE / RAM"
                                                        color: "#A9C7D8"
                                                        font.family: "Segoe UI"
                                                        font.pixelSize: 9
                                                        font.weight: Font.DemiBold
                                                    }
                                                    Item { Layout.fillWidth: true }
                                                    Text {
                                                        objectName: "prepareMemoryDeviceStatus"
                                                        text: root.appMemoryAdvisor ? root.appMemoryAdvisor.statusText
                                                            : "UNAVAILABLE"
                                                        color: "#8FAAB9"
                                                        font.pixelSize: 9
                                                        elide: Text.ElideRight
                                                        Layout.maximumWidth: 120
                                                    }
                                                    Button {
                                                        objectName: "prepareMemoryRefresh"
                                                        text: "↻"
                                                        flat: true
                                                        font.pixelSize: 12
                                                        implicitWidth: 24
                                                        implicitHeight: 18
                                                        enabled: !!root.appMemoryAdvisor
                                                        onClicked: if (root.appMemoryAdvisor)
                                                            root.appMemoryAdvisor.refresh()
                                                        StudioTooltipDwell {
                                                            id: prepareRefreshDwell
                                                            anchors.fill: parent
                                                        }
                                                        ToolTip.text: "Refresh available RAM and audio device information"
                                                        ToolTip.visible: prepareRefreshDwell.ready
                                                        ToolTip.delay: 0
                                                        Accessible.name: "Refresh Prepare memory guidance"
                                                    }
                                                }
                                                GridLayout {
                                                    Layout.fillWidth: true
                                                    Layout.fillHeight: true
                                                    columns: 2
                                                    columnSpacing: 4
                                                    rowSpacing: 2
                                                    Repeater {
                                                        model: root.appMemoryAdvisor
                                                            ? root.appMemoryAdvisor.recommendations : []
                                                        Rectangle {
                                                            required property var modelData
                                                            Layout.fillWidth: true
                                                            Layout.fillHeight: true
                                                            Layout.minimumHeight: 19
                                                            radius: 3
                                                            color: "#0D2130"
                                                            border.color: modelData.kind === "recommended" ? "#3C786C"
                                                                : modelData.kind === "caution" ? "#806A3B"
                                                                : modelData.kind === "discouraged" ? "#82525A"
                                                                : modelData.kind === "blocked" ? "#B35A64"
                                                                : "#365064"
                                                            RowLayout {
                                                                anchors.fill: parent
                                                                anchors.leftMargin: 4
                                                                anchors.rightMargin: 3
                                                                spacing: 3
                                                                Text {
                                                                    text: modelData.rateLabel
                                                                    color: "#E0EBF2"
                                                                    font.pixelSize: 9
                                                                    font.weight: Font.DemiBold
                                                                    Layout.preferredWidth: 56
                                                                }
                                                                Text {
                                                                    id: adviceText
                                                                    text: modelData.label
                                                                    color: modelData.kind === "recommended" ? "#9DD8C2"
                                                                        : modelData.kind === "caution" ? "#F2CE82"
                                                                        : modelData.kind === "discouraged" ? "#F4A5AA"
                                                                        : modelData.kind === "blocked" ? "#FFB5BC"
                                                                        : "#91AABA"
                                                                    font.pixelSize: 9
                                                                    elide: Text.ElideRight
                                                                    Layout.fillWidth: true
                                                                    StudioTooltipDwell {
                                                                        id: prepareAdviceDwell
                                                                        anchors.fill: parent
                                                                    }
                                                                    ToolTip.text: modelData.details
                                                                    ToolTip.visible: prepareAdviceDwell.ready
                                                                    ToolTip.delay: 0
                                                                }
                                                            }
                                                            Accessible.name: modelData.rateLabel + ": " + modelData.label
                                                            Accessible.description: modelData.details
                                                        }
                                                    }
                                                }
                                                Text {
                                                    Layout.fillWidth: true
                                                    Layout.preferredHeight: 12
                                                    text: "PCM estimate · CPU not qualified"
                                                    font.pixelSize: 8
                                                    color: "#8FAAB9"
                                                    elide: Text.ElideRight
                                                    Accessible.description: "Minimum PCM estimate; CPU not qualified; refresh before allocation"
                                                    StudioTooltipDwell {
                                                        id: prepareEstimateDwell
                                                        anchors.fill: parent
                                                    }
                                                    ToolTip.text: "Minimum PCM estimate · CPU not qualified · refresh before allocation"
                                                    ToolTip.visible: prepareEstimateDwell.ready
                                                    ToolTip.delay: 0
                                                }
                                            }
                                        }
                                    }
                                }
    }

    FileDialog {
        id: m18ExportFileDialog
        objectName: "m18ExportFileDialog"
        title: "Export verified Master WAV"
        fileMode: FileDialog.SaveFile
        nameFilters: ["WAV audio (*.wav *.wave)"]
        onAccepted: {
            const formatIndex = root.m18PendingExportFormatIndex >= 0
                ? root.m18PendingExportFormatIndex : root.m18ExportFormatIndex
            root.m18PendingExportFormatIndex = -1
            const model = root.appM18ExportModel
            if (!model) return
            // Real native Product beginExport owns the exact WAV format,
            // post-readback verification, ACK and privacy-safe diagnostics.
            // Both SUCCESS and FAIL appear in the permanent M17 footer.
            model.beginExport(selectedFile, formatIndex)
        }
        onRejected: root.m18PendingExportFormatIndex = -1
    }
    StudioProductDialog {
        id: m18ExportFormatDialog
        accentColor: root.accent
        objectName: "m18ExportFormatDialog"
        parent: Overlay.overlay
        anchors.centerIn: parent
        title: "Export Master · WAV format"
        modal: true
        width: Math.min(420, root.width - 48)
        closePolicy: Popup.CloseOnEscape
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            StudioButton {
                objectName: "m18ExportFormatCancelButton"
                text: "Cancel"
                accentColor: root.accent
                Layout.bottomMargin: 8
                onClicked: m18ExportFormatDialog.reject()
            }
            StudioButton {
                objectName: "m18ExportFormatContinueButton"
                text: "Continue"
                tone: "primary"
                accentColor: root.accent
                Layout.rightMargin: 14; Layout.bottomMargin: 8
                onClicked: m18ExportFormatDialog.accept()
            }
        }
        contentItem: ColumnLayout {
            spacing: 10
            Label {
                Layout.fillWidth: true
                text: "Choose the final WAV encoding. The verified M17 Ceiling is unchanged. "
                    + "Existing files are never overwritten; use a new filename."
                color: root.textPrimary
                wrapMode: Text.Wrap
            }
            ComboBox {
                id: m18FormatChoice
                objectName: "m18ExportEncoding"
                Layout.fillWidth: true
                model: ["24-bit PCM · TPDF dither", "32-bit Float · no dither"]
                currentIndex: root.m18ExportFormatIndex
                onActivated: {
                    if (root.appM18ProjectSession)
                        root.appM18ProjectSession.chooseM18WavEncoding(currentIndex)
                }
            }
        }
        onAccepted: root.requestVerifiedWavExport(root.m18ExportFormatIndex)
    }

    // No M18 result dialog or independent progress window. The existing
    // Product M18 ViewModel drives M17's copper progress / inline receipt.

    // X/Alt+F4 is NOT permission to retry an absent Windows DEVICE.
    // Keep the in-RAM M17 MASTER or explicitly discard on shutdown.
    StudioProductDialog {
        id: m17RecoveryExitDialog
        accentColor: root.accent
        objectName: "m17RecoveryExitConfirmation"
        modal: true
        focus: true
        title: "Audio device unavailable"
        anchors.centerIn: parent
        width: Math.min(500, root.width - 36)
        closePolicy: Popup.CloseOnEscape
        contentItem: ColumnLayout {
            spacing: 12
            Label {
                Layout.fillWidth: true
                color: root.textPrimary
                wrapMode: Text.WordWrap
                text: "Windows could not verify a safe return from Master "
                    + "listening to the Source device. Your prepared Master "
                    + "remains in memory. Keep working and retry Return to "
                    + "Source, or explicitly exit and lose the unsaved Master."
            }
            RowLayout {
                Layout.fillWidth: true
                StudioButton {
                    accentColor: root.accent
                    tone: "primary"
                    objectName: "m17KeepRecoverySessionButton"
                    text: "Keep working"
                    onClicked: m17RecoveryExitDialog.close()
                }
                Item { Layout.fillWidth: true }
                StudioButton {
                    accentColor: root.error
                    objectName: "m17DiscardRecoverySessionButton"
                    text: "Discard unsaved Master and exit"
                    onClicked: {
                        root.m17ConfirmedDiscardExit = true
                        m17RecoveryExitDialog.close()
                        root.close()
                    }
                }
            }
        }
    }

    // File-menu text is only a caption; it does NOT create a native
    // keyboard accelerator. Install the real application-wide binding.
    // Reusing Ctrl+O for Replace Source is intentional: it always opens
    // the same source WAV chooser, preserving SOURCE admission checks.
    Shortcut {
        objectName: "sourceLoadShortcut"
        sequence: "Ctrl+O"
        context: Qt.ApplicationShortcut
        enabled: !root.monitorExclusive && !root.privateAutoHealReviewBlocked
        onActivated: sourceDialog.open()
    }
    Shortcut {
        sequence: "F10"
        context: Qt.ApplicationShortcut
        onActivated: desktopMenu.forceActiveFocus(Qt.ShortcutFocusReason)
    }

    onClosing: function(close) {
        // An attached unavailable review also retains exact ownership.
        // Never quit or manufacture a close gesture on its behalf.
        if (root.privateAutoHealReviewBlocked) {
            close.accepted = false
            return
        }
        // An async WAV candidate must never outlive a normal Product exit.
        // Cancel is nonblocking; keep the UI alive until the worker is
        // terminal and its transactional writer has finished rollback.
        // This takes precedence over the M17 discard-recovery exit.
        if (root.appM18ExportModel && root.appM18ExportModel.exportInProgress) {
            close.accepted = false
            root.appM18ExportModel.cancelExport()
            // M17's copper progress rail continues to show CANCELLING.
            // No modal dialog may be raised by the close guard.
            return
        }
        if (root.m17ConfirmedDiscardExit) {
            close.accepted = true
            Qt.quit()
            return
        }
        if (root.m17RecoveryExitRequired) {
            close.accepted = false
            if (!m17RecoveryExitDialog.opened)
                m17RecoveryExitDialog.open()
            return
        }
        if (root.monitorExclusive && !root.appTerminalMonitorViewModel.cancel()) {
            close.accepted = false
            return
        }
        if (playbackTransport.canStop) playbackTransport.stop()
        close.accepted = true
        Qt.quit()
    }

    // Neutral Item Pool holding real stateful target components for LayoutItemProxy
    Item {
        id: responsiveItemPool
        visible: false
        width: 0
        height: 0

        Rectangle {
            id: realWaveformPanel
            objectName: "sourceWaveformPanel"
            color: "#050C11"
            border.color: root.border
            radius: 5

            Rectangle {
                id: waveformRuler
                objectName: "waveformRuler"
                clip: true // timestamps stay inside the Source waveform panel
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 1
                height: 20; color: "#0A151D"
                RowLayout {
                    anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12
                    Label {
                        objectName: "activeWaveformScopeLabel"
                        text: root.referenceWaveformActive ? "REFERENCE WAVEFORM" : "SOURCE WAVEFORM"
                        ToolTip.text: root.referenceWaveformActive ? goldSelection.displayName : sourceSelection.displayName
                        ToolTip.visible: waveformNameHover.hovered && waveformNameDwell.ready
                        ToolTip.delay: 0
                        HoverHandler { id: waveformNameHover }
                        StudioTooltipDwell { id: waveformNameDwell; anchors.fill: parent }
                        color: root.referenceWaveformActive ? root.referenceAccent : root.textSecondary
                        font.pixelSize: 9; font.weight: Font.DemiBold
                    }
                    Item { Layout.fillWidth: true }
                    Label {
                        objectName: "sourceWaveformVisibleClock"
                        visible: root.displayedWaveform.canNavigate
                        Layout.maximumWidth: Math.max(0, waveformRuler.width - 130)
                        elide: Text.ElideRight
                        text: root.displayedWaveform.viewportStartText.slice(0,8)
                            + " · " + root.displayedWaveform.viewportEndText.slice(0,8)
                        color: "#647682"; font.family: "Consolas"; font.pixelSize: 9
                        HoverHandler { id: waveformClockHover }
                        ToolTip.text: root.displayedWaveform.viewportStartText
                            + " — " + root.displayedWaveform.viewportEndText
                        ToolTip.visible: (waveformClockHover.hovered && waveformClockDwell.ready)
                        ToolTip.delay: 0
                        StudioTooltipDwell {
                            id: waveformClockDwell
                            anchors.fill: parent
                        }
                    }
                }
            }
            WaveformItem {
                id: waveformOverview
                objectName: "sourceWaveformOverview"
                anchors.left: parent.left; anchors.right: parent.right; anchors.top: waveformRuler.bottom; anchors.bottom: parent.bottom
                anchors.leftMargin: 12; anchors.rightMargin: 12; anchors.topMargin: 6; anchors.bottomMargin: 6
                presentation: root.displayedWaveform
                positionFrames: root.monitorExclusive
                    && root.appTerminalMonitorViewModel
                    && root.appTerminalMonitorViewModel.masterDurationFrames > 0
                    && sourceWaveform.sourceFrameCount > 0
                    ? Math.min(sourceWaveform.sourceFrameCount,
                        Math.floor(root.appTerminalMonitorViewModel.masterPositionFrames
                            * sourceWaveform.sourceFrameCount
                            / root.appTerminalMonitorViewModel.masterDurationFrames))
                    : (root.pairedAuditionActive || auditionSelector.sourcePlayheadVisible
                        || root.referenceWaveformActive) ? playbackTransport.positionFrames : 0
                durationFrames: root.monitorExclusive
                    ? sourceWaveform.sourceFrameCount
                    : root.displayedWaveform.sourceFrameCount
                waveformColor: root.referenceWaveformActive ? root.referenceAccent : root.accent
                zeroLineColor: "#29414F"
                // White cue over emerald REFERENCE is discernible even in
                // dense peaks; original SOURCE and MASTER keep amber cue.
                playheadColor: root.referenceWaveformActive ? root.textPrimary
                    : (root.monitorExclusive || root.pairedAuditionActive || auditionSelector.sourcePlayheadVisible
                        ? root.warning : "transparent")
                overrangeColor: root.error
                regionColor: root.referenceWaveformActive ? Qt.alpha(root.referenceAccent,0.16)
                    : workspaceAccentTheme.mastering ? "#2A87A95C" : Qt.alpha(workspaceAccentTheme.primary, 0.16)
                regionHandleColor: "#E6EEF0"
                visible: root.displayedWaveform.ready && root.displayedWaveform.sourceFrameCount > 0
                activeFocusOnTab: visible
                enabled: !root.monitorExclusive
                    && (!root.pairedAuditionActive || root.activeAuditionRegion.controlsEnabled)
                KeyNavigation.backtab: clearRegionButton
                KeyNavigation.tab: restoreWorkspaceButton
                Accessible.role: Accessible.Pane
                Accessible.name: (root.referenceWaveformActive ? "Reference" : "Source")
                    + (root.displayedWaveform.channelCount === 2
                        ? " waveform, separate left and right lanes" : " waveform, mono lane")
                Accessible.description: root.referenceWaveformActive
                    ? "Click to seek within Reference, drag to pan and zoom independently"
                    : "Click to seek, drag to pan, Shift drag to create an Audition Region"
            }
            // MASTER sees the same waveform timeline, but click-to-seek
            // addresses only the anonymous DEVICE monitor's MASTER frames.
            // No SOURCE region drag or SOURCE sink seek is permitted.
            MouseArea {
                objectName: "masterWaveformSeek"
                anchors.fill: waveformOverview
                visible: root.monitorExclusive && waveformOverview.visible
                    && !!root.appTerminalMonitorViewModel
                    && root.appTerminalMonitorViewModel.monitorControllable
                enabled: visible
                acceptedButtons: Qt.LeftButton
                cursorShape: Qt.PointingHandCursor
                onClicked: function(mouse) {
                    const vm=root.appTerminalMonitorViewModel
                    const total=sourceWaveform.sourceFrameCount
                    if (!vm || total <= 0 || vm.masterDurationFrames <= 0
                        || width <= 0) return
                    const sourceFrame=sourceWaveform.sourceFrameAtVisibleFraction(
                        mouse.x / width)
                    if (sourceFrame < 0) return
                    const masterFrame=Math.min(vm.masterDurationFrames,
                        Math.floor(sourceFrame * vm.masterDurationFrames / total))
                    vm.seekMaster(masterFrame)
                }
            }
            Rectangle {
                visible: waveformOverview.visible && root.displayedWaveform.channelCount === 2
                anchors.left: waveformOverview.left; anchors.right: waveformOverview.right; anchors.verticalCenter: waveformOverview.verticalCenter
                height: 12; color: "#071117"
                Rectangle { anchors.verticalCenter: parent.verticalCenter; width: parent.width; height: 1; color: "#20313D" }
            }
            Label { objectName: "sourceWaveformLeftLane"; anchors.left: waveformOverview.left; anchors.leftMargin: 4; anchors.top: waveformOverview.top; anchors.topMargin: 2; visible: waveformOverview.visible && root.displayedWaveform.channelCount === 2; text: "L"; color: root.textSecondary; font.pixelSize: 10 }
            Label { objectName: "sourceWaveformRightLane"; anchors.left: waveformOverview.left; anchors.leftMargin: 4; anchors.bottom: waveformOverview.bottom; anchors.bottomMargin: 2; visible: waveformOverview.visible && root.displayedWaveform.channelCount === 2; text: "R"; color: root.textSecondary; font.pixelSize: 10 }
            Label { objectName: "sourceWaveformMonoLane"; anchors.left: waveformOverview.left; anchors.verticalCenter: waveformOverview.verticalCenter; visible: waveformOverview.visible && root.displayedWaveform.channelCount === 1; text: "C"; color: root.textSecondary; font.pixelSize: 10 }
            Label { id: sourceWaveformStatus; objectName: "sourceWaveformStatus"; anchors.centerIn: waveformOverview; width: waveformOverview.width - 40; visible: !root.displayedWaveform.ready || root.displayedWaveform.sourceFrameCount === 0; text: root.displayedWaveform.statusText; color: root.displayedWaveform.state === "FAILED" ? root.error : root.textSecondary; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; font.pixelSize: 12 }
            BusyIndicator { objectName: "sourceWaveformBuildingIndicator"; anchors.horizontalCenter: sourceWaveformStatus.horizontalCenter; anchors.bottom: sourceWaveformStatus.top; running: root.displayedWaveform.state === "BUILDING"; visible: running }
            StudioButton { objectName: "sourceWaveformRetryButton"; anchors.horizontalCenter: sourceWaveformStatus.horizontalCenter; anchors.top: sourceWaveformStatus.bottom; anchors.topMargin: 8; text: "Retry waveform analysis"; visible: root.displayedWaveform.state === "FAILED"; onClicked: root.displayedWaveform.requestRetry() }
            Label { anchors.right: waveformOverview.right; anchors.bottom: waveformOverview.bottom; visible: waveformOverview.visible && root.displayedWaveform.hasOverrange; text: root.referenceWaveformActive ? "Reference peaks exceed 1.0" : "Source peaks exceed 1.0"; color: root.error; font.pixelSize: 10 }
        }

        Rectangle {
            id: realControlStrip
            objectName: "controlStrip"
            color: "transparent"
            border.color: root.border
            radius: 5
            RowLayout {
                objectName: "controlStripContent"
                anchors.fill: parent
                anchors.leftMargin: root.upperStripHorizontalPadding
                anchors.rightMargin: root.upperStripHorizontalPadding
                spacing: 8
                // Shared transport, time and waveform navigation in visual order.
                TransportButton {
                    id: playPauseButton
                    objectName: "playPauseButton"
                    compact: false
                    primary: true
                    accentColor: root.accent
                    useWorkspaceAccent: !workspaceAccentTheme.mastering
                    accentBright: workspaceAccentTheme.mastering ? "#66DCFF" : workspaceAccentTheme.bright
                    accentDark: workspaceAccentTheme.mastering ? "#20566B" : workspaceAccentTheme.dark
                    iconKind: (root.monitorExclusive
                        ? root.masterTransportPlaying : playbackTransport.isPlaying)
                        ? "pause" : "play"
                    enabled: !root.privateAutoHealReviewBlocked && (root.monitorExclusive
                        ? !!root.appTerminalMonitorViewModel
                            && root.appTerminalMonitorViewModel.monitorControllable
                        : (playbackTransport.canPlay || playbackTransport.canPause))
                    KeyNavigation.backtab: referenceOpenButton
                    KeyNavigation.tab: stopButton
                    onClicked: root.toggleCurrentTransport()
                    Accessible.name: root.monitorExclusive
                        ? (root.masterTransportPlaying ? "Pause Master" : "Play Master")
                        : (playbackTransport.isPlaying ? "Pause" : "Play")
                }
                TransportButton {
                    id: stopButton
                    objectName: "stopButton"
                    accentColor: root.accent
                    compact: false
                    iconKind: "stop"
                    enabled: !root.privateAutoHealReviewBlocked && (root.monitorExclusive
                        ? !!root.appTerminalMonitorViewModel
                            && root.appTerminalMonitorViewModel.monitorControllable
                        : playbackTransport.canStop)
                    KeyNavigation.backtab: playPauseButton
                    KeyNavigation.tab: zoomOutButton
                    onClicked: root.stopCurrentTransport()
                    Accessible.name: root.monitorExclusive ? "Stop Master" : "Stop"
                }
                Rectangle {
                    objectName: "transportTimeModule"
                    Layout.preferredWidth: 246
                    Layout.preferredHeight: 38
                    color: "#050D12"
                    border.color: root.border
                    radius: 5
                    RowLayout {
                        anchors.fill: parent; anchors.leftMargin: 16; anchors.rightMargin: 16; spacing: 16
                        ColumnLayout { spacing: 1
                            Label { text: "CURRENT POSITION"; color: root.textSecondary; font.pixelSize: 8; font.weight: Font.DemiBold }
                            Label { objectName: "playbackTimeLabel"; text: root.monitorExclusive
                                    && root.appTerminalMonitorViewModel
                                ? root.formattedMasterTime(root.appTerminalMonitorViewModel.masterPositionFrames)
                                : playbackTransport.positionLabel
                                color: root.textPrimary; font.family: "Consolas"; font.pixelSize: 18
                                elide: Text.ElideRight }
                        }
                        Rectangle { Layout.preferredWidth: 1; Layout.fillHeight: true; Layout.topMargin: 4; Layout.bottomMargin: 4; color: root.border }
                        ColumnLayout { spacing: 1
                            Label { text: "TOTAL DURATION"; color: root.textSecondary; font.pixelSize: 8; font.weight: Font.DemiBold }
                            Label { text: root.monitorExclusive
                                    && root.appTerminalMonitorViewModel
                                ? root.formattedMasterTime(root.appTerminalMonitorViewModel.masterDurationFrames)
                                : playbackTransport.durationLabel
                                color: root.textPrimary; font.family: "Consolas"; font.pixelSize: 18
                                elide: Text.ElideRight }
                        }
                    }
                }
                TransportButton { id: zoomOutButton; accentColor: root.accent; objectName: "waveformZoomOutButton"; iconKind: "zoom-out"; compact: true; diameterOverride: 32; glyphOverride: 18; enabled: root.displayedWaveform.canNavigate && !root.displayedWaveform.fullFit; KeyNavigation.backtab: stopButton; KeyNavigation.tab: zoomControl; onClicked: root.displayedWaveform.zoomOut(); Accessible.name: "Zoom out Source waveform" }
                Slider {
                    id: zoomControl
                    objectName: "waveformZoomControl"
                    Layout.preferredWidth: root.width < 1360 ? 100 : 160
                    Layout.minimumWidth: 80
                    from: 0.0; to: 1.0; stepSize: 0.001
                    enabled: root.displayedWaveform.canNavigate
                    activeFocusOnTab: true
                    KeyNavigation.backtab: zoomOutButton
                    KeyNavigation.tab: zoomInButton
                    onMoved: root.displayedWaveform.setZoomPosition(value)
                    Accessible.name: "Continuous Source waveform zoom"
                    Binding { target: zoomControl; property: "value"; value: root.displayedWaveform.zoomPosition; when: !zoomControl.pressed }
                    background: Rectangle {
                        x: zoomControl.leftPadding
                        y: zoomControl.topPadding + (zoomControl.availableHeight - height) / 2
                        width: zoomControl.availableWidth
                        height: 8; radius: 4; color: "#15232D"; border.color: "#324A5B"; clip: true
                        Rectangle {
                            anchors.left: parent.left
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.leftMargin: 1
                            height: 4
                            width: Math.max(0, (parent.width - 2) * zoomControl.visualPosition)
                            radius: 2
                            color: zoomControl.enabled ? root.accent : "#586773"
                        }
                    }
                    handle: Rectangle {
                        x: zoomControl.leftPadding + zoomControl.visualPosition * (zoomControl.availableWidth - width)
                        y: zoomControl.topPadding + (zoomControl.availableHeight - height) / 2
                        width: 16; height: width; radius: width / 2
                        gradient: Gradient {
                            GradientStop { position: 0; color: zoomControl.enabled ? (zoomControl.pressed ? "#324A5B" : "#DDE6F3") : "#586773" }
                            GradientStop { position: 1; color: "#263844" }
                        }
                        border.color: zoomControl.activeFocus ? root.accent : "#425663"
                        border.width: zoomControl.activeFocus ? 2 : 1
                    }
                }
                TransportButton { id: zoomInButton; accentColor: root.accent; objectName: "waveformZoomInButton"; iconKind: "zoom-in"; compact: true; diameterOverride: 32; glyphOverride: 18; enabled: root.displayedWaveform.canNavigate && root.displayedWaveform.zoomPosition < 1.0; KeyNavigation.backtab: zoomControl; KeyNavigation.tab: fitSourceButton; onClicked: root.displayedWaveform.zoomIn(); Accessible.name: "Zoom in Source waveform" }
                TransportButton { id: fitSourceButton; accentColor: root.accent; objectName: "waveformFitSourceButton"; iconKind: "fit-source"; compact: true; diameterOverride: 32; glyphOverride: 18; enabled: root.displayedWaveform.canNavigate && !root.displayedWaveform.fullFit; KeyNavigation.backtab: zoomInButton; KeyNavigation.tab: auditionTargetSelector.firstTarget; onClicked: root.displayedWaveform.fitSource(); Accessible.name: "Fit complete Source waveform" }
                Item { objectName: "controlStripElasticCenter"; Layout.fillWidth: true }
                AuditionSourceSelector { id: auditionTargetSelector; enabled: true; masteringWorkspace: root.masteringWorkspace; targetSwitchHandler: function(target) { return root.requestAuditionTarget(target) }; objectName: "headerAuditionTargetSelector"; Layout.preferredWidth: implicitWidth; Layout.alignment: Qt.AlignVCenter; previousTabItem: fitSourceButton; nextTabItem: auditionStartEditor.firstField }
            }
        }

        Rectangle {
            id: realRegionPanel
            enabled: true
            objectName: "auditionRegionControls"
            color: "transparent"
            border.color: root.border
            radius: 5
            function verifyRegionLayout() {
                const controls = [auditionStartEditor.firstField, auditionStartEditor.lastField,
                    auditionEndEditor.firstField, auditionEndEditor.lastField,
                    fitRegionButton, loopRegionCheckBox, clearRegionButton]
                const reference = fitRegionButton.mapToItem(realRegionPanel, 0, 0)
                for (const control of controls) {
                    const p = control.mapToItem(realRegionPanel, 0, 0)
                    if (Math.abs(p.y - reference.y) > 0.5
                        || Math.abs(control.height - fitRegionButton.height) > 0.5
                        || p.x < 0 || p.x + control.width > realRegionPanel.width + 0.5)
                        return false
                }
                for (const pair of [[regionStartLabel, auditionStartEditor.firstField],
                                    [regionEndLabel, auditionEndEditor.firstField]]) {
                    const label = pair[0].mapToItem(realRegionPanel, 0, 0)
                    const field = pair[1].mapToItem(realRegionPanel, 0, 0)
                    if (label.x + pair[0].width > field.x
                        || Math.abs(label.y + pair[0].height / 2 - field.y - pair[1].height / 2) > 0.5)
                        return false
                }
                return true
            }
            RowLayout {
                objectName: "auditionRegionContent"
                visible: true
                enabled: true
                anchors.fill: parent
                anchors.leftMargin: root.upperStripHorizontalPadding
                anchors.rightMargin: root.upperStripHorizontalPadding
                anchors.topMargin: root.auditionRegionVerticalPadding
                anchors.bottomMargin: root.auditionRegionVerticalPadding
                spacing: 8
                RowLayout {
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 6
                    Label { id: regionStartLabel; text: "START"; color: root.textSecondary; font.pixelSize: 9; font.weight: Font.DemiBold; Layout.alignment: Qt.AlignVCenter }
                    SegmentedTimeEditor {
                        compact: true
                        useWorkspaceAccent: !workspaceAccentTheme.mastering
                        accentColor: root.accent
                        accentDark: workspaceAccentTheme.mastering ? "#00A8D8" : workspaceAccentTheme.primary
                        id: auditionStartEditor; objectName: "auditionRegionStartEditor"; objectPrefix: "auditionRegionStart"; endpointName: root.monitorExclusive ? "Master Region start" : "Audition Region start"
                        enabled: !root.monitorExclusive
                            && root.activeAuditionRegion.controlsEnabled
                            && root.activeAuditionRegion.hasRegion
                        readonly property var masterParts: root.masterRegionSegments(root.appTerminalMonitorViewModel ? root.appTerminalMonitorViewModel.masterRegionStartFrames : 0)
                        hoursText: root.monitorExclusive ? masterParts[0] : root.activeAuditionRegion.startHours
                        minutesText: root.monitorExclusive ? masterParts[1] : root.activeAuditionRegion.startMinutes
                        secondsText: root.monitorExclusive ? masterParts[2] : root.activeAuditionRegion.startSeconds
                        fractionText: root.monitorExclusive ? masterParts[3] : root.activeAuditionRegion.startFraction
                        previousTabItem: auditionTargetSelector.lastTarget; nextTabItem: auditionEndEditor.firstField
                        onCommitRequested: function(hours, minutes, seconds, fraction) {
                            if(root.monitorExclusive)root.updateSharedMasterRegion("start",hours,minutes,seconds,fraction)
                            else root.activeAuditionRegion.commitStartSegments(hours,minutes,seconds,fraction)
                        }
                        onEscapeRequested: if(!root.monitorExclusive)root.activeAuditionRegion.clearError()
                        onNudgeBackwardRequested: if(root.monitorExclusive)root.nudgeSharedMasterRegion("start",-1); else root.activeAuditionRegion.nudgeStartBackward()
                        onNudgeForwardRequested: if(root.monitorExclusive)root.nudgeSharedMasterRegion("start",1); else root.activeAuditionRegion.nudgeStartForward()
                    }
                }
                Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 28; color: root.border }
                RowLayout {
                    Layout.alignment: Qt.AlignVCenter
                    spacing: 6
                    Label { id: regionEndLabel; text: "END"; color: root.textSecondary; font.pixelSize: 9; font.weight: Font.DemiBold; Layout.alignment: Qt.AlignVCenter }
                    SegmentedTimeEditor {
                        compact: true
                        useWorkspaceAccent: !workspaceAccentTheme.mastering
                        accentColor: root.accent
                        accentDark: workspaceAccentTheme.mastering ? "#00A8D8" : workspaceAccentTheme.primary
                        id: auditionEndEditor; objectName: "auditionRegionEndEditor"; objectPrefix: "auditionRegionEnd"; endpointName: root.monitorExclusive ? "Master Region end exclusive" : "Audition Region end exclusive"
                        enabled: !root.monitorExclusive
                            && root.activeAuditionRegion.controlsEnabled
                            && root.activeAuditionRegion.hasRegion
                        readonly property var masterParts: root.masterRegionSegments(root.appTerminalMonitorViewModel ? root.appTerminalMonitorViewModel.masterRegionEndFrames : 0)
                        hoursText: root.monitorExclusive ? masterParts[0] : root.activeAuditionRegion.endHours
                        minutesText: root.monitorExclusive ? masterParts[1] : root.activeAuditionRegion.endMinutes
                        secondsText: root.monitorExclusive ? masterParts[2] : root.activeAuditionRegion.endSeconds
                        fractionText: root.monitorExclusive ? masterParts[3] : root.activeAuditionRegion.endFraction
                        previousTabItem: auditionStartEditor.lastField; nextTabItem: fitRegionButton
                        onCommitRequested: function(hours, minutes, seconds, fraction) {
                            if(root.monitorExclusive)root.updateSharedMasterRegion("end",hours,minutes,seconds,fraction)
                            else root.activeAuditionRegion.commitEndSegments(hours,minutes,seconds,fraction)
                        }
                        onEscapeRequested: if(!root.monitorExclusive)root.activeAuditionRegion.clearError()
                        onNudgeBackwardRequested: if(root.monitorExclusive)root.nudgeSharedMasterRegion("end",-1); else root.activeAuditionRegion.nudgeEndBackward()
                        onNudgeForwardRequested: if(root.monitorExclusive)root.nudgeSharedMasterRegion("end",1); else root.activeAuditionRegion.nudgeEndForward()
                    }
                }
                StudioButton { id: fitRegionButton; accentColor: root.accent; objectName: "waveformFitRegionButton"; text: "Fit Region"; iconKind: "fit-region"; minimumControlWidth: 80; enabled: !root.monitorExclusive && root.activeAuditionRegion.controlsEnabled && root.activeAuditionRegion.hasRegion; KeyNavigation.backtab: auditionEndEditor.lastField; KeyNavigation.tab: loopRegionCheckBox; onClicked: root.displayedWaveform.fitRegion(); Accessible.name: "Fit Audition Region in waveform" }
                Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 20; color: root.border }
                StudioToggle {
                    id: loopRegionCheckBox; objectName: "auditionRegionLoopCheckBox"
                    text: "Loop Region"
                    accentColor: root.accent
                    useFamilyAccent: !workspaceAccentTheme.mastering
                    checked: !root.monitorExclusive
                        && root.activeAuditionRegion.loopEnabled
                    enabled: !root.monitorExclusive && !root.pairedAuditionActive
                        && (root.activeAuditionRegion.canLoop || root.activeAuditionRegion.loopEnabled)
                    KeyNavigation.backtab: fitRegionButton
                    KeyNavigation.tab: clearRegionButton
                    onClicked: {
                        if (!root.monitorExclusive)
                            root.activeAuditionRegion.requestLoopEnabled(checked)
                    }
                    Accessible.name: root.monitorExclusive ? "Loop Master Region" : "Loop Audition Region"
                }
                Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: 20; color: root.border }
                StudioButton {
                    id: clearRegionButton; objectName: "auditionRegionClearButton"
                    text: "Clear Region"; accentColor: root.accent; iconKind: "clear-region"; minimumControlWidth: 80
                    enabled: !root.monitorExclusive && !root.pairedAuditionActive
                        && root.activeAuditionRegion.controlsEnabled
                        && root.activeAuditionRegion.hasRegion
                    KeyNavigation.backtab: loopRegionCheckBox
                    KeyNavigation.tab: waveformOverview
                    onClicked: {
                        if(!root.monitorExclusive)root.activeAuditionRegion.requestClearRegion()
                    }
                    Accessible.name: root.monitorExclusive ? "Clear Master Region" : "Clear Audition Region"
                }
                Item { Layout.fillWidth: true }
            }
            // The compact Region editor always remains visible. Under
            // monitorExclusive it edits only the independent MASTER
            // coordinates; the SOURCE region and waveform are untouched.
        }

        DspWorkspace {
            id: realDspWorkspace
            objectName: "dspWorkspace"
            globalHistoryHosted: true
            workspaceAccentColor: root.accent
            autoMatchModel: root.appAutoMatchModel
            breathingPhase: root.autoMatchBreath
            adapterModel: typeof dspChainAdapterModel !== "undefined" ? dspChainAdapterModel : null
            moduleActivationHandler: function(module) { root.activateOrFocusModule(module) }
            tearOffHandler: function(globalX,globalY) {
                // Legacy gesture is no longer an active UI path.
            }
            hostDetached: root.primaryDetached
            dockToggleHandler: function(host) {
                if (host && host.detachedWindow && host.activeModuleOverride)
                    root.dockFloatingById(host.activeModuleOverride.instanceId)
                else
                    root.detachSelectedModule()
            }
            gainViewModel: root.appGainViewModel
            eqViewModel: root.appEqViewModel
            spectrumViewModel: root.appSpectrumViewModel
            analysisStatusViewModel: typeof m21ProductStatusViewModel !== "undefined"
                ? m21ProductStatusViewModel : null
            errorsInGlobalStatusBar: true
            truePeakStaticViewModel: typeof truePeakStatic !== "undefined"
                ? truePeakStatic : null
            truePeakLiveViewModel: typeof truePeakLive !== "undefined"
                ? truePeakLive : null
            terminalPostLimiterTruePeak: root.appTerminalPostLimiterMeter
            // The context value is captured on root. Directly reading the
            // same-named child property here creates a QML binding loop.
            terminalLimiterViewModel: root.appTerminalLimiterViewModel
            terminalMonitorViewModel: root.appTerminalMonitorViewModel
            terminalProductActivation: root.appTerminalProductActivation
            masterListeningHandler: function() { return root.listenToPreparedMaster() }
            masterExportModel: root.appM18ExportModel
            masterExportHandler: function(formatIndex) {
                return root.requestVerifiedWavExport(formatIndex)
            }
            masterExportAutoReturnAvailable: root.m18AutoReturnForExportAvailable
            masterExportFormatIndex: root.m18ExportFormatIndex
            masterRateState: root.appMasterRateState
            memoryAdvisor: root.appMemoryAdvisor
            limiterOfflineGrProvider: typeof terminalPrivateGrViewModel !== "undefined"
                ? terminalPrivateGrViewModel : null
            m17GrTimelineFraction: root.m17GrTimelineFraction
            m17GrTimelineScope: root.m17GrTimelineScope
        }
    }

    // The FIRST floating module retains the exact original Main host.
    // Subsequent native windows are created only for other instance IDs.
    DspFloatingModuleWindow {
        id: floatingModuleWindow
        editorTarget: realDspWorkspace.editorHost
        moduleInstanceId: root.primaryDetachedInstanceId
        editorKind: root.primaryDetachedModule
            ? root.primaryDetachedModule.editorContentKey : ""
        dockReferenceWidth: root.primaryDockReferenceWidth
        dockReferenceHeight: root.primaryDockReferenceHeight
        moduleTitle: root.primaryDetachedModule
            ? root.primaryDetachedModule.displayName : "Module"
        familyAccent: root.primaryDetachedModule
            ? root.primaryDetachedModule.familyAccent : "#718092"
        detached: root.primaryDetached
        workspaceVisible: root.masteringWorkspace
        onRedockRequested: function(id) { root.dockFloatingById(id) }
    }
    Component {
        id: additionalFloatingWindowFactory
        DspFloatingModuleWindow {
            onRedockRequested: function(id) { root.dockFloatingById(id) }
        }
    }

    Rectangle {
        id: functionalPanelSeparator
        objectName: "functionalPanelSeparator"
        parent: root.contentItem
        z: 5
        visible: root.useAdaptiveDspComposition
        width: 1
        x: root.width-root.functionalPanelRightMargin-auditionTargetSelector.implicitWidth-7
        // Observe actual layout ancestry, including LayoutItemProxy
        // reparenting, so polish/resizing cannot leave a stale separator.
        function layoutY(item) {
            let value = 0
            for (let ancestor = item; ancestor && ancestor !== root.contentItem; ancestor = ancestor.parent)
                value += ancestor.y
            return value
        }
        y: layoutY(permanentWorkspaceSelector)
        height: Math.max(0, layoutY(auditionTargetSelector) + auditionTargetSelector.height - y)
        color: root.border
    }

    Column {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            id: applicationHeader
            objectName: "applicationHeader"
            width: parent.width
            height: 48
            color: root.surface
            border.color: root.border

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: root.functionalPanelRightMargin
                spacing: 12
                // Compact horizontal brand lockup, derived from the approved
                // large RGS badge (without its decorative cyan background waves).
                Item {
                    objectName: "headerBrandIconFrame"
                    Layout.preferredWidth: 40
                    Layout.preferredHeight: 40
                    Image {
                        id: headerAppIcon
                        objectName: "headerAppIcon"
                        anchors.fill: parent
                        // Keep the existing high-DPI native icon resources.
                        source: Screen.devicePixelRatio >= 2
                            ? "qrc:/qt/qml/Rgsml/Ui/resources/RGS_MasterLab_96x96.png"
                            : Screen.devicePixelRatio >= 1.25
                                ? "qrc:/qt/qml/Rgsml/Ui/resources/RGS_MasterLab_64x64.png"
                                : "qrc:/qt/qml/Rgsml/Ui/resources/RGS_MasterLab_40x40.png"
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: true
                    }
                    Rectangle {
                        objectName: "headerBrandIconBorder"
                        anchors.fill: parent
                        radius: 9
                        color: "transparent"
                        border.width: 1
                        border.color: "#30CFEA"
                        opacity: 0.8
                    }
                }
                StudioBrandLockup {
                    id: headerBrandLockup
                    objectName: "headerBrandLockup"
                    Layout.alignment: Qt.AlignVCenter
                    Layout.preferredWidth: implicitWidth
                    Layout.preferredHeight: implicitHeight
                }

                MenuBar {
                    id: desktopMenu
                    objectName: "desktopMenuBar"
                    Layout.preferredWidth: 370
                    Layout.fillHeight: true
                    background: Item { }
                    delegate: MenuBarItem {
                        id: menuBarItem
                        objectName: "desktopMenuBarItem_" + menuBarItem.text.replace("&", "")
                        implicitWidth: contentItem.implicitWidth + 24
                        implicitHeight: 48
                        contentItem: Text { objectName: "desktopMenuBarLabel_" + menuBarItem.text.replace("&", ""); text: menuBarItem.text.replace("&", ""); color: menuBarItem.highlighted ? root.textPrimary : root.textSecondary; font.family: "Segoe UI"; font.pixelSize: 14; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                        background: Rectangle { color: menuBarItem.highlighted ? root.surfaceRaised : "transparent" }
                    }
                    Menu {
                        objectName: "desktopFileMenu"
                        popupType: Popup.Item
                        width: 230
                        title: "&File"; background: Rectangle { color: root.surface; border.color: root.border }
                        StudioMenuItem { text: "New Project"; enabled: false }
                        StudioMenuItem { objectName: "menuOpenProject"; text: "Open Project…"; enabled: !root.monitorExclusive; onTriggered: projectOpenDialog.open() }
                        MenuSeparator { }
                        StudioMenuItem { objectName: "menuOpenSource"; text: (sourceSelection.hasSource ? "Replace Source" : "Open Source") + "\tCtrl+O"; enabled: !root.monitorExclusive && !root.privateAutoHealReviewBlocked; onTriggered: sourceDialog.open() }
                        StudioMenuItem { objectName: "menuOpenGold"; text: goldSelection.hasGold ? "Replace Reference" : "Open Reference"; enabled: root.masteringWorkspace && !root.monitorExclusive; onTriggered: goldDialog.open() }
                        StudioMenuItem { objectName: "menuClearGold"; text: "Clear Reference"; enabled: root.masteringWorkspace && !root.monitorExclusive && goldSelection.hasGold; onTriggered: goldSelection.clearGold() }
                        MenuSeparator { }
                        StudioMenuItem { objectName: "menuSaveProjectAs"; text: "Save Project As…"; enabled: projectSession.canSaveProject; onTriggered: projectSaveDialog.open() }
                        StudioMenuItem {
                            objectName: "menuExportMaster"
                            text: "Export verified Master…"
                            enabled: !!root.appM18ExportModel
                                && (root.appM18ExportModel.canExport
                                    || root.m18AutoReturnForExportAvailable)
                            onTriggered: m18ExportFormatDialog.open()
                        }
                        MenuSeparator { }
                        StudioMenuItem { text: "Exit"; onTriggered: root.close() }
                    }
                    Menu {
                        id: desktopEditMenu
                        objectName: "desktopEditMenu"
                        popupType: Popup.Item
                        width: 230
                        title: "&Edit"
                        delegate: StudioMenuItem {}
                        background: Rectangle { color: root.surface; border.color: root.border }
                        StudioMenuItem {
                            objectName: "menuUndoDspChainChange"
                            text: root.historyLabel(false)
                            enabled: root.historyOwner(false).length > 0
                            onTriggered: root.changeGlobalHistory(false)
                        }
                        StudioMenuItem {
                            objectName: "menuRedoDspChainChange"
                            text: root.historyLabel(true)
                            enabled: root.historyOwner(true).length > 0
                            onTriggered: root.changeGlobalHistory(true)
                        }
                        MenuSeparator { }
                        StudioMenuItem {
                            objectName: "menuCopyAutoMatchVerification"
                            text: root.autoMatchVerificationCopyLabel
                            enabled: root.autoMatchVerificationAvailable
                            onTriggered: root.copyAutoMatchVerification()
                        }
                        StudioMenuItem {
                            objectName: "menuCopyRestoredMeasurement"
                            text: "Copy restored measurement"
                            enabled: root.autoMatchRestoredMeasurementAvailable
                            onTriggered: root.appAutoMatchModel.copyRestoredMeasurement()
                        }
                        StudioMenuItem {
                            objectName: "menuCopyAutoMatchDiagnostics"
                            text: root.autoMatchDiagnosticsCopyLabel
                            enabled: root.autoMatchDiagnosticsAvailable
                            onTriggered: root.copyAutoMatchDiagnostics()
                        }
                        MenuSeparator { }
                        Menu {
                            id: autoMatchEngineMenu
                            objectName: "autoMatchEngineMenu"
                            title: "AutoMatch engine"
                            enabled: root.masteringWorkspace && !!root.appAutoMatchModel
                                && root.appAutoMatchModel.engineMenuAvailable === true
                            width: 250
                            popupType: Popup.Item
                            background: Rectangle { color: root.surface; border.color: root.border }
                            StudioMenuItem {
                                text: (root.appAutoMatchModel && root.appAutoMatchModel.engineChoice === "V1" ? "✓  " : "    ") + "V1 (comparison)"
                                enabled: !!root.appAutoMatchModel && root.appAutoMatchModel.engineMenuEditable === true
                                    && !root.monitorExclusive && !root.privateAutoHealReviewBlocked
                                onTriggered: root.appAutoMatchModel.selectEngine("V1")
                            }
                            StudioMenuItem {
                                text: (root.appAutoMatchModel && root.appAutoMatchModel.engineChoice === "V2" ? "✓  " : "    ") + "V2"
                                enabled: !!root.appAutoMatchModel && root.appAutoMatchModel.engineMenuEditable === true
                                    && !root.monitorExclusive && !root.privateAutoHealReviewBlocked
                                onTriggered: root.appAutoMatchModel.selectEngine("V2")
                            }
                            StudioMenuItem {
                                text: (root.appAutoMatchModel && root.appAutoMatchModel.engineChoice === "V2.1" ? "✓  " : "    ") + "V2.1 (experimental)"
                                enabled: !!root.appAutoMatchModel && root.appAutoMatchModel.engineMenuEditable === true
                                    && !root.monitorExclusive && !root.privateAutoHealReviewBlocked
                                onTriggered: root.appAutoMatchModel.selectEngine("V2.1")
                            }
                            StudioMenuItem {
                                text: (root.appAutoMatchModel && root.appAutoMatchModel.engineChoice === "V3" ? "✓  " : "    ") + "V3 (experimental)"
                                enabled: !!root.appAutoMatchModel && root.appAutoMatchModel.engineMenuEditable === true
                                    && !root.monitorExclusive && !root.privateAutoHealReviewBlocked
                                onTriggered: root.appAutoMatchModel.selectEngine("V3")
                            }
                            StudioMenuItem {
                                text: (root.appAutoMatchModel && root.appAutoMatchModel.engineChoice === "V2.1+V3" ? "✓  " : "    ") + "V2.1+V3 (experimental)"
                                enabled: !!root.appAutoMatchModel && root.appAutoMatchModel.engineMenuEditable === true
                                    && !root.monitorExclusive && !root.privateAutoHealReviewBlocked
                                onTriggered: root.appAutoMatchModel.selectEngine("V2.1+V3")
                            }
                            MenuSeparator {}
                            StudioMenuItem {
                                text: root.appAutoMatchModel && root.appAutoMatchModel.engineResultText
                                    ? "Last: " + root.appAutoMatchModel.engineResultText : "No search result"
                                enabled: false
                            }
                        }
                        StudioMenuItem { text: "Preferences"; enabled: false }
                        MenuSeparator { }
                        StudioMenuItem {
                            objectName: "menuQ0ResourcesIncomplete"
                            // All 16 immutable FIR files must be deployed
                            // beside the EXE. Missing/corrupt assets require
                            // repair of the installation, not user-selected
                            // folders or accidental developer overrides.
                            visible: root.appPrivateFirLibrary
                                && !root.appPrivateFirLibrary.originalQ0Ready
                            text: "Q0 FIR resources missing — reinstall app"
                            enabled: false
                        }
                    }
                    Menu {
                        id: desktopViewMenu
                        objectName: "desktopViewMenu"
                        popupType: Popup.Item
                        width: 230
                        title: "&View"
                        background: Rectangle { color: root.surface; border.color: root.border }
                        // FIX-UI-002: use the same live module-adapter list as
                        // the DSP chain/editor host. No positional DSP menu list.
                        Instantiator {
                            id: viewEditorInstantiator
                            objectName: "viewEditorInstantiator"
                            model: typeof dspChainAdapterModel !== "undefined"
                                && dspChainAdapterModel
                                ? dspChainAdapterModel.modules : []
                            delegate: StudioMenuItem {
                                readonly property var editorAdapter: modelData
                                readonly property string editorKey: editorAdapter
                                    ? editorAdapter.editorContentKey : ""
                                // Keep the historical smoke object names without
                                // hard-coding a menu entry for each DSP type.
                                objectName: "menuView" + editorKey.toLowerCase()
                                    .split("_").map(function(part) {
                                        return part.charAt(0).toUpperCase()
                                            + part.slice(1)
                                    }).join("")
                                text: editorAdapter ? editorAdapter.displayName : ""
                                enabled: root.masteringWorkspace && editorAdapter !== null
                                    && editorAdapter !== undefined
                                    && editorKey.length > 0
                                onTriggered: {
                                    if (enabled && editorAdapter && dspChainAdapterModel) {
                                        root.activateOrFocusModule(editorAdapter)
                                    }
                                }
                            }
                            onObjectAdded: (index, object) =>
                                desktopViewMenu.insertItem(index, object)
                            onObjectRemoved: (index, object) =>
                                desktopViewMenu.removeItem(object)
                        }
                        MenuSeparator { }
                        StudioMenuItem {
                            objectName: "menuDockUndockSelectedModule"
                            text: root.editorDetached ? "Dock selected module"
                                                      : "Undock selected module"
                            enabled: root.masteringWorkspace && !!root.statusDspModule
                            onTriggered: {
                                if (root.editorDetached)
                                    root.returnCurrentEditorToDock()
                                else
                                    root.detachSelectedModule()
                            }
                        }
                        MenuSeparator { }
                        StudioMenuItem {
                            objectName: "menuAutoMatch"
                            text: "AutoMatch"
                            enabled: root.masteringWorkspace && (root.endpointDirectMode || (!!root.appAutoMatchModel && root.appAutoMatchModel.canStart && autoMatchAmounts.canDispatchAmounts))
                            onTriggered: {
                                adaptiveContextWorkspace.activeContextMode = "GOLD_AUTOMATCH"
                                if (!root.endpointDirectMode) autoMatchAmounts.startSearch()
                            }
                        }
                        StudioMenuItem {
                            objectName: "menuAutoMatchResume"
                            text: "Resume prior match"
                            enabled: root.masteringWorkspace && !!root.appAutoMatchModel && root.appAutoMatchModel.canResume && !root.monitorExclusive
                            onTriggered: root.appAutoMatchModel.resume()
                        }
                        StudioMenuItem {
                            objectName: "menuTransferLinkedDsp"
                            text: "Transfer linked DSP…"
                            enabled: root.masteringWorkspace && !!root.appAutoMatchModel && root.appAutoMatchModel.canBeginTransfer
                                && !!root.statusDspModule && root.statusDspModule.linkedReadOnly && root.statusDspModule.editorContentKey !== "STREAMING_TRUE_PEAK_LIMITER"
                                && !root.monitorExclusive
                            onTriggered: {
                                adaptiveContextWorkspace.activeContextMode = "GOLD_AUTOMATCH"
                                autoMatchAmounts.resultsRequested = true
                                root.appAutoMatchModel.beginTransfer(root.statusDspModule.instanceId)
                            }
                        }
                        StudioMenuItem { text: "Zoom In\tCtrl++"; enabled: root.displayedWaveform.canNavigate; onTriggered: sourceWaveform.zoomIn() }
                        StudioMenuItem { text: "Zoom Out\tCtrl+-"; enabled: root.displayedWaveform.canNavigate && !root.displayedWaveform.fullFit; onTriggered: sourceWaveform.zoomOut() }
                        StudioMenuItem { text: "Fit Source\tHome"; enabled: root.displayedWaveform.canNavigate && !root.displayedWaveform.fullFit; onTriggered: sourceWaveform.fitSource() }
                        StudioMenuItem { text: "Fit Region"; enabled: !root.monitorExclusive && root.activeAuditionRegion.controlsEnabled && root.activeAuditionRegion.hasRegion; onTriggered: root.displayedWaveform.fitRegion() }
                    }
                    Menu {
                        title: "&Transport"
                        background: Rectangle { color: root.surface; border.color: root.border }
                        StudioMenuItem {
                            text: root.monitorExclusive
                                ? (root.masterTransportPlaying ? "Pause Master" : "Play Master")
                                : (playbackTransport.isPlaying ? "Pause\tSpace" : "Play\tSpace")
                            enabled: playPauseButton.enabled
                            onTriggered: root.toggleCurrentTransport()
                        }
                        StudioMenuItem { text: root.monitorExclusive ? "Stop Master" : "Stop"
                            enabled: stopButton.enabled; onTriggered: root.stopCurrentTransport() }
                        StudioMenuItem { text: "Listen to Master"
                            enabled: root.masteringWorkspace && root.canListenMaster
                            onTriggered: root.listenToPreparedMaster() }
                        StudioMenuItem { text: "Return to Source"
                            enabled: root.m17ReturnAvailable
                            onTriggered: root.returnFromM17Audition() }
                        MenuSeparator { }
                        StudioMenuItem {
                            text: !root.monitorExclusive && root.activeAuditionRegion.loopEnabled
                                ? "Disable Loop Region" : "Enable Loop Region"
                            enabled: !root.monitorExclusive
                                && (root.activeAuditionRegion.canLoop || root.activeAuditionRegion.loopEnabled)
                            onTriggered: {
                                if (!root.monitorExclusive)
                                    root.activeAuditionRegion.requestLoopEnabled(!root.activeAuditionRegion.loopEnabled)
                            }
                        }
                    }
                    Menu {
                        title: "&Help"
                        background: Rectangle { color: root.surface; border.color: root.border }
                        StudioMenuItem { text: "RGS MasterLab Help"; enabled: false }
                        StudioMenuItem { text: "About RGS MasterLab"; enabled: false }
                    }
                }

                Item { Layout.fillWidth: true }
                RowLayout {
                    id: permanentWorkspaceSelector
                    objectName: "permanentWorkspaceSelector"
                    spacing: 6
                    Layout.alignment: Qt.AlignRight | Qt.AlignVCenter
                    StudioWorkspaceButton {
                        id: restoreWorkspaceButton
                        objectName: "adaptiveModeToggle_Restoration"
                        text: "RESTORE"
                        Accessible.name: "Restore workspace"
                        Layout.minimumWidth: (auditionTargetSelector.implicitWidth-92-12)/2
                        Layout.preferredWidth: Layout.minimumWidth
                        Layout.maximumWidth: Layout.minimumWidth
                        subtitle: "SOURCE → RESTORED"
                        iconKind: "workspace-restore"
                        accentBright: workspaceAccentTheme.rpBright
                        accentDark: workspaceAccentTheme.rpDark
                        selected: !adaptiveContextWorkspace.matching
                        accentColor: workspaceAccentTheme.rpPrimary
                        KeyNavigation.backtab: waveformOverview
                        KeyNavigation.tab: masteringWorkspaceButton
                        ToolTip.text: "SOURCE → RESTORED workspace. Workspace selection does not change the audition signal."
                        ToolTip.visible: adaptiveModeToggle_RestorationDwell.ready
                        ToolTip.delay: 0
                        StudioTooltipDwell {
                            id: adaptiveModeToggle_RestorationDwell
                            anchors.fill: parent
                        }
                        onClicked: root.requestWorkspaceMode("PREPARE_RESTORATION")
                    }
                    StudioWorkspaceButton {
                        id: masteringWorkspaceButton
                        objectName: "adaptiveModeToggle_Gold"
                        text: "MASTERING"
                        Accessible.name: "Mastering workspace"
                        Layout.minimumWidth: (auditionTargetSelector.implicitWidth-92-12)/2
                        Layout.preferredWidth: Layout.minimumWidth
                        Layout.maximumWidth: Layout.minimumWidth
                        subtitle: "SOURCE → PROCESSED"
                        iconKind: "workspace-mastering"
                        accentBright: workspaceAccentTheme.amBright
                        accentDark: workspaceAccentTheme.amDark
                        selected: adaptiveContextWorkspace.matching
                        enabled: !root.privateAutoHealReviewBlocked
                        accentColor: workspaceAccentTheme.amPrimary
                        KeyNavigation.backtab: restoreWorkspaceButton
                        KeyNavigation.tab: sourceOpenButton
                        ToolTip.text: "SOURCE → PROCESSED workspace. REFERENCE is optional for manual DSP. Workspace selection does not change the audition signal."
                        ToolTip.visible: adaptiveModeToggle_GoldDwell.ready
                        ToolTip.delay: 0
                        StudioTooltipDwell {
                            id: adaptiveModeToggle_GoldDwell
                            anchors.fill: parent
                        }
                        onClicked: {
                            if (root.requestWorkspaceMode("GOLD_AUTOMATCH"))
                                prepareAdviceDialog.close()
                        }
                    }
                    Item { Layout.minimumWidth: 92; Layout.maximumWidth: 92; Layout.preferredHeight: 42 }

                }

            }
        }

        // Legacy standard container (inactive while adaptive composition is authoritative)
        ColumnLayout {
            id: standardMainLayout
            objectName: "mainColumnLayout"
            width: parent.width
            height: parent.height - applicationHeader.height - statusBar.height
            visible: !root.useAdaptiveDspComposition
            spacing: 6

            Rectangle {
                id: standardSourcePanel
                objectName: root.useAdaptiveDspComposition ? "standardSourceMetadataPanel" : "sourceMetadataPanel"
                Layout.fillWidth: true
                Layout.leftMargin: 12
                Layout.rightMargin: 12
                Layout.preferredHeight: 72
                color: root.panel
                border.color: root.border
                radius: 5

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    spacing: 12
                    Rectangle {
                        Layout.preferredWidth: 40; Layout.preferredHeight: 40; radius: 5; color: "#0E2632"; border.color: sourceSelection.hasSource ? root.accent : root.border
                        StudioIcon { anchors.centerIn: parent; width: 24; height: 24; kind: "source"; strokeColor: sourceSelection.hasSource ? root.accent : root.textSecondary }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.fillHeight: true; spacing: 3
                        Label { id: sourceDisplayNameStandard; Layout.fillWidth: true; visible: sourceSelection.hasSource; text: sourceSelection.hasSource ? sourceSelection.displayName + (root.masteringWorkspace && auditionSelector.restoredAvailable ? " · RESTORED SOURCE" : " · ORIGINAL SOURCE") : "No Source selected"; color: sourceSelection.hasSource ? root.textPrimary : root.textSecondary; font.family: "Segoe UI"; font.pixelSize: 14; font.weight: Font.DemiBold; elide: Text.ElideRight }
                        RowLayout {
                            Layout.fillWidth: true; spacing: 16
                            Label { visible: sourceSelection.hasSource; text: "FORMAT  " + sourceSelection.sampleFormatLabel; color: root.textSecondary; font.pixelSize: 10 }
                            Label { visible: sourceSelection.hasSource; text: "SAMPLE RATE  " + sourceSelection.sampleRateHz + " Hz"; color: root.textSecondary; font.pixelSize: 10 }
                            Label { visible: sourceSelection.hasSource; text: "BIT DEPTH  " + sourceSelection.sampleFormatLabel; color: root.textSecondary; font.pixelSize: 10 }
                            Label { visible: sourceSelection.hasSource; text: "CHANNELS  " + sourceSelection.channelLayoutLabel; color: root.textSecondary; font.pixelSize: 10 }
                            Label { visible: sourceSelection.hasSource; text: "DURATION  " + sourceSelection.durationLabel; color: root.textSecondary; font.pixelSize: 10 }
                            Label { visible: !sourceSelection.hasSource; text: "Choose a WAV Source to begin"; color: "#667783"; font.pixelSize: 10 }
                            Item { Layout.fillWidth: true }
                        }
                    }
                    StudioButton {
                        text: sourceSelection.hasSource ? "Replace Source" : "Open Source"
                        iconKind: "source-import"; tone: "primary"
                        illuminatedImport: true
                        accentColor: root.accent
                        importBright: workspaceAccentTheme.bright
                        importDark: workspaceAccentTheme.dark
                        iconStrokeColor: enabled ? importBright : "#65717C"
                        contentPadding: 8
                        Layout.preferredWidth: 134
                        enabled: !root.privateAutoHealReviewBlocked
                        onClicked: sourceDialog.open()
                        Accessible.name: text
                    }
                    StudioButton {
                        objectName: "referenceOpenButtonStandard"
                        enabled: !root.monitorExclusive
                        text: goldSelection.hasGold ? "Replace Reference" : "Open Reference"
                        iconKind: "reference-import"
                        illuminatedImport: true
                        iconStrokeColor: enabled ? importBright : "#52685F"
                        accentColor: root.referenceAccent
                        importBright: signalPalette.referenceBright
                        importDark: signalPalette.referenceDark
                        useSignalLabelColor: true
                        signalLabelColor: root.referenceAccent
                        tone: "secondary"
                        contentPadding: 8
                        Layout.preferredWidth: 157
                        onClicked: goldDialog.open()
                        Accessible.name: text
                    }
                }
            }

            LayoutItemProxy {
                id: standardWaveformProxy
                target: realWaveformPanel
                Layout.fillWidth: true
                Layout.preferredHeight: 180
            }

            LayoutItemProxy {
                id: standardControlStripProxy
                target: realControlStrip
                Layout.fillWidth: true
                Layout.preferredHeight: root.transportStripHeight
            }

            LayoutItemProxy {
                id: standardRegionPanelProxy
                target: realRegionPanel
                Layout.fillWidth: true
                Layout.preferredHeight: root.auditionRegionStripHeight
            }

            RowLayout {
                id: standardDspWorkspaceLayout
                objectName: "standardDspWorkspaceLayout"
                Layout.fillWidth: true
                Layout.fillHeight: true
                spacing: 8

                LayoutItemProxy {
                    id: standardChainProxy
                    target: realDspWorkspace.chainSelector
                    Layout.minimumWidth: 180
                    Layout.preferredWidth: 180
                    Layout.maximumWidth: 180
                    Layout.fillHeight: true
                }

                Item {
                    id: standardEditorSlot
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumWidth: 0
                    Layout.preferredWidth: 0
                    Layout.minimumHeight: 400
                    Layout.preferredHeight: 400
                    LayoutItemProxy {
                        id: standardDspEditorHostProxy
                        anchors.fill: parent
                        visible: !root.editorDetached
                        target: root.dockedEditorHost
                    }
                    // Placeholder occupies exactly the same geometry with
                    // or without a detached editor: NO unrelated reflow.
                    Rectangle {
                        objectName: "standardEditorDockDropZone"
                        anchors.fill: parent
                        visible: root.editorDetached
                        radius: 6
                        color: "#0B1622"
                        border.width: 1
                        border.color: "#27465F"
                        Column {
                            anchors.centerIn: parent
                            spacing: 10
                            StudioIcon {
                                objectName: "centerDockIcon"
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: 64
                                height: 64
                                kind: "dock-large"
                                strokeColor: "#6CBCE2"
                                strokeWidth: 1.5
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: "Dock"
                                font.family: "Segoe UI"
                                font.pixelSize: 15
                                font.weight: Font.DemiBold
                                color: "#BFEAF6"
                            }
                        }
                        MouseArea {
                            objectName: "centralDockButton"
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.returnCurrentEditorToDock()
                            Accessible.name: "Dock this floating module"
                            StudioTooltipDwell {
                                id: standardCenterDockTooltipDwell
                                anchors.fill: parent
                            }
                            ToolTip.text: "Dock floating module"
                            ToolTip.visible: standardCenterDockTooltipDwell.ready
                            ToolTip.delay: 0
                        }
                    }
                }
            }
        }

        // Authoritative minimum-first adaptive desktop composition
        ColumnLayout {
            id: compactMainLayout
            width: parent.width
            height: parent.height - applicationHeader.height - statusBar.height
            visible: root.useAdaptiveDspComposition
            spacing: 6

            Rectangle {
                id: compactSourcePanel
                objectName: root.useAdaptiveDspComposition ? "sourceMetadataPanel" : "compactSourceMetadataPanel"
                Layout.fillWidth: true
                Layout.leftMargin: 12
                Layout.rightMargin: 12
                Layout.minimumHeight: root.sourceTransportPanelHeight
                Layout.preferredHeight: root.sourceTransportPanelHeight
                Layout.maximumHeight: root.sourceTransportPanelHeight
                color: root.panel
                border.color: root.border
                radius: 5

                ColumnLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 12
                    anchors.rightMargin: 12
                    anchors.topMargin: 6
                    anchors.bottomMargin: 6
                    spacing: 3

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.preferredHeight: root.sourceCommandHeight
                        spacing: 12
                        Rectangle {
                            Layout.preferredWidth: 24; Layout.preferredHeight: 24; radius: 4; color: "#0E2632"; border.color: sourceSelection.hasSource ? root.accent : root.border
                            StudioIcon { anchors.centerIn: parent; width: 16; height: 16; kind: "source"; strokeColor: sourceSelection.hasSource ? root.accent : root.textSecondary }
                        }
                        ColumnLayout {
                            Layout.fillWidth: true; Layout.fillHeight: true; spacing: 1
                            Label { id: sourceDisplayName; objectName: "sourceDisplayName"; Layout.fillWidth: true; visible: sourceSelection.hasSource; text: sourceSelection.hasSource ? sourceSelection.displayName + (root.masteringWorkspace && auditionSelector.restoredAvailable ? " · RESTORED SOURCE" : " · ORIGINAL SOURCE") : "No Source selected"; color: sourceSelection.hasSource ? root.textPrimary : root.textSecondary; font.family: "Segoe UI"; font.pixelSize: 12; font.weight: Font.DemiBold; elide: Text.ElideRight }
                            RowLayout {
                                Layout.fillWidth: true; spacing: 12
                                Label { objectName: "sourceFormatMetadata"; visible: sourceSelection.hasSource; text: "FORMAT  " + sourceSelection.sampleFormatLabel; color: root.textSecondary; font.pixelSize: 9 }
                                Label { objectName: "sourceRateMetadata"; visible: sourceSelection.hasSource; text: "SAMPLE RATE  " + sourceSelection.sampleRateHz + " Hz"; color: root.textSecondary; font.pixelSize: 9 }
                                Label { objectName: "sourceBitDepthMetadata"; visible: sourceSelection.hasSource; text: "BIT DEPTH  " + sourceSelection.sampleFormatLabel; color: root.textSecondary; font.pixelSize: 9 }
                                Label { objectName: "sourceChannelsMetadata"; visible: sourceSelection.hasSource; text: "CHANNELS  " + sourceSelection.channelLayoutLabel; color: root.textSecondary; font.pixelSize: 9 }
                                Label { objectName: "sourceDurationMetadata"; visible: sourceSelection.hasSource; text: "DURATION  " + sourceSelection.durationLabel; color: root.textSecondary; font.pixelSize: 9 }
                                Label { visible: !sourceSelection.hasSource; text: "Choose a WAV Source to begin"; color: "#667783"; font.pixelSize: 9 }
                                Item { Layout.fillWidth: true }
                            }
                        }
                        RowLayout {
                            id: functionalImportRow
                            objectName: "functionalImportRow"
                            Layout.rightMargin: root.upperStripHorizontalPadding
                            spacing: 6
                            StudioButton {
                                id: sourceOpenButton; objectName: "sourceOpenButton"
                                enabled: !root.monitorExclusive && !root.privateAutoHealReviewBlocked
                                text: sourceSelection.hasSource ? "Replace Source" : "Open Source"
                                iconKind: "source-import"; tone: "primary"
                                illuminatedImport: true
                                accentColor: root.accent
                                importBright: workspaceAccentTheme.bright
                                importDark: workspaceAccentTheme.dark
                                iconStrokeColor: enabled ? importBright : "#65717C"
                                contentPadding: 8
                                Layout.minimumWidth: (auditionTargetSelector.implicitWidth-92-12)/2; Layout.preferredWidth: Layout.minimumWidth; Layout.maximumWidth: Layout.minimumWidth; Layout.preferredHeight: root.sourceCommandHeight
                                KeyNavigation.backtab: masteringWorkspaceButton
                                KeyNavigation.tab: referenceOpenButton
                                onClicked: sourceDialog.open()
                                Accessible.name: text
                            }
                            StudioButton {
                                id: referenceOpenButton; objectName: "referenceOpenButton"
                                enabled: root.masteringWorkspace && !root.monitorExclusive
                                text: goldSelection.hasGold ? "Replace Reference" : "Open Reference"
                                iconKind: "reference-import"
                                illuminatedImport: true
                                iconStrokeColor: enabled ? importBright : "#52685F"
                                accentColor: root.referenceAccent
                                importBright: signalPalette.referenceBright
                                importDark: signalPalette.referenceDark
                                useSignalLabelColor: true
                                signalLabelColor: root.referenceAccent
                                tone: "secondary"
                                contentPadding: 8
                                Layout.minimumWidth: (auditionTargetSelector.implicitWidth-92-12)/2; Layout.preferredWidth: Layout.minimumWidth; Layout.maximumWidth: Layout.minimumWidth; Layout.preferredHeight: root.sourceCommandHeight
                                KeyNavigation.backtab: sourceOpenButton
                                KeyNavigation.tab: playPauseButton
                                onClicked: goldDialog.open()
                                Accessible.name: text
                            }
                    Item {
                        id: globalHistoryPlaceholder
                        Layout.minimumWidth: 92
                        Layout.maximumWidth: 92
                        Layout.preferredHeight: root.sourceCommandHeight
                    }
                    Row {
                        id: globalHistoryControls
                        objectName: "globalHistoryControls"
                        spacing: 4
                        parent: root.contentItem
                        z: 6
                        x: root.width-root.functionalPanelRightMargin-92
                        y: functionalPanelSeparator.y
                        width: 92
                        height: functionalPanelSeparator.layoutY(sourceOpenButton)+sourceOpenButton.height-y
                        visible: root.useAdaptiveDspComposition
                        Repeater {
                            id: globalHistoryButtons
                            model: [false, true]
                            delegate: StudioButton {
                                id: historyButton
                                required property bool modelData
                                objectName: modelData ? "globalRedoButton" : "globalUndoButton"
                                width: 44
                                height: globalHistoryControls.height
                                minimumControlWidth: 0
                                contentPadding: 4
                                text: ""
                                iconKind: modelData ? "history-redo" : "history-undo"
                                accentColor: workspaceAccentTheme.primary
                                illuminatedAction: true
                                enabled: root.historyOwner(modelData).length > 0
                                Accessible.name: root.historyLabel(modelData)
                                ToolTip.text: root.historyLabel(modelData) + (modelData ? " (Ctrl+Y)" : " (Ctrl+Z)")
                                ToolTip.visible: historyDwell.ready
                                ToolTip.delay: 0
                                StudioTooltipDwell { id: historyDwell; anchors.fill: parent }
                                onClicked: root.changeGlobalHistory(modelData)
                            }
                        }
                    }
                        }
                    }

                    ColumnLayout {
                        id: compactControlsContainer
                        objectName: "compactControlsContainer"
                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        spacing: 2

                        LayoutItemProxy {
                            id: compactControlStripProxy
                            target: realControlStrip
                            Layout.fillWidth: true
                            Layout.minimumHeight: root.transportStripHeight
                            Layout.preferredHeight: root.transportStripHeight
                            Layout.maximumHeight: root.transportStripHeight
                        }

                        LayoutItemProxy {
                            id: compactRegionPanelProxy
                            target: realRegionPanel
                            Layout.fillWidth: true
                            Layout.minimumHeight: root.auditionRegionStripHeight
                            Layout.preferredHeight: root.auditionRegionStripHeight
                            Layout.maximumHeight: root.auditionRegionStripHeight
                        }
                    }
                }
            }

            // Compact Authored Bottom Split (~36% Left Context Area / ~64% Right DSP Editor Area)
            RowLayout {
                id: compactBottomSplit
                objectName: "compactBottomSplit"
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.leftMargin: 12
                Layout.rightMargin: 12
                spacing: 8

                // Left Context Area (~36% width, max 420 px width)
                Rectangle {
                    id: compactBottomLeft
                    objectName: "compactBottomLeft"
                    Layout.minimumWidth: root.fixedLeftColumnWidth
                    Layout.preferredWidth: root.fixedLeftColumnWidth
                    Layout.maximumWidth: root.fixedLeftColumnWidth
                    Layout.fillHeight: true
                    color: "transparent"

                    RowLayout {
                        anchors.fill: parent
                        spacing: 6

                        ColumnLayout {
                            Layout.minimumWidth: root.fixedContextColumnWidth
                            Layout.preferredWidth: root.fixedContextColumnWidth
                            Layout.maximumWidth: root.fixedContextColumnWidth
                            Layout.fillHeight: true
                            spacing: 6

                        // Upper Left: Waveform Host
                        LayoutItemProxy {
                            id: compactWaveformProxy
                            objectName: "compactWaveformHost"
                            target: realWaveformPanel
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Layout.minimumHeight: 135
                        }

                        // Permanent 4+1 control surface. Prepare shares its geometry
                        // but cannot act on AutoMatch or fabricate L4 parameters.
                        Rectangle {
                            id: adaptiveContextWorkspace
                            objectName: "adaptiveContextWorkspace"
                            Layout.fillWidth: true
                            Layout.minimumHeight: root.fixedContextHeight
                            Layout.preferredHeight: root.fixedContextHeight
                            Layout.maximumHeight: root.fixedContextHeight
                            color: root.panel
                            border.color: root.border
                            radius: 5
                            property string activeContextMode: "GOLD_AUTOMATCH"
                            readonly property bool matching: activeContextMode === "GOLD_AUTOMATCH"
                                && !root.privateAutoHealReviewBlocked
                            // Defensive presentation boundary for direct writes
                            // by existing native diagnostics or other callers.
                            onActiveContextModeChanged: {
                                if (root.privateAutoHealReviewBlocked && activeContextMode === "GOLD_AUTOMATCH")
                                    activeContextMode = "PREPARE_RESTORATION"
                            }
                            readonly property bool directMatching: matching && root.endpointDirectMode
                            readonly property bool commonControlShell: !matching || directMatching
                            readonly property int controlInset: 5
                            readonly property int profileStripHeight: commonControlShell ? 28 : 34
                            readonly property int actionStripHeight: 22
                            readonly property int stripGap: 2
                            readonly property int mainGlowClearance: 6
                            readonly property int commonDomainDiameter: 52
                            readonly property int commonMainDiameter: 58
                            readonly property int commonRowHeight: 72
                            // Exactly the outer AH cell centres: one eighth and seven eighths
                            // of the same inset content width.
                            readonly property real commonDomainCellWidth: (width-2*controlInset)/4
                            readonly property real directDomainColumnGap: 2*commonDomainCellWidth
                            // AH upper row is staggered by half a four-column cell.
                            readonly property int commonMainWidth: Math.max(commonMainDiameter,Math.floor(commonDomainCellWidth))
                            readonly property var domainNames: ["Tonal", "Dynamics", "Stereo", "Loudness"]
                            readonly property var domainColors: ["#E5BC55", "#E08C91", "#40B9E8", "#5ACB78"]

                            function verifyActionUnderlightContract() {
                                const layers = [autoMatchActionUnderlightHalo, autoMatchActionUnderlightCore]
                                for (const layer of layers) {
                                    const g = layer.gradient
                                    if (!g || g.orientation !== Gradient.Horizontal || g.stops.length !== 5)
                                        return false
                                    const s = g.stops
                                    if (s[0].position !== 0 || s[4].position !== 1
                                        || Math.abs(s[2].position - 0.5) > 0.001
                                        || Math.abs(s[1].position + s[3].position - 1) > 0.001
                                        || s[0].color.a !== 0 || s[4].color.a !== 0
                                        || Math.abs(s[1].color.a - s[3].color.a) > 0.001
                                        || s[2].color.a <= s[1].color.a || s[1].color.a <= 0)
                                        return false
                                }
                                return autoMatchActionUnderlight.visible ===
                                    (adaptiveContextWorkspace.matching && !adaptiveContextWorkspace.directMatching && root.autoMatchBreathing)
                            }
                            function workspaceShellDiagnostics() {
                                function rect(item, relative) {
                                    const p = item.mapToItem(relative, 0, 0)
                                    return [p.x, p.y, item.width, item.height, item.visible]
                                }
                                const domains = []
                                for (let i = 0; i < amountDomains.count; ++i) {
                                    const domain = amountDomains.itemAt(i)
                                    if (domain) domains.push([rect(domain, adaptiveContextWorkspace), domain.geometryValid(adaptiveContextWorkspace)])
                                }
                                return JSON.stringify({
                                    mode: activeContextMode, panel: [width,height],
                                    waveform: rect(compactWaveformProxy, root.contentItem),
                                    chain: rect(compactChainSlot, root.contentItem),
                                    masteringChainVisible: compactChainProxy.visible,
                                    masteringEditorVisible: compactDspEditorHostProxy.visible,
                                    rpChainVisible: rpChainSurface.visible,
                                    rpEditorVisible: rpEditorSurface.visible,
                                    left: rect(compactBottomLeft, root.contentItem),
                                    strip: rect(realControlStrip, root.contentItem),
                                    selector: rect(permanentWorkspaceSelector, applicationHeader),
                                    globalHistory: rect(globalHistoryControls, applicationHeader),
                                    balance: [rect(balanceAction, adaptiveContextWorkspace), balanceAction.diameter],
                                    auditionSelector: rect(auditionTargetSelector, realControlStrip),
                                    sourceImport: rect(sourceOpenButton, root.contentItem),
                                    brand: headerBrandLockup.visualDiagnostics(),
                                    fit: rect(fitSourceButton, realControlStrip),
                                    selected: [restoreWorkspaceButton.selected,masteringWorkspaceButton.selected],
                                    accents: [String(root.accent),String(playPauseButton.accentColor),String(auditionStartEditor.accentColor),String(auditionEndEditor.accentColor),String(loopRegionCheckBox.accentColor)],
                                    regionValid: realRegionPanel.verifyRegionLayout(),
                                    total: [rect(totalAmount, adaptiveContextWorkspace), totalAmount.geometryValid(adaptiveContextWorkspace)],
                                    domains: domains,
                                    actions: rect(directMatchActions, adaptiveContextWorkspace),
                                    status: rect(directMatchStatus, adaptiveContextWorkspace),
                                    profiles: rect(processingProfileRow, adaptiveContextWorkspace)
                                })
                            }
                            function verifyGlobalHistoryGeometry() {
                                const pos = globalHistoryControls.mapToItem(root.contentItem,0,0)
                                const workspacePos = permanentWorkspaceSelector.mapToItem(root.contentItem,0,0)
                                const imports = functionalImportRow.mapToItem(root.contentItem,0,0)
                                const audition = auditionTargetSelector.mapToItem(root.contentItem,0,0)
                                const separator = functionalPanelSeparator.mapToItem(root.contentItem,0,0)
                                if (!functionalPanelSeparator.visible || functionalPanelSeparator.width!==1
                                    || Math.abs(separator.x+7-imports.x)>1
                                    || Math.abs(separator.y-workspacePos.y)>1
                                    || Math.abs(separator.y+functionalPanelSeparator.height-audition.y-auditionTargetSelector.height)>1
                                    || !sourceOpenButton.verifyImportFace() || !referenceOpenButton.verifyImportFace()
                                    || Math.abs(restoreWorkspaceButton.height-masteringWorkspaceButton.height)>0.5
                                    || !globalHistoryControls.visible || globalHistoryButtons.count !== 2
                                    || Math.abs(globalHistoryControls.width-92)>0.5
                                    || Math.abs(workspacePos.x-imports.x)>1 || Math.abs(audition.x-imports.x)>1
                                    || Math.abs(pos.x+globalHistoryControls.width-imports.x-functionalImportRow.width)>1
                                    || Math.abs(auditionTargetSelector.width-functionalImportRow.width)>1
                                    || Math.abs(permanentWorkspaceSelector.width-functionalImportRow.width)>1
                                    || Math.abs(sourceOpenButton.width-referenceOpenButton.width)>0.5
                                    || Math.abs(restoreWorkspaceButton.width-masteringWorkspaceButton.width)>0.5
                                    || sourceOpenButton.height!==referenceOpenButton.height
                                    || Math.abs(pos.y-workspacePos.y)>1 || Math.abs(pos.y+globalHistoryControls.height-imports.y-functionalImportRow.height)>1
                                    || Math.abs(restoreWorkspaceButton.width-sourceOpenButton.width)>0.5
                                    || Math.abs(masteringWorkspaceButton.mapToItem(root.contentItem,0,0).x-referenceOpenButton.mapToItem(root.contentItem,0,0).x)>1)
                                    return false
                                for (let i=0;i<2;++i) {
                                    const b=globalHistoryButtons.itemAt(i)
                                    if (!b || !b.visible || Math.abs(b.width-44)>0.5 || Math.abs(b.height-globalHistoryControls.height)>0.5 || b.height<=b.width
                                        || Math.abs(b.x-i*48)>0.5 || b.y < -0.5
                                        || b.y+b.height>globalHistoryControls.height+0.5
                                        || b.enabled !== (root.historyOwner(i===1).length>0)) return false
                                }
                                return true
                            }
                            function verifyWorkspaceShellGeometry() {
                                const pos = permanentWorkspaceSelector.mapToItem(applicationHeader, 0, 0)
                                const auditionPos = auditionTargetSelector.mapToItem(realControlStrip, 0, 0)
                                const menuPos = desktopMenu.mapToItem(applicationHeader, 0, 0)
                                const sourcePos = sourceOpenButton.mapToItem(root.contentItem, 0, 0)
                                const headerPos = applicationHeader.mapToItem(root.contentItem, 0, 0)
                                const transportPos = realControlStrip.mapToItem(root.contentItem, 0, 0)
                                const fit = fitSourceButton.mapToItem(realControlStrip, 0, 0)
                                return Math.abs(width - root.fixedContextColumnWidth) <= 0.5
                                    && Math.abs(height - root.fixedContextHeight) <= 0.5
                                    && Math.abs(compactWaveformProxy.width - width) <= 0.5
                                    && compactWaveformProxy.height >= 135-0.5
                                    && Math.abs(compactChainSlot.width - root.fixedChainWidth) <= 0.5
                                    && compactChainProxy.visible === matching
                                    && rpChainSurface.visible === !matching
                                    && rpEditorSurface.visible === !matching
                                    && compactDspEditorHostProxy.visible === (matching && !root.editorDetached)
                                    && Math.abs(compactBottomLeft.width - root.fixedLeftColumnWidth) <= 0.5
                                    && Qt.colorEqual(playPauseButton.accentColor, root.accent)
                                    && Qt.colorEqual(auditionStartEditor.accentColor, root.accent)
                                    && Qt.colorEqual(auditionEndEditor.accentColor, root.accent)
                                    && Qt.colorEqual(loopRegionCheckBox.accentColor, root.accent)
                                    && permanentWorkspaceSelector.visible
                                    && restoreWorkspaceButton.visible && masteringWorkspaceButton.visible
                                    && restoreWorkspaceButton.text === "RESTORE"
                                    && restoreWorkspaceButton.selected === !matching
                                    && masteringWorkspaceButton.selected === matching
                                    && Qt.colorEqual(root.accent, matching ? workspaceAccentTheme.amPrimary : workspaceAccentTheme.rpPrimary)
                                    && headerBrandLockup.verifyBrandGeometry()
                                    && pos.x >= menuPos.x + desktopMenu.width
                                    && pos.y >= 0 && pos.y + permanentWorkspaceSelector.height <= applicationHeader.height + 0.5
                                    && verifyGlobalHistoryGeometry()
                                    && restoreWorkspaceButton.height >= 42 && masteringWorkspaceButton.height >= 42
                                    && restoreWorkspaceButton.verifyFace() && masteringWorkspaceButton.verifyFace()
                                    && auditionTargetSelector.visible
                                    && auditionTargetSelector.verifyWorkspaceTargets()
                                    && auditionPos.x >= fit.x + fitSourceButton.width
                                    && auditionPos.y >= 0 && auditionPos.y + auditionTargetSelector.height <= realControlStrip.height + 0.5
                                    && Math.abs(auditionPos.x + auditionTargetSelector.width - (realControlStrip.width - root.upperStripHorizontalPadding)) <= 1
                                    && headerPos.y + applicationHeader.height <= sourcePos.y + 0.5
                                    && sourcePos.y + sourceOpenButton.height <= transportPos.y + 0.5
                            }
                            function verifyH1ReadoutLayout() {
                                if (matching || !root.appRpH1Readout)
                                    return !rpDehumH1Status.visible && !rpDehumH1Measurement.visible
                                if (!rpDehumH1Status.visible || rpDehumH1Status.width <= 0) return false
                                const guide = rpGuidanceButton.mapToItem(rpChainSurface, 0, 0)
                                for (const control of [rpDehumH1Status, rpDehumH1Measurement]) {
                                    if (!control.visible) continue
                                    const pos = control.mapToItem(rpChainSurface, 0, 0)
                                    if (pos.x < 0 || pos.y < 0 || pos.x + control.width > rpChainSurface.width + 0.5
                                        || pos.y + control.height > guide.y + 0.5) return false
                                }
                                return true
                            }
                            function statusPosForGrid() {
                                return controlInset+profileStripHeight+stripGap+mainGlowClearance+commonRowHeight+4
                            }
                            function verifyAmountLayout() {
                                if (!verifyWorkspaceShellGeometry() || !realRegionPanel.verifyRegionLayout()) {
                                    console.warn("Workspace geometry failure: audition=" + auditionTargetSelector.geometryWitness()
                                        + " strip=" + realControlStrip.width + " selectorX=" + auditionTargetSelector.mapToItem(realControlStrip,0,0).x
                                        + " fitEnd=" + (fitSourceButton.mapToItem(realControlStrip,0,0).x+fitSourceButton.width))
                                    return false
                                }
                                if (commonControlShell) {
                                    if (processingProfileButtons.count !== 3 || !processingProfileRow.visible || !directMatchActions.visible
                                        || processingProfileRow.parent !== adaptiveContextWorkspace
                                        || directMatchActions.parent !== adaptiveContextWorkspace
                                        || Math.abs(processingProfileRow.x-controlInset)>0.5
                                        || Math.abs(processingProfileRow.y-controlInset)>0.5
                                        || Math.abs(directMatchActions.x-controlInset)>0.5
                                        || Math.abs(directMatchActions.y+directMatchActions.height-(height-controlInset))>0.5
                                        || Math.abs(processingProfileRow.width-(width-2*controlInset))>0.5
                                        || Math.abs(directMatchActions.width-processingProfileRow.width)>0.5
                                        || Math.abs(processingProfileRow.height-profileStripHeight)>0.5
                                        || Math.abs(directMatchActions.height-actionStripHeight)>0.5) return false
                                    const statusPos = directMatchStatus.mapToItem(adaptiveContextWorkspace,0,0)
                                    if (!directMatchStatus.visible || Math.abs(statusPos.x-(controlInset+commonMainWidth+8))>0.5
                                        || Math.abs(statusPos.y-(controlInset+profileStripHeight+stripGap+mainGlowClearance))>0.5
                                        || Math.abs(directMatchStatus.width-(width-2*controlInset-commonMainWidth-8))>0.5
                                        || Math.abs(directMatchStatus.height-commonRowHeight)>0.5) return false
                                    for (let i=0;i<processingProfileButtons.count;++i) {
                                        const slot=processingProfileButtons.itemAt(i)
                                        if (!slot || slot.requestedSelected !== (!!root.appAutoMatchModel && root.appAutoMatchModel.processingProfileKey === slot.modelData.storageKey)) return false
                                    }
                                    for (const action of [matchCancelAction,matchReviewAction,matchApplyAction]) {
                                        const pos=action.mapToItem(directMatchActions,0,0)
                                        if (!action.visible || action.width<=0 || pos.x < -0.5 || pos.y < -0.5
                                            || pos.x+action.width>directMatchActions.width+0.5
                                            || pos.y+action.height>directMatchActions.height+0.5) return false
                                    }
                                    if (!matching) {
                                        for (let i=0;i<processingProfileButtons.count;++i) {
                                            const slot=processingProfileButtons.itemAt(i)
                                            if (!slot || slot.profileButton.enabled !== (!!root.appAutoMatchModel && root.appAutoMatchModel.processingProfilesAvailable)) return false
                                        }
                                        if (matchCancelAction.enabled || matchReviewAction.enabled || matchApplyAction.enabled) return false
                                        const top=rpWorkspaceContent.mapToItem(adaptiveContextWorkspace,0,0).y
                                        if (top < processingProfileRow.y+processingProfileRow.height-0.5
                                            || top+rpWorkspaceContent.height>directMatchActions.y+0.5) return false
                                    }
                                }
                                if (!matching) {
                                    return rpWorkspaceContent.visible && !amWorkspaceContent.visible
                                        && rpWorkspaceHeading.text === "AutoHeal"
                                        && rpWorkspaceContent.verifyIndicators()
                                        && (auditionSelector.rawAvailable || !rpWorkspaceHeading.actionAvailable)
                                        && verifyH1ReadoutLayout()
                                        && rpEditorSurface.verifyLayout()
                                        && rpChainSurface.verifyRows()
                                }
                                if (!totalAmount.geometryValid(adaptiveContextWorkspace)
                                    || amountDomains.count !== 4
                                    || !realRegionPanel.verifyRegionLayout()) return false
                                if (directMatching) {
                                    if (adaptiveStartAction.visible || !directMatchStatus.visible || !directMatchActions.visible
                                        || !processingProfileRow.visible) return false
                                    const controls = [directMatchStatus, directMatchActions, processingProfileRow]
                                    for (const control of controls) {
                                        const pos = control.mapToItem(adaptiveContextWorkspace, 0, 0)
                                        if (pos.x < -0.5 || pos.y < -0.5 || pos.x + control.width > width + 0.5
                                            || pos.y + control.height > height + 0.5 || control.width <= 0) return false
                                    }
                                    const actionsTop = directMatchActions.mapToItem(adaptiveContextWorkspace, 0, 0).y
                                    // Qt GridLayout distributes fractional logical pixels among its
                                    // integer-sized cells. Keep visibility, hit geometry, style and
                                    // containment mandatory; exact aesthetic alignment is reported
                                    // independently by verifyDirectDomainAlignment().
                                    if (totalAmount.dialSize!==commonMainDiameter) return false
                                    if (balanceAction.visible && (!balanceAction.visualValid
                                        || Math.abs(balanceAction.diameter-commonDomainDiameter)>0.5
                                        || balanceAction.width > directDomainColumnGap)) return false
                                    const placed = []
                                    if (balanceAction.visible) {
                                        const pos=balanceAction.mapToItem(adaptiveContextWorkspace,0,0)
                                        if (pos.x < -0.5 || pos.y < -0.5
                                            || pos.x+balanceAction.width > width+0.5
                                            || pos.y+balanceAction.height > actionsTop+0.5) return false
                                        placed.push({x:pos.x,y:pos.y,w:balanceAction.width,h:balanceAction.height})
                                    }
                                    for (let i = 0; i < amountDomains.count; ++i) {
                                        const control = amountDomains.itemAt(i)
                                        if (!control || !control.geometryValid(adaptiveContextWorkspace)
                                            || control.dialSize!==commonDomainDiameter
                                            || (balanceAction.visible && Math.abs(control.actualDialDiameter-balanceAction.diameter)>0.5)
                                            || control.width < control.actualDialDiameter
                                            || control.height < control.actualDialDiameter) return false
                                        const pos=control.mapToItem(adaptiveContextWorkspace,0,0)
                                        // The cells may use the inset padding for rounding,
                                        // but cannot leave the panel or collide with the actions.
                                        if (pos.x < -0.5 || pos.y < -0.5
                                            || pos.x+control.width > width+0.5
                                            || pos.y+control.height > actionsTop+0.5) return false
                                        for (const prior of placed) {
                                            if (Math.min(pos.x+control.width,prior.x+prior.w)-Math.max(pos.x,prior.x)>0.5
                                                && Math.min(pos.y+control.height,prior.y+prior.h)-Math.max(pos.y,prior.y)>0.5)
                                                return false
                                        }
                                        placed.push({x:pos.x,y:pos.y,w:control.width,h:control.height})
                                    }
                                    return true
                                }
                                const actionPos = adaptiveStartAction.mapToItem(adaptiveContextWorkspace, 0, 0)
                                const numericPos = totalAmount.numericField.mapToItem(adaptiveContextWorkspace, 0, 0)
                                if (Math.abs(actionPos.y - numericPos.y) > 0.5
                                    || Math.abs(adaptiveStartAction.height - totalAmount.numericHeight) > 0.5
                                    || actionPos.x < numericPos.x + totalAmount.numericField.width
                                    || actionPos.x + adaptiveStartAction.width > adaptiveContextWorkspace.width + 0.5
                                    || adaptiveStartAction.width <= 0) return false
                                const titlePos = adaptiveAmountTitle.mapToItem(adaptiveContextWorkspace, 0, 0)
                                const profilePos = processingProfileRow.mapToItem(adaptiveContextWorkspace, 0, 0)
                                if (processingProfileButtons.count !== 3
                                    || titlePos.y + adaptiveAmountTitle.height > profilePos.y + 0.5
                                    || profilePos.y + processingProfileRow.height > actionPos.y + 0.5
                                    || Math.abs(profilePos.x - actionPos.x) > 0.5
                                    || Math.abs(processingProfileRow.width - adaptiveStartAction.width) > 0.5)
                                    return false
                                for (let i = 0; i < processingProfileButtons.count; ++i) {
                                    const slot = processingProfileButtons.itemAt(i)
                                    if (!slot || !slot.visible || !slot.profileButton.visible
                                        || slot.profileButton.enabled || slot.profileButton.checked
                                        || slot.width < 24 || slot.height < 24
                                        || Math.abs(slot.profileGlyph.width - 24) > 0.5
                                        || Math.abs(slot.profileGlyph.height - 24) > 0.5)
                                        return false
                                    const pos = slot.mapToItem(adaptiveContextWorkspace, 0, 0)
                                    if (pos.x < actionPos.x - 0.5
                                        || pos.x + slot.width > actionPos.x + adaptiveStartAction.width + 0.5)
                                        return false
                                }
                                for (let i = 0; i < amountDomains.count; ++i) {
                                    const control = amountDomains.itemAt(i)
                                    if (!control || !control.geometryValid(adaptiveContextWorkspace)) return false
                                }
                                return true
                            }
                            // Non-FQ visual diagnostic: preserve the historical ideal
                            // coordinates and tolerance; deviations are not functional
                            // failures. Actual panel/controls are captured for PO review.
                            function verifyDirectDomainAlignment() {
                                if (!directMatching) return true
                                const gridPos=commonDomainGrid.mapToItem(adaptiveContextWorkspace,0,0)
                                if (Math.abs(commonDomainGrid.width-2*commonDomainCellWidth-directDomainColumnGap)>0.5
                                    || Math.abs(commonDomainGrid.height-2*commonRowHeight)>0.5
                                    || Math.abs(gridPos.x+commonDomainGrid.width/2-width/2)>0.5
                                    || Math.abs(gridPos.y-statusPosForGrid())>0.5) return false
                                if (balanceAction.visible && (
                                    Math.abs(balanceAction.x+balanceAction.width/2-width/2)>0.5
                                    || Math.abs(balanceAction.y+balanceAction.height/2-gridPos.y-commonDomainGrid.height/2)>0.5
                                    || Math.abs(balanceAction.width-commonRowHeight)>0.5
                                    || Math.abs(balanceAction.height-commonRowHeight)>0.5
                                    || Math.abs(balanceAction.glyphAspect-(commonDomainCellWidth+directDomainColumnGap)/commonRowHeight)>0.01)) return false
                                for (let i=0;i<amountDomains.count;++i) {
                                    const control=amountDomains.itemAt(i)
                                    if (!control) return false
                                    const pos=control.mapToItem(adaptiveContextWorkspace,0,0)
                                    const expectedX=controlInset+(i%2)*3*commonDomainCellWidth
                                    const expectedCenter=expectedX+commonDomainCellWidth/2
                                    if (Math.abs(control.x-(i%2)*(commonDomainCellWidth+directDomainColumnGap))>0.5
                                        || Math.abs(control.y-Math.floor(i/2)*commonRowHeight)>0.5
                                        || Math.abs(control.width-commonDomainCellWidth)>0.5
                                        || Math.abs(control.height-commonRowHeight)>0.5
                                        || Math.abs(pos.x+control.width/2-expectedCenter)>0.5
                                        || Math.abs(pos.x-expectedX)>0.5 || pos.x<controlInset-0.5
                                        || pos.x+control.width>width-controlInset+0.5
                                        || Math.abs(pos.y-gridPos.y-Math.floor(i/2)*commonRowHeight)>0.5) return false
                                }
                                return true
                            }
                            // Independent screenshot witness: never let the
                            // legacy amount-layout contract certify direct UI.
                            function verifyDirectPushLayout() {
                                if (!root.endpointDirectMode || !directMatching || !matching
                                    || adaptiveStartAction.visible || !directMatchStatus.visible
                                    || !directMatchActions.visible || amountDomains.count !== 4
                                    || !totalAmount.verifyDirectPushOnly()) return false
                                for (let i = 0; i < amountDomains.count; ++i) {
                                    const control = amountDomains.itemAt(i)
                                    if (!control || !control.verifyDirectPushOnly()) return false
                                }
                                return verifyAmountLayout()
                            }
                            function verifyAmountEditorContract() {
                                if (!matching || !autoMatchAmounts.amountsEditable) return false
                                // Exercise the same pure predicate used by the live
                                // panel binding without manufacturing a failed DSP run.
                                if (!root.autoMatchFailedSearch({statusText: "SEARCH FAILED", transferBusy: false, transferReady: false})
                                    || root.autoMatchFailedSearch({statusText: "CANDIDATE READY", transferBusy: false, transferReady: false})
                                    || root.autoMatchFailedSearch({statusText: "SEARCHING", transferBusy: false, transferReady: false})
                                    || root.autoMatchFailedSearch({statusText: "SEARCH FAILED", transferBusy: false, transferReady: true})
                                    || root.autoMatchFailedSearch(null)) return false
                                const beforeValues = autoMatchAmounts.amountValues.slice()
                                const beforeDrafts = autoMatchAmounts.amountDrafts.slice()
                                const beforeResults = autoMatchAmounts.resultsRequested
                                try {
                                    if (root.endpointDirectMode) {
                                        if (!totalAmount.verifyDirectPushOnly()) return false
                                        for (let req = -1; req <= 5; ++req)
                                            for (let button = 0; button <= 4; ++button)
                                                if (root.directEndpointBreath(req, button) !== (req >= 0 && req <= 4 && (req === 0 || req === button))) return false
                                        for (let i = 0; i < amountDomains.count; ++i) {
                                            const control = amountDomains.itemAt(i)
                                            if (!control || !control.verifyDirectPushOnly()) return false
                                        }
                                        // Screenshot qualification tests the pure dispatch mapping only,
                                        // never starts an actual search by clicking a live control.
                                        for (let i = 0; i < 5; ++i) {
                                            const values = autoMatchAmounts.endpointInvocationValues(i)
                                            if (autoMatchAmounts.endpointInvocationIndex(values) !== i) return false
                                        }
                                        const owner = autoMatchAmounts.amountProject
                                        const stored = owner ? Array.from(owner.autoMatchAmounts).join(",") : ""
                                        if (autoMatchAmounts.persistAmountValues([0,0,0,0,0])
                                            || autoMatchAmounts.toggleEndpoint(0)
                                            || autoMatchAmounts.commitAmount(1)
                                            || autoMatchAmounts.startSearch()
                                            || autoMatchAmounts.canDispatchAmounts) return false
                                        autoMatchAmounts.setAmountDraft(2, "101")
                                        autoMatchAmounts.setAmountValue(0, 0)
                                        if (autoMatchAmounts.amountValues.join(",") !== beforeValues.join(",")
                                            || autoMatchAmounts.amountDrafts.join(",") !== beforeDrafts.join(",")
                                            || autoMatchAmounts.amountError(2) !== ""
                                            || autoMatchAmounts.resultsRequested !== beforeResults
                                            || (owner && Array.from(owner.autoMatchAmounts).join(",") !== stored)) return false
                                        return autoMatchAmounts.endpointInvocationValues(-1) === null
                                            && autoMatchAmounts.endpointInvocationValues(5) === null
                                            && autoMatchAmounts.endpointInvocationIndex([100,100,100,0,0]) === -1
                                            && autoMatchAmounts.endpointInvocationIndex([0,0,0,0,0]) === -1
                                    }
                                    if (root.endpointButtonMode) {
                                        // Test only the explicit presentation mode, without DSP dispatch.
                                        if (!autoMatchAmounts.persistAmountValues([80,90,85,95,90])) return false
                                        if (!autoMatchAmounts.allEndpointsSelected) return false
                                        if (!totalAmount.exerciseEndpointToggle()
                                            || autoMatchAmounts.anyEndpointSelected
                                            || autoMatchAmounts.canDispatchAmounts) return false
                                        const tonal = amountDomains.itemAt(0)
                                        if (!tonal || !tonal.exerciseEndpointToggle()
                                            || !autoMatchAmounts.endpointSelected(1)
                                            || autoMatchAmounts.allEndpointsSelected
                                            || !autoMatchAmounts.canDispatchAmounts
                                            || autoMatchAmounts.amountValues.join(",") !== "100,100,0,0,0") return false
                                        if (!totalAmount.exerciseEndpointToggle()
                                            || !autoMatchAmounts.allEndpointsSelected
                                            || autoMatchAmounts.amountValues.join(",") !== "100,100,100,100,100") return false
                                        const preferenceOwner = autoMatchAmounts.amountProject
                                        return !preferenceOwner || Array.from(preferenceOwner.autoMatchAmounts)
                                            .every(n => Number(n) === 100)
                                    }
                                    if (!totalAmount.exerciseDraftContract()) return false
                                    for (let i = 0; i < amountDomains.count; ++i) {
                                        const control = amountDomains.itemAt(i)
                                        if (!control || !control.exerciseDraftContract()) return false
                                    }
                                    const preferenceOwner = autoMatchAmounts.amountProject
                                    const storedBeforeInvalid = preferenceOwner && preferenceOwner.autoMatchAmounts !== undefined
                                        ? Array.from(preferenceOwner.autoMatchAmounts) : null
                                    autoMatchAmounts.setAmountDraft(2, "101")
                                    if (autoMatchAmounts.startSearch()
                                        || autoMatchAmounts.amountError(2).length === 0
                                        || autoMatchAmounts.resultsRequested) return false
                                    if (storedBeforeInvalid && !storedBeforeInvalid.every((n, i) =>
                                        Number(preferenceOwner.autoMatchAmounts[i]) === Number(n))) return false
                                    autoMatchAmounts.cancelAmountDraft(2)
                                    if (autoMatchResultsPanel.visible) return false
                                    autoMatchAmounts.setAmountValue(0, 70.4)
                                    if (autoMatchAmounts.amountValue(0) !== 70
                                        || autoMatchAmounts.amountDrafts[0] !== "70") return false
                                    autoMatchAmounts.setAmountValue(0, 70.6)
                                    return autoMatchAmounts.amountValue(0) === 71
                                        && autoMatchAmounts.amountDrafts[0] === "71"
                                        && (!storedBeforeInvalid || Number(preferenceOwner.autoMatchAmounts[0]) === 71)
                                } finally {
                                    if (!root.endpointDirectMode) autoMatchAmounts.persistAmountValues(beforeValues)
                                    autoMatchAmounts.amountDrafts = beforeDrafts
                                    autoMatchAmounts.resultsRequested = beforeResults
                                }
                            }

                            // Retain the same AM objects and their bindings while RP is visible.
                            ColumnLayout {
                                id: amWorkspaceContent
                                visible: adaptiveContextWorkspace.matching
                                anchors.fill: parent
                                anchors.margins: adaptiveContextWorkspace.commonControlShell ? adaptiveContextWorkspace.controlInset : 6
                                anchors.topMargin: adaptiveContextWorkspace.directMatching ? adaptiveContextWorkspace.controlInset+adaptiveContextWorkspace.profileStripHeight+adaptiveContextWorkspace.stripGap+adaptiveContextWorkspace.mainGlowClearance : 6
                                anchors.bottomMargin: adaptiveContextWorkspace.directMatching ? adaptiveContextWorkspace.controlInset+adaptiveContextWorkspace.actionStripHeight+adaptiveContextWorkspace.stripGap : 6
                                spacing: adaptiveContextWorkspace.directMatching ? 4 : 2
                                RowLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumHeight: adaptiveContextWorkspace.directMatching ? adaptiveContextWorkspace.commonRowHeight : 94
                                    Layout.preferredHeight: Layout.minimumHeight
                                    Layout.maximumHeight: Layout.minimumHeight
                                    spacing: 8
                                    AmountControl {
                                        id: totalAmount
                                        amountStore: autoMatchAmounts
                                        matching: adaptiveContextWorkspace.matching
                                        hue: root.accent
                                        amountIndex: 0
                                        knobName: "totalMatchAmountKnob"
                                        amountLabel: adaptiveContextWorkspace.directMatching ? "AutoMatch" : "Total Match"
                                        labelAbove: false
                                        dialSize: adaptiveContextWorkspace.directMatching ? adaptiveContextWorkspace.commonMainDiameter : 66
                                        boxWidth: adaptiveContextWorkspace.directMatching ? adaptiveContextWorkspace.commonMainWidth : 62
                                        Layout.preferredWidth: adaptiveContextWorkspace.directMatching ? adaptiveContextWorkspace.commonMainWidth : 68
                                        Layout.fillHeight: true
                                    }
                                    Item {
                                        id: matchStatusHost
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        Text {
                                            id: adaptiveAmountTitle
                                            visible: !adaptiveContextWorkspace.directMatching
                                            width: parent.width
                                            y: adaptiveContextWorkspace.directMatching ? directMatchStatus.y - height - 4 : 6
                                            text: adaptiveContextWorkspace.directMatching
                                                ? (autoMatchAmounts.lastEndpointIndex < 0 ? ""
                                                    : autoMatchAmounts.lastRequestBalance ? "Balance" : autoMatchAmounts.lastEndpointIndex === 0 ? "Joint"
                                                    : "Sequential · " + adaptiveContextWorkspace.domainNames[autoMatchAmounts.lastEndpointIndex - 1])
                                                : adaptiveContextWorkspace.matching ? "TOTAL MATCH %" : "RESTORATION"
                                            color: root.textPrimary
                                            font.family: "Segoe UI"
                                            font.pixelSize: 12
                                            font.weight: Font.Bold
                                            elide: Text.ElideRight
                                        }
                                        // Shared requested resource preference; actual consumption remains
                                        // separately gated by each admitted native operation.
                                        Row {
                                            id: processingProfileRow
                                            objectName: "processingProfileRow"
                                            parent: adaptiveContextWorkspace.commonControlShell ? adaptiveContextWorkspace : matchStatusHost
                                            x: adaptiveContextWorkspace.commonControlShell ? adaptiveContextWorkspace.controlInset : 0
                                            width: parent.width - (adaptiveContextWorkspace.commonControlShell ? 2*adaptiveContextWorkspace.controlInset : 0)
                                            height: adaptiveContextWorkspace.profileStripHeight
                                            y: adaptiveContextWorkspace.commonControlShell ? adaptiveContextWorkspace.controlInset : adaptiveStartAction.y-height-4
                                            z: 2
                                            spacing: 4
                                            Repeater {
                                                id: processingProfileButtons
                                                model: [
                                                    { key: "profile-background", storageKey: "background", title: "Background", hint: "Up to four workers; reduced offline thread priority." },
                                                    { key: "profile-balanced", storageKey: "balanced", title: "Balanced", hint: "Up to eight workers; normal offline thread priority." },
                                                    { key: "profile-high-performance", storageKey: "high-performance", title: "High Performance", hint: "Up to sixteen workers; elevated offline thread priority." }
                                                ]
                                                delegate: Item {
                                                    id: profileSlot
                                                    required property var modelData
                                                    property alias profileButton: profilePlaceholder
                                                    property alias profileGlyph: profileIcon
                                                    readonly property bool canSelect: adaptiveContextWorkspace.commonControlShell && !!root.appAutoMatchModel && root.appAutoMatchModel.processingProfilesAvailable
                                                    readonly property bool requestedSelected: adaptiveContextWorkspace.commonControlShell && !!root.appAutoMatchModel && root.appAutoMatchModel.processingProfileKey === modelData.storageKey
                                                    width: (processingProfileRow.width - 2 * processingProfileRow.spacing) / 3
                                                    height: processingProfileRow.height
                                                    StudioTooltipDwell {
                                                        id: profileDwell
                                                        anchors.fill: parent
                                                    }
                                                    ToolTip.visible: profileDwell.ready
                                                    ToolTip.delay: 0
                                                    ToolTip.text: modelData.title + (canSelect ? "\n" + modelData.hint + (requestedSelected ? "\nRequested. Click again for AUTO." : "\nClick to request at next safe batch.") : " — not available in this runtime")
                                                    Button {
                                                        id: profilePlaceholder
                                                        objectName: modelData.key + "Button"
                                                        anchors.fill: parent
                                                        enabled: profileSlot.canSelect
                                                        checkable: false
                                                        activeFocusOnTab: enabled
                                                        padding: 0
                                                        Accessible.name: modelData.title
                                                        Accessible.description: profileSlot.requestedSelected ? "Requested resource profile; click again for AUTO" : profileSlot.canSelect ? "Request resource profile" : "Processing profile not available"
                                                        onClicked: if (profileSlot.canSelect && enabled) root.appAutoMatchModel.toggleProcessingProfile(profileSlot.modelData.storageKey)
                                                        background: Rectangle {
                                                            radius: 4
                                                            color: profileSlot.requestedSelected ? "#203B48" : "#101D27"
                                                            border.color: profileSlot.requestedSelected ? "#69CDEB" : "#30434E"
                                                            border.width: profileSlot.requestedSelected ? 2 : 1
                                                        }
                                                        contentItem: Item {
                                                            StudioIcon {
                                                                id: profileIcon
                                                                anchors.centerIn: parent
                                                                kind: profileSlot.modelData.key
                                                                width: 24
                                                                height: 24
                                                            }
                                                        }
                                                    }
                                                }
                                            }
                                        }
                                        StudioSegmentButton {
                                            id: adaptiveStartAction
                                            visible: !adaptiveContextWorkspace.directMatching
                                            // Match the DSP row underlight: soft halo plus
                                            // bright center, transparent at both ends. Share
                                            // the existing optical phase without a new timer.
                                            Item {
                                                id: autoMatchActionUnderlight
                                                parent: adaptiveContextWorkspace.directMatching ? directMatchStatus : adaptiveStartAction
                                                objectName: "autoMatchActionUnderlight"
                                                anchors.fill: parent
                                                z: 1
                                                clip: true
                                                visible: adaptiveContextWorkspace.matching && !adaptiveContextWorkspace.directMatching && root.autoMatchBreathing
                                                opacity: root.autoMatchBreath * 0.78
                                                Rectangle {
                                                    id: autoMatchActionUnderlightHalo
                                                    objectName: "autoMatchActionUnderlightHalo"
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
                                                    id: autoMatchActionUnderlightCore
                                                    objectName: "autoMatchActionUnderlightCore"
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
                                            objectName: "autoMatchStartButton"
                                            ToolTip.text: adaptiveContextWorkspace.matching ? "Start AutoMatch directly using the five amounts." : "View sample-rate and available RAM guidance."
                                            ToolTip.visible: adaptiveActionDwell.ready
                                            ToolTip.delay: 0
                                            StudioTooltipDwell {
                                                id: adaptiveActionDwell
                                                anchors.fill: parent
                                            }
                                            text: adaptiveContextWorkspace.matching ? "AutoMatch" : "Sample rate / RAM…"
                                            tone: "primary"
                                            width: parent.width
                                            y: totalAmount.numericTop
                                            height: totalAmount.numericHeight
                                            minimumControlWidth: 0
                                            enabled: adaptiveContextWorkspace.matching
                                                ? !!root.appAutoMatchModel && root.appAutoMatchModel.canStart && autoMatchAmounts.canDispatchAmounts
                                                : !!root.appMemoryAdvisor
                                            onClicked: {
                                                if (adaptiveContextWorkspace.matching) autoMatchAmounts.startSearch()
                                                else prepareAdviceDialog.open()
                                            }
                                        }
                                        Rectangle {
                                            id: directMatchStatus
                                            objectName: "autoMatchDirectStatus"
                                            parent: adaptiveContextWorkspace.matching ? matchStatusHost : rpStatusHost
                                            visible: adaptiveContextWorkspace.commonControlShell
                                            anchors.fill: parent
                                            radius: 5
                                            readonly property var vm: root.appAutoMatchModel
                                            readonly property var dc: root.appRpDcModel
                                            readonly property var hum: root.appRpH1Readout
                                            readonly property bool isAm: adaptiveContextWorkspace.matching
                                            readonly property bool working: isAm ? root.autoMatchBreathing
                                                : (!!dc && dc.insightState === 1) || (!!hum && hum.insightState === 1)
                                                  || (!!root.appRpOfflineScan && root.appRpOfflineScan.busy)
                                            readonly property string activeDsp: vm && vm.evaluatingDspTypes ? vm.evaluatingDspTypes.join(", ") : ""
                                            readonly property string admission: vm && vm.directAdmissionText ? vm.directAdmissionText : ""
                                            readonly property string headline: isAm ? (!vm ? "Unavailable"
                                                : vm.historyEvidenceAvailable === true ? "History restored"
                                                : admission.length && vm.statusText === "READY" ? "Not ready" : sentence(vm.statusText))
                                                : !auditionSelector.rawAvailable ? "Not ready"
                                                : working ? "Analyzing"
                                                : !!root.appRpOfflineScan && !root.autoHealScanStartAvailable && !root.appRpOfflineScan.available ? "Preparing / waiting"
                                                : (!!dc && dc.insightState === 2) || (!!hum && hum.insightState === 2) ? "Observation ready" : "Diagnostics"
                                            readonly property string detail: isAm ? (!vm ? "" : vm.historyEvidenceAvailable === true ? vm.historyStatusText
                                                : admission.length ? admission : (vm.elapsedTimeText || "") + (activeDsp.length ? " · " + activeDsp : ""))
                                                : !auditionSelector.rawAvailable ? "Original SOURCE unavailable."
                                                : !!root.appRpOfflineScan && (root.appRpOfflineScan.busy || root.appRpOfflineScan.available) ? root.appRpOfflineScan.statusText
                                                : !!root.appRpOfflineScan && !root.autoHealScanStartAvailable ? root.appRpOfflineScan.statusText
                                                : !!hum && hum.insightState > 0 ? hum.statusText
                                                : dc ? dc.statusText : "Diagnostic unavailable."
                                            readonly property string modeDetail: isAm && autoMatchAmounts.lastEndpointIndex >= 0
                                                ? (autoMatchAmounts.lastRequestBalance ? "Balance" : autoMatchAmounts.lastEndpointIndex === 0 ? "Joint" : "Sequential · " + adaptiveContextWorkspace.domainNames[autoMatchAmounts.lastEndpointIndex-1]) : ""
                                            function sentence(value) {
                                                return value.length ? value.charAt(0) + value.slice(1).toLowerCase() : value
                                            }
                                            color: "#101D27"
                                            border.color: working ? root.accent : "#30434E"
                                            border.width: 1
                                            Rectangle {
                                                anchors.fill: parent
                                                anchors.margins: -2
                                                radius: 7
                                                color: "transparent"
                                                border.color: root.accent
                                                border.width: 2
                                                opacity: directMatchStatus.working ? 0.18 + 0.18*root.autoMatchBreath : 0
                                            }
                                            Column {
                                                anchors.centerIn: parent
                                                width: parent.width-10
                                                spacing: 2
                                                Text {
                                                    width: parent.width
                                                    text: directMatchStatus.headline
                                                    font.family: "Segoe UI"
                                                    font.pixelSize: 11
                                                    font.weight: Font.DemiBold
                                                    color: root.textPrimary
                                                    horizontalAlignment: Text.AlignHCenter
                                                    elide: Text.ElideRight
                                                }
                                                Text {
                                                    width: parent.width
                                                    text: directMatchStatus.detail
                                                    font.family: "Segoe UI"
                                                    font.pixelSize: 9
                                                    color: root.textSecondary
                                                    horizontalAlignment: Text.AlignHCenter
                                                    wrapMode: Text.WordWrap
                                                    maximumLineCount: 2
                                                    elide: Text.ElideRight
                                                    visible: text.length>0
                                                }
                                                Text {
                                                    width: parent.width
                                                    text: directMatchStatus.modeDetail
                                                    font.pixelSize: 9
                                                    color: root.textSecondary
                                                    horizontalAlignment: Text.AlignHCenter
                                                    elide: Text.ElideRight
                                                    visible: text.length>0
                                                }
                                            }
                                            StudioTooltipDwell { id: directMatchStatusDwell; anchors.fill: parent }
                                            ToolTip.visible: directMatchStatusDwell.ready
                                            ToolTip.delay: 0
                                            ToolTip.text: headline + "\n" + detail + (modeDetail.length ? "\n" + modeDetail : "")
                                                + (isAm && vm && vm.errorText ? "\n" + vm.errorText : "")
                                        }

                                    }
                                }

                                GridLayout {
                                    id: commonDomainGrid
                                    objectName: "goldAutomatchView"
                                    columns: adaptiveContextWorkspace.directMatching ? 2 : 4
                                    columnSpacing: adaptiveContextWorkspace.directMatching ? adaptiveContextWorkspace.directDomainColumnGap : 0
                                    rowSpacing: 0
                                    Layout.fillWidth: !adaptiveContextWorkspace.directMatching
                                    Layout.alignment: Qt.AlignHCenter
                                    Layout.minimumWidth: adaptiveContextWorkspace.directMatching ? 2*adaptiveContextWorkspace.commonDomainCellWidth + adaptiveContextWorkspace.directDomainColumnGap : 0
                                    Layout.preferredWidth: adaptiveContextWorkspace.directMatching ? Layout.minimumWidth : -1
                                    Layout.maximumWidth: adaptiveContextWorkspace.directMatching ? Layout.minimumWidth : 16777215
                                    Layout.fillHeight: true
                                    Layout.minimumHeight: adaptiveContextWorkspace.directMatching ? 2*adaptiveContextWorkspace.commonRowHeight : 0
                                    Layout.preferredHeight: adaptiveContextWorkspace.directMatching ? Layout.minimumHeight : -1
                                    Layout.maximumHeight: adaptiveContextWorkspace.directMatching ? Layout.minimumHeight : 16777215
                                    Repeater {
                                        id: amountDomains
                                        model: adaptiveContextWorkspace.domainNames
                                        AmountControl {
                                            amountStore: autoMatchAmounts
                                            matching: adaptiveContextWorkspace.matching
                                            required property int index
                                            required property string modelData
                                            amountIndex: index + 1
                                            knobName: "automatchKnob_" + modelData
                                            amountLabel: modelData
                                            hue: adaptiveContextWorkspace.domainColors[index]
                                            Layout.fillWidth: true
                                            Layout.fillHeight: true
                                            dialSize: adaptiveContextWorkspace.commonDomainDiameter
                                            boxWidth: adaptiveContextWorkspace.directMatching ? adaptiveContextWorkspace.commonDomainCellWidth : 52
                                            Layout.minimumWidth: adaptiveContextWorkspace.directMatching ? adaptiveContextWorkspace.commonDomainCellWidth : 52
                                            Layout.preferredWidth: Layout.minimumWidth
                                            Layout.minimumHeight: adaptiveContextWorkspace.directMatching ? adaptiveContextWorkspace.commonRowHeight : 0
                                        }
                                    }
                                }
                                // Anchored to the declarative domain-grid geometry, not an
                                // imperative mapToItem whose dependencies miss layout changes.
                                AutoHealIndicator {
                                    id: balanceAction
                                    objectName: "autoMatchBalance"
                                    parent: adaptiveContextWorkspace
                                    visible: adaptiveContextWorkspace.directMatching && !!root.appAutoMatchModel
                                             && typeof root.appAutoMatchModel.startBalance === "function"
                                    actionAvailable: visible && autoMatchAmounts.amountsEditable && root.appAutoMatchModel.canBalance
                                    enabled: actionAvailable || activity === "processing"
                                    x: (parent.width-width)/2
                                    y: adaptiveContextWorkspace.statusPosForGrid()+adaptiveContextWorkspace.commonRowHeight-height/2
                                    width: adaptiveContextWorkspace.commonRowHeight
                                    height: adaptiveContextWorkspace.commonRowHeight
                                    z: 3
                                    requestedDiameter: adaptiveContextWorkspace.commonDomainDiameter
                                    label: "Balance"
                                    fullName: "AutoMatch Balance"
                                    glyph: "am-balance"
                                    moduleTint: "#60D9BD"
                                    glyphAspect: (adaptiveContextWorkspace.commonDomainCellWidth+adaptiveContextWorkspace.directDomainColumnGap)
                                        / adaptiveContextWorkspace.commonRowHeight
                                    breath: root.autoMatchBreath
                                    activity: autoMatchAmounts.lastRequestBalance && root.autoMatchBreathing ? "processing" : "inactive"
                                    actionHint: "Improve the weakest measured domains while preserving the current overall mean."
                                    onActionRequested: autoMatchAmounts.startBalance()
                                }
                                RowLayout {
                                    id: directMatchActions
                                    objectName: "autoMatchDirectActions"
                                    parent: adaptiveContextWorkspace
                                    visible: adaptiveContextWorkspace.commonControlShell
                                    x: adaptiveContextWorkspace.controlInset
                                    y: parent.height-adaptiveContextWorkspace.controlInset-height
                                    width: parent.width-2*adaptiveContextWorkspace.controlInset
                                    height: adaptiveContextWorkspace.actionStripHeight
                                    z: 2
                                    spacing: 4
                                    StudioSegmentButton {
                                        id: matchCancelAction
                                        objectName: "autoMatchDirectCancel"
                                        text: "Cancel"
                                        minimumControlWidth: 0
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        enabled: adaptiveContextWorkspace.directMatching ? !!root.appAutoMatchModel && root.appAutoMatchModel.canCancel
                                            : !!root.appRpOfflineScan && root.appRpOfflineScan.canCancel
                                        onClicked: {
                                            if (!enabled) return
                                            if (adaptiveContextWorkspace.directMatching) root.appAutoMatchModel.cancel()
                                            else root.appRpOfflineScan.cancel()
                                        }
                                    }
                                    StudioSegmentButton {
                                        id: matchReviewAction
                                        objectName: "autoMatchDirectReview"
                                        text: "Review"
                                        selected: autoMatchResultsPanel.visible
                                        accentColor: root.accent
                                        minimumControlWidth: 0
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        enabled: adaptiveContextWorkspace.directMatching && !!root.appAutoMatchModel && (autoMatchResultsPanel.visible || root.appAutoMatchModel.canAdopt || autoMatchAmounts.historyAvailable)
                                            && !root.monitorExclusive
                                        Accessible.name: selected ? "Close AutoMatch review" : "Open AutoMatch review"
                                        onClicked: if (adaptiveContextWorkspace.directMatching && enabled) autoMatchAmounts.toggleResults()
                                    }
                                    StudioSegmentButton {
                                        id: matchApplyAction
                                        objectName: "autoMatchDirectApply"
                                        text: "Apply"
                                        tone: "primary"
                                        illuminatedAction: true
                                        accentColor: root.accent
                                        minimumControlWidth: 0
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                        enabled: adaptiveContextWorkspace.directMatching && !!root.appAutoMatchModel && root.appAutoMatchModel.canAdopt
                                            && !root.monitorExclusive
                                        onClicked: if (adaptiveContextWorkspace.directMatching && enabled) root.appAutoMatchModel.adopt()
                                    }
                                }
                            }
                            ColumnLayout {
                                id: rpWorkspaceContent
                                objectName: "rpWorkspaceContent"
                                visible: !adaptiveContextWorkspace.matching
                                anchors.fill: parent
                                anchors.margins: adaptiveContextWorkspace.controlInset
                                anchors.topMargin: adaptiveContextWorkspace.controlInset+adaptiveContextWorkspace.profileStripHeight+adaptiveContextWorkspace.stripGap+adaptiveContextWorkspace.mainGlowClearance
                                anchors.bottomMargin: adaptiveContextWorkspace.controlInset+adaptiveContextWorkspace.actionStripHeight+adaptiveContextWorkspace.stripGap
                                spacing: 4
                                readonly property var modules: [
                                    { label: "DC", fullName: "DC OFFSET", glyph: "ah-dc-offset", tint: root.autoHealModuleColors.dc_offset },
                                    { label: "HUM", fullName: "DEHUM", glyph: "ah-dehum", tint: root.autoHealModuleColors.dehum },
                                    { label: "CLIP", fullName: "DECLIP", glyph: "ah-declip", tint: root.autoHealModuleColors.declip },
                                    { label: "NOISE", fullName: "DENOISE", glyph: "ah-denoise", tint: root.autoHealModuleColors.denoise },
                                    { label: "HISS", fullName: "DEHISS", glyph: "ah-dehiss", tint: root.autoHealModuleColors.dehiss },
                                    { label: "CLICK", fullName: "DECLICK", glyph: "ah-declick", tint: root.autoHealModuleColors.declick },
                                    { label: "CRACKLE", fullName: "DECRACKLE", glyph: "ah-decrackle", tint: root.autoHealModuleColors.decrackle },
                                    { label: "OVERTONE", fullName: "Overtone — independent neural spectral reconstruction diagnostic", glyph: "ah-overtone", tint: root.autoHealModuleColors.overtone }
                                ]
                                // Actual diagnostic processing only; no observation is applied.
                                function displayLabel(key) {
                                    return key === "DC" ? key : key.charAt(0) + key.slice(1).toLowerCase()
                                }
                                function activityFor(label) {
                                    if (label === "OVERTONE" && root.appOvertoneModel) {
                                        if (root.appOvertoneModel.busy) return "processing"
                                        if (root.appOvertoneModel.reviewReady) return "review"
                                    }
                                    const scan = root.appRpOfflineScan
                                    if (scan && scan.busy) {
                                        if (scan.rawStageActive && ["DC","CLIP","CLICK","CRACKLE","NOISE","HISS"].indexOf(label)>=0) return "processing"
                                        if (scan.humStageActive && label === "HUM") return "processing"
                                        return "inactive"
                                    }
                                    if (label === "DC" && root.appRpDcModel
                                            && root.appRpDcModel.insightState === 1) return "processing"
                                    if (label === "HUM" && root.appRpH1Readout
                                            && root.appRpH1Readout.insightState === 1) return "processing"
                                    return "inactive"
                                }
                                function verifyIndicators() {
                                    if (ahRadialIndicators.count !== 8 || rpWorkspaceHeading.actionAvailable !== root.autoHealScanStartAvailable
                                        || !rpWorkspaceHeading.visible || !rpWorkspaceHeading.visualValid
                                        || rpWorkspaceHeading.activeFocusOnTab) return false
                                    const cells = []
                                    const grid=ahRadialPanel.mapToItem(adaptiveContextWorkspace,0,0)
                                    if (Math.abs(rpWorkspaceHeading.diameter-adaptiveContextWorkspace.commonMainDiameter)>0.5
                                        || !directMatchStatus.visible || directMatchStatus.parent !== rpStatusHost
                                        || Math.abs(grid.y-adaptiveContextWorkspace.statusPosForGrid())>0.5
                                        || Math.abs(ahRadialPanel.height-2*adaptiveContextWorkspace.commonRowHeight)>0.5) return false
                                    for (let i=0; i<ahRadialIndicators.count; ++i) {
                                        const cell = ahRadialIndicators.itemAt(i)
                                        if (!cell || !cell.visible || cell.activeFocusOnTab || !cell.visualValid
                                            || cell.activity !== activityFor(modules[i].label) || cell.diameter <= 0
                                            || cell.actionAvailable !== (modules[i].label === "OVERTONE" && root.overtoneActionAvailable)
                                            || cell.label !== displayLabel(modules[i].label)
                                            || !Qt.colorEqual(cell.moduleTint,modules[i].tint)
                                            || cell.glyph !== modules[i].glyph
                                            || (modules[i].label === "OVERTONE"
                                                ? cell.glyph !== "ah-overtone" || !Qt.colorEqual(cell.moduleTint,root.neuralAiAccent)
                                                : Qt.colorEqual(cell.moduleTint,root.neuralAiAccent))
                                            || Math.abs(cell.diameter-adaptiveContextWorkspace.commonDomainDiameter)>0.5
                                            || Math.abs(cell.y-Math.floor(i/4)*ahRadialPanel.cellHeight)>0.5
                                            || Math.abs(cell.x-(i%4)*ahRadialPanel.cellWidth)>0.5) return false
                                        const center=cell.mapToItem(adaptiveContextWorkspace,cell.width/2,cell.height/2)
                                        if (Math.abs(center.x-(adaptiveContextWorkspace.controlInset+(i%4+0.5)*adaptiveContextWorkspace.commonDomainCellWidth))>0.5
                                            || Math.abs(center.y-(adaptiveContextWorkspace.statusPosForGrid()+(Math.floor(i/4)+0.5)*adaptiveContextWorkspace.commonRowHeight))>0.5) return false
                                        cells.push(cell)
                                    }
                                    for (let i=0; i<cells.length; ++i) {
                                        const a = cells[i]
                                        const p = a.mapToItem(ahRadialPanel,0,0)
                                        if (p.x < -0.5 || p.y < -0.5 || p.x+a.width > ahRadialPanel.width+0.5
                                            || p.y+a.height > ahRadialPanel.height+0.5) return false
                                        for (let j=i+1; j<cells.length; ++j) {
                                            const b=cells[j], q=b.mapToItem(ahRadialPanel,0,0)
                                            if (p.x < q.x+b.width-0.5 && p.x+a.width > q.x+0.5
                                                && p.y < q.y+b.height-0.5 && p.y+a.height > q.y+0.5) return false
                                        }
                                    }
                                    return true
                                }
                                RowLayout {
                                    Layout.fillWidth: true
                                    Layout.minimumHeight: adaptiveContextWorkspace.commonRowHeight
                                    Layout.preferredHeight: Layout.minimumHeight
                                    Layout.maximumHeight: Layout.minimumHeight
                                    spacing: 8
                                    AutoHealIndicator {
                                        id: rpWorkspaceHeading
                                        objectName: "autoHealStart"
                                        property string text: "AutoHeal"
                                        label: text
                                        glyph: "adaptive-brain"
                                        fullName: "AutoHeal — offline descriptive scan"
                                         actionAvailable: root.autoHealScanStartAvailable
                                         actionHint: "Start AutoHeal scan (observation only)"
                                         onActionRequested: root.startAutoHealScan()
                                        moduleTint: workspaceAccentTheme.rpPrimary
                                        breath: root.autoHealBreath
                                        activity: (!!root.appRpOfflineScan && root.appRpOfflineScan.busy)
                                            || rpWorkspaceContent.activityFor("DC") === "processing"
                                            || rpWorkspaceContent.activityFor("HUM") === "processing" ? "processing" : "inactive"
                                        requestedDiameter: adaptiveContextWorkspace.commonMainDiameter
                                        Layout.minimumWidth: adaptiveContextWorkspace.commonMainWidth
                                        Layout.preferredWidth: Layout.minimumWidth
                                        Layout.maximumWidth: Layout.minimumWidth
                                        Layout.fillHeight: true
                                    }
                                    Item {
                                        id: rpStatusHost
                                        Layout.fillWidth: true
                                        Layout.fillHeight: true
                                    }
                                }
                                Item {
                                    id: ahRadialPanel
                                    Layout.fillWidth: true
                                    Layout.minimumHeight: 2*adaptiveContextWorkspace.commonRowHeight
                                    Layout.preferredHeight: Layout.minimumHeight
                                    Layout.maximumHeight: Layout.minimumHeight
                                    readonly property real cellWidth: width/4
                                    readonly property real cellHeight: adaptiveContextWorkspace.commonRowHeight
                                    Repeater {
                                        id: ahRadialIndicators
                                        model: rpWorkspaceContent.modules
                                        delegate: AutoHealIndicator {
                                            required property var modelData
                                            required property int index
                                            requestedDiameter: adaptiveContextWorkspace.commonDomainDiameter
                                            width: ahRadialPanel.cellWidth
                                            height: ahRadialPanel.cellHeight
                                            x: (index%4)*width
                                            y: Math.floor(index/4)*height
                                            label: rpWorkspaceContent.displayLabel(modelData.label)
                                            fullName: modelData.fullName
                                            glyph: modelData.glyph
                                            objectName: "autoHealIndicator_" + modelData.label
                                            activity: rpWorkspaceContent.activityFor(modelData.label)
                                            moduleTint: modelData.tint
                                            breath: root.autoHealBreath
                                            actionAvailable: modelData.label === "OVERTONE" && root.overtoneActionAvailable
                                            actionHint: "Overtone · independent offline diagnostic"
                                            onActionRequested: {
                                                overtoneDialog.open()
                                                if (!root.appOvertoneModel.busy && !root.appOvertoneModel.resultAvailable)
                                                    root.appOvertoneModel.start(sourceSelection.localSourceUrl)
                                            }
                                            StudioTooltipDwell { id: moduleDwell; anchors.fill: parent }
                                            ToolTip.visible: moduleDwell.ready && !actionAvailable
                                            ToolTip.delay: 0
                                            ToolTip.text: modelData.label === "OVERTONE"
                                                ? (!sourceSelection.hasSource ? "Open a Source first" : "Overtone: local diagnostic launcher unavailable or busy")
                                                : modelData.label === "NOISE" || modelData.label === "HISS"
                                                    ? "Not measured by this offline scan"
                                                    : modelData.label === "CLIP" ? "RAW equal-run observations; not a clipping diagnosis"
                                                    : modelData.label === "CLICK" || modelData.label === "CRACKLE"
                                                        ? "RAW curvature observations; not an independent impulse diagnosis"
                                                        : "Read-only diagnostic indicator"
                                        }
                                    }
                                }
                            }
                        }
                    }

                    // Right Edge of Left Context Area: Vertical Single-Column DSP Chain (frozen 164 px)
                    Item {
                        id: compactChainSlot
                        Layout.minimumWidth: root.fixedChainWidth
                        Layout.preferredWidth: root.fixedChainWidth
                        Layout.maximumWidth: root.fixedChainWidth
                        Layout.fillHeight: true
                        LayoutItemProxy {
                            id: compactChainProxy
                            objectName: "compactChainContainer"
                            anchors.fill: parent
                            visible: root.masteringWorkspace
                            target: realDspWorkspace.chainSelector
                        }
                        Rectangle {
                            id: rpChainSurface
                            objectName: "rpChainSurface"
                            function verifyRows() {
                                const guide = rpGuidanceButton.mapToItem(rpChainSurface,0,0)
                                return rpDiagnostics.visible && guide.x >= 0 && guide.y >= 0
                                    && guide.x+rpGuidanceButton.width <= width+0.5
                                    && guide.y+rpGuidanceButton.height <= height+0.5
                                    && rpWorkspaceHeading.actionAvailable === root.autoHealScanStartAvailable
                                    && ahCategoryChain.verifyGroups()
                            }
                            anchors.fill: parent
                            visible: !root.masteringWorkspace
                            color: root.panel
                            border.color: root.border
                            radius: 5
                            ColumnLayout {
                                id: rpDiagnostics
                                anchors.fill: parent
                                anchors.margins: 7
                                spacing: 4
                                Label {
                                    text: root.appRpOfflineScan ? root.appRpOfflineScan.statusText : "DIAGNOSTICS"
                                    objectName: "rpOfflineScanStatus"
                                    color: workspaceAccentTheme.rpPrimary
                                    font.pixelSize: 10
                                    font.weight: Font.DemiBold
                                    Layout.fillWidth: true
                                    Layout.minimumWidth: 0
                                    Layout.preferredWidth: 0
                                    elide: Text.ElideRight
                                    readonly property string shapeSummary: root.appRpOfflineScan
                                        && typeof root.appRpOfflineScan.shapeText === "string"
                                        ? root.appRpOfflineScan.shapeText : ""
                                    ToolTip.text: shapeSummary.length > 0 ? text + "\n" + shapeSummary : text
                                    Accessible.description: ToolTip.text
                                    ToolTip.visible: rpOfflineScanStatusDwell.ready
                                    ToolTip.delay: 0
                                    StudioTooltipDwell {
                                        id: rpOfflineScanStatusDwell
                                        anchors.fill: parent
                                    }
                                }
                                Label {
                                    text: root.appRpDcModel ? root.appRpDcModel.statusText : "DC analysis unavailable"
                                    color: root.textSecondary
                                    font.pixelSize: 11
                                    wrapMode: Text.WordWrap
                                    Layout.fillWidth: true
                                }
                                Label {
                                    text: root.appRpDcModel && root.appRpDcModel.measurementText.length > 0
                                        ? root.appRpDcModel.measurementText : "Audition: " + root.retainedAuditionTarget
                                    color: root.textSecondary
                                    font.pixelSize: 10
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }
                                Label {
                                    id: rpDehumH1Status
                                    objectName: "rpDehumH1Status"
                                    visible: !!root.appRpH1Readout
                                    text: root.appRpH1Readout ? root.appRpH1Readout.statusText : ""
                                    color: root.textSecondary
                                    font.pixelSize: 11
                                    Layout.fillWidth: true
                                    elide: Text.ElideRight
                                }
                                Label {
                                    id: rpDehumH1Measurement
                                    objectName: "rpDehumH1Measurement"
                                    visible: !!root.appRpH1Readout && text.length > 0
                                    text: root.appRpH1Readout ? root.appRpH1Readout.measurementText : ""
                                    color: root.textSecondary
                                    font.pixelSize: 10
                                    Layout.fillWidth: true
                                    maximumLineCount: 2
                                    elide: Text.ElideRight
                                    wrapMode: Text.WordWrap
                                    ToolTip.text: text
                                    ToolTip.visible: rpH1MeasurementDwell.ready
                                    ToolTip.delay: 0
                                    StudioTooltipDwell {
                                        id: rpH1MeasurementDwell
                                        anchors.fill: parent
                                    }
                                }
                                // Non-DSP category modules are a read-only projection of
                                // the same roster displayed in the editor. Only actual visible
                                // rows create groups, never an unmeasured category or a repair.
                                ScrollView {
                                    id: ahCategoryChain
                                    objectName: "autoHealCategoryChain"
                                    function verifyGroups() {
                                        if (categoryRows.count !== groups.length) return false
                                        const keys = []
                                        for (let i=0; i<groups.length; ++i) {
                                            const g=groups[i], row=categoryRows.itemAt(i)
                                            if (!row || row.height !== 52 || row.width <= 0
                                                || g.unmeasured === true || Number(g.visibleCount)+Number(g.rejectedCount)<=0
                                                || keys.indexOf(g.key)>=0 || row.modelData.key!==g.key) return false
                                            keys.push(g.key)
                                        }
                                        return true
                                    }
                                    readonly property var groups: {
                                        const source = rpUnifiedEditor.offlineRosterFamilies
                                        const result = []
                                        for (let i=0; i<source.length; ++i)
                                            if (source[i].unmeasured !== true && Number(source[i].visibleCount)+Number(source[i].rejectedCount) > 0)
                                                result.push(source[i])
                                        return result
                                    }
                                    visible: groups.length > 0
                                    Layout.fillWidth: true
                                    Layout.minimumHeight: 0
                                    Layout.fillHeight: visible
                                    Layout.preferredHeight: groups.length * 54
                                    contentWidth: availableWidth
                                    clip: true
                                    Column {
                                        width: ahCategoryChain.availableWidth
                                        spacing: 2
                                        Repeater {
                                            id: categoryRows
                                            model: ahCategoryChain.groups
                                            delegate: Rectangle {
                                                id: categoryRow
                                                required property var modelData
                                                objectName: "autoHealCategory_" + modelData.key
                                                width: parent.width
                                                height: 52
                                                radius: 4
                                                readonly property bool selected: rpUnifiedEditor.offlineSelectedFamily === modelData.key
                                                readonly property string title: rpUnifiedEditor.offlineRosterObservationOnly && modelData.key === "Clip" ? "Runs"
                                                    : rpUnifiedEditor.offlineRosterObservationOnly && modelData.key === "Impulse" ? "Curve" : modelData.key
                                                readonly property var identity: {
                                                    const key = modelData.key
                                                    const modules = rpWorkspaceContent.modules
                                                    const label = key === "DC" ? "DC" : key === "Hum" ? "HUM"
                                                        : key === "Clip" ? "CLIP" : key === "Impulse" ? "CLICK"
                                                        : key.toUpperCase()
                                                    return modules.find(m => m.label === label)
                                                }
                                                readonly property color familyTint: identity ? identity.tint : workspaceAccentTheme.rpPrimary
                                                color: selected ? "#1A324A" : categoryMouse.containsMouse ? "#122538" : "#0D1D2B"
                                                border.color: selected ? workspaceAccentTheme.rpPrimary : "#1A324A"
                                                border.width: 1
                                                activeFocusOnTab: true
                                                Accessible.role: Accessible.Button
                                                Accessible.name: "Navigate to " + title + " observations"
                                                Accessible.onPressAction: rpUnifiedEditor.selectOfflineFamily(modelData.key)
                                                Keys.onReturnPressed: rpUnifiedEditor.selectOfflineFamily(modelData.key)
                                                Keys.onSpacePressed: rpUnifiedEditor.selectOfflineFamily(modelData.key)
                                                MouseArea {
                                                    id: categoryMouse
                                                    anchors.fill: parent
                                                    hoverEnabled: true
                                                    cursorShape: Qt.PointingHandCursor
                                                    onClicked: {
                                                        rpUnifiedEditor.selectOfflineFamily(categoryRow.modelData.key)
                                                        categoryRow.forceActiveFocus()
                                                    }
                                                }
                                                Rectangle {
                                                    width: 3; radius: 1
                                                    anchors.left: parent.left
                                                    anchors.top: parent.top
                                                    anchors.bottom: parent.bottom
                                                    color: categoryRow.familyTint
                                                }
                                                StudioIcon {
                                                    x: 7; width: 16; height: 16
                                                    anchors.verticalCenter: parent.verticalCenter
                                                    kind: categoryRow.identity ? categoryRow.identity.glyph : "adaptive-brain"
                                                    strokeColor: categoryRow.familyTint
                                                    glowEnabled: categoryRow.selected
                                                }
                                                Text {
                                                    x: 25; y: 8; width: parent.width-29; height: 16
                                                    text: categoryRow.title
                                                    color: categoryRow.selected ? "#F5F8FC" : "#C4D4E0"
                                                    font.family: "Segoe UI"; font.pixelSize: 12; font.weight: Font.DemiBold
                                                    elide: Text.ElideRight
                                                }
                                                Text {
                                                    x: 25; y: 25; width: parent.width-29; height: 26
                                                    text: categoryRow.modelData.visibleCount + " observations"
                                                    color: "#7A8E9E"
                                                    font.family: "Segoe UI"; font.pixelSize: 9
                                                    wrapMode: Text.WordWrap
                                                }
                                            }
                                        }
                                    }
                                }
                                Item { Layout.fillHeight: !ahCategoryChain.visible; visible: !ahCategoryChain.visible }
                                StudioButton {
                                    id: rpGuidanceButton
                                    objectName: "openPrepareAdviceDialog"
                                    text: "Sample rate / RAM…"
                                    Layout.fillWidth: true
                                    accentColor: workspaceAccentTheme.rpPrimary
                                    enabled: !!root.appMemoryAdvisor
                                    ToolTip.text: "View sample-rate and available RAM guidance."
                                    ToolTip.visible: rpGuidanceDwell.ready
                                    ToolTip.delay: 0
                                    StudioTooltipDwell {
                                        id: rpGuidanceDwell
                                        anchors.fill: parent
                                    }
                                    onClicked: prepareAdviceDialog.open()
                                }
                            }
                        }
                    }
                }
                }

                // Right DSP Editor Area (~57% width)
                Item {
                    id: compactEditorSlot
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumWidth: 0
                    Layout.preferredWidth: 0
                    Layout.minimumHeight: 300
                    Layout.preferredHeight: 300
                    StudioEditorPopup {
                        id: autoMatchResultsPanel
                        objectName: "autoMatchResultsPanel"
                        parent: compactEditorSlot
                        panelAccent: root.accent
                        visible: adaptiveContextWorkspace.matching && autoMatchAmounts.resultsRequested && !!root.appAutoMatchModel
                            && (root.appAutoMatchModel.canAdopt || root.appAutoMatchModel.transferBusy
                                || root.appAutoMatchModel.transferReady || (autoMatchAmounts.historyRequested && autoMatchAmounts.historyAvailable))
                        onClosed: if (autoMatchAmounts.resultsRequested) autoMatchAmounts.closeResults()
                        ColumnLayout {
                            anchors.fill: parent
                            anchors.margins: 8
                            spacing: 4
                            RowLayout {
                                Layout.fillWidth: true
                                Text {
                                    text: "AUTOMATCH · REVIEW"
                                    color: "#F0F6FB"
                                    font.family: "Segoe UI"
                                    font.pixelSize: 12
                                    font.weight: Font.DemiBold
                                    Layout.fillWidth: true
                                }
                                StudioEditorPopupClose {
                                    objectName: "autoMatchReviewClose"
                                    onClicked: autoMatchAmounts.closeResults()
                                    Accessible.name: "Close AutoMatch review"
                                }
                            }
                            ScrollView {
                                id: matchResultsScroll
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                clip: true
                                contentWidth: availableWidth
                                ColumnLayout {
                                    width: matchResultsScroll.availableWidth
                                    spacing: 6
                                    Text {
                                        Layout.fillWidth: true
                                        text: root.appAutoMatchModel ? (root.appAutoMatchModel.historyEvidenceAvailable === true
                                            ? root.appAutoMatchModel.historyStatusText : root.appAutoMatchModel.statusText) : "UNAVAILABLE"
                                        color: root.accent
                                        font.bold: true
                                    }
                                    Text {
                                        objectName: "autoMatchElapsedTimeText"
                                        Layout.fillWidth: true
                                        visible: !!root.appAutoMatchModel
                                            && root.appAutoMatchModel.elapsedTimeText.length > 0
                                        text: root.appAutoMatchModel
                                            ? "Elapsed search: " + root.appAutoMatchModel.elapsedTimeText : ""
                                        color: root.textPrimary
                                        font.family: "Segoe UI"
                                        font.pixelSize: 12
                                    }
                                    Text {
                                        objectName: "autoMatchCurrentStateText"
                                        Layout.fillWidth: true
                                        text: root.appAutoMatchModel ? root.appAutoMatchModel.currentMatchText : ""
                                        color: root.textSecondary
                                        elide: Text.ElideRight
                                    }
                                    Text {
                                        Layout.fillWidth: true
                                        visible: text.length > 0
                                        text: root.appAutoMatchModel ? root.appAutoMatchModel.errorText : ""
                                        color: root.error
                                        wrapMode: Text.WrapAnywhere
                                    }
                                    Text {
                                        objectName: "autoMatchReviewMetrics"
                                        Layout.fillWidth: true
                                        visible: text.length > 0
                                        text: root.appAutoMatchModel ? root.appAutoMatchModel.reviewMetricsText : ""
                                        color: root.textSecondary
                                        wrapMode: Text.WordWrap
                                    }
                                    Text {
                                        objectName: "autoMatchVerificationNote"
                                        Layout.fillWidth: true
                                        visible: text.length > 0
                                        text: root.appAutoMatchModel ? root.appAutoMatchModel.verificationNote : ""
                                        color: root.textSecondary
                                        wrapMode: Text.WrapAnywhere
                                    }
                                    StudioButton {
                                        objectName: "autoMatchReviewCopyVerification"
                                        Layout.fillWidth: true
                                        visible: root.autoMatchVerificationAvailable
                                        enabled: visible
                                        text: root.autoMatchVerificationCopyLabel
                                        onClicked: root.copyAutoMatchVerification()
                                    }
                                    StudioButton {
                                        objectName: "autoMatchReviewCopyRestoredMeasurement"
                                        Layout.fillWidth: true
                                        visible: root.autoMatchRestoredMeasurementAvailable
                                        enabled: visible
                                        text: "Copy restored measurement"
                                        onClicked: root.appAutoMatchModel.copyRestoredMeasurement()
                                    }
                                    StudioButton {
                                        objectName: "autoMatchReviewCopyDiagnostics"
                                        Layout.fillWidth: true
                                        visible: root.autoMatchDiagnosticsAvailable
                                        enabled: visible
                                        text: root.autoMatchDiagnosticsCopyLabel
                                        onClicked: root.copyAutoMatchDiagnostics()
                                    }
                                    StudioButton {
                                        objectName: "autoMatchMbeqBandDetails"
                                        Layout.fillWidth: true
                                        visible: root.mbeqReviewBands.length > 0 && root.mbeqReviewBands.length <= 32
                                        text: "Review MBEQ bands"
                                        onClicked: mbeqBandDialog.open()
                                    }
                                    ScrollView {
                                        objectName: "autoMatchReviewScroll"
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: visible ? 88 : 0
                                        visible: !!root.appAutoMatchModel && root.appAutoMatchModel.canAdopt
                                        clip: true
                                        TextArea {
                                            objectName: "autoMatchReviewText"
                                            readOnly: true
                                            selectByMouse: true
                                            wrapMode: TextEdit.Wrap
                                            color: root.textPrimary
                                            text: root.appAutoMatchModel ? root.appAutoMatchModel.reviewText : ""
                                        }
                                    }
                                    Rectangle {
                                        Layout.fillWidth: true
                                        Layout.preferredHeight: transferColumn.implicitHeight + 14
                                        visible: !!root.appAutoMatchModel && (root.appAutoMatchModel.transferBusy
                                            || root.appAutoMatchModel.transferReady
                                            || (root.statusDspModule && root.statusDspModule.linkedReadOnly && root.statusDspModule.editorContentKey !== "STREAMING_TRUE_PEAK_LIMITER"
                                                && root.appAutoMatchModel.canBeginTransfer))
                                        color: root.surface
                                        border.color: root.border
                                        radius: 4
                                        ColumnLayout {
                                            id: transferColumn
                                            anchors.fill: parent
                                            anchors.margins: 7
                                            Text {
                                                Layout.fillWidth: true
                                                text: "Manual fine-tuning"
                                                color: root.textPrimary
                                                font.bold: true
                                            }
                                            Text {
                                                Layout.fillWidth: true
                                                text: root.appAutoMatchModel && root.appAutoMatchModel.transferText.length
                                                    ? root.appAutoMatchModel.transferText
                                                    : "Transfer the selected linked DSP into its manual slot. Processing order may change."
                                                color: root.textSecondary
                                                wrapMode: Text.WordWrap
                                            }
                                            RowLayout {
                                                StudioButton {
                                                    objectName: "autoMatchBeginTransfer"
                                                    text: "Prepare transfer"
                                                    visible: !!root.appAutoMatchModel && !root.appAutoMatchModel.transferBusy && !root.appAutoMatchModel.transferReady
                                                    enabled: !!root.appAutoMatchModel && root.appAutoMatchModel.canBeginTransfer && !!root.statusDspModule
                                                        && root.statusDspModule.linkedReadOnly && root.statusDspModule.editorContentKey !== "STREAMING_TRUE_PEAK_LIMITER" && !root.monitorExclusive
                                                    onClicked: root.appAutoMatchModel.beginTransfer(root.statusDspModule.instanceId)
                                                }
                                                StudioButton {
                                                    objectName: "autoMatchListenTransfer"
                                                    text: root.appAutoMatchModel && root.appAutoMatchModel.transferListening ? "Stop listening" : "Listen to candidate"
                                                    visible: !!root.appAutoMatchModel && root.appAutoMatchModel.transferReady
                                                    enabled: visible && !root.appAutoMatchModel.busy && !root.monitorExclusive
                                                    onClicked: root.appAutoMatchModel.transferListening
                                                        ? root.appAutoMatchModel.stopTransferListening()
                                                        : root.appAutoMatchModel.listenTransfer()
                                                }
                                                StudioButton {
                                                    objectName: "autoMatchApplyTransfer"
                                                    text: "Apply transfer"
                                                    visible: !!root.appAutoMatchModel && root.appAutoMatchModel.transferReady
                                                    enabled: visible && !root.appAutoMatchModel.busy && !root.monitorExclusive
                                                    onClicked: root.appAutoMatchModel.applyTransfer()
                                                }
                                                StudioButton {
                                                    objectName: "autoMatchDiscardTransfer"
                                                    text: "Discard"
                                                    visible: !!root.appAutoMatchModel && (root.appAutoMatchModel.transferBusy || root.appAutoMatchModel.transferReady)
                                                    onClicked: root.appAutoMatchModel.discardTransfer()
                                                }
                                            }
                                        }
                                    }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        StudioButton {
                                            objectName: "autoMatchResumeButton"
                                            text: "Resume prior"
                                            visible: !!root.appAutoMatchModel && root.appAutoMatchModel.canResume
                                            ToolTip.visible: autoMatchResumeDwell.ready
                                            ToolTip.delay: 0
                                            ToolTip.text: "Restore the exact previous match; numeric fields are for the next search."
                                            StudioTooltipDwell { id: autoMatchResumeDwell; anchors.fill: parent }
                                            enabled: visible && !root.monitorExclusive
                                            onClicked: root.appAutoMatchModel.resume()
                                        }
                                        Item { Layout.fillWidth: true }
                                    }
                                    RowLayout {
                                        Layout.fillWidth: true
                                        Layout.leftMargin: 4
                                        Layout.rightMargin: 4
                                        spacing: 8
                                        StudioButton {
                                            objectName: "autoMatchAdoptButton"
                                            tone: "primary"
                                            accentColor: root.accent
                                            illuminatedAction: true
                                            ToolTip.text: "Accept the reviewed match or the indicated removal / suspension."
                                            ToolTip.visible: autoMatchAdoptButtonDwell.ready
                                            ToolTip.delay: 0
                                            StudioTooltipDwell {
                                                id: autoMatchAdoptButtonDwell
                                                anchors.fill: parent
                                            }
                                            text: root.appAutoMatchModel
                                                && root.appAutoMatchModel.statusText === "NO CORRECTION / REVIEW REMOVAL"
                                                ? "Remove match" : (root.appAutoMatchModel
                                                && root.appAutoMatchModel.statusText === "AMOUNT ZERO / REVIEW SUSPENSION"
                                                ? "Suspend match" : "Apply")
                                            enabled: !!root.appAutoMatchModel && root.appAutoMatchModel.canAdopt
                                                && !root.monitorExclusive
                                            onClicked: root.appAutoMatchModel.adopt()
                                        }
                                        StudioButton {
                                            objectName: "autoMatchCancelButton"
                                            ToolTip.text: "Cancel the search or discard the pending change and keep the current match."
                                            ToolTip.visible: autoMatchCancelButtonDwell.ready
                                            ToolTip.delay: 0
                                            StudioTooltipDwell {
                                                id: autoMatchCancelButtonDwell
                                                anchors.fill: parent
                                            }
                                            text: root.appAutoMatchModel
                                                && (root.appAutoMatchModel.statusText === "NO CORRECTION / REVIEW REMOVAL"
                                                    || root.appAutoMatchModel.statusText === "REPLACEMENT READY"
                                                    || root.appAutoMatchModel.statusText === "AMOUNT ZERO / REVIEW SUSPENSION")
                                                ? "Keep current" : "Cancel"
                                            enabled: !!root.appAutoMatchModel && root.appAutoMatchModel.canCancel
                                            onClicked: root.appAutoMatchModel.cancel()
                                        }
                                    }
                                }
                            }
                        }
                    }
                    LayoutItemProxy {
                        id: compactDspEditorHostProxy
                        objectName: "compactBottomRight"
                        anchors.fill: parent
                        visible: root.masteringWorkspace && !root.editorDetached
                        target: root.dockedEditorHost
                    }
                    Item {
                        id: rpEditorSurface
                        objectName: "rpEditorSurface"
                        anchors.fill: parent
                        visible: !root.masteringWorkspace
                        function verifyLayout() {
                            if (root.autoHealDetached) return rpFloatingWindow.visible && rpUnifiedEditor.verifyLayout()
                            return rpUnifiedEditor.parent === rpEditorSurface && rpUnifiedEditor.verifyLayout()
                        }
                        Rectangle {
                            anchors.fill: parent
                            objectName: "autoHealEditorDockDropZone"
                            visible: root.autoHealDetached
                            radius: 6
                            color: "#0B1622"
                            border.width: 1
                            border.color: "#27465F"
                            Column {
                                anchors.centerIn: parent
                                spacing: 10
                                StudioIcon {
                                    objectName: "autoHealCenterDockIcon"
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    width: 64
                                    height: 64
                                    kind: "dock-large"
                                    strokeColor: workspaceAccentTheme.rpPrimary
                                    strokeWidth: 1.5
                                }
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    text: "Dock"
                                    font.family: "Segoe UI"
                                    font.pixelSize: 15
                                    font.weight: Font.DemiBold
                                    color: "#BFEAF6"
                                }
                            }
                            MouseArea {
                                objectName: "autoHealCentralDockButton"
                                anchors.fill: parent
                                cursorShape: Qt.PointingHandCursor
                                onClicked: root.dockAutoHealEditor()
                                Accessible.name: "Dock this floating module"
                                StudioTooltipDwell {
                                    id: autoHealCenterDockTooltipDwell
                                    anchors.fill: parent
                                }
                                ToolTip.text: "Dock floating module"
                                ToolTip.visible: autoHealCenterDockTooltipDwell.ready
                                ToolTip.delay: 0
                            }
                        }
                    }
                    DspFloatingModuleWindow {
                        id: rpFloatingWindow
                        objectName: "autoHealFloatingWindow"
                        editorTarget: rpUnifiedEditor
                        directEditorParenting: true
                        moduleInstanceId: "AUTOHEAL"
                        moduleTitle: "AutoHeal"
                        editorKind: "AUTOHEAL"
                        familyAccent: workspaceAccentTheme.rpPrimary
                        dockReferenceWidth: root.autoHealDockReferenceWidth
                        dockReferenceHeight: root.autoHealDockReferenceHeight
                        detached: root.autoHealDetached
                        workspaceVisible: !root.masteringWorkspace
                        onRedockRequested: function(id) { root.dockAutoHealEditor() }
                    }
                    AutoHealEditor {
                        id: rpUnifiedEditor
                        objectName: "autoHealUnifiedEditor"
                        globalHistoryHosted: true
                        parent: root.autoHealDetached ? rpFloatingWindow.directEditorSurface : rpEditorSurface
                        anchors.fill: parent
                        visible: !root.masteringWorkspace
                        detached: root.autoHealDetached
                        onDockToggleRequested: {
                            if (root.autoHealDetached) root.dockAutoHealEditor()
                            else root.detachAutoHealEditor()
                        }
                        waveformModel: typeof autoHealWaveform !== "undefined" ? autoHealWaveform : null
                        breath: root.autoHealBreath
                        dcModel: root.appRpDcModel
                        h1Model: root.appRpH1Readout
                        diagnosticModel: root.appRpMathInsightDiagnostic
                        privateReviewModel: root.privateAutoHealReviewModel
                        privateOfflineRosterModel: root.privateAutoHealOfflineRosterReady
                            ? root.privateAutoHealOfflineRosterModel
                            : !root.privateAutoHealOfflineRosterBlocked && root.appRpOfflineScan
                              && root.appRpOfflineScan.presentationAvailable === true
                                ? root.appRpOfflineScan : null
                        privateRecoveryKey: root.privateReviewRecoveryKey
                        onPrivateRecoveryCloseRequested: function(key) {
                            root.closePrivateReviewRecovery(key)
                        }
                        auditionSnapshot: !root.privateAutoHealReviewBlocked && root.pairedAuditionActive
                            ? playbackTransport.pairedAuditionSelector : null
                        onAuditionToggleRequested: function(ownerKey,sessionKey,arm) {
                            playbackTransport.requestPairedAuditionToggle(ownerKey,sessionKey,arm)
                        }
                        onAuditionAutomaticRequested: function(ownerKey,sessionKey,automatic) {
                            playbackTransport.requestPairedAuditionAutomatic(ownerKey,sessionKey,automatic)
                        }
                        accent: workspaceAccentTheme.rpPrimary
                        foreground: root.textPrimary
                        secondary: root.textSecondary
                        panelColor: root.panel
                        borderColor: root.border
                    }
                    // Placeholder occupies exactly the same geometry with
                    // or without a detached editor: NO unrelated reflow.
                    Rectangle {
                        objectName: "compactEditorDockDropZone"
                        anchors.fill: parent
                        visible: root.masteringWorkspace && root.editorDetached
                        radius: 6
                        color: "#0B1622"
                        border.width: 1
                        border.color: "#27465F"
                        Column {
                            anchors.centerIn: parent
                            spacing: 10
                            StudioIcon {
                                objectName: "centerDockIcon"
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: 64
                                height: 64
                                kind: "dock-large"
                                strokeColor: "#6CBCE2"
                                strokeWidth: 1.5
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                text: "Dock"
                                font.family: "Segoe UI"
                                font.pixelSize: 15
                                font.weight: Font.DemiBold
                                color: "#BFEAF6"
                            }
                        }
                        MouseArea {
                            objectName: "centralDockButton"
                            anchors.fill: parent
                            cursorShape: Qt.PointingHandCursor
                            onClicked: root.returnCurrentEditorToDock()
                            Accessible.name: "Dock this floating module"
                            StudioTooltipDwell {
                                id: compactCenterDockTooltipDwell
                                anchors.fill: parent
                            }
                            ToolTip.text: "Dock floating module"
                            ToolTip.visible: compactCenterDockTooltipDwell.ready
                            ToolTip.delay: 0
                        }
                    }
                }
            }
        }

        Rectangle {
            id: statusBar
            objectName: "statusBar"
            width: parent.width
            height: 24
            color: "#0B151C"
            border.color: root.border
            RowLayout {
                anchors.fill: parent; anchors.leftMargin: 12; anchors.rightMargin: 12; spacing: 8
                Rectangle {
                    objectName: "statusReadyIndicator"
                    Layout.preferredWidth: 8
                    Layout.preferredHeight: 8
                    radius: 4
                    color: root.statusColor(root.statusKind)
                }
                Rectangle {
                    objectName: "autoMatchBreathingStatus"
                    visible: root.autoMatchBreathing
                    Layout.preferredWidth: 6
                    Layout.preferredHeight: 6
                    radius: 3
                    color: "#70DFFF"
                    opacity: root.autoMatchBreath
                }
                Label {
                    id: statusMessage
                    objectName: "statusBarMessage"
                    Layout.fillWidth: true
                    text: root.statusText
                    color: root.statusKind === "INFO" ? root.textSecondary : root.statusColor(root.statusKind)
                    font.pixelSize: 10
                    elide: Text.ElideRight
                    HoverHandler { id: globalStatusHover }
                    ToolTip.text: root.statusText + "\n" + root.statusMessageCount + " active messages. Click to " + (statusDetails.opened ? "collapse." : "expand.")
                    ToolTip.visible: (globalStatusHover.hovered && root.statusText.length > 0) && stationaryTooltipDwell1.ready
                    ToolTip.delay: 0
                    StudioTooltipDwell {
                        id: stationaryTooltipDwell1
                        anchors.fill: parent
                    }
                    Accessible.name: root.statusText
                    Accessible.description: root.statusSeverity + ": " + root.statusText
                    TapHandler { onTapped: root.toggleStatusDetails() }
                }
                StudioButton {
                    objectName: "autoMatchCopyFailureDiagnostics"
                    text: root.autoMatchDiagnosticsCopyLabel
                    visible: root.autoMatchDiagnosticsAvailable
                    enabled: visible
                    minimumControlWidth: 108
                    contentPadding: 4
                    Layout.preferredHeight: 20
                    onClicked: root.copyAutoMatchDiagnostics()
                    ToolTip.text: root.autoMatchCurrentDiagnosticsAvailable ? "Copy current AutoMatch diagnostics."
                        : "Copy historical search diagnostics; not current PCM."
                    ToolTip.visible: matchDiagnosticsDwell.ready
                    ToolTip.delay: 0
                    StudioTooltipDwell { id: matchDiagnosticsDwell; anchors.fill: parent }
                    Accessible.name: root.autoMatchDiagnosticsCopyLabel
                }
                StudioButton {
                    objectName: "autoMatchCopyVerificationDiagnostics"
                    text: root.autoMatchVerificationCopyLabel
                    visible: root.autoMatchVerificationAvailable
                    enabled: visible
                    minimumControlWidth: 108
                    contentPadding: 4
                    Layout.preferredHeight: 20
                    onClicked: root.copyAutoMatchVerification()
                    ToolTip.text: root.autoMatchCurrentVerificationAvailable ? "Copy current AutoMatch numerical verification and native PROCESSED PCM SHA-256."
                        : "Copy historical numerical verification; not current PCM."
                    ToolTip.visible: matchVerificationDwell.ready
                    ToolTip.delay: 0
                    StudioTooltipDwell { id: matchVerificationDwell; anchors.fill: parent }
                    Accessible.name: root.autoMatchVerificationCopyLabel
                }
                StudioButton {
                    objectName: "autoMatchReviewAccess"
                    text: root.appAutoMatchModel && (root.appAutoMatchModel.canAdopt || autoMatchAmounts.historyAvailable) ? "Review match"
                        : root.appAutoMatchModel && root.appAutoMatchModel.busy ? "Cancel match" : "Transfer"
                    visible: !root.endpointDirectMode && !!root.appAutoMatchModel && (root.appAutoMatchModel.canAdopt
                        || root.appAutoMatchModel.canCancel || root.appAutoMatchModel.transferBusy
                        || root.appAutoMatchModel.transferReady || autoMatchAmounts.historyAvailable)
                    enabled: visible && !root.monitorExclusive
                    selected: autoMatchResultsPanel.visible
                    minimumControlWidth: 82
                    contentPadding: 4
                    Layout.preferredHeight: 20
                    onClicked: {
                        if (root.appAutoMatchModel.canAdopt || root.appAutoMatchModel.transferBusy
                            || root.appAutoMatchModel.transferReady || autoMatchAmounts.historyAvailable) {
                            autoMatchAmounts.toggleResults()
                        } else if (root.appAutoMatchModel.canCancel) root.appAutoMatchModel.cancel()
                    }
                }
                StudioButton {
                    objectName: "statusMessageCounter"
                    text: String(root.statusMessageCount) + (statusDetails.opened ? "  ▾" : "  ▴")
                    minimumControlWidth: 38
                    contentPadding: 4
                    Layout.preferredHeight: 20
                    onClicked: root.toggleStatusDetails()
                    ToolTip.text: root.statusMessageCount + " active messages. Click to " + (statusDetails.opened ? "collapse." : "expand.")
                    ToolTip.visible: counterDwell.ready
                    ToolTip.delay: 0
                    StudioTooltipDwell { id: counterDwell; anchors.fill: parent }
                    Accessible.name: root.statusMessageCount + " active messages"
                }
                StudioButton {
                    objectName: "statusHistoryButton"
                    text: "History"
                    minimumControlWidth: 52
                    contentPadding: 4
                    Layout.preferredHeight: 20
                    onClicked: {
                        if (statusDetails.opened && root.notificationHistoryMode) statusDetails.close()
                        else { root.notificationHistoryMode = true; statusDetails.open() }
                    }
                    ToolTip.text: "Show complete notification history for this session."
                    ToolTip.visible: historyButtonDwell.ready
                    ToolTip.delay: 0
                    StudioTooltipDwell { id: historyButtonDwell; anchors.fill: parent }
                    Accessible.name: "Notification history"
                }
                Text {
                    id: statusBuildProvenanceLabel
                    objectName: "statusBuildProvenanceLabel"
                    text: typeof buildProvenance !== "undefined" ? buildProvenance : "DEV"
                    color: root.textSecondary
                    font.family: "Segoe UI"
                    font.pixelSize: 10
                    Layout.alignment: Qt.AlignVCenter
                }
            }
        }
    }

    function toggleStatusDetails() {
        if (statusDetails.opened && !root.notificationHistoryMode) statusDetails.close()
        else { root.notificationHistoryMode = false; statusDetails.open() }
    }
    Popup {
        id: statusDetails
        objectName: "activeStatusMessagesPopup"
        parent: Overlay.overlay
        x: 0
        y: Math.max(0, parent.height - 24 - height)
        width: Math.min(parent.width, 820)
        height: Math.min(parent.height - 24, root.notificationHistoryMode ? 390 : 260,
            Math.max(88, 48 + (root.notificationHistoryMode ? root.notificationHistory.length : root.statusMessageCount) * 48))
        padding: 8
        modal: false
        focus: true
        closePolicy: Popup.CloseOnEscape
        background: Rectangle { color: "#0F2030"; border.color: root.border; radius: 4 }
        contentItem: ColumnLayout {
            spacing: 4
            RowLayout {
                Layout.fillWidth: true
                Text {
                    text: root.notificationHistoryMode
                        ? "NOTIFICATION HISTORY (" + root.notificationHistory.length + ")"
                        : "ACTIVE STATUS MESSAGES (" + root.statusMessageCount + ")"
                    color: root.textSecondary
                    font.pixelSize: 11
                    font.bold: true
                    Layout.fillWidth: true
                }
                StudioButton {
                    text: root.notificationHistoryMode ? "Active" : "History"
                    minimumControlWidth: 52
                    onClicked: root.notificationHistoryMode = !root.notificationHistoryMode
                }
                StudioButton {
                    text: "Close"
                    minimumControlWidth: 48
                    onClicked: statusDetails.close()
                }
            }
            Label {
                visible: root.notificationHistoryMode ? root.notificationHistory.length === 0 : root.statusMessageCount === 0
                text: root.notificationHistoryMode ? "No recorded notifications." : "No active messages."
                color: root.textPrimary
            }
            ListView {
                objectName: "activeStatusMessagesList"
                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: root.notificationHistoryMode ? root.notificationHistory.slice().reverse() : root.statusMessages
                spacing: 2
                ScrollBar.vertical: ScrollBar {}
                delegate: Rectangle {
                    required property var modelData
                    width: ListView.view.width
                    height: Math.max(32, detailText.implicitHeight + 10)
                    color: "#13222F"
                    RowLayout {
                        anchors.fill: parent
                        anchors.margins: 5
                        spacing: 8
                        Rectangle { width: 7; height: 7; radius: 4; color: root.statusColor(modelData.kind) }
                        Text {
                            text: modelData.kind
                            color: root.statusColor(modelData.kind)
                            font.pixelSize: 10
                            Layout.preferredWidth: 78
                        }
                        Text {
                            id: detailText
                            text: (modelData.time ? modelData.time + "  ·  " : "") + modelData.message
                            color: root.textPrimary
                            font.pixelSize: 11
                            wrapMode: Text.Wrap
                            Layout.fillWidth: true
                        }
                    }
                }
            }
        }
    }

    StudioProductDialog {
        id: limitedMemoryConfirmation
        accentColor: root.accent
        objectName: "transportMasterMemoryConfirmation"
        parent: Overlay.overlay
        anchors.centerIn: parent
        modal: true
        title: "Master listening · memory headroom"
        width: Math.min(460, root.width - 48)
        closePolicy: Popup.CloseOnEscape
        footer: RowLayout {
            spacing: 8
            Item { Layout.fillWidth: true }
            StudioButton {
                objectName: "transportMasterMemoryCancelButton"
                text: "Cancel"
                accentColor: root.accent
                Layout.bottomMargin: 8
                onClicked: limitedMemoryConfirmation.reject()
            }
            StudioButton {
                objectName: "transportMasterMemoryRetryButton"
                text: "Retry"
                tone: "primary"
                accentColor: root.accent
                Layout.rightMargin: 14; Layout.bottomMargin: 8
                onClicked: limitedMemoryConfirmation.accept()
            }
        }
        contentItem: Label {
            padding: 12
            color: root.textPrimary
            wrapMode: Text.Wrap
            text: "Device-rate Master listening requires additional RAM. "
                + "Retry only if the memory policy permits limited headroom? "
                + "Unknown or insufficient memory remains blocked."
        }
        onAccepted: root.listenToPreparedMaster(true)
    }
    Label { objectName: "playbackErrorMessage"; visible: false; text: playbackTransport.errorMessage }
    Label { objectName: "goldErrorLabel"; visible: false; text: goldSelection.errorMessage }
    Label { objectName: "auditionRoutingStatus"; visible: false; text: auditionSelector.statusText }
    Label { objectName: "goldStateLabel"; visible: false; text: goldSelection.hasGold ? "Reference: " + goldSelection.displayName : "Reference: not loaded" }
    Label { objectName: "sourceEmptyState"; visible: !sourceSelection.hasSource; opacity: 0; width: 0; height: 0; text: "No Source selected" }
    Label { objectName: "sourceReadOnlyBadge"; visible: sourceSelection.hasSource; opacity: 0; width: 0; height: 0; text: "Read-only" }
    Label { objectName: "sourceErrorMessage"; visible: sourceSelection.errorMessage.length > 0; opacity: 0; width: 0; height: 0; text: sourceSelection.errorMessage }
    Label { objectName: "sourceContainerMetadata"; visible: false; text: "Container  " + sourceSelection.containerLabel }
    Label { objectName: "sourceFramesMetadata"; visible: false; text: "Frames  " + sourceSelection.frameCount }
    Label { objectName: "playbackStateLabel"; visible: false; text: playbackTransport.stateLabel }
}

