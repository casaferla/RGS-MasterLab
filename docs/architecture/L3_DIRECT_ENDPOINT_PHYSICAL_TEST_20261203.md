# AutoMatch direct endpoints — Windows qualification (NON-FQ)

This test launcher selects the experimental mixed ordinary-instance search for direct Joint and Sequential controls. It does not activate the experimental solver for the normal executable or the existing AM-PAR launcher.

## Launch
- Extract the complete standalone artifact into a new directory.
- Run `Start-RGSMasterLab-AutoMatch-Endpoints-Test.cmd` for the serial control.
- Optional: invoke the same launcher from CMD with `/parallel` to opt in to the existing idle-only runtime qualification. Resource admission may still fall back to serial.
- Use the normal EXE to return to the ordinary Amount route. Environment settings are process-local.

## Test sequence
1. Open a clean project with PREPARED and independent REFERENCE; stop transport.
2. Use TOTAL for Joint, then inspect the candidate Review. Do not Apply an unwanted change.
3. Apply a valid candidate and record the independently verified five-domain results, elapsed search, trial count and PCM identity from Copy AutoMatch Verification.
4. Use TONAL (or another single domain) for a subsequent Sequential action on the currently accepted ordinary graph. Inspect the requested domain and any proposed updates/additions. Compare global measurements before and after the action.
5. A measured no-candidate/no-correction result may be legitimate; it must leave the accepted DSP chain and PCM unchanged. Search failure is not a successful no-correction result.
6. Save a separate test project, close/reopen and verify the same accepted DSP IDs, bindings and processed audio. Check that the normal editors remain usable.

This is architecture qualification, not a promise of better proximity scores than the historical Amount solver. No formal qualification, release verification, or proof of subjective audio quality is conferred by this launcher.
