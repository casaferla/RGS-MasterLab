# Product numeric presentation audit — PO CI445
Baseline: 018b48567237f60154bd2e6b9b06156c99626813. Status: initial source inventory, not qualified.
## Contract
One stable decimal precision per continuous editable parameter across typed entry (raw draft allowed while typing), slider, graph drag/wheel, keyboard, reset, undo/redo, band switch, preset/project reopen and owner replacement. Retain trailing zeroes. Integers and discrete enums remain integer/discrete. No blanket 3-decimal policy, no changes to native range, step, DSP precision or persistence merely to format. Display may round to the declared presentation precision; untouched native data must remain exact. Explicit new user edits retain existing validated resolution. Separate display string from exact stored/draft value. Raw invalid text remains editable and never committed. Numeric fields must not change visual width merely because trailing zeros vanish.
## First source inventory
| Surface | Fields / observations | Status |
| --- | --- | --- |
| PEQ / native and additional MBEQ | frequency, gain, Q, shelf slope; graph, numeric field, slider; EqViewModel uses QString::number and special integer gain format; Q first fixed-display lot | Q under CI446; others open |
| Dynamic EQ | frequency, gain, Q, shelf slope in DynamicEqEditor, dynamics strip linked VM and additional detector/threshold controls | open, inspect binding and underlying editor owner |
| Input Gain | custom TextInput and large slider; GainViewModel gain_text fixed 1 | open, compare step and fine controls |
| Compressor | threshold, ratio, knee, attack, release, RMS time, lookahead, mix, makeup; CompressorViewModel fixed 1/2 format at several distinct paths | open, compare precision of all paths and native values |
| Transient Shaper | two custom TextInputs and sliders | open |
| Stereo Imager | width, mono bass cutoff, low-band width, mid/side gain; StereoMsEditor inline toFixed(1) | open, validate actual step and graph |
| Streaming TP Limiter | custom TextInputs, sliders | open |
| Export TP Limiter | TerminalLimiterViewModel ceiling fixed 2, inspect other controls | open |
| Legacy AM Amount | Main AmountControl numeric and rotary paths | open, integer semantics where intended |
| Region/time | SegmentedTimeEditor numeric segments, integer/time precision | open, preserve canonical time representation |
| Monitor / MasterMonitorPopup | custom TextFields | open, inspect active user-editable fields and native precision |
| Other numeric fields, dialogs, preset/export and standalone panels | enumerate remaining QML / native editable fields; classify read-only telemetry separately | open |
## Qualification
Inventory actual fields, declared domain/resolution, editable surfaces, raw-text owner, exact native value, display formatter, commit parser; do not infer precision from default string alone. Adopt a shared display policy wherever semantics match and keep parameter-specific scale where needed. Test values ending in zeros and nonzero final digit, negative and boundary values, repeated slider/wheel/keyboard edits, text entry including incomplete invalid syntax, exact unrelated-field preservation, undo/redo and reopen. Check focus commit once, no unexpected gesture changes and no changes to saved native bindings for mere formatting. Include selected band changes and module variants. Existing audit A03 PO physical rapid switch reported PASS, exact interleaving still requires deterministic owner test. No global numeric completion claim until every editable field has a disposition and relevant tests pass.


## Increment — Input Gain (post CI451)
Manual and read-only linked gain use three fixed decimal places in the editable/readout presentation; slider/wheel retain existing 0.1 dB resolution, direct native input remains unchanged. Focus/blur without a user text edit is not a commit; Escape clears validation using exact native gain, never formatted text. Chain row summaries and range ticks are separate compact metadata. Native witness covers fine value, cancellation, undo/redo/reset. Actual focus event regression remains to be qualified physically or in UI smoke. Q fixed display qualified in CI449; remaining inventory open.
