import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// MASTER / DEVICE monitoring is a workflow utility, not an audio DSP.
// One editor instance belongs to the common dock/undock host. All shown
// rates, clocks and admission states come from the typed monitor ViewModel.
Item {
    id: root
    objectName: "masterMonitorEditor"
    property var monitorViewModel: null
    // Shared product PROJECT rate, not a separate DEVICE-rate preference.
    property var masterRateState: null
    property bool advancedNavigationExpanded: false
    readonly property color slate: "#718092"
    readonly property color fg: "#D5E2EC"
    readonly property color secondary: "#98AFC0"
    readonly property bool active: !!monitorViewModel && monitorViewModel.monitorInstalled
    readonly property bool controlsAvailable: !!monitorViewModel
        && monitorViewModel.monitorControllable
    readonly property bool ready: !!monitorViewModel && monitorViewModel.canInstall
    implicitWidth: 610
    implicitHeight: 460

    ColumnLayout {
        id: page
        anchors.fill: parent
        spacing: root.height < 420 ? 3 : 6

            // Title/identity shares the other DSP editors' 11px section
            // grammar, dark wells and restrained family accent.
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: root.height < 420 ? 20 : 24
                spacing: 8
                Text {
                    text: "Master Audition"
                    font.family: "Segoe UI"
                    font.pixelSize: 11
                    font.weight: Font.Bold
                    color: root.secondary
                }
                Rectangle {
                    Layout.preferredWidth: 2
                    Layout.preferredHeight: 15
                    color: root.slate
                }
                Text {
                    text: "LISTENING ONLY"
                    font.family: "Segoe UI"
                    font.pixelSize: 10
                    color: root.secondary
                }
                Item { Layout.fillWidth: true }
                Text {
                    objectName: "monitorStateHeadline"
                    text: root.monitorViewModel
                        ? root.monitorViewModel.transportState : "UNAVAILABLE"
                    color: root.active ? "#B7D6DB" : root.secondary
                    font.family: "Segoe UI"
                    font.pixelSize: 10
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                }
            }

            GridLayout {
                objectName: "monitorMasterDevicePair"
                Layout.fillWidth: true
                // PO: stable geometry at EVERY window height/width.
                // No responsive two-to-one-column jump at minimum size:
                // each card keeps its own logical column and shrinks only
                // its internal free space, not its position.
                columns: 2
                columnSpacing: 8
                rowSpacing: 8

                Rectangle {
                    objectName: "monitorMasterCard"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    Layout.preferredHeight: root.height < 420 ? 110 : 132
                    radius: 6
                    color: "#0A1C2D"
                    border.color: "#31506B"
                    border.width: 1
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 7
                        spacing: 4
                        Text {
                            text: "01  FINAL MASTER"
                            color: root.secondary
                            font.family: "Segoe UI"
                            font.pixelSize: 11
                            font.weight: Font.Bold
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 6
                            Text {
                                text: "MASTER RATE"
                                color: root.secondary
                                font.pixelSize: 10
                            }
                            Item { Layout.fillWidth: true }
                            // Read-only projection: Project/Render is the ONE
                            // MASTER rate authority, edited from M17 Rate/Time.
                            // A second combo here looks like a second Prepare.
                            Text {
                                objectName: "monitorMasterRateSummary"
                                Layout.preferredWidth: 148
                                horizontalAlignment: Text.AlignRight
                                color: root.fg
                                font.family: "Segoe UI"
                                font.pixelSize: 11
                                font.weight: Font.DemiBold
                                text: root.masterRateState
                                    && root.masterRateState.hasSupportedMasterRate
                                    ? root.masterRateState.masterRateHz
                                      + " Hz · Project" : "RATE UNAVAILABLE"
                                Accessible.name: "Read-only project master rate from M17"
                            }
                        }
                        // An audible MANUAL uses ONLY the single M17 Prepare.
                        // Keep the exceptional no-DEVICE pathway available
                        // when initial SOURCE/DEVICE format was refused:
                        // this renders an offline master without inventing a
                        // playable MANUAL RealizationId.
                        StudioButton {
                            objectName: "monitorPrepareMaster"
                            ToolTip.text: "Prepare an offline Master when no manual playback device is available."
                            ToolTip.visible: monitorPrepareMasterDwell.ready
                            ToolTip.delay: 0
                            StudioTooltipDwell {
                                id: monitorPrepareMasterDwell
                                anchors.fill: parent
                            }
                            text: "Prepare offline · No device"
                            visible: !!root.monitorViewModel
                                && root.monitorViewModel.canPrepareOffline
                            Layout.fillWidth: true
                            accentColor: root.slate
                            enabled: visible
                                && !!root.masterRateState
                                && root.masterRateState.hasSupportedMasterRate
                            onClicked: {
                                if (root.monitorViewModel
                                    && root.masterRateState
                                    && root.masterRateState.hasSupportedMasterRate
                                    && root.monitorViewModel.requestMaster(
                                        root.masterRateState.masterRateHz))
                                    limitedConsent.checked = false
                            }
                            Accessible.name: "Exceptional offline MASTER when no manual device is available"
                        }
                        Text {
                            objectName: "monitorSinglePrepareGuidance"
                            visible: !root.monitorViewModel
                                || !root.monitorViewModel.canPrepareOffline
                            Layout.fillWidth: true
                            font.family: "Segoe UI"
                            font.pixelSize: 10
                            color: root.secondary
                            elide: Text.ElideRight
                            text: root.monitorViewModel
                                && root.monitorViewModel.monitorInstalled
                                ? "Shared MASTER retained · Return to MANUAL"
                                : root.ready
                                    ? (root.monitorViewModel
                                          && root.monitorViewModel.statusText.indexOf(
                                              "M17 PREVIEW ACTIVE") >= 0
                                        ? "M17 Preview active · handoff retains MASTER"
                                        : "M17 MASTER verified · no second Prepare")
                                    : "Use Prepare in M17 · then Start Device Audition"
                            Accessible.name: text
                        }
                        Text {
                            Layout.fillWidth: true
                            text: root.monitorViewModel
                                && root.monitorViewModel.masterRateHz > 0
                                ? "MASTER " + root.monitorViewModel.masterRateHz + " Hz · immutable"
                                : "No prepared MASTER"
                            color: root.secondary
                            font.pixelSize: 10
                            elide: Text.ElideRight
                        }
                    }
                }

                Rectangle {
                    objectName: "monitorDeviceCard"
                    Layout.fillWidth: true
                    Layout.minimumWidth: 0
                    Layout.preferredHeight: root.height < 420 ? 110 : 132
                    radius: 6
                    color: "#0A1C2D"
                    border.color: "#31506B"
                    border.width: 1
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 7
                        spacing: 4
                        Text {
                            text: "02  DEVICE AUDITION"
                            color: root.secondary
                            font.family: "Segoe UI"
                            font.pixelSize: 11
                            font.weight: Font.Bold
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Text {
                                text: "DEVICE RATE"
                                color: root.secondary
                                font.pixelSize: 10
                            }
                            Item { Layout.fillWidth: true }
                            Text {
                                objectName: "monitorDeviceRate"
                                text: root.monitorViewModel && root.monitorViewModel.deviceRateHz > 0
                                    ? root.monitorViewModel.deviceRateHz + " Hz" : "UNAVAILABLE"
                                color: root.fg
                                font.family: "Segoe UI"
                                font.pixelSize: 12
                                font.weight: Font.DemiBold
                            }
                        }
                        StudioButton {
                            objectName: "monitorAllocateAndInstall"
                            ToolTip.text: "Allocate and install the authorized device audition PCM."
                            ToolTip.visible: monitorAllocateAndInstallDwell.ready
                            ToolTip.delay: 0
                            StudioTooltipDwell {
                                id: monitorAllocateAndInstallDwell
                                anchors.fill: parent
                            }
                            text: "Start Device Audition"
                            Layout.fillWidth: true
                            accentColor: root.slate
                            enabled: !!root.monitorViewModel
                                && root.monitorViewModel.canInstall
                            onClicked: root.monitorViewModel.installMonitor(limitedConsent.checked)
                            Accessible.name: "Allocate authorized device audition PCM"
                        }
                        CheckBox {
                            id: limitedConsent
                            objectName: "monitorCautionConsent"
                            text: "Permit limited memory headroom"
                            checked: false
                            enabled: !!root.monitorViewModel
                                && root.monitorViewModel.canInstall
                            font.pixelSize: 10
                            ToolTip.text: "Explicit consent for CAUTION only. UNKNOWN and DISCOURAGED remain refused."
                            ToolTip.visible: hovered && monitorMemoryConsentDwell.ready
                            ToolTip.delay: 0
                            StudioTooltipDwell {
                                id: monitorMemoryConsentDwell
                                anchors.fill: parent
                            }
                        }
                    }
                }
            }

            // Truthful, readable operational status; this is not a fake
            // spectral display, loudness meter or verified M16 LIVE reading.
            Rectangle {
                objectName: "monitorStatusWell"
                // Compact editor: SEEK/LOOP replaces the secondary status
                // panel while expanded. The primary MASTER/DEVICE pair is
                // never collapsed or moved. No vertical scroll is allowed.
                visible: !root.advancedNavigationExpanded || root.height >= 420
                Layout.fillWidth: true
                Layout.preferredHeight: root.height < 420 ? 42 : 52
                radius: 6
                color: "#0B1D2B"
                border.color: "#31506B"
                border.width: 1
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 4
                    Text {
                        Layout.fillWidth: true
                        text: root.monitorViewModel
                            ? root.monitorViewModel.statusText : "AUDITION UNAVAILABLE"
                        color: root.fg
                        font.family: "Segoe UI"
                        font.pixelSize: 11
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    Text {
                        Layout.fillWidth: true
                        text: root.monitorViewModel
                            ? (root.monitorViewModel.errorText.length
                                ? root.monitorViewModel.errorText
                                : "No device signal becomes the FINAL MASTER or M16 LIVE.")
                            : "No authoritative monitoring owner"
                        color: root.monitorViewModel
                            && root.monitorViewModel.errorText.length
                            ? "#F27683" : root.secondary
                        font.family: "Segoe UI"
                        font.pixelSize: 10
                        elide: Text.ElideRight
                    }
                }
            }

            Rectangle {
                objectName: "monitorTransportWell"
                // At the minimum supported Main height, the user's
                // explicit SEEK/LOOP expansion temporarily replaces the
                // transport actions; collapsing restores Play/Pause/Stop.
                // This keeps every *visible* interactive control inside
                // the editor, without a Flickable or hidden lower region.
                visible: !root.advancedNavigationExpanded || root.height >= 420
                Layout.fillWidth: true
                Layout.preferredHeight: root.height < 420 ? 62 : 72
                radius: 6
                color: "#0A1C2D"
                border.color: "#31506B"
                border.width: 1
                ColumnLayout {
                    anchors.fill: parent
                    anchors.margins: 8
                    spacing: 6
                    RowLayout {
                        Layout.fillWidth: true
                        Text {
                            text: "MASTER TRANSPORT"
                            color: root.secondary
                            font.family: "Segoe UI"
                            font.pixelSize: 10
                            font.weight: Font.Bold
                        }
                        Item { Layout.fillWidth: true }
                        Text {
                            text: root.monitorViewModel
                                ? root.monitorViewModel.masterPositionFrames
                                  + " / " + root.monitorViewModel.masterDurationFrames
                                  + " FRAMES" : "—"
                            color: root.secondary
                            font.family: "Segoe UI"
                            font.pixelSize: 10
                            elide: Text.ElideRight
                        }
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 5
                        StudioButton {
                            objectName: "monitorPlay"
                            ToolTip.text: "Play Master audition."
                            ToolTip.visible: monitorPlayDwell.ready
                            ToolTip.delay: 0
                            StudioTooltipDwell {
                                id: monitorPlayDwell
                                anchors.fill: parent
                            }
                            text: "Play"
                            enabled: root.controlsAvailable
                            onClicked: root.monitorViewModel.play()
                        }
                        StudioButton {
                            objectName: "monitorPause"
                            ToolTip.text: "Pause Master audition."
                            ToolTip.visible: monitorPauseDwell.ready
                            ToolTip.delay: 0
                            StudioTooltipDwell {
                                id: monitorPauseDwell
                                anchors.fill: parent
                            }
                            text: "Pause"
                            enabled: root.controlsAvailable
                            onClicked: root.monitorViewModel.pause()
                        }
                        StudioButton {
                            objectName: "monitorStop"
                            ToolTip.text: "Stop Master audition."
                            ToolTip.visible: monitorStopDwell.ready
                            ToolTip.delay: 0
                            StudioTooltipDwell {
                                id: monitorStopDwell
                                anchors.fill: parent
                            }
                            text: "Stop"
                            enabled: root.controlsAvailable
                            onClicked: root.monitorViewModel.stop()
                        }
                        Item { Layout.fillWidth: true }
                        StudioButton {
                            objectName: "monitorReturnManual"
                            ToolTip.text: "Close or cancel the Master audition and return to the previous source."
                            ToolTip.visible: monitorReturnManualDwell.ready
                            ToolTip.delay: 0
                            StudioTooltipDwell {
                                id: monitorReturnManualDwell
                                anchors.fill: parent
                            }
                            text: root.active ? root.monitorViewModel.returnTargetText : "Cancel"
                            accentColor: root.slate
                            enabled: !!root.monitorViewModel
                                && root.monitorViewModel.canDismiss
                            onClicked: root.monitorViewModel.cancel()
                        }
                    }
                }
            }

            // Hidden by USER intent, never by a width breakpoint. The
            // two primary cards and the transport never change columns.
            RowLayout {
                objectName: "monitorAdvancedNavigationToggle"
                Layout.fillWidth: true
                Layout.preferredHeight: root.height < 420 ? 22 : 27
                StudioButton {
                    objectName: "monitorAdvancedNavigationButton"
                    ToolTip.text: "Show or hide navigation in Master-frame coordinates."
                    ToolTip.visible: monitorAdvancedNavigationButtonDwell.ready
                    ToolTip.delay: 0
                    StudioTooltipDwell {
                        id: monitorAdvancedNavigationButtonDwell
                        anchors.fill: parent
                    }
                    text: root.advancedNavigationExpanded
                        ? "SEEK  ▾" : "SEEK  ▸"
                    accentColor: root.slate
                    onClicked: root.advancedNavigationExpanded
                        = !root.advancedNavigationExpanded
                    Accessible.name: "Show or hide optional Master seek command"
                }
                Item { Layout.fillWidth: true }
                Text {
                    text: "Secondary · MASTER-frame coordinates"
                    color: root.secondary
                    font.family: "Segoe UI"
                    font.pixelSize: 10
                    elide: Text.ElideRight
                }
            }
            RowLayout {
                objectName: "monitorNavigationRow"
                visible: root.advancedNavigationExpanded
                Layout.fillWidth: true
                spacing: 5
                TextField {
                    id: seekFrame
                    objectName: "monitorSeekMasterFrame"
                    selectByMouse: true
                    activeFocusOnTab: true
                    function selectAcquiredValue() {
                        if (activeFocus && enabled && !readOnly) selectAll()
                    }
                    onActiveFocusChanged: if (activeFocus) Qt.callLater(selectAcquiredValue)
                    ToolTip.text: "Enter a non-negative Master frame number."
                    ToolTip.visible: monitorSeekMasterFrameDwell.ready
                    ToolTip.delay: 0
                    StudioTooltipDwell {
                        id: monitorSeekMasterFrameDwell
                        anchors.fill: parent
                        interacting: parent.activeFocus
                    }
                    Layout.fillWidth: true
                    placeholderText: "Seek · MASTER frame"
                    font.pixelSize: 10
                    inputMethodHints: Qt.ImhDigitsOnly
                    function commitSeek() {
                        const raw = text.trim()
                        const n = Number(raw)
                        if (!root.controlsAvailable || !/^[0-9]+$/.test(raw) || !Number.isSafeInteger(n)) return false
                        return root.monitorViewModel.seekMaster(n)
                    }
                    Keys.onReturnPressed: function(event) {
                        if (commitSeek()) root.forceActiveFocus(Qt.OtherFocusReason)
                        event.accepted = true
                    }
                    Keys.onEnterPressed: function(event) {
                        if (commitSeek()) root.forceActiveFocus(Qt.OtherFocusReason)
                        event.accepted = true
                    }
                }
                StudioButton {
                    objectName: "monitorSeekCommit"
                    ToolTip.text: "Seek to the specified Master frame."
                    ToolTip.visible: monitorSeekCommitDwell.ready
                    ToolTip.delay: 0
                    StudioTooltipDwell {
                        id: monitorSeekCommitDwell
                        anchors.fill: parent
                    }
                    text: "Seek"
                    enabled: root.controlsAvailable
                    onClicked: {
                        seekFrame.commitSeek()
                    }
                }
            }
            Text {
                objectName: "monitorAdvancedNavigationFooter"
                Layout.fillWidth: true
                visible: root.advancedNavigationExpanded
                text: "Master Audition is a listening branch. Memory and DEVICE SRC are independently checked; final MASTER PCM is unchanged."
                color: root.secondary
                font.family: "Segoe UI"
                font.pixelSize: 10
                wrapMode: Text.WordWrap
            }
        }
  }
