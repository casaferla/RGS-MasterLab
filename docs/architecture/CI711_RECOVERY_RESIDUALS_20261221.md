# CI711 — recovery and bounded residual work (NON-FQ)

## CI710 evidence
[CI710](https://github.com/casaferla/RGS-MasterLab/actions/runs/50901320165), exact SHA 53e04b6fdadda688006918ff42ccbb716bd9790a, failed at packaged cumulative AutoHeal Standard (29 PASS, one FAIL). Product build, installed cold smoke, GUI context capture, optional MBEQ screenshots and prior regression steps passed. The failed-row CSV was not retained by CI710. Source reproduction identifies an independent concrete defect: calibration Combined clip_plus_dc 88200 Hz stereo occurs in both grid and targeted tier with identical case ID and seed. This necessarily fails the mandatory distinct case inventory, but does not prove it was the only possible CI710 failure.

## Changes
- Preserve the first deterministic fixture; on repeated IDs create an independent deterministic seed and regenerate the signal, refusing if uniqueness cannot be obtained. No case count, holdout separation or mandatory edge gate relaxed. Native runner checks unique IDs, all 8 families × 3 splits × 6 rates × 2 channels, and exact totals before asserting coverage.
- Correct threshold CSV column placement and validate all input/output PCM plane lengths and exact rate before sample access in M05 evaluation.
- Retain bounded failed-row details and M05 summary on CI failure; no skipped failure or false green.
- Reuse shared dark StudioProductDialog for bulk AH review, explicit Remove/Cancel labels, existing exact receipt and one-use gate unchanged. Trash actions capture snapshot/owner/selection/epoch at press; reject stale, hidden, disabled, changed or repeated tickets at dispatch. No new audio permission.
- Run the existing shared PEQ/MBEQ DSP and blind V2 MBEQ Product Apply gates with the existing scope tags on the next CI; no new fit/score threshold or speculative change to gains, Q, default engine or budget.

## Local evidence (GNU native C++ standalone)
- Actual corpus inventory: Standard 426/426 unique; Extended 558/558 unique; one repeated tuple per mode now has independent seed and different PCM.
- Complete M05 C++ executable built from exact fetched baseline primitives plus these changes; Standard 426, Extended 558, both exit 0 and 49/49 edge PASS. Independent CSV/JSON checks passed full matrix, unique IDs, holdout SHA/inventory and unchanged bypass/review PCM. Sample clipping introduced in 13 and 19 experimental cases respectively, so no productive admission.
- Changed C++ translation units compile with -Werror; workflow YAML parses. Extracted trash request JS logic passed stale snapshot, epoch, pending, selected ID, disabled, one-use and valid dispatch checks. Not actual QML/Qt or Windows execution.
- Prior CI710 results do not qualify this candidate. Actual packaged MSVC/PowerShell and UI witness are still mandatory.

## Open — not closed
- Global chronology across independent DSP/AM/AH owners: keep refusal when ambiguous; do not infer owner order, fake history or alter unrelated preset import. Requires exact native joint transaction history and real undo/redo replay.
- 80 Math Insight diagrams: exact native operation-to-scene associations are not established for all 80; approved archive and existing DC02 pin retained, no fictitious observation mappings.
- Full review dialog/action audit only partially advanced by above.
- MBEQ fitting evolution: existing B01 full-fit parity and real evidence remain required; diagnostic gates do not establish numerical improvement. Productive AH repair admission withheld; synthetic experimental pass does not establish true peak, independent real-track causal evidence or verified publication.
- PC findings, CI698, witness, ContentBox synchronization not closed. Single-Writer, all HOLDs, O2-P1 freeze, default V2, no physical listening/PR/main/FQ/Copilot unchanged.
