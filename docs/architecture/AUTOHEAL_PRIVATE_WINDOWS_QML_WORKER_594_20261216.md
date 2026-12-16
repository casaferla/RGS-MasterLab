# AutoHeal full private QML worker matrix — CI594 candidate

Single-Writer · production HOLD · O2-P1 frozen. Baseline CI593 run 49746045976 exact HEAD 36142a4067e45197e998c4b1d488ee8f7cb7e941 SUCCESS (24m21s). Controlled QML/worker 24 lifecycle and 24 recovery rows passed.

## Candidate
- Extend the real QML scene to all 15 native pair cases per rate/channel in each mode: 360 lifecycle rows, six rates, mono/stereo. Gate checks family multiplicities against existing native active ProjectSession rows rather than accepting a total alone.
- Exercise positive seek via actual QML fraction conversion at first and last admissible frame, with exact source cursor readback. The existing crop-end refusal stays mandatory. Finite opposite arm now uses actual QML nextArm.
- For protected loops, disable automatic mode at the consumed arm; test both manual A/B directions; restore automatic. Each transition requires unchanged queued/consumed counters at submission, old consumed-arm presentation while pending, rejection of further policy/seek gestures, then draining previously queued frames and consuming the first new frame before the readback clears pending. Gate requires 180 each seek, manual, policy witness rows matching native family multiplicities.
- Independent native policy denial is exercised through actual captured QML play. Status, controls, automatic text and pending/consumed text must agree with the real QObject. Existing 24 QML recovery and native gates remain.
- No production registration, external permit issuance, physical audio, repair acceptance/promotion or O2 change. No local Windows compilation or execution claimed. Tests invoke actual QML gesture functions, not physical mouse input; standalone QML mouse test unchanged. The laboratory output models accepted/consumed frame counts, not measured DAC or perceptual outcomes.
