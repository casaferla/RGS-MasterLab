# AutoHeal private owner observation — CI595 candidate

Single-Writer · production HOLD · O2-P1 frozen. Baseline CI594 run 49750753147, exact HEAD ac1398d415121aef85c80d239be01cfa4f51b107, SUCCESS (17m35s), 3 succeeded, 5 skipped, 4 nonexpired artifacts. All 924 mandatory integrated QML/worker witnesses passed.

## Candidate
- Private native owner may explicitly start a 50 ms coarse Qt timer on its existing QObject thread. Not QML invokable, not registered in Main, default off. It only calls existing refresh; it does not issue play, pause, seek or arm/policy commands, install, generate permission or advance the worker clock.
- Existing refresh can revoke/retire fail-safe on invalid owner or authority; timer stops at unavailability, exact lease loss, revision exhaustion, close attempt or destruction. No repeated automatic close retry. Retained unavailable owner remains visible until explicit close succeeds. Foreign and reentrant calls cannot control observer.
- Real QML witness waits on GUI events without direct refresh for consumed projection, verifies idle stability, close and detached silence (24 rows). Cursor-only updates preserve semantic revision and match actual QML cursor geometry (12 rows). Authority and endpoint revocations stop the observer and preserve explicit recovery (24 rows).
- Full CI594 matrix remains mandatory. This is controlled laboratory consumption only. Fixed interval is a candidate engineering default, not measured physical latency or performance guarantee. No product activation, physical output, perceptual comparison, repair acceptance/promotion, O2 change or local Windows execution claimed.
