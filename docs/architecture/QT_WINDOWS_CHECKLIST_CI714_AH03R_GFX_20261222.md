# Checklist CI714 Windows/Qt — AH-03R-GFX (NON ESEGUITA)

Ambiente richiesto: Windows 10/11 x64, MSVC 2022, Qt 6.8.3, Release,
warnings-as-errors. Tutte le voci Qt/QML/MSVC/rendering sono **NOT_RUN** in
questo ambiente locale (qmake/moc/rcc/qmlscene/qmltestrunner/qmllint/cl
assenti). Prepared for CI714; nessuna autorizzazione workflow/CI/push/merge/FQ.

## Build/registrazione
- [ ] Compilazione Product `rgsml_app` MSVC/Qt/MOC warnings-as-errors;
      `rp_math_insight_diagnostic_view_model.hpp` (nuova property
      `diagnosticProjection` e stage observation), `main.cpp` e QML compilano.
- [ ] `qt_add_qml_module(rgsml_ui ...)` registra `qml/AutoHealV2Scene.qml` e
      `qml/AutoHealV2SceneData.js`; import JS relativo
      `import "AutoHealV2SceneData.js" as SceneData` valido in qmlcachegen.
- [ ] Asset qrc `/rgsml/autoheal/v2`: 154 SVG invariati (150 per 75 carrier
      + 4 CL-01/IM-01 + 30 AH-03R; alias `<ID>_<size>.svg`); DC-02 body
      generati da `RgsmlAhDc02Assets.cmake` invariati.
- [ ] Target nativi: `rgsml_ah02_math_insight_tests`,
      `rgsml_ah03_math_insight_diagnostic_tests`,
      `rgsml_ah03r_math_insight_product_path_tests`,
      `rgsml_ah03r_clip_audit_tests` compilano/eseguono.
- [ ] Target Qt: `rgsml_numeric_focus_tests` (include nuovo test
      `autoHealV2DynamicSceneCoversAll80SchemasAndRealEvents`) e
      `rgsml_ah03r_math_insight_product_tests` (include asserzioni
      `diagnosticProjection`) compilano e PASS.

## Test nativi (attesi in CI714)
- [ ] `rgsml_ah02_math_insight_tests.exe` PASS 1369 check; 80 schemi.
- [ ] `rgsml_ah03r_math_insight_diagnostic_tests.exe` PASS 1955 check.
- [ ] `rgsml_ah03r_math_insight_product_path_tests.exe` PASS 80 check.
- [ ] `rgsml_ah03r_clip_audit_tests.exe` PASS 25 check.
- [ ] `verify_ah02_math_insight.py`, `verify_ah03_math_insight.py`,
      `verify_ah03r_math_insight.py`, `verify_ah03r_gfx_visual.py` PASS
      (80/80 catalog, 160 varianti, 640 layer, 154 asset SHA, CSV 80 righe).
- [ ] AutoHeal M05 standard 426/426, extended 558/558, 64 edge PASS; M02 92
      righe; M03 PASS; M04 standard/extended PASS (invariati).

## AH-03R-GFX — renderer dinamico e sincronizzazione
- [ ] `AutoHealV2Scene.qml` compila e disegna via Canvas i quattro layer
      `under`/`weak`/`glowB`/`over` per tutti gli 80 schemi (loop test 80/80
      in `autoHealV2DynamicSceneCoversAll80SchemasAndRealEvents`), entrambe le
      varianti 413x168 e 511x326, senza `Image`/`PreserveAspectFit`.
- [ ] Geometria/palette originali: path, rect, line, circle/ellisse, polyline,
      polygon e text preservano colori/ordine; stroke width e font size restano
      fissi in px logici; geometria si adatta alla body area.
- [ ] Glow B selettivo: inattivo ⇒ solo `weak` (9/.055, 5/.13); attivo visibile
      ⇒ `weak` nascosto, `glowB` sotto `over` con 26/.035, 20/.065, 15/.115,
      10/.20, 6/.34, 3.5/.48; opacità .12..1 dal clock condiviso;
      reduced-motion ⇒ glow statico .12; storico/off-screen statico.
- [ ] `AutoHealDiagram.qml` shell: piastra gradiente #17232D→#0C131B, bordo e
      divisore #354653, header 16/10 px, geometria scene x=10/y=40, `codeText`
      dal catalogo, `hasDynamicV2Scene`, `verifyGeometry` a 413x168 e 511x326;
      DC-02 applied continua a usare `AutoHealDc02Scene` storico.
- [ ] `AutoHealEventRibbon.qml`: card delegate usa `AutoHealDiagram` +
      `AutoHealV2Scene`; `working` pilota `dynamicActive`; conferma/espulsione e
      restore confermato mantengono Swipe C 350 ms (t³, opacity piatta ≤0.35,
      poi lineare), selezione/identità e geometria; test 80/80 + ribbon card.
- [ ] `MathInsightTape.qml`: percorso v2 usa il renderer dinamico per 78
      carrier (inclusi CL-01/IM-01/DC-02, DC-03 contestuale e tutti i
      diagnostici); fallback v1.5 solo DC-01/DH-01 e pagina contestuale DC-03
      storica; `dynamicActive` attivo solo visibile/pagina corrente; nessuna
      immagine Piattaforma `PreserveAspectFit` per schemi v2 dinamici.
- [ ] `AutoHealEditor.qml`: roster offline CL-01/IM-01 usa `AutoHealDiagram`
      dinamico; `diagnosticProjectionLive` e `busy` reali abilitano Glow B;
      nessun modello fittizio o repair.
- [ ] `Main.qml`: `autoHealBreathing` include
      `appRpMathInsightDiagnostic.busy`; un solo clock condiviso, nessun
      secondo oscillatore; indicatori e editor ricevono la stessa fase.
- [ ] Eventi reali: `RpMathInsightDiagnosticViewModel.diagnosticProjection`
      emette observation_started / observation_significant /
      observation_discarded dal worker reale, con owner/revision/instance;
      nessun intervention_applied/candidate/review/repair; trace diagnostico
      distinto; cancel/revoke/stale/owner change generano discarded.
- [ ] `AutoHealV2SceneData.js`: 80 ID, 160 varianti, 640 layer, 3.862
      elementi; tool deterministico da `prepare_ah_v2_layers.py`; verificare
      import JS, size/performance qmlcachegen e caricamento iniziale.
- [ ] Verifica visiva reale minima 413x168 e estesa 511x326 (DPI 100/125/150/
      200%, dock/undock, navigazione 26px): testi non sovrapposti/clippati,
      colori semantici corretti, Glow B percepibile, nessun flicker/resize
      stale; screenshot Product reali allegati a CI714.
- [ ] Prestazioni: un solo canvas layer attivo animato per istanza visibile,
      nessun repaint continuo di under/over durante il breath; nessuna
      regressione playback/UI; profilo CPU/GPU registrato.

## AH-03R / Math Insight 80/80 preservato
- [ ] Main reale: `rpMathInsightDiagnosticViewModel` esposto, selettore schema
      e Run/Cancel visibili solo con modello; provider RAW reale; cattura
      owner-thread e analisi off-UI; refresh/complete scartano stale.
- [ ] Catalogo 75; DC-04/DC-09/CL-16 e contesti DC-03/CA-01..CA-10; carrier
      con premesse esplicite withheld senza valori inventati.
- [ ] `MathInsightTape.qml` `schemaRules` 60+4+11 esatti; badge corretti; DC-02
      receipt autentico; DC-01/DH-01/CL-01/IM-01 invariati.
- [ ] Layout reale selettore/controllo/metadati non sovrapposti; waveform non
      oscurata; Bin/Restore invariati.

## AH-01/F3 clipping preservato
- [ ] M05 `clipping_introduced` non-zero reale (2 casi Decrackle holdout,
      10 run/20 campioni ambigui) classificazioni separate; true peak separato;
      nessun limiter/normalizzazione.
- [ ] M02 nuove colonne preserved; decisioni/FN/astensioni/riparazioni
      invariate; holdout SHA invariati; BYPASS/REVIEW_ONLY bit-exact.

## Chiusura
- [ ] Eseguire solo dopo autorizzazione supervisore; registrare SHA CI714, log
      integrali, screenshot e verdetto; non dichiarare PASS/FQ/ascolto oltre le
      evidenze effettivamente eseguite.
