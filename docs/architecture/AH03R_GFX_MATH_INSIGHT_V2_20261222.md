# AH-03R-GFX — Math Insight v2.0 dynamic graphical system (NON-FQ)

Data: 2026-12-22 (UTC). Questo lotto **non** modifica DSP, matematica,
parametri, autorità produttiva, HOLD, default V2, workflow `.github`, `main` o
branch preservati. Nessun push/PR/merge/CI/FQ/ascolto fisico. Baseline AH-03R:
commit `fe8298e6da051882635ac67960483dcab0da95f6`, tree
`bcac1687b9360acf7f923a2a4196191ac5a4313d`, branch
`work/ah-03r-final-20261222`; `main`/`origin/main`
`d381c22b4e6fbca5860ca0c00d3844e96549c679`.

## Obiettivo e confini

Preservare il sistema grafico originale Math Insight v2.0 (geometrie, palette
semantica, layer `under`/`weak`/`glowB`/`over`, Glow B selettivo, focus e draw
order, transizioni nastro Swipe C) e collegarlo agli eventi reali già esistenti,
recuperando le implementazioni precedenti scollegate:

- `ui/qml/AutoHealDiagram.qml` (shell grafica, header, clock condiviso);
- `ui/qml/AutoHealEventRibbon.qml` (nastro e transizioni Swipe C);
- `app/src/internal/ah_insight_projection.hpp` (reducer tipizzato eventi);
- `tools/qualification/prepare_ah_v2_layers.py` (derivazione 640 layer);
- `cmake/RgsmlAhDc02Assets.cmake` e i 154 SVG v2 immutabili già registrati;
- archivio verificato `AutoHeal_Visual_Library_v2.0_COMPLETE_RETTIFICA_1(1).zip`
  SHA-256 `5c447a8f1cef23e3e22804cf263aa17d037aea85627990c5cc1667a41a41e4a6`.

Nessun asset originale è stato modificato o sostituito con un'immagine SVG
statica scalata nel percorso dinamico v2. I 154 file `ui/resources/autoheal/v2`
restano byte-identici all'archivio.

## Catalogo dinamico 80/80

Nuovo generatore deterministico
`tools/qualification/generate_ah_v2_scene_catalog.py`:

- usa direttamente `layers()` di `prepare_ah_v2_layers.py`, quindi gli stessi
  quattro layer derivati per ciascuna delle 160 varianti (80 schemi ×
  `413x168`/`511x326`), totale **640 layer**;
- appiattisce translate/scale e i path SVG originali (`M/L/H/V/Q/T`) in primitive
  vettoriali assolute preservando trasformazioni, colori, testi, stroke width,
  opacità, dash, cap/join, ordine di disegno e ordine dei layer;
- produce `ui/qml/AutoHealV2SceneData.js` (catalogo 80 schemi, 160 varianti,
  3.862 elementi vettoriali, metadati originali, palette, specifica Glow B);
- non modifica i riferimenti SVG né concede autorità evento/DSP; ogni entry
  conserva `native_event_mapping: "unverified; no authority implied"`.

Copertura individuale per tutti gli 80 schemi:
`docs/architecture/AH03R_GFX_80_SCHEMA_COVERAGE_20261222.csv` (80 righe; layer,
conteggi elementi, focus, palette, stroke Glow B, wiring, stato Qt/CI714).

## Renderer nativo layered

Nuovo `ui/qml/AutoHealV2Scene.qml` (registrato in `ui/CMakeLists.txt` insieme al
catalogo JS):

- quattro `Canvas` separati e sovrapposti con objectName stabili:
  `autoHealV2Under`, `autoHealV2Weak`, `autoHealV2GlowB`, `autoHealV2Over`;
- disegna vettori nativi (`rect`, `line`, `circle`/ellisse, `path`, `polyline`,
  `polygon`, `text`) con geometria scalata responsivamente nella body area
  (minimo 393×118, esteso 491×276), **tipografia fissa** (12/13 px corpo,
  header shell 16/10) e **stroke width fisso** in pixel logici;
- stato inattivo: layer `weak` visibile (glow secondario statico 9/.055 e
  5/.13); stato attivo: `weak` nascosto, `glowB` visibile sotto la geometria
  `over` con le esatte sei stroke originali 26/.035, 20/.065, 15/.115, 10/.20,
  6/.34, 3.5/.48;
- opacità Glow B guidata dal clock condiviso AH (`AutoHealDiagram.glowOpacity`,
  range .12..1, nessun secondo oscillatore); `reducedMotion` mantiene glow
  statico 0.12; fuori schermo o storico restano statici (`weak`);
- nessun `Image` né `Image.PreserveAspectFit` nel renderer dinamico;
- funzioni di verifica/introspezione (`verifyScene`, `schemaCount`,
  `schemaAt`, `schemaMetadata`) per i test nativi/CI714.

## Shell, nastro, tape ed editor

- `AutoHealDiagram.qml`: aggiunge la chrome piastra v2 (gradiente #17232D →
  #0C131B, bordo/divisore #354653), `codeText` dal catalogo, e carica
  `AutoHealV2Scene` per tutti gli 80 ID quando non è presente una scena DC-02
  applied storica né una scena custom; preserva header 16/10, geometria
  `scene.x=10`, `scene.y=40`, `glowOpacity` e reduced-motion.
- `AutoHealEventRibbon.qml`: i delegate passano ora per
  `AutoHealDiagram → AutoHealV2Scene`; Swipe C 350 ms (`t^3`, opacity piatta
  fino a 0.35 poi lineare) e `expelConfirmed`/`restoreConfirmed` restano
  invariati. `diagramState` propaga lo stato reale del lavoro.
- `MathInsightTape.qml`: il percorso v2 (77 carrier + CL-01/IM-01/DC-02; in
  totale 78 schemi oltre ai due legacy DC-01/DH-01 preservati) usa
  `AutoHealDiagram` + scena dinamica; l'`Image` statica v1.5 resta solo per il
  fallback legacy DC-01/DH-01 e per la pagina contestuale storica DC-03,
  senza essere usata per gli schemi dinamici v2. `dynamicActive` abilita Glow B
  solo se l'istanza è visibile e sulla pagina corrente; `reducedMotion`
  disponibile.
- `AutoHealEditor.qml`: il roster offline (CL-01/IM-01) usa la scena dinamica
  via `AutoHealDiagram` invece dell'immagine statica; `dynamicActive` del tape
  deriva dalla projection tipizzata live e dal worker diagnostico reale.
- `Main.qml`: il clock condiviso `autoHealBreathing` include anche
  `appRpMathInsightDiagnostic.busy`.
- `AutoHealEventRibbon` in editor continua a usare `AutoHealDc02Scene` per il
  receipt DC-02 applied storico secondo contratto CI496; i file body DC-02 e
  `RgsmlAhDc02Assets.cmake` restano invariati e verificati.

## Sincronizzazione con eventi reali

- `RpMathInsightDiagnosticViewModel` usa il reducer esistente
  `ah_insight::Projection` per gli eventi reali del worker diagnostico:
  `observation_started` su avvio esplicito, `observation_significant` su
  snapshot accettato, `observation_discarded` su cancel/revoke/stale/owner
  change/errore. Nessun evento `intervention_applied`, candidate, review,
  consenso o repair viene generato; il trace resta diagnostico.
- Nuova property read-only `diagnosticProjection` (ownerKey, revisionKey,
  schemaId, live, entries, trace) esposta a QML; `AutoHealEditor` deriva
  `diagnosticProjectionLive` e lo usa insieme a `busy` per l'attività Glow B.
- `MathInsightTape` sincronizza schema/stato/owner/revision della projection
  reale con title/code/geometry del catalogo; `AutoHealEventRibbon` sincronizza
  `working` con `dynamicActive` e le conferme native con Swipe C.
- Test Qt predispongono fixture reali per tutte le 80 scene, shell, ribbon card
  attiva→statica→espulsione, tape con proiezione dinamica e change schema;
  test nativo ViewModel Qt (=CI714) verifica gli stage observation del reducer.

## Verifica eseguibile locale

- `python3 tools/qualification/generate_ah_v2_scene_catalog.py` → PASS 80/160/
  640/3.862 deterministico.
- `python3 tools/qualification/verify_ah03r_gfx_visual.py` → PASS: archivio
  SHA, catalogo deterministico, confronto indipendente conteggi forme e palette
  con SVG statici/overlay per tutte le 160 varianti, Glow B 6 stroke, glow
  statico 2 stroke, 154 asset preservati, token renderer/wiring/eventi,
  coverage CSV 80 righe.
- `verify_ah02_math_insight.py`, `verify_ah03_math_insight.py`,
  `verify_ah03r_math_insight.py` → PASS invariati.
- Test nativi C++ preesistenti (AH-02R/AH-03R/product path/clip audit) non
  toccati nel comportamento; rieseguiti nella consegna quando disponibili.
- Qt/MSVC/QML/rendering: **NOT_RUN** in questo ambiente (toolchain assente).
  CI714 checklist aggiornata in
  `docs/architecture/QT_WINDOWS_CHECKLIST_CI714_AH03R_GFX_20261222.md` e nel
  pacchetto come `QT_WINDOWS_CHECKLIST.md`; nessun PASS Qt dichiarato.

## Rischi e residui dichiarati

- Verifica visiva/pixel e performance GPU/Canvas su Windows reale restano
  **NOT_RUN** fino a CI714; nessuna dichiarazione di equivalenza pixel Qt vs
  browser/Windows.
- `AutoHealV2Scene` usa Canvas 2D nativo; font metrici reali (Segoe UI) e
  antialiasing devono essere verificati in Qt/Windows CI714.
- `glowOpacity` continua a usare il clock condiviso AH esistente e la
  normalizzazione già ratificata (CI461); il prototipo browser 3.1 s non
  introduce un secondo oscillatore.
- I mapping evento→schema restano `unverified; no authority implied`; il
  percorso dinamico non modifica HOLD, ammissione produttiva né DSP.
- DC-01/DH-01 e la pagina contestuale DC-03 mantengono il fallback v1.5 per
  contratto; tutti gli 80 schemi sono comunque presenti e verificati nel
  catalogo/renderer dinamico v2 (test diretto 80/80).
