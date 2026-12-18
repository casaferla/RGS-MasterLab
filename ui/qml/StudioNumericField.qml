import QtQuick
import QtQuick.Controls

Item {
    id: control

    property string labelText: ""
    property string unitText: ""
    property string fieldName: ""
    property string rawText: ""
    property var viewModel: null
    property bool compact: false
    // Opt in per zero-valid field; empty stays literal until a dirty commit.
    property bool emptyCommitsZero: false
    // Opt-in dense knob companion; defaults preserve all existing DSP fields.
    property bool showLabel: true
    property int inputHorizontalMargin: 8
    property int inputPixelSize: compact ? 14 : 16
    // Per-instance compact width seam. Default preserves the shared EQ contract;
    // dense editors may opt into a narrower field without module-name branching.
    property int compactFieldWidth: 120
    // Desktop interaction guidance. Android/touch presentation may replace or
    // suppress mouse-specific wording without changing parameter semantics.
    property string interactionHint: ""
    readonly property string commitInteractionHint: emptyCommitsZero
        ? interactionHint + (interactionHint.length > 0 ? "\n" : "") + "Clear and commit to set zero."
        : interactionHint
    // Accepted Enter commits leave every numeric editor, without
    // moving focus to a potentially activating button.
    property Item commitFocusTarget: control
    property bool transferringCommitFocus: false
    // Keep literal input separate from the model's canonical numeric display.
    // TextInput changes must not be overwritten by a synchronous changed().
    property bool textDirty: false
    property bool committingText: false
    // Band identity may change without changing the displayed number.
    readonly property string editBandIdentity: viewModel && viewModel.selectedBandId !== undefined
        ? String(viewModel.selectedBandId) : ""
    function syncCanonicalText() {
        if (input && input.text !== rawText) input.text = rawText
        textDirty = false
    }
    onRawTextChanged: {
        if (!committingText && (!textDirty || viewModel)) {
            // A model-side change outside our own commit invalidates a
            // pending text edit instead of applying it to a new value.
            syncCanonicalText()
        }
    }
    onViewModelChanged: if (!committingText) syncCanonicalText()
    onFieldNameChanged: if (!committingText) syncCanonicalText()
    onEditBandIdentityChanged: if (!committingText) syncCanonicalText()
    onEnabledChanged: if (!enabled && !committingText) syncCanonicalText()
    Component.onCompleted: syncCanonicalText()
    function stageText() {
        if (!viewModel || !textDirty) return false
        // Both common decimal conventions are accepted; grouping is not.
        const token = emptyCommitsZero && input.text.length === 0 ? "0" : input.text.trim()
        const value = /^[+-]?(?:\d+,\d*|,\d+)$/.test(token)
            ? token.replace(",", ".") : token
        let accepted = false
        if (typeof viewModel.setDraftFieldText === "function") {
            accepted = viewModel.setDraftFieldText(fieldName, value)
        } else if (fieldName === "frequency") {
            accepted = viewModel.setDraftFrequencyText(value)
        } else if (fieldName === "gain") {
            accepted = viewModel.setDraftGainText(value)
        } else if (fieldName === "q") {
            accepted = viewModel.setDraftQText(value)
        } else if (fieldName === "shelfSlope") {
            accepted = viewModel.setDraftShelfSlopeText(value)
        } else return false
        // Legacy EQ draft setters return void; commitDraft validates them.
        return accepted !== false
    }
    function commitText() {
        if (!viewModel || !enabled || committingText) return false
        if (!textDirty) return !isInvalid
        committingText = true
        let accepted = false
        try {
            accepted = stageText() && viewModel.commitDraft() === true
            if (accepted) syncCanonicalText()
        } finally {
            committingText = false
        }
        return accepted
    }
    function commitFromKeyboard() {
        const accepted = commitText()
        if (accepted === true && commitFocusTarget) {
            transferringCommitFocus = true
            commitFocusTarget.forceActiveFocus(Qt.OtherFocusReason)
            transferringCommitFocus = false
        }
        return accepted === true
    }

    readonly property bool isInvalid: viewModel !== null && viewModel !== undefined && viewModel.validationField === fieldName
    // The same error message used by the fixed global status bar is readable
    // at its owning field. Gain exposes validationError; other DSPs use
    // validationMessage. This is tooltip-only and never changes layout/sonics.
    readonly property string validationTooltip: !isInvalid || !viewModel ? ""
        : (viewModel.validationMessage || viewModel.validationError || "")

    readonly property int fieldWidth: compact ? compactFieldWidth : 164
    implicitWidth: fieldWidth + (unitText.length > 0 ? unitTextLabel.implicitWidth + (compact ? 6 : 8) : 0)
    implicitHeight: showLabel ? (compact ? 40 : 50) : (compact ? 24 : 28)

    Column {
        anchors.fill: parent
        spacing: control.compact ? 2 : 6

        Text {
            id: label
            visible: control.showLabel
            text: control.labelText
            color: "#A1B5C9"
            font.family: "Segoe UI"
            font.pixelSize: control.compact ? 11 : 12
            font.weight: Font.Bold
            height: control.compact ? 14 : 16
        }

        Row {
            spacing: control.compact ? 6 : 8

            Rectangle {
                width: control.fieldWidth
                height: control.compact ? 24 : 28
                radius: 4
                color: "#0E1F2E"
                border.width: input.activeFocus ? 2 : 1
                border.color: {
                    if (control.isInvalid) return "#F27683"
                    if (input.activeFocus) return "#00C8FF"
                    if (fieldMouseArea.containsMouse) return "#5900C8FF"
                    return "#2C5A78"
                }

                // Focus/Invalid Overlays
                Rectangle {
                    anchors.fill: parent
                    radius: 3
                    color: control.isInvalid ? "#14F27683" : (input.activeFocus ? "#1400C8FF" : "transparent")
                }

                MouseArea {
                    id: fieldMouseArea
                    anchors.fill: parent
                    hoverEnabled: true
                    onClicked: input.forceActiveFocus()
                }

                StudioTooltipDwell {
                    id: numericTooltipDwell
                    anchors.fill: parent
                    canShow: control.validationTooltip.length > 0
                        || control.commitInteractionHint.length > 0
                    interacting: input.activeFocus
                }
                ToolTip.text: control.validationTooltip.length > 0
                    ? control.validationTooltip : control.commitInteractionHint
                ToolTip.visible: numericTooltipDwell.ready
                ToolTip.delay: 0

                TextInput {
                    id: input
                    objectName: control.fieldName + "Input"
                    anchors.fill: parent
                    anchors.leftMargin: control.inputHorizontalMargin
                    anchors.rightMargin: control.inputHorizontalMargin
                    verticalAlignment: TextInput.AlignVCenter
                    horizontalAlignment: TextInput.AlignRight

                    clip: true
                    text: ""
                    font.family: "Consolas"
                    font.pixelSize: control.inputPixelSize
                    color: control.isInvalid ? "#F27683" : "#F5F8FC"
                    selectByMouse: true
                    selectionColor: "#4000C8FF"
                    selectedTextColor: "#F5F8FC"
                    activeFocusOnTab: true

                    // Partial tokens (empty, sign, decimal point) stay local.
                    // Validate the completed token only on Enter or focus loss.
                    onTextEdited: control.textDirty = true

                    Keys.onReturnPressed: function(event) {
                        control.commitFromKeyboard()
                        event.accepted = true
                    }
                    Keys.onEnterPressed: function(event) {
                        control.commitFromKeyboard()
                        event.accepted = true
                    }
                    Keys.onEscapePressed: {
                        if (control.viewModel) {
                            control.committingText = true
                            try {
                                control.viewModel.cancelDraft()
                                control.syncCanonicalText()
                            } finally {
                                control.committingText = false
                            }
                        }
                    }

                    // Select once on acquisition, not on every click or edit.
                    // Deferred selection runs after the native mouse cursor placement.
                    function selectAcquiredValue() {
                        if (activeFocus && enabled && !readOnly) selectAll()
                    }
                    onActiveFocusChanged: {
                        if (activeFocus) {
                            Qt.callLater(selectAcquiredValue)
                        } else if (control.viewModel && !control.transferringCommitFocus) {
                            control.commitText()
                        }
                    }

                    Accessible.name: control.labelText + " numeric input field"
                    Accessible.description: control.isInvalid
                        ? (control.viewModel ? control.viewModel.validationMessage : "")
                        : control.commitInteractionHint
                }
            }

            Text {
                id: unitTextLabel
                visible: control.unitText.length > 0
                anchors.verticalCenter: parent.verticalCenter
                text: control.unitText
                color: "#A1B5C9"
                font.family: "Segoe UI"
                font.pixelSize: 12
            }
        }
    }
}
