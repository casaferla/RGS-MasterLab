# AutoHeal AH-C2 — root typed first stage (pilot, 18 December 2026)

Pilot writer: Pino, authorized by Luca 2026-12-18, branch `pilot/pino-ah-c2-20261218` from CI662 green HEAD `27f7dee`. ChatGPT 166 Instant is reviewer, not writer for this pilot. HOLD/O2-P1 frozen, first listening NOT AUTHORIZED, no productive PREPARED, no main/FQ.

## Change
- `RpPrivateSerialClosure::capture_root_tap`: binds only the exact live root prefix (count 0, root carrier/digest, first admitted intent, entries empty) and binds the stage resource ledger without a prior Dehum stage. Downstream taps still require a changed non-root prefix and refuse root.
- `RpPrivateImpulseInput::root_first_stage`: ordinal 0 is valid only when this flag is set by the root tap; downstream ordinal 0 remains invalid, and a root flag with nonzero ordinal is invalid.
- Matched-evidence `matches_input` no longer rejects ordinal 0 by itself; plan/intent/digest/study binding still required, so AH-C1 evidence can bind to the root stage.
- Existing owner witness: real AH-C1 matched evidence derived via `RpPrivateMatchedImpulseStudy` from the independent known counterpart (record 128), admitted only through `matches_input`, rendered on worker, benefit verified against the reference, appended and completed as sole first stage on root. Negatives: wrong scope, absent admission, revoked admission (derive and prepare refused), incoherent root intent/pin, forged `root_first_stage`/ordinal inputs refused by both `matches_input` and input validation; downstream tap on root refused; root PCM immutable. Marker `AH_C2_ROOT_TYPED_STAGE_PASS root=1 ordinal=0 downstream_refused=1 complete=1` required exactly once in CI report (workflow check; connector cannot push workflow files, so marker enforcement lands with dispatch/promotion by a workflow-permitted writer).

## Limits
This is the typed-stage/operator-route extension only. It does not add a detector, threshold, grant issuance, productive publication, physical listening, or support for unsupported families (Dehum profile/Declip/Denoise/Dehiss autonomous, DC O2-P1 remain withheld/frozen). Independent counterpart intake UI and real-track qualification remain AH-C3.
