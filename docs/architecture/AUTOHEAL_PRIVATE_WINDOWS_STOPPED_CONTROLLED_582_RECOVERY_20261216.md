# AutoHeal — CI581 recovery, exact downstream STOPPED stage liveness

CI581 independently verified FAILURE (run 49693754980, HEAD 67c89d11b86076ebad2fd31f8a402d573917ef8e). Product compiled; raw paired worker, native playback and Linux strict-FP gates passed. ProjectSession: 45 passed, 12 failed, 0 skipped. The new controlled rows failed at AH_WINDOWS_STOPPED_DEVICE_POLICY_REFUSED after successful installation/readback.

Root cause from code inspection: the already accepted Dehum stage revalidates its retired review via the generic playback snapshot even under the exact downstream M18 exclusion. CI580 deliberately hides the actual STOPPED-only installation from that generic snapshot. This makes the upstream stage appear stale during otherwise legitimate downstream validation. The generic retired/ordinary route must not be weakened.

Recovery: private serialized worker exact-token non-audible STOPPED liveness, independent of endpoint health; a weak exclusion-bound bridge installed only by the actual private stopped owner, removed after successful exact retirement. Only the already-admitted upstream stage path may use that readback. The ordinary snapshot stays unavailable, raw tokens cannot issue PLAY, physical device protection and authority are still rechecked independently. Endpoint loss is checked before invoking upstream authority so a downstream device failure does not unnecessarily revoke valid preceding PCM. Wrong/stale tokens, loss of endpoint and failed-retirement ownership are covered by explicit tests. All CI581 positive and negative ProjectSession witnesses and counts remain unchanged.

No local Windows compilation, no productive activation, no acoustic or physical endpoint qualification. Single-Writer and HOLD unchanged, O2-P1 frozen, SR separate.
