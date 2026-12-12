# Native MBEQ product mandate — 2026-12-12

PO mandate: new default mastering sessions contain a protected native MBEQ immediately before P2 (or last in the ordinary chain when P2 is absent). Initially bypassed with 32 neutral stereo BELL bands. No Engine V3 dependency.

## Implementation and compatibility
- Typed shared registry/factory and existing per-instance EQ editor; no new DSP kernel.
- Fixed log-spaced 20–20000 Hz centers, Q 4, gain 0 dB. Reset restores the neutral template and bypass; surviving band UUIDs retained, missing bands allocated.
- Explicit optional nativeMbeq role in existing ordinary primary-ID extension. Never infer role by type or position. Old archives load their exact existing graphs and roles; no automatic insertion into archived topology or reinterpretation of a previously added MBEQ. New archives retain native identity, payload, bypass and other ordinary instances.
- Native instance excluded from ordinary-removal authority. Additional ordinary instances retain existing independent IDs and removal semantics.
- PO ratification (Chat 143): native MBEQ is a fixed 32-slot editor bank. Add/Remove controls remain visible, permanently disabled and geometrically identical to other EQ editors; invocations refused by the typed editor, based on explicit native role, not band count or type alone. Individual Enable/Disable preserves slot order and IDs. PEQ and additional MBEQ retain existing variable cardinality. A previously saved shortened native bank is loaded verbatim; explicit Reset restores 32 neutral slots, without silent archive migration. This does not change archive compatibility or grant new optimizer authority.
- AutoMatch V2 prefers the exact neutral bypassed native instance for Tonal residuals, keeping all 32 band UUIDs. Occupied native instances are not overwritten. Existing append-only reuse and additive fallback remain available with their existing permissions. Apply remains subject to exact live owner, fresh measured replay and existing gates.
- Existing explicit historical screenshot/smoke fixtures retain their old topology; ordinary startup uses the new native bank. P2 research/streaming semantics and persistence policy unchanged.

## Manual qualification on the first successful standalone Windows artifact containing this change
1. New session: verify native MBEQ immediately before P2 (last ordinary if absent), 32 BELL/STEREO bands, 0 dB, bypass and no trash. Inspect at minimum window size and undocked, if applicable.
2. Select a source and audition at safe monitoring level. With AutoMatch unused, edit individual bands, toggle bypass, verify audible and displayed response, no changes to PEQ. Test low/mid/high bands and switching.
3. Reset, undo, redo: verify restoration of 32 neutral bands and bypass; verify independence of another MBEQ if one is added by an ordinary workflow.
4. Save As and reopen customized settings; compare band IDs/parameters, bypass, position and native role. Open a copy of an earlier archive; verify no silent graph change.
5. On a new neutral baseline, run Tonal AutoMatch with appropriate material and permissions. If a valid MBEQ candidate is selected, Apply should retain the native module rather than create an unnecessary duplicate. Verify reject/cancel do not change the live chain. On a customized baseline, verify the existing bands are not overwritten; legitimate extra corrections may still be added. Reset and save/reopen again.
6. Listen to bypass versus processed with controlled level; report functional issues and perceptual observations separately. A green CI is not PO perceptual qualification.

## Qualification boundary
Added owner, editor Reset/undo/redo, V2 native reuse/staged Apply, and real project archive regression coverage. Windows build and actual execution are pending the next CI; the prior artifact does not contain this mandate. No new FQ, production release, AP2 audition authority or HOLD change.
