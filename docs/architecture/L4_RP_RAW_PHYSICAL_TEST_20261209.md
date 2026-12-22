# Restore/Prepare — native RAW owner physical evidence (NON-FQ)

Extract the complete installed Product artifact on Windows 10/11 x64. Close other RGS MasterLab instances and stop playback. A working default audio output is required; this diagnostic does not play audio.

Double-click Start-RGSMasterLab-RP-RAW-Test.cmd. It launches the installed executable with explicit preview and evidence flags. The program generates two temporary stereo 48 kHz PCM16 WAVs, opens them via the genuine checked Product SOURCE route, compares every sample in RAW and PREPARED and verifies retained previous PCM across replacement. The fixture directory lives through native owner teardown. No user source or project is modified. The console reports the exit code and report directory (stdout.txt, stderr.txt, artifact provenance).

Required success: exit code 0, RP_RAW_ACTUAL_FIRST=PASS, RP_RAW_ACTUAL_REPLACEMENT=PASS. RP_RAW_PROCESS_MEMORY records Windows working set and private commit where measurable. RP_RAW_COLLECTION reports completed owner collection and remaining live charges; pending external owners may delay release. No claim that small fixture overhead generalizes to long music or that all independent workers share one global ledger. Report errors verbatim, not as PASS. The ordinary Product default remains legacy discard, and this test does not qualify audible RAW, DSP correction, or project persistence.

Alternative invocation (from extracted directory): bin\RGSMasterLab.exe --rgsml-rp-raw-preview --rgsml-rp-raw-evidence.
