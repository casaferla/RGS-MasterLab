import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Always explicit. The selectable MASTER rate never follows the DAC rate;
// DEVICE SRC here is full-resource experimental and never certifies M16 LIVE.
Popup {
    id: root
    objectName: "m17MasterMonitorPopup"
    property var monitorViewModel: null
    // The editor can be as narrow as a single adaptive DSP column.
    // Place the modal in the window overlay, not at negative editor x.
    parent: Overlay.overlay
    modal: true
    focus: true
    width: Math.min(610, parent ? Math.max(220,parent.width-24) : 610)
    height: Math.min(implicitHeight, parent ? Math.max(180,parent.height-24) : implicitHeight)
    x: parent ? (parent.width-width)/2 : 0
    y: parent ? (parent.height-height)/2 : 0
    padding: 14
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    background: Rectangle {
        color: "#102330"
        border.color: "#56778A"
        radius: 8
    }
    // Keep the whole dialog accessible at minimum window size and
    // 150% DPI; vertical and (only if necessary) horizontal scroll remain.
    contentItem: ScrollView {
        id: monitorScroll
        clip: true
        implicitWidth: monitorForm.implicitWidth
        implicitHeight: monitorForm.implicitHeight
        contentWidth: Math.max(580,availableWidth)
        contentHeight: monitorForm.implicitHeight
        ScrollBar.vertical.policy: ScrollBar.AsNeeded
        ScrollBar.horizontal.policy: ScrollBar.AsNeeded
        ColumnLayout {
            id: monitorForm
            width: Math.max(580,monitorScroll.availableWidth)
            spacing: 8
        Text {
            Layout.fillWidth: true
            text: "EXPERIMENTAL MASTER / DEVICE MONITOR · NOT M16 LIVE"
            color: "#E5EEF4"
            font.pixelSize: 12
            font.weight: Font.DemiBold
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            Text {text: "MASTER Hz"; color: "#B8CCD8"; font.pixelSize: 11}
            ComboBox {
                id: masterRate
                objectName: "monitorMasterRateSelector"
                model: ["44100","48000","88200","96000","176400","192000"]
                currentIndex: 1
                Layout.preferredWidth: 108
                enabled: root.monitorViewModel && root.monitorViewModel.canPrepare
            }
            StudioButton {
                objectName: "monitorPrepareMaster"
                text: "Prepare MASTER"
                enabled: root.monitorViewModel && root.monitorViewModel.canPrepare
                onClicked: {
                    if (root.monitorViewModel.requestMaster(Number(masterRate.currentText)))
                        allowLimited.checked = false
                }
            }
            Item {Layout.fillWidth: true}
            StudioButton {
                objectName: "monitorReturnManual"
                text: root.monitorViewModel && root.monitorViewModel.monitorInstalled
                    ? "Return MANUAL" : "Cancel"
                enabled: root.monitorViewModel && root.monitorViewModel.canDismiss
                onClicked: root.monitorViewModel.cancel()
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            CheckBox {
                id: allowLimited
                objectName: "monitorCautionConsent"
                text: "Permit limited headroom"
                checked: false
                enabled: root.monitorViewModel && root.monitorViewModel.canInstall
            }
            StudioButton {
                objectName: "monitorAllocateAndInstall"
                text: "Allocate DEVICE / Monitor"
                enabled: root.monitorViewModel && root.monitorViewModel.canInstall
                onClicked: root.monitorViewModel.installMonitor(allowLimited.checked)
            }
        }
        Text {
            Layout.fillWidth: true
            text: root.monitorViewModel ? root.monitorViewModel.statusText : "UNAVAILABLE"
            color: "#90D2E1"
            font.pixelSize: 11
            wrapMode: Text.Wrap
        }
        Text {
            Layout.fillWidth: true
            text: root.monitorViewModel ? root.monitorViewModel.errorText : ""
            visible: text.length > 0
            color: "#F27683"
            font.pixelSize: 11
            wrapMode: Text.Wrap
        }
        Text {
            Layout.fillWidth: true
            text: root.monitorViewModel
                ? ("MASTER " + root.monitorViewModel.masterRateHz
                    + " Hz / DEVICE " + root.monitorViewModel.deviceRateHz
                    + " Hz · " + root.monitorViewModel.transportState
                    + " · MASTER frame " + root.monitorViewModel.masterPositionFrames
                    + " / " + root.monitorViewModel.masterDurationFrames)
                : "MASTER and DEVICE clocks unavailable"
            color: "#D0E0EA"
            font.pixelSize: 11
            wrapMode: Text.Wrap
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            StudioButton {
                objectName: "monitorPlay"
                text: "Play"
                enabled: root.monitorViewModel && root.monitorViewModel.monitorInstalled
                onClicked: root.monitorViewModel.play()
            }
            StudioButton {
                objectName: "monitorPause"
                text: "Pause"
                enabled: root.monitorViewModel && root.monitorViewModel.monitorInstalled
                onClicked: root.monitorViewModel.pause()
            }
            StudioButton {
                objectName: "monitorStop"
                text: "Stop"
                enabled: root.monitorViewModel && root.monitorViewModel.monitorInstalled
                onClicked: root.monitorViewModel.stop()
            }
            TextField {
                id: seekFrame
                objectName: "monitorSeekMasterFrame"
                selectByMouse: true
                activeFocusOnTab: true
                function selectAcquiredValue() {
                    if (activeFocus && enabled && !readOnly) selectAll()
                }
                onActiveFocusChanged: if (activeFocus) Qt.callLater(selectAcquiredValue)
                function commitSeek() {
                    const raw = text.trim()
                    const n = Number(raw)
                    return !!root.monitorViewModel && root.monitorViewModel.monitorInstalled
                        && /^[0-9]+$/.test(raw) && Number.isSafeInteger(n)
                        && root.monitorViewModel.seekMaster(n)
                }
                Keys.onReturnPressed: function(event) {
                    if (commitSeek()) root.contentItem.forceActiveFocus(Qt.OtherFocusReason)
                    event.accepted = true
                }
                Keys.onEnterPressed: function(event) {
                    if (commitSeek()) root.contentItem.forceActiveFocus(Qt.OtherFocusReason)
                    event.accepted = true
                }
                placeholderText: "MASTER frame"
                inputMethodHints: Qt.ImhDigitsOnly
                Layout.fillWidth: true
            }
            StudioButton {
                objectName: "monitorSeekCommit"
                text: "Seek"
                enabled: root.monitorViewModel && root.monitorViewModel.monitorInstalled
                onClicked: {
                    seekFrame.commitSeek()
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 6
            TextField {
                id: loopStart
                objectName: "monitorLoopStartFrame"
                selectByMouse: true
                activeFocusOnTab: true
                function selectAcquiredValue() {
                    if (activeFocus && enabled && !readOnly) selectAll()
                }
                onActiveFocusChanged: if (activeFocus) Qt.callLater(selectAcquiredValue)
                Keys.onReturnPressed: function(event) {
                    if (loopEnd.commitLoop()) root.contentItem.forceActiveFocus(Qt.OtherFocusReason)
                    event.accepted = true
                }
                Keys.onEnterPressed: function(event) {
                    if (loopEnd.commitLoop()) root.contentItem.forceActiveFocus(Qt.OtherFocusReason)
                    event.accepted = true
                }
                placeholderText: "Loop start (MASTER)"
                inputMethodHints: Qt.ImhDigitsOnly
                Layout.fillWidth: true
            }
            TextField {
                id: loopEnd
                objectName: "monitorLoopEndFrame"
                selectByMouse: true
                activeFocusOnTab: true
                function selectAcquiredValue() {
                    if (activeFocus && enabled && !readOnly) selectAll()
                }
                onActiveFocusChanged: if (activeFocus) Qt.callLater(selectAcquiredValue)
                function commitLoop() {
                    const a = Number(loopStart.text.trim())
                    const b = Number(text.trim())
                    return !!root.monitorViewModel && root.monitorViewModel.monitorInstalled
                        && /^[0-9]+$/.test(loopStart.text.trim()) && /^[0-9]+$/.test(text.trim())
                        && Number.isSafeInteger(a) && Number.isSafeInteger(b) && b > a
                        && root.monitorViewModel.setMasterLoop(a,b,true)
                }
                Keys.onReturnPressed: function(event) {
                    if (loopEnd.commitLoop()) root.contentItem.forceActiveFocus(Qt.OtherFocusReason)
                    event.accepted = true
                }
                Keys.onEnterPressed: function(event) {
                    if (loopEnd.commitLoop()) root.contentItem.forceActiveFocus(Qt.OtherFocusReason)
                    event.accepted = true
                }
                placeholderText: "Loop end exclusive"
                inputMethodHints: Qt.ImhDigitsOnly
                Layout.fillWidth: true
            }
            StudioButton {
                objectName: "monitorSetLoop"
                text: "Loop"
                enabled: root.monitorViewModel && root.monitorViewModel.monitorInstalled
                onClicked: {
                    loopEnd.commitLoop()
                }
            }
            StudioButton {
                objectName: "monitorClearLoop"
                text: "No loop"
                enabled: root.monitorViewModel && root.monitorViewModel.monitorInstalled
                onClicked: root.monitorViewModel.setMasterLoop(0,0,false)
            }
        }
        Text {
            Layout.fillWidth: true
            text: "Device SRC: experimental full-track RAM; CPU/DAC not qualified. "
                + "Normal SOURCE transport is locked during MONITOR."
            color: "#92A5B5"
            font.pixelSize: 10
            wrapMode: Text.Wrap
        }
        }
    }
}
