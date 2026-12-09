# Mandato operativo – Integrazione GUI Restore/Prepare e razionalizzazione degli ambienti operativi

Product Owner, 8 dicembre 2026, chat operativa 135. APPROVATO / VINCOLANTE. Questo mandato integra la roadmap L4, non modifica il perimetro DSP già approvato e non certifica implementazioni o FQ. Principio: stessa console, due ambienti: ciano per Mastering, ambra per Restore/Prepare.

In occasione dell'implementazione di Restore/Prepare (RP), procedere alla razionalizzazione dell'interfaccia generale di RGS MasterLab secondo le seguenti decisioni del Product Owner. L'obiettivo è rendere immediatamente riconoscibili i due ambienti operativi, mantenendo l'identità grafica del prodotto e valorizzando quanto già sviluppato, senza inutili riprogettazioni.

## 1. Due ambienti operativi

RGS MasterLab deve presentare due ambienti distinti:
- Restore/Prepare (RP): RAW → PREPARED.
- Mastering/AutoMatch (AM): PREPARED → PROCESSED, con REFERENCE.

La commutazione deve avvenire all'interno della stessa applicazione, senza riavvio, perdita delle configurazioni DSP o alterazioni indesiderate dello stato del progetto. PREPARED rappresenta il punto di raccordo fra i due ambienti.

## 2. Identità cromatica

Adottare due differenti accenti cromatici: AM, mantenere l'attuale ciano/blu; RP, introdurre un arancione ambrato.

| Token | AM | RP |
|---|---|---|
| Accent Primary | #00BDE8 | #F4A340 |
| Accent Bright | #65E4FF | #FFD18A |
| Accent Dark | #106079 | #80501C |
| Accent Glow | Ciano | Ambra |

Le tonalità AM sono indicative: preservare prioritariamente la palette attualmente implementata.

Il cambio di accento cromatico deve interessare coerentemente l'intera interfaccia, compresi controlli attivi, bordi di selezione, pulsanti, cursori, waveform ove appropriato, archi luminosi, glow, elementi grafici degli editor DSP. Mantenere invariati sfondi scuri, struttura generale, font, icone e linguaggio grafico. Preservare tutti i colori aventi un significato funzionale specifico, compresi clipping, errori, warning, livelli, canali, domini AutoMatch e curve degli analizzatori. Non trasformare indiscriminatamente tutti gli elementi ciano in elementi arancioni. Implementare un sistema centralizzato di Workspace Accent Theme in QML, riutilizzando l'infrastruttura grafica esistente ed evitando duplicazioni degli editor e colori hardcoded.

## 3. Selettore permanente degli ambienti operativi

Introdurre un selettore permanente a due pulsanti RESTORE / PREPARE e MASTERING. Collocarlo all'estrema destra della barra del Transport, dopo i controlli dello Zoom, sfruttando lo spazio disponibile o recuperabile mediante la razionalizzazione già discussa. Non collocarlo nella barra superiore degli Audition Target e non introdurre una nuova barra orizzontale dedicata. Sempre visibile, deve rendere inequivocabile quale ambiente sia attivo con il rispettivo accento cromatico. Mantenere rigorosamente distinti Workspace (ambiente nel quale si sta operando) e Audition Target (segnale che si sta ascoltando).

## 4. Razionalizzazione delle barre superiori

Verificare quanto già implementato e completare ove necessario. Prima riga Transport: Play e Stop a sinistra; Current Position; Total Duration; controlli Zoom e View; selettore permanente all'estrema destra. Seconda riga Region: Region Start, Region End, Fit Region, Loop Region, Clear Region. Raggruppare coerentemente controlli, valori e funzioni. Ridurre ingombri verticali non necessari preservando leggibilità, precisione temporale e tutte le funzionalità. Verificare finestra minima 1184 × 688 px e scaling DPI Windows.

## 5. Pannello inferiore sinistro AM/RP

Eliminare i due pulsanti Prepare e AutoMatch ancora presenti nella parte superiore dell'attuale pannello AutoMatch, resi ridondanti dal selettore permanente. Non confonderli con i controlli operativi effettivi AutoMatch, da preservare. Lo stesso contenitore inferiore sinistro ospita alternativamente i controlli AutoMatch in AM e Restore/Prepare in RP. Larghezza e altezza fisse, rigorosamente identiche nei due ambienti indipendentemente dalle dimensioni della finestra principale. Progettare RP rispettando fin dall'inizio tale vincolo. Nessuno spostamento, variazione dimensionale o salto geometrico dei pannelli alla commutazione.

## 6. Razionalizzazione interna del pannello AutoMatch

Usare lo spazio recuperato principalmente per qualità e leggibilità: ingrandire moderatamente TOTAL del 10–15%; mantenere sostanzialmente invariato il diametro dei quattro pulsanti Tonal, Dynamics, Stereo e Loudness; migliorare ove opportuno le percentuali interne; aumentare la spaziatura verticale fra gruppi; lasciare più spazio agli archi luminosi e al glow respirante; preservare i tre pulsanti risorse (batteria, bilancia, tachimetro); migliorare leggibilità barra messaggi; conservare una piccola riserva di spazio. Non aggiungere controlli solo perché c'è spazio. Preservare integralmente semantica dei cinque pulsanti, animazioni, archi percentuali, cinque stati operativi e sincronizzazione AutoMatch. Adattare le dimensioni indicative alla geometria effettiva dell'ultima GUI senza compromettere l'equilibrio grafico.

## 7. Regole permanenti di ridimensionamento

| Componente | Larghezza | Altezza |
|---|---|---|
| Pannello AutoMatch/RP | Fissa | Fissa |
| DSP Chain | Fissa | Variabile |
| Singole schede DSP nella Chain | Fissa | Fissa |
| Waveform | Fissa | Variabile |
| Editor DSP | Variabile | Variabile |
| Transport e Region Tools | Variabile | Fissa |
| Barre superiori e Status Bar | Variabile | Fissa |

Il ridimensionamento verticale della DSP Chain è già implementato e va preservato. Ingrandendo la finestra, mostrare più moduli senza scrolling, dimensioni singole schede inalterate. Destinare lo spazio aggiuntivo prevalentemente a waveform ed editor DSP, non ai controlli operativi. Principio: superfici di controllo stabili, superfici di rappresentazione e analisi ridimensionabili.

## 8. Commutazione dei contenuti

Aggiornare coerentemente accento cromatico, DSP Chain, editor DSP disponibili, pannello inferiore sinistro, waveform e segnali rappresentabili, Audition Target disponibili, comandi specifici, messaggi e indicazioni di stato. Preservare configurazioni e stati dei due ambienti durante la commutazione. Gestire invalidazione/ricalcolo a valle quando una modifica RP varia PREPARED. Il semplice cambio di ambiente non deve modificare il segnale audio. Non introdurre DSP RP estranei al perimetro funzionale già autorizzato dal PO.

## 9. Qualificazione grafica e funzionale

Test e screenshot espliciti in entrambi gli ambienti: minimo 1184 × 688 px; ingrandita e massimizzata; Windows DPI scaling; coerenza accenti; identità dimensionale pannelli; ridimensionamento verticale waveform/chain; ridimensionamento editor; nessuna sovrapposizione, troncamento o salto geometrico; leggibilità AutoMatch; animazioni e glow; commutazione Audition Target; conservazione stati; assenza regressioni funzionali, audio e prestazionali. Screenshot comparativi AM/RP nelle medesime condizioni geometriche da sottoporre al PO.

## 10. Collocazione nella roadmap e modalità operative

Recepire nel corrente sviluppo RP, individuare il momento opportuno di integrazione GUI. Audit preventivo, non riscrivere componenti funzionanti o ripetere attività qualificate. Macro-lotti coerenti, Single-Writer Epoch, preproduzione writer durante CI lunghe, razionalizzazione Focused, Product, Music Replay. Registrare tutte le decisioni in documentazione persistente per le chat successive.

## Principio conclusivo del Product Owner

RGS MasterLab deve essere percepito come un'unica console professionale con due ambienti operativi complementari, chiaramente riconoscibili attraverso l'identità cromatica e il contenuto funzionale, ma geometricamente stabili e graficamente coerenti. Stessa console, due ambienti: ciano per Mastering, ambra per Restore/Prepare.

---

## Operational decomposition — implementation decisions, NOT additional PO authority

Baseline audited at verified CI313 Product SHA cc1174edc0436cb1cb21fc8f72870512c6b15a5d. Existing Main.qml already has min 1184×688, shared Transport Play/Stop/time/zoom/fit order with right elastic spacer, separate Region start/end/fit/loop/clear row, common proxy-based layout, active compact panel height 236, fixed DSP Chain width 164 and vertical fill, native detached editor lifecycle, five direct endpoint controls with common breathing phase, resource glyphs, message/action area. Current AM accent #00C8FF; keep it. Left column width currently min((root.width−32)*0.36,420), not fixed; existing Prepare/AutoMatch toggle changes local context only and leaves disabled AM amount controls and sample rate/RAM guidance; NOT real RP chain or RAW audition. Screenshot harness in app/src/main.cpp already captures both old contexts; extend real capture rather than synthesize. Audit remaining semantic colors by role; do not globally replace hex literals.

G1 shell geometry + persistent transport selector + central accent tokens: retain existing context behavior until functional RP model; do not claim RP complete. PO follow-up approval: freeze left column width at 415 logical px (chain 164, spacing 6, waveform/panel 245), height 236. This preserves the nominal original minimum-window left width 414.72 rather than spending another 5px of editor width. CI314 candidate still tests 420/250; subsequent candidate tests 415/245, identical across modes. Moderate TOTAL 66→74 for direct controls only; preserve legacy Amount contract and four 52px domains. Existing disabled/placeholder RP surface must be replaced with actual approved controls after owner seam, never simulate active processing.

G2 separate content and state: dedicated RP panel within same fixed shell; RP and AM chain adapters/editor state and stable instance identities, no copied editor implementations; detached window ownership rules; workspace switch is presentation only, not DSP action, not transport audition command; retain last applicable audition state without silently changing PCM. If current audition target is not offered in other workspace, define explicit honest retained/disabled presentation until user chooses; verify no hidden transport command.

G3 audio integration: real RAW tap and RP chain → PREPARED, explicit authorized DSP only; generation-based invalidation of downstream AM evidence/results on actual accepted PREPARED changes, not on workspace change; do not reset AM parameter configuration. O1 diagnostics never auto-generate DC correction. No new DSP outside PO-approved scope. Persistence and replay only through native authoritative contracts.

G4 comprehensive visual qualification: existing genuine Product screenshots + same geometry paired AM/RP (minimum, enlarged, maximized, Windows DPI 100/125/150 where supported), exact panel/chain/card dimensions and position, editor and waveform elasticity, no overflow, keyboard/tooltip/state/animation tests; real physical DPI/device PO acceptance distinguished from CI. Screenshots of incomplete shell explicitly labelled as such. Product at application/QML boundary, focused only for isolated DSP, Music Replay for material audio/AM route changes, no redundant suites merely for docs/theme. No main merge/FQ without separate authorization. Update persistent operator log and retain screenshots for PO review. V3 deferred.

## Revisione PO successiva agli screenshot CI315 — disposizione e gerarchia dei tre gruppi (vincolante)

Il PO approva esplicitamente l'inversione delle righe 1 e 3 del mandato iniziale. Questa revisione prevale sulla collocazione precedente: prima riga header, a destra del logo/menu, selettore RESTORE / PREPARE e MASTERING; seconda riga Open Source / Open Reference resta nella barra metadati; terza riga Transport, dopo Zoom/View, AUDITION TARGET. Nessuna nuova barra. Il selettore Workspace resta distinto da Audition Target e non comanda il segnale. Soltanto i due pulsanti Workspace assumono gerarchia premium: altezza indicativa 42–48px, icona vettoriale dedicata nel pack, titolo e sottotitolo RAW → PREPARED / PREPARED → PROCESSED, rilievo discreto e glow statico per lo stato attivo, inattivo neutro e leggibile, ambra/ciano. Nessuna animazione respirante qui: quella indica attività AutoMatch, non appartenenza a workspace. Preservare header, font, tutte le altre famiglie di pulsanti, dimensioni minime e geometria pannelli. Verificare spazio Audition Target al minimo, anche quando RAW verrà collegato. Non aumentare indiscriminatamente gli ingombri.

## Revisione PO icone Workspace

RP: approvato disegno alternativo traccia irregolare a sinistra → traccia regolare a destra, sparkle di riparazione. AM: scartati i fader per somiglianza PEQ, approvata proposta 2 disco → disco master, a condizione di mantenere tutti i dettagli del disegno ingrandito: cerchio e foro centrale a sinistra, arco di solco, freccia, cerchio/solco concentrico/foro centrale a destra, sparkle. Nessuna forma d'onda AM. Ottimizzare contrasto e spessori per pixel reali; slot icona 30px proposto al posto di 25, senza cambiare pulsanti 186×42 né header 48; verifica screenshot effettivo, non mockup. Glow AM sulla faccia del pulsante, non sui minuti anelli.

## PO header wordmark refinement

Align left and right ends of RGS MasterLab and Reference Guided Sound through native font metrics and optical tracking (subpixel fit), preserving the subtitle, emblem, header height and identity. Replace flat gold rule with symmetric five-stop faded core and soft halo, same visual grammar as AutoMatch underlight, always static gold. Locate and preserve archived high-resolution originals; live wordmark now a reusable resolution-independent source, not a raster substitute. Verify actual header geometry and pixels in Product, including enlarged/high-DPI when supported.

PO follow-up approves using the original raster wordmark rather than drawing it in QML. Supersedes provisional vector source: use the actual archived horizontal IconaTesto art's already aligned title/tagline and luminous separator; transparent 3× derivative 492×120, display 164×40, no header height change. Maintain other brand assets unchanged and verify actual Product rendering/optical fit.


## PO revision 9 December 2026 — RESTORE / AutoRestore
See L4_AUTORESTORE_PO_DIRECTION_20261209.md. Eliminate autonomous Prepare, including minimal technical conditioning. Workspace display RESTORE, engine/panel AutoRestore. RAW -> PREPARED and PREPARED -> PROCESSED subtitles and all geometry, color, icon and independent audition semantics remain. Historical labels and internal object/schema names may remain for compatibility; no blanket replacement. Earlier Prepare-editor/conditioning plans superseded, common Restoration Map design is the working direction subject to detailed review.
