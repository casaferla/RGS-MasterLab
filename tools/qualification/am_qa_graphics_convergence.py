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
