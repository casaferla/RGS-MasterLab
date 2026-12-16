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
    'qsTr("DSP REMOVAL UNAVAILABLE")',
    'qsTr("OK")',
    'dspChainRemoveDialogBackground',
    'dspChainRemovalErrorBackground',
    'Qt.alpha(root.dialogAccentColor, 0.72)',
):
    assert expected in chain, expected
for unexpected in ('Rimuovi', 'Annulla', 'Conferma'):
    assert unexpected not in chain, unexpected

print("AM_QA_GRAPHICS_STATIC_AUDIT_PASS")
