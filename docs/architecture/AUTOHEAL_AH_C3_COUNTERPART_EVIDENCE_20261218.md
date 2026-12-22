# AutoHeal AH-C3 — counterpart evidence intake (18 December 2026)

Current qualification is consolidated in
[AH-C1–C3 consolidation and migration handover](AUTOHEAL_AH_C1_C3_CONSOLIDATION_20261218.md).
The integrated evidence is deterministic fixture/owner testing, not real-track
qualification.

Writer: Pino, authorized by Luca 2026-12-18 ("Prosegui come writer") after
AH-C2 ratified in perimeter A at CI 664 green (HEAD `d332967`). ChatGPT 166
Instant remains reviewer, no ChatGPT credits consumed. HOLD/O2-P1 frozen,
first listening NOT AUTHORIZED, no productive PREPARED, no main/FQ.

## Change
- New `RpPrivateCounterpartEvidence`: sole intake for independent evidence
  on a real track. Caller supplies exact aligned counterpart, independently
  bound causal scope/domains, parameters and live independent admission.
- Typed conservative refusals: cancelled, admission absent, identical
  counterpart, digest mismatch, geometry mismatch, scope/domain invalid,
  parameters invalid, derivation refused (incl. difference outside the
  bound scope), benefit not demonstrated. No silent fallback.
- Declick (singleton) and Decrackle (multi-sample) only, derived through
  existing `RpPrivateMatchedImpulseStudy`; unsupported families never
  enter this path and remain withheld/frozen.
- Traceability: predecessor/reference digests, mode, scope/derived/domain
  counts bound in `Trace`; benefit re-verified against the same
  digest-bound counterpart. Borrowed views only, PCM immutable.
- Owner witness: test-fixture Decrackle counterpart (frames 128-129) acquired through
  intake after 5 typed refusals, rendered as root first stage, benefit
  verified, wrong-counterpart benefit refused, appended/completed, root
  PCM unchanged. Marker
  `AH_C3_COUNTERPART_EVIDENCE_PASS decrackle=1 refusals=5 benefit=1 complete=1 ah_c2_root=1`
  appears exactly once in the retained [CI667 report](https://github.com/casaferla/RGS-MasterLab/actions/runs/50328803790);
  the AH-C2 marker also appears exactly once in that report.

## Limits
Counterpart acquisition UI/file intake and rights/causal-scope issuance
remain caller responsibilities; this layer validates and binds, it does
not detect defects, issue grants, publish productively or authorize
physical listening. Real-track qualification by Luca remains pending.
