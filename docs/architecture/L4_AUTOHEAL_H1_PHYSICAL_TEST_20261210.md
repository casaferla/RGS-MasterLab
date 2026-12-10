# AutoHeal — Dehum H1 Windows physical diagnostic (NON-FQ)

Extract the complete installed Product artifact on Windows 10/11 x64. Close other RGS MasterLab instances and stop playback. A working default audio output is required; the fixture does not play audio.

Double-click Start-RGSMasterLab-RP-H1-Test.cmd. The installed EXE opens two temporary stereo 48 kHz PCM16 WAVs through the real checked SOURCE owner route, verifies all RAW and PREPARED samples and retained ownership across replacement, then requests an asynchronous H1 observation on the actual replacement PREPARED. The fixture uses explicitly requested 50 and 60 Hz and FFT size 65536 over its 48000 frames. These are fixture values, NOT detector defaults or a frequency-selection policy.

Required success:
- Exit code 0.
- RP_RAW_ACTUAL_FIRST=PASS and RP_RAW_ACTUAL_REPLACEMENT=PASS.
- RP_H1_ACTUAL_PREPARED=PASS and RP_H1_ACTUAL_RESOURCE_RELEASE=PASS.
- RP_H1_MEASURED_GUI_LAYOUT=PASS and minimum-autoheal-h1-measured.png in the report directory (launcher mode).
- RP_H1_BATCH: jobs=2 and reconciled completion counts. Report the actual companion_completed count, including zero; a zero value does not prove physical companion execution.

The launcher prints stdout, stderr and the report directory, which also includes artifact provenance. Return these reports verbatim if a gate refuses or fails. The resource ledger reservation is conservative; the fixture does not establish a general memory bound for long musical material. No PCM correction, audible RAW, project persistence, causal classification, automatic frequency selection or release/FQ qualification is claimed.

Alternative invocation:
`bin\RGSMasterLab.exe --rgsml-rp-raw-preview --rgsml-rp-raw-evidence --rgsml-rp-h1-evidence`

The ordinary Product default remains unchanged.

Launcher mode captures the actual measured AutoHeal readout at 1184 × 688. It checks the current numerical projection, QML text and geometry against the same immutable owner. Direct invocation without RGSML_RP_H1_PHYSICAL_SHOT_DIR does not request the screenshot.
