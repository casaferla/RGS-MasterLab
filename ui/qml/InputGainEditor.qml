import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: root
    objectName: "inputGainEditor"

    property var viewModel: null
    property var linkedModule: null
    readonly property var linkedValues: linkedModule ? linkedModule.linkedParameters : ({})
    readonly property bool linkedAvailable: !!linkedModule && !!linkedValues.instanceId
        && Number.isFinite(linkedValues.gainDb)
    property bool showLocalValidation: true
    // Escape cancels the local numeric draft before the host returns
    // keyboard focus to the selected DSP-chain row (M12 smoke contract).
    signal escapeToChainRequested()

    readonly property color textPrimary: "#F5F8FC"
    readonly property color textSecondary: "#A1B5C9"
    readonly property color textMuted: "#586773"
    readonly property color accent: "#00C8FF"
    readonly property color error: "#F27683"
    readonly property color borderDark: "#1E354A"
    readonly property color panelBg: "#0B1824"

    readonly property double currentGainDb: linkedModule
        ? (linkedAvailable ? linkedValues.gainDb : 0.0) : (root.viewModel ? root.viewModel.gainDb : 0.0)
    readonly property string currentGainText: linkedModule
        ? (linkedAvailable ? currentGainDb.toFixed(3) : "—") : (root.viewModel ? root.viewModel.gainDbText : "0.000")
    readonly property string draftGainText: linkedModule ? currentGainText
        : (root.viewModel ? root.viewModel.draftGainDbText : "0.000")
    readonly property bool editingNumeric: gainInput.activeFocus

    function commitNumericDraft() {
        if (root.linkedModule || !root.viewModel) return false
        // Focus alone is never a numerical edit of a rounded projection.
        if (!gainInput.userEdited) return !root.hasError
        // Empty means zero only at the dirty commit seam.
        const token = gainInput.text.length === 0 ? "0" : gainInput.text.trim()
        const normalized = /^[+-]?(?:\d+,\d*|,\d+)$/.test(token)
            ? token.replace(",", ".") : token
        const accepted = root.viewModel.setGainDbText(normalized)
        gainInput.userEdited = false
        gainInput.text = root.draftGainText
        return accepted
    }
    function cancelNumericDraft() {
        if (root.linkedModule || !root.viewModel) return
        // Cancel uses the exact native value, not its rounded display.
        gainInput.userEdited = false
        root.viewModel.setGainDb(root.currentGainDb)
        gainInput.text = root.currentGainText
    }
    readonly property string validationErrorText: root.viewModel ? root.viewModel.validationError : ""
    readonly property bool hasError: validationErrorText.length > 0

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 20
        spacing: 16

        // Reset moved to the shared fixed 2x2 header utility cluster.
        // Center Panel: Large Display, Slider, Direct Numeric Input
        Rectangle {
            id: mainPanel
            objectName: "gainMainPanel"
            Layout.fillWidth: true
            Layout.fillHeight: true
            color: root.panelBg
            border.color: root.borderDark
            border.width: 1
            radius: 8

            Text {
                anchors.centerIn: parent
                visible: !!root.linkedModule && !root.linkedAvailable
                text: "Linked DSP unavailable"
                color: root.textSecondary
            }
            ColumnLayout {
                visible: !root.linkedModule || root.linkedAvailable
                anchors.fill: parent
                anchors.margins: 24
                spacing: 20

                // Readout Section
                ColumnLayout {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 4

                    Text {
                        text: root.linkedModule ? "MATCH GAIN · REF LINKED" : "INPUT GAIN"
                        color: root.textSecondary
                        font.family: "Segoe UI"
                        font.pixelSize: 11
                        font.weight: Font.Bold
                        Layout.alignment: Qt.AlignHCenter
                    }

                    Text {
                        id: readout
                        objectName: "gainDbDisplay"
                        text: (root.currentGainDb > 0 ? "+" : "") + root.currentGainText + " dB"
                        color: root.currentGainDb === 0.0 ? root.textPrimary : root.accent
                        font.family: "Consolas"
                        font.pixelSize: 36
                        font.weight: Font.Bold
                        horizontalAlignment: Text.AlignHCenter
                        Layout.preferredWidth: 240
                        Layout.alignment: Qt.AlignHCenter
                    }
                }

                // Continuous Slider with 0 dB Tick & Range Labels
                ColumnLayout {
                    Layout.fillWidth: true
                    Layout.maximumWidth: 640
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 6

                    // Top Range Labels
                    RowLayout {
                        Layout.fillWidth: true

                        Text {
                            text: "-24.0 dB"
                            color: root.textMuted
                            font.family: "Consolas"
                            font.pixelSize: 10
                        }

                        Item { Layout.fillWidth: true }

                        Text {
                            text: "0.0 dB"
                            color: root.currentGainDb === 0.0 ? root.accent : root.textSecondary
                            font.family: "Consolas"
                            font.pixelSize: 11
                            font.weight: Font.Bold
                        }

                        Item { Layout.fillWidth: true }

                        Text {
                            text: "+24.0 dB"
                            color: root.textMuted
                            font.family: "Consolas"
                            font.pixelSize: 10
                        }
                    }

                    // Slider Track & Handle
                    Slider {
                        id: gainSlider
                        objectName: "gainSlider"
                        ToolTip.text: root.linkedModule ? "Reference-linked gain (read only)"
                            : "Adjust input gain in 0.1 dB steps. Release to apply."
                        ToolTip.visible: gainSliderDwell.ready
                        ToolTip.delay: 0
                        StudioTooltipDwell {
                            id: gainSliderDwell
                            anchors.fill: parent
                        }
                        Layout.fillWidth: true
                        from: -24.0
                        to: 24.0
                        stepSize: root.linkedModule ? 0 : 0.1
                        value: root.currentGainDb
                        enabled: !root.linkedModule && root.viewModel !== null
                        activeFocusOnTab: true

                        Binding {
                            target: gainSlider
                            property: "value"
                            value: root.currentGainDb
                            when: !gainSlider.pressed
                        }

                        // Keep continuous pointer motion presentation-only.
                        // Committing every pixel would request a full-chain render for
                        // every move. Track the drag locally and commit exactly once
                        // at release. Keyboard moves are discrete and may commit
                        // immediately because Slider.pressed is false for them.
                        property real pendingGainDb: root.currentGainDb

                        // UX-002: accumulate sub-detent motion without
                        // scheduling a render for each high-resolution tick.
                        property real wheelRemainder: 0

                        // Transparent whole-slider wheel target: preserve
                        // the Slider's existing mouse drag/handle semantics.
                        MouseArea {
                            id: gainWheelArea
                            objectName: "inputGainWheelArea"
                            anchors.fill: parent
                            z: 5
                            acceptedButtons: Qt.NoButton
                            hoverEnabled: true
                            enabled: gainSlider.enabled && !gainSlider.pressed
                            onWheel: function(wheel) {
                                gainSlider.wheelRemainder += wheel.angleDelta.y
                                var steps = Math.trunc(gainSlider.wheelRemainder / 120)
                                if (steps !== 0) {
                                    gainSlider.wheelRemainder -= steps * 120
                                    var next = Math.round(
                                        (root.currentGainDb + steps * 0.1) * 10) / 10
                                    next = Math.max(gainSlider.from,
                                                    Math.min(gainSlider.to, next))
                                    if (!root.linkedModule && next !== root.currentGainDb && root.viewModel) {
                                        gainSlider.pendingGainDb = next
                                        // Existing undo and preview; never
                                        // commit sub-detent high-resolution ticks.
                                        root.viewModel.setGainDb(next)
                                    }
                                }
                                wheel.accepted = true
                            }
                        }

                        onMoved: {
                            pendingGainDb = gainSlider.value
                            if (!root.linkedModule && !gainSlider.pressed && root.viewModel) {
                                root.viewModel.setGainDb(pendingGainDb)
                            }
                        }

                        onPressedChanged: {
                            if (gainSlider.pressed) {
                                pendingGainDb = gainSlider.value
                            } else if (!root.linkedModule && root.viewModel) {
                                root.viewModel.setGainDb(pendingGainDb)
                            }
                        }

                        background: Rectangle {
                            id: gainSliderTrack
                            objectName: "gainSliderTrack"
                            x: gainSlider.leftPadding
                            y: gainSlider.topPadding + gainSlider.availableHeight / 2 - height / 2
                            width: gainSlider.availableWidth
                            height: 8
                            radius: 4
                            color: "#08121C"
                            border.color: "#1E354A"
                            border.width: 1

                            // Same bipolar convention as Compressor MAKE-UP
                            // and Stereo/M-S gains: fill from the 0 dB handle
                            // CENTER to the actual handle CENTER, never to
                            // the visual track edge. No fill at exactly 0 dB.
                            readonly property real thumbRadius:
                                gainSlider.handle ? gainSlider.handle.width / 2 : 9
                            readonly property real zeroCenterX:
                                thumbRadius + 0.5 * (width - 2 * thumbRadius)
                            readonly property real thumbCenterX:
                                thumbRadius + gainSlider.visualPosition
                                * Math.max(0, width - 2 * thumbRadius)
                            Rectangle {
                                objectName: "gainSliderTrackFill"
                                x: Math.min(gainSliderTrack.zeroCenterX,
                                            gainSliderTrack.thumbCenterX)
                                y: 0
                                width: Math.abs(gainSliderTrack.thumbCenterX
                                                - gainSliderTrack.zeroCenterX)
                                height: parent.height
                                radius: parent.radius
                                color: Qt.alpha(root.accent, 0.38)
                            }

                            // Center 0 dB Reference Line
                            Rectangle {
                                anchors.horizontalCenter: parent.horizontalCenter
                                anchors.verticalCenter: parent.verticalCenter
                                width: 2
                                height: 14
                                color: root.currentGainDb === 0.0 ? root.accent : "#3A5268"
                            }
                        }

                        handle: Rectangle {
                            objectName: "gainSliderThumb"
                            x: gainSlider.leftPadding + gainSlider.visualPosition * (gainSlider.availableWidth - width)
                            y: gainSlider.topPadding + gainSlider.availableHeight / 2 - height / 2
                            width: 18
                            height: 18
                            radius: 9
                            color: gainSlider.enabled ? "#E6EEF0" : "#586773"
                            border.color: gainSlider.activeFocus ? root.accent : "#1E354A"
                            border.width: gainSlider.activeFocus ? 2 : 1
                        }

                        Accessible.name: "Input Gain continuous adjustment slider"
                        Accessible.description: "Range -24.0 dB to +24.0 dB"
                    }
                }

                // Numeric Input Field
                RowLayout {
                    Layout.alignment: Qt.AlignHCenter
                    spacing: 12

                    Text {
                        objectName: "gainParameterLabel"
                        text: "GAIN"
                        color: root.textSecondary
                        font.family: "Segoe UI"
                        font.pixelSize: 12
                        font.weight: Font.Bold
                    }

                    Rectangle {
                        width: 120
                        height: 32
                        radius: 4
                        color: "#0E1F2E"
                        border.width: gainInput.activeFocus ? 2 : 1
                        border.color: {
                            if (root.hasError) return root.error
                            if (gainInput.activeFocus) return root.accent
                            return "#2C5A78"
                        }

                        TextInput {
                            id: gainInput
                            objectName: "gainDbInput"
                            anchors.fill: parent
                            anchors.leftMargin: 8
                            anchors.rightMargin: 8
                            verticalAlignment: TextInput.AlignVCenter
                            horizontalAlignment: TextInput.AlignRight

                            property bool userEdited: false
                            text: root.draftGainText
                            Binding { target: gainInput; property: "text"; value: root.draftGainText; when: !gainInput.activeFocus }
                            onTextEdited: userEdited = true
                            font.family: "Consolas"
                            font.pixelSize: 16
                            color: root.hasError ? root.error : root.textPrimary
                            selectByMouse: true
                            selectionColor: "#4000C8FF"
                            selectedTextColor: root.textPrimary
                            activeFocusOnTab: true
                            readOnly: !!root.linkedModule
                            property string interactionHint: root.linkedModule
                                ? (root.linkedAvailable ? "Exact linked gain: " + String(root.currentGainDb) + " dB (read only)" : "Unavailable")
                                : "Drag the slider above to adjust\nClear and commit for 0 dB • Enter to apply • Esc to cancel"

                            HoverHandler {
                                id: gainInputHover
                            }

                            ToolTip.text: gainInput.interactionHint
                            ToolTip.visible: (gainInputHover.hovered) && stationaryTooltipDwell2.ready
                            ToolTip.delay: 0
                            StudioTooltipDwell {
                                id: stationaryTooltipDwell2
                                anchors.fill: parent
                            }

                            // Treat typed text as a local draft. Committing on
                            // every keystroke would both reformat partial input
                            // (for example "3" -> "3.0") and request a full-chain
                            // preview before the user has finished entering a value.
                            // Enter/Return commits the complete text exactly once.
                            Keys.onReturnPressed: function(event) {
                                if (root.commitNumericDraft()) root.forceActiveFocus(Qt.OtherFocusReason)
                                event.accepted = true
                            }
                            Keys.onEnterPressed: function(event) {
                                if (root.commitNumericDraft()) root.forceActiveFocus(Qt.OtherFocusReason)
                                event.accepted = true
                            }
                            Keys.onEscapePressed: function(event) {
                                root.cancelNumericDraft()
                                root.escapeToChainRequested()
                                event.accepted = true
                            }
                            function selectAcquiredValue() {
                                if (activeFocus && enabled && !readOnly) selectAll()
                            }
                            onActiveFocusChanged: {
                                if (activeFocus) {
                                    userEdited = false
                                    text = root.draftGainText
                                    Qt.callLater(selectAcquiredValue)
                                } else root.commitNumericDraft()
                            }

                            Accessible.name: "Input Gain numeric text input field"
                            Accessible.description: gainInput.interactionHint
                        }
                    }

                    Text {
                        text: "dB"
                        color: root.textSecondary
                        font.family: "Segoe UI"
                        font.pixelSize: 12
                    }
                }

            }

            // Fixed bottom-edge feedback, OUTSIDE ColumnLayout: invalid
            // text cannot move the readout, slider or numeric field.
            Rectangle {
                id: gainValidationStatus
                objectName: "gainValidationStatusRegion"
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.margins: 8
                height: 16
                z: 10
                color: "#E012243F"
                radius: 3
                visible: root.showLocalValidation && root.hasError

                Text {
                    id: validationErrorLabel
                    objectName: "gainValidationError"
                    anchors.centerIn: parent
                    width: parent.width - 8
                    text: root.validationErrorText
                    color: root.error
                    font.family: "Segoe UI"
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                }
            }
        }
    }
}
