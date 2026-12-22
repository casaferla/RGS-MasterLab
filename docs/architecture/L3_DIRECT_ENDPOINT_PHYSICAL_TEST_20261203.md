# AutoMatch direct endpoints — Windows qualification (NON-FQ)

The direct Product composition uses the actual mixed ordinary-instance search for Joint and Sequential controls. The activation candidate on writer181 makes it the normal executable default, subject to CI180 Product and changed-path musical qualification before promotion. The endpoint test launcher explicitly selects the same route and clears historical endpoint/recovery environment switches. The AM-PAR launcher changes only parallel qualification, not the solver selection.

## Launch
- Extract the complete standalone artifact into a new directory.
- Run `Start-RGSMasterLab-AutoMatch-Endpoints-Test.cmd` for the serial control.
- Optional: invoke the same launcher from CMD with `/parallel` to opt in to the existing idle-only runtime qualification. Resource admission may still fall back to serial.
- With the activated default, the normal EXE uses the direct route. Explicit historical recovery remains available with `bin\RGSMasterLab.exe --rgsml-automatch-legacy-amount` even after the direct default is promoted. The explicit recovery selection clears experimental endpoint flags and does not migrate a project. Never combine both mode arguments or use either with the separate research P2 bundle. Optional parallel qualification remains process-local.

## Test sequence
1. Open a clean project with PREPARED and independent REFERENCE; stop transport.
2. Use TOTAL for Joint, then inspect the candidate Review. Do not Apply an unwanted change.
3. Apply a valid candidate and record the independently verified five-domain results, elapsed search, trial count and PCM identity from Copy AutoMatch Verification.
4. Use TONAL (or another single domain) for a subsequent Sequential action on the currently accepted ordinary graph. Inspect the requested domain and any proposed updates/additions. Compare global measurements before and after the action.
5. A measured no-candidate/no-correction result may be legitimate; it must leave the accepted DSP chain and PCM unchanged. Search failure is not a successful no-correction result.
6. Save a separate test project, close/reopen and verify the same accepted DSP IDs, bindings and processed audio. Verify all seven ordinary editors: Input Gain, Parametric EQ, Dynamic EQ, Compressor, Transient Shaper, Stereo/M-S Imager and Streaming TP Limiter (P2). P2 must be an ordinary writable DSP with identity-preserving bypass, not the separate Export TP Limiter (M17).

This is architecture qualification, not a promise of better proximity scores than the historical Amount solver. No formal qualification, release verification, or proof of subjective audio quality is conferred by this launcher.

## Physical operator evidence — 2026-12-11, artifact 405

Exact NON-FQ Product 69a4371cfcec5fbf4562a9a2da1e101d8ee40f85, run 48863106980. Operator launched direct endpoints CMD, serial, stopped playback; SOURCE displayed Reati universali (Remastered) (Edit) 44.wav, 44100 Hz stereo 32-bit PCM, 3:19.184. Reference loaded, identity/name not supplied; no claim of independent V1/V2 A/B. User screenshots and final pasted verification show Joint TOTAL -> Review -> Apply -> NUMERICAL CHECK PASSED, then Sequential TONAL on accepted graph -> Review -> Apply -> NUMERICAL CHECK PASSED. Joint screenshot 386.8s / 29 calls, TP -0.07 dBTP ceiling 0.00; updates Input Gain (+1.5 dB displayed), PEQ five bands, activates Dynamic EQ. Joint full text report not received; subsequent sequential Global Fixed scores represent the pre-sequential graph, not an independently retained Joint receipt.

| Global metric | Fixed (post-Joint) | Actual (post-Sequential) |
| --- | ---: | ---: |
| Total | 7.0209685805232542 | 7.7103835080029741 |
| Tonal | 6.9750641107436113 | 9.7700482450065564 |
| Dynamics | -0.16036746993834949 | -0.30492465623324083 |
| Stereo | -0.657500596634919 | -0.66391163657877339 |
| Loudness | 21.926678277922672 | 22.040322079817354 |

Sequential 320.2s, 21 calls incl fresh, existing 12/additive 4, 8 admissible, MBEQ scheduled 32 capacity 31 active, strength .60, predictive cost 4.4340965 -> 3.3516696, new module, two measured repair trials, winner=no. Accepted ordinary PEQ update adds sixth band HS; no MBEQ materialized in visible chain. M13 verification 27 bindings, proximity, M16, protected and stereo PASS. Actual M16 -0.053 dBTP (linear 0.9939193550314519). Native PCM binary64 channel-major 44100 Hz stereo 8783999 frames SHA256 fe4d303e766269aa3f09a0673fbd5afb8b6a7d132ffc133229bd27ac1eab34c9. Originals 19.3s / fixed 13.0s / search 287.9s, seed wall 209.925s, IDIR 25.980s, fresh replay 14.017s. 16 seed, 8 peak rejected, 7 protected rejected, 0 stereo rejected (categories not assumed disjoint); IDIR two passes, one accepted. AM-PAR launch requested no. Serial only, not a performance comparison. Total elapsed search 707.0s across the two searches, excluding Apply; modest improvement, Dynamics and Stereo slightly regress. V2 MBEQ predictive improvement not equivalent to measured candidate acceptance. No independent musical or perceptual validation or formal qualification.

Joint/Sequential functional physical witness PASS; persistence save/reopen, accepted binding and PCM comparison, and all seven ordinary editors still pending. Before replacing/reopening preserve current Copy verification report; a missing post-reopen report is not proof of changed audio or a verified PCM identity. Compare at same source, rate, chain and context, no additional search/apply. Actual playback/cancellation/pressure AM-PAR tests remain separate. This evidence is available to Engine V3 lane, not a change to that branch.

Chat 141 physical follow-up CI405: operator reports saved, closed and reopened test project. Screenshots show Input Gain +1.5 dB, PEQ five Bell plus sixth HS with same visible response, Dynamic EQ Active (one LS 52 Hz, base gain 0.0 dB, shelf slope 1.00), source restored and AutoMatch READY after reopen. Visible configuration persistence PASS, not independently verified all parameter bindings or native PCM SHA256 after reopen. No fresh search required. AM-PAR physical playback/GUI responsiveness and cancellation/source replacement remain OPEN, recommended deferral to Engine V3 integration/qualification, not waived. H1 repeat remains immediate priority with CI408 artifact 16568946905 (diagnostic instrumentation and docking alignment). No engine change or separate CI for documentation only.
