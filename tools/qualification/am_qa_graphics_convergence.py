#!/usr/bin/env python3
"""Static guard for the AM-QA Product graphics-convergence increment."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]


def read(relative: str) -> str:
    return (ROOT / relative).read_text(encoding="utf-8")


host = read("ui/qml/DspEditorHost.qml")
assert '{ role: "PREPARED", label: "SOURCE",' in host
assert 'text: modelData.label' in host
assert 'sourceRole === modelData.role' in host
assert 'selectPanelSource(' in host and 'modelData.role)' in host
assert 'PREPARED source before manual DSP processing' not in host

button = read("ui/qml/StudioButton.qml")
assert 'property bool illuminatedAction: false' in button
assert 'objectName: "studioActionGlow"' in button
assert 'visible: control.illuminatedAction && control.enabled' in button
assert 'control.illuminatedImport || control.illuminatedAction ? 0 : -2' in button

main = read("ui/qml/Main.qml")
adopt = main.split('objectName: "autoMatchAdoptButton"', 1)[1].split(
    'objectName: "autoMatchCancelButton"', 1
)[0]
assert 'illuminatedAction: true' in adopt
assert 'tone: "primary"' in adopt
assert 'accentColor: root.accent' in adopt
assert 'Layout.leftMargin: 4' in main and 'Layout.rightMargin: 4' in main
assert 'panelAccent: root.accent' in main
assert 'workspaceAccentColor: root.accent' in main

workspace = read("ui/qml/DspWorkspace.qml")
assert 'property color workspaceAccentColor: "#00C8FF"' in workspace
assert 'dialogAccentColor: root.workspaceAccentColor' in workspace

chain = read("ui/qml/DspChainSelector.qml")
assert 'standardButtons: Dialog.Yes | Dialog.No' not in chain
for expected in (
    'qsTr("REMOVE DSP MODULE")',
    'qsTr("Remove")',
    'qsTr("Cancel")',
    'qsTr("DSP removal unavailable")',
    'text: removalError.title.toUpperCase()',
    'qsTr("OK")',
    'dspChainRemoveDialogBackground',
    'dspChainRemovalErrorBackground',
    'Qt.alpha(root.dialogAccentColor, 0.72)',
):
    assert expected in chain, expected
for unexpected in ('Rimuovi', 'Annulla', 'Conferma'):
    assert unexpected not in chain, unexpected

# The two Review affordances must toggle actual panel visibility, not merely
# re-request opening. All three copy surfaces must use the same dispatcher.
toggle = main.split("function toggleResults() {", 1)[1].split("}", 1)[0]
assert "if (autoMatchResultsPanel.visible) closeResults()" in toggle
assert "else openResults()" in toggle
direct_review = main.split('objectName: "autoMatchDirectReview"', 1)[1].split(
    'objectName: "autoMatchDirectApply"', 1)[0]
assert "selected: autoMatchResultsPanel.visible" in direct_review
assert "autoMatchAmounts.toggleResults()" in direct_review
for name in ("menuCopyAutoMatchVerification", "autoMatchCopyVerificationDiagnostics",
             "autoMatchReviewCopyVerification"):
    section = main.split(f'objectName: "{name}"', 1)[1].split("objectName:", 1)[0]
    assert "root.autoMatchVerificationAvailable" in section
    assert "root.copyAutoMatchVerification()" in section
for name in ("menuCopyAutoMatchDiagnostics", "autoMatchCopyFailureDiagnostics",
             "autoMatchReviewCopyDiagnostics"):
    section = main.split(f'objectName: "{name}"', 1)[1].split("objectName:", 1)[0]
    assert "root.autoMatchDiagnosticsAvailable" in section
    assert "root.copyAutoMatchDiagnostics()" in section
knob = read("ui/qml/StudioMatchKnob.qml")
assert "endpointHistorical && endpointMeasured" in knob
assert "endpointMeasured && !endpointHistorical ? endpointValue : 0" in knob
assert 'Historical measurement — not current PCM' in main
print("AM_QA_HISTORY_STATIC_AUDIT_PASS")

print("AM_QA_GRAPHICS_STATIC_AUDIT_PASS")

# The reset must not route through per-module or preset file setters.
reset = chain.split('id: resetChainConfirmation', 1)[1].split(
    'id: removeModuleConfirmation', 1)[0]
for expected in ('objectName: "dspChainResetConfirmButton"',
                 'objectName: "dspChainResetCancelButton"',
                 'root.resetChainAvailable',
                 'owner.requestResetOrdinaryChain(confirmedToken)',
                 'owner.cancelOrdinaryChainReset(confirmedToken)',
                 'confirmationOwner.cancelOrdinaryChainReset(token)'):
    assert expected in reset, expected
assert 'owner.prepareOrdinaryChainReset()' in chain
assert 'objectName: "dspChainResetButton"' in chain
assert 'objectName: "dspChainResetMenuAction"' in chain
assert 'root.canChangeChainHistory(false)' in main
assert 'root.canChangeChainHistory(true)' in main
assert 'requestChangeOrdinaryRemovalHistory(false)' in main
assert 'requestChangeOrdinaryRemovalHistory(true)' in main
print("AM_QA_CHAIN_RESET_STATIC_AUDIT_PASS")

# UI-07/08: one native Button command face; exact owner actions retained.
transport = read("ui/qml/TransportButton.qml")
for name in ("transportCommandRim", "transportCommandFace",
             "transportCommandGlyph", "transportCommandFocusRing"):
    assert f'objectName: "{name}"' in transport
assert "readonly property int focusHaloExtra: 0" in transport
assert "Button {" in transport and "MouseArea {" not in transport
for name, action in (
    ("waveformZoomOutButton", "root.displayedWaveform.zoomOut()"),
    ("waveformZoomInButton", "root.displayedWaveform.zoomIn()"),
    ("waveformFitSourceButton", "root.displayedWaveform.fitSource()"),
):
    cmd = main.split(f'objectName: "{name}"', 1)[1].split("}", 1)[0]
    assert "diameterOverride: 32" in cmd and action in cmd
assert "onClicked: root.toggleCurrentTransport()" in main
assert "onClicked: root.stopCurrentTransport()" in main
assert "onMoved: root.displayedWaveform.setZoomPosition(value)" in main
for dialog in ("prepareAdviceDialog", "m18ExportFormatDialog",
               "m17RecoveryExitDialog", "limitedMemoryConfirmation"):
    assert f"StudioProductDialog {{\n        id: {dialog}" in main
assert "onAccepted: root.listenToPreparedMaster(true)" in main
assert "onAccepted: root.requestVerifiedWavExport(root.m18ExportFormatIndex)" in main
assert "onClicked: limitedMemoryConfirmation.reject()" in main
assert "onClicked: limitedMemoryConfirmation.accept()" in main
assert "root.m17ConfirmedDiscardExit = true" in main
assert "standardButtons: Dialog.Ok | Dialog.Cancel" not in main
shell = read("ui/qml/StudioProductDialog.qml")
assert 'color: "#0F1820"' in shell and "control.accentColor" in shell
# UX-09: opt-in at per-field UI seam, never the native parameter validator.
field = read("ui/qml/StudioNumericField.qml")
assert "property bool emptyCommitsZero: false" in field
assert 'emptyCommitsZero && input.text.length === 0 ? "0"' in field
assert "if (!viewModel || !textDirty) return false" in field
assert "property alias emptyCommitsZero: numericField.emptyCommitsZero" in read(
    "ui/qml/StudioNumericSliderPair.qml")
import re
for editor, valid in (
    ("StereoMsEditor.qml", {"widthPercent", "lowBandWidthPercent", "midGainDb", "sideGainDb"}),
    ("ParametricEqEditor.qml", {"gain"}),
    ("DynamicEqEditor.qml", {"gain"}),
    ("CompressorEditor.qml", {"thresholdDbfs", "kneeDb", "lookAheadMs", "mixPercent", "makeupGainDb"}),
):
    actual = set(re.findall(r'fieldName: "([^"]+)"\s+emptyCommitsZero: true', read("ui/qml/" + editor)))
    assert actual == valid, (editor, actual)
p2 = read("ui/qml/StreamingTruePeakLimiterEditor.qml")
assert 'control === driveEntry && control.text.length === 0 ? "0"' in p2
assert "if (observed !== canonical)" in p2
print("AM_QA_P3_STATIC_AUDIT_PASS")
