# AutoHeal AH-C1–C3 consolidation and handover (18 December 2026)

This record consolidates the narrow AH-C1 matched-evidence, AH-C2 root-stage,
and AH-C3 counterpart-intake work. It supersedes the earlier "pending CI"
statements in the individual checkpoints only for the exact evidence recorded
below; it does not broaden qualification, family support, or authority.

## Qualified source and evidence

- Canonical staging branch: `staging/l3-windows-product-artifact-20261126`.
- Code under review: HEAD `1c9fa662abc5a1de50e9b7673029bce1bd03300d`.
- Qualifying run: [CI667, run 50328803790](https://github.com/casaferla/RGS-MasterLab/actions/runs/50328803790), attempt 2, completed SUCCESS at that exact SHA. The retained `l3-windows-artifact-diagnostics` artifact (ID `17243316371`) contains `rp-project-owner.txt`.
- Product step `Verify RP physical owner and ordinary ProjectSession safeguards`: PASS; `rp-project-owner.txt` reports 64 passed, 0 failed. The three AH markers below each occur once in the `48000-2` native owner row. The same report also contains `AH_OFFLINE_HUM_WINDOWS_PASS windows=3 support=196608 immutable=1` in its separate offline-track row.
- CI667's workflow explicitly checks the AH-C1 marker exactly once. AH-C2 and AH-C3 markers are present exactly once in the retained report and their containing native test passed; the workflow does not have separate exact-count assertions for those two markers.

Observed markers:

```text
AH_C1_MATCHED_IMPULSE_EVIDENCE_PASS native=1 exact_support=1 strict_kernel=1 joint=1 revoke=1
AH_C2_ROOT_TYPED_STAGE_PASS root=1 ordinal=0 downstream_refused=1 complete=1
AH_C3_COUNTERPART_EVIDENCE_PASS decrackle=1 refusals=5 benefit=1 complete=1 ah_c2_root=1
```

## What this evidence establishes

- **AH-C1:** Existing matched-impulse math derives exact support from a known
  counterpart; the existing IK kernel repairs the deterministic fixture,
  checks strict benefit and immutable PCM, and refuses after admission
  revocation. Declick and explicit Decrackle are the only modes exercised.
- **AH-C2:** The exact live PREPARED root can be the first typed serial stage
  under existing root/intent/generation/resource binding. Downstream-on-root,
  forged root/ordinal, absent or revoked admission, invalid support, and
  incoherent root authority remain refused. The completed candidate remains
  private and nonproductive.
- **AH-C3:** The intake binds predecessor/reference digests and geometry,
  supplied scope/domains/parameters and a live admission; it carries the
  accepted Decrackle study through the existing root stage and verifies benefit
  against the same counterpart. The witness records five conservative
  refusals: identical counterpart, absent admission, digest mismatch, invalid
  scope, and derivation refusal when the changed samples fall outside declared
  support. It also refuses benefit verification against the wrong counterpart.

These are deterministic fixture/owner-integration witnesses, not qualification
on a user recording. The counterpart and admission in the integration witness
are constructed by the test. The tests do not establish an independent real
provider, rights, real-track causal scope, arbitrary-track benefit, a user
intake workflow, general restoration quality, or physical listening. The
64/0 total is for the bounded ProjectSession owner test invocation, not a
claim that every possible refusal enum or product path was exhaustively tested.

## Frozen boundaries

No new family or detector is qualified. Autonomous Dehum profile, Declip,
Denoise, and Dehiss remain withheld; only the narrow explicitly evidenced
Declick/Decrackle path is in scope. All existing HOLDs and DC O2-P1 remain
unchanged. First listening remains **NOT AUTHORIZED**. No productive PREPARED,
main merge, or FQ approval follows from CI667 or this record.

## Handover for migration

Treat AH-C1–C3 as a bounded private technical foundation, not a completed
real-track migration. Any next migration/operational handover must preserve:

1. A real user-selected track and an independently sourced, rights-cleared,
   sample-aligned counterpart; the caller/provider must independently establish
   causal scope/domains and admission. No synthetic evidence or guessed scope.
2. Exact native predecessor/reference digests, format/range identity, typed
   refusals, immutable PCM, strict local benefit, and the same existing serial
   owner/stage/review gates. Missing, stale, conflicting or mismatched evidence
   fails closed.
3. Declick/Decrackle only. Do not extend into other families, loosen refusal
   conditions, issue grants from this layer, or connect this private result to
   productive publication.
4. Separate evidence for user intake, real-track results, and any requested
   physical listening. Listening remains unauthorized until the Product Owner
   separately authorizes it.

Read this record with `AUTOHEAL_AH_C1_MATCHED_EVIDENCE_20261218.md`,
`AUTOHEAL_AH_C2_ROOT_TYPED_STAGE_20261218.md`,
`AUTOHEAL_AH_C3_COUNTERPART_EVIDENCE_20261218.md`,
`ACTIVE_OPERATOR_STATE.md`, and the repository operating contract before
further work. Record exact branch/HEAD and CI evidence in the next handover;
do not treat this documentation update's CI as new real-track or physical
qualification.
