import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Rectangle {
    id: root
    objectName: "dspWorkspace"

    property bool globalHistoryHosted: false
    property var adapterModel: null
    property var autoMatchModel: null
    property real breathingPhase: 0.72
    // Handles Chain selections consistently whether an editor is docked
    // or already floating, without allocating a duplicate DSP QML editor.
    property var moduleActivationHandler: null
    property var tearOffHandler: null
    property var dockToggleHandler: null
    property bool hostDetached: false
    property bool errorsInGlobalStatusBar: false
    property color workspaceAccentColor: "#00C8FF"
    property int selectedModuleIndex: adapterModel ? adapterModel.selectedIndex : 0
    property var gainViewModel: null
    property var eqViewModel: null
    property var spectrumViewModel: null
    property var analysisStatusViewModel: null
    property var truePeakStaticViewModel: null
    property var truePeakLiveViewModel: null
    property var terminalPostLimiterTruePeak: null
    property var terminalLimiterViewModel: null
    property var terminalMonitorViewModel: null
    property var terminalProductActivation: null
    property var masterListeningHandler: null
    property var masterExportModel: null
    property var masterExportHandler: null
    // Forward Main-owned UI affordance through the workspace to BOTH
    // docked and detached editor hosts. Real M18 authorization unchanged.
    property bool masterExportAutoReturnAvailable: false
    property int masterExportFormatIndex: 0
    property var masterRateState: null
    property var memoryAdvisor: null
    property var limiterOfflineGrProvider: null
    property real m17GrTimelineFraction: -1
    property string m17GrTimelineScope: ""

    // Backward-compatibility alias so code referencing workspace.viewModel sets/gets eqViewModel
    property alias viewModel: root.eqViewModel

    property alias chainSelector: realChainSelector
    property alias editorHost: realEditorHost

    // Allocate another QML HOST (not an audio module) only when the existing
    // persistent editor has been frozen and moved to a native Window.
    // Each detached host keeps its original QObject / draft controls while
    // selection uses a new host. Main alone owns window/session lifetimes.
    function createExtraEditorHost() {
        return extraEditorHostFactory.createObject(workspaceItemPool)
    }

    Component {
        id: extraEditorHostFactory
        DspEditorHost {
            id: additionalEditorHost
            objectName: "dspAdditionalEditorHost"
            adapterModel: root.adapterModel
            gainViewModel: root.gainViewModel
            eqViewModel: root.eqViewModel
            errorsInGlobalStatusBar: root.errorsInGlobalStatusBar
            spectrumViewModel: root.spectrumViewModel
            analysisStatusViewModel: root.analysisStatusViewModel
            truePeakStaticViewModel: root.truePeakStaticViewModel
            truePeakLiveViewModel: root.truePeakLiveViewModel
            terminalPostLimiterTruePeak: root.terminalPostLimiterTruePeak
            terminalLimiterViewModel: root.terminalLimiterViewModel
            terminalMonitorViewModel: root.terminalMonitorViewModel
            terminalProductActivation: root.terminalProductActivation
            masterListeningHandler: root.masterListeningHandler
            masterExportModel: root.masterExportModel
            masterExportHandler: root.masterExportHandler
            masterExportAutoReturnAvailable: root.masterExportAutoReturnAvailable
            masterExportFormatIndex: root.masterExportFormatIndex
            masterRateState: root.masterRateState
            memoryAdvisor: root.memoryAdvisor
            limiterOfflineGrProvider: root.limiterOfflineGrProvider
            m17GrTimelineFraction: root.m17GrTimelineFraction
            m17GrTimelineScope: root.m17GrTimelineScope
            activeChainRow: realChainSelector.activeRow
            onDockToggleRequested: {
                if (root.dockToggleHandler) root.dockToggleHandler(additionalEditorHost)
            }
        }
    }

    onSelectedModuleIndexChanged: {
        if (adapterModel && adapterModel.selectedIndex !== selectedModuleIndex) {
            adapterModel.setSelectedIndex(selectedModuleIndex)
        }
    }

    color: "transparent"

    // Logical workspace geometry follows the active docked editor/chain geometry.
    // The visual children are independently rehosted by Main.qml LayoutItemProxy
    // instances so no proxy ever targets both a parent and its descendant.
    width: realEditorHost.width
    height: Math.max(realEditorHost.height, realChainSelector.height)

    Item {
        id: workspaceItemPool
        visible: false
        width: 0
        height: 0

        DspChainSelector {
            id: realChainSelector
            objectName: "dspChainSelector"
            globalHistoryHosted: root.globalHistoryHosted
            autoMatchModel: root.autoMatchModel
            breathingPhase: root.breathingPhase
            adapterModel: root.adapterModel
            moduleActivationHandler: root.moduleActivationHandler
            dialogAccentColor: root.workspaceAccentColor
            gainViewModel: root.gainViewModel
            eqViewModel: root.eqViewModel
        }

        DspEditorHost {
            id: realEditorHost
            objectName: "dspEditorHost"
            adapterModel: root.adapterModel
            gainViewModel: root.gainViewModel
            eqViewModel: root.eqViewModel
            errorsInGlobalStatusBar: root.errorsInGlobalStatusBar
            spectrumViewModel: root.spectrumViewModel
            analysisStatusViewModel: root.analysisStatusViewModel
            truePeakStaticViewModel: root.truePeakStaticViewModel
            truePeakLiveViewModel: root.truePeakLiveViewModel
            terminalPostLimiterTruePeak: root.terminalPostLimiterTruePeak
            terminalLimiterViewModel: root.terminalLimiterViewModel
        terminalMonitorViewModel: root.terminalMonitorViewModel
        terminalProductActivation: root.terminalProductActivation
        masterListeningHandler: root.masterListeningHandler
        masterExportModel: root.masterExportModel
        masterExportHandler: root.masterExportHandler
        masterExportAutoReturnAvailable: root.masterExportAutoReturnAvailable
        masterExportFormatIndex: root.masterExportFormatIndex
        masterRateState: root.masterRateState
        memoryAdvisor: root.memoryAdvisor
            limiterOfflineGrProvider: root.limiterOfflineGrProvider
            m17GrTimelineFraction: root.m17GrTimelineFraction
            m17GrTimelineScope: root.m17GrTimelineScope
            activeChainRow: realChainSelector.activeRow
            detachedWindow: root.hostDetached
            onDockToggleRequested: {
                if (root.dockToggleHandler) root.dockToggleHandler(realEditorHost)
            }
            onTearOffRequested: function(globalX,globalY) {
                if(root.tearOffHandler)root.tearOffHandler(globalX,globalY)
            }
        }
    }
}
