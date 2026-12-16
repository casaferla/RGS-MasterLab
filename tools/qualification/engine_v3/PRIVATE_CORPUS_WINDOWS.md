# RGS MasterLab — corpus musicale privato, Windows x64

Pacchetto sperimentale di qualificazione Engine V3, NON installatore RGS MasterLab.
Non sostituisce AutoMatch di produzione. Non contiene musica né pubblica risultati.
Richiede Windows x64 e Python 3.10+ disponibile come `python`. Le DLL Qt sono
distribuite accanto all'eseguibile; su PC non configurati potrebbe servire il
Microsoft Visual C++ Redistributable x64. La CI verifica l'esecuzione con PATH
senza Qt o toolchain, non su un'installazione pulita di Windows.

## Preparazione
Estrarre tutto lo ZIP in una cartella. Mantenere le sottocartelle (platforms, ecc.).
Creare una cartella separata per i WAV: cinque brani, ciascuno con quattro file
(20 in totale), stereo 48 kHz, durata 3–600 secondi, senza normalizzazione.
Conservare separatamente gli originali a risoluzione nativa. Assegnare i brani
01–03 allo sviluppo e 04–05 alla validazione prima di osservare i risultati.

Per ogni numero da 01 a 05:
- 01_PREPARED.wav: premaster
- 01_REF_ORIGINAL.wav: master originale
- 01_REF_BANDLAB_A.wav: primo master alternativo
- 01_REF_BANDLAB_B.wav: secondo master alternativo

Sostituire 01 con il numero appropriato per ciascun brano.
Tutti i master devono derivare dallo stesso premaster, per quanto possibile.

## Esecuzione locale
Aprire il Prompt dei comandi nella cartella estratta. Prima eseguire un
collaudo sintetico (cartella di output non ancora esistente):

```cmd
python run_private_music_corpus.py smoke --exe rgsml_l3_m10_p2_real_native_product_tests.exe --output smoke
```

Poi, adeguando il percorso dei WAV:

```cmd
python run_private_music_corpus.py run --exe rgsml_l3_m10_p2_real_native_product_tests.exe --corpus "D:\PrivateCorpus" --output development --partition development --profile both
```

Sono 9 coppie, 2 profili, 18 esecuzioni; i brani integrali possono richiedere
molto tempo. Il file development/summary.json viene aggiornato a ogni esecuzione.
Condividere solo summary.json; non i WAV né i log locali. SOURCE_COMMIT.txt
identifica il codice sorgente, il riepilogo identifica eseguibile e runner via SHA256.
Non avviare holdout prima di aver congelato profilo e identificativo della
politica sulla base dello sviluppo. Non modificare la politica sul holdout.

La prova è un confronto matched-refinement con anchor comune, non una prova
end-to-end di AutoMatch. Un costo Fixed non valido o un dominio non correttivo
rende la coppia indisponibile per questo esperimento; non indica successo o
fallimento qualitativo di V3.

## Corpus non uniforme (manifest facoltativo)
Se non disponi di tre master per ogni brano, non duplicare i file per riempire lo schema. Puoi usare un piano JSON locale con percorsi relativi alla cartella WAV. Esempio minimo (solo esempio di formato, non numerosità sufficiente per validazione):

```json
{"schema":"rgsml.v3.corpus-plan/1","tracks":[
  {"id":"01","partition":"development","prepared":"mix1.wav","references":[{"id":"BANDLAB","file":"master1.wav"},{"id":"MATCHERING","file":"master2.wav"}]},
  {"id":"02","partition":"holdout","prepared":"mix2.wav","references":[{"id":"ORIGINAL","file":"master3.wav"}]}
]}
```

Aggiungere `--manifest "D:\PrivateCorpus\plan.json"` al comando precedente. Dichiarare tutti i brani e i riferimenti prima delle prove; non spostare versioni dello stesso mix in partizioni diverse. I riferimenti Matchering originali non servono, se il master risultante è disponibile e corrisponde al premaster. Il programma controlla percorsi e duplicati esatti prima di avviare entrambe le partizioni; non può garantire indipendenza musicale o riconoscere tutte le copie ricodificate. Il riepilogo contiene solo identificativi anonimi e risultati, non percorsi o hash dei WAV. Non condividere il manifest se contiene nomi privati.

## Interpretazione dei risultati: Loudness non normativo
Il master esterno è un target osservato, non uno standard assoluto di qualità. I costi T/D/S/L e il costo bilanciato nativo restano invariati. Il riepilogo aggiunge conteggi per singolo dominio e una relazione T/D/S separata, basata soltanto sul segno delle differenze di perdita (nessuna nuova funzione obiettivo o graduatoria); L resta visibile separatamente. La traccia V3 riporta ogni tentativo, ammissione, costi, protezioni, inviluppo minimo diagnostico e predizione del candidato nominato rispetto alla sua misura, distinguendola dal candidato selezionato. Non è ancora disponibile una traccia equivalente di ogni tentativo V2: il confronto V2 resta al livello dell'esito finale verificato, delle risorse e del costo per dominio. Il manifest generico accetta anche SONGMASTR. Per un handoff solo sviluppo con riferimenti storici condivisi si usa un adattatore separato; non importare la partizione riservata per soddisfare i requisiti del manifest generico.

## Traccia del comparatore V2
Il pacchetto aggiunge la traccia del seed comune e dei tentativi IDIR seriali V2, con esito misurato, ammissione, accettazione IDIR, costi, durata e protezioni osservate. Il costo bilanciato per tentativo ammesso è ricostruito dal registro di perdita nativo mediante lo stesso aggregatore Fixed; il candidato finale verificato viene riconciliato con il riepilogo nativo. Il minimo diagnostico progressivo non coincide necessariamente con l'incumbent selezionato. Nessun render aggiuntivo; non è il percorso completo di AutoMatch di produzione.

## Comparatore esterno storico (diagnostica sperimentale)
L'interfaccia Python execute(..., external=Path(...)) accetta facoltativamente un terzo WAV 48 kHz stereo completo. parse_report(..., external_expected=True) restituisce external_observation. La misura del terzo audio usa gli stessi analizzatori e il medesimo Fixed/REFERENCE, senza inserirlo nella ricerca o attribuirgli ammissione di sicurezza. Se copertura o binding non coincidono, la misura è esplicitamente indisponibile. Il controllo sintetico usa lo stesso PCM oracle del riferimento, non un master indipendente. Il percorso esterno viene eliminato dall'ambiente per le esecuzioni che non lo richiedono. Il confronto non costituisce valutazione qualitativa assoluta e non compensa il Loudness. L'adattatore locale dovrà invocare esplicitamente questa interfaccia per i nove casi storici.

## Analisi a Loudness compensato (solo diagnostica)
Il fixture ricostruisce i draft finali verificati, controlla il digest del nuovo PCM contro quello del fresh replay e analizza una copia con guadagno scalare costante per uguagliare il Loudness integrato della REFERENCE. Limite di guadagno ±24 dB e tolleranza post-misura 0,05 LU; niente limiter, clipping intenzionale o cambiamento del grafo. Il terzo master esterno riceve la stessa diagnostica. Misurazioni aggiuntive escluse dai timer e dai cap della ricerca. Le nuove misure usano le definizioni native, il medesimo Fixed e supporto comparabile; nessuna ammissione di sicurezza e nessuna autorizzazione di applicazione. In caso di digest non identico, supporto/costo non valido, Loudness indisponibile o livello non coincidente si riporta unavailable, mai un punteggio inventato. Il riepilogo espone il delta T/D/S/L e costo bilanciato per coppie misurate, con media macro per brano. Non equivale a loudness-matching percettivo perfetto, né altera la funzione obiettivo o determina la qualità assoluta. Il controllo sintetico attenua di 6 dB il PCM oracle e verifica la compensazione, poi misura i due render selezionati. Adapter selettivo locale v0.3, distinto dal repository, collega le prove Development v0.2 senza accesso a calibrazione/holdout. Prima dell'uso su PC attendere CI verde; restituire solo il riepilogo anonimo.


### Private music initialization revision (CI087)
The private matched-refinement profiles now use the shared near-neutral v1 initialization (Gain 0 dB, compressor 1:1, Side 0 dB, PEQ 0 dB, TS 0/0, signed DEQ range -0.01 dB). The native DEQ coordinate requires a nonzero signed range; the reduced local positive probe stays within that range. This is a feasibility arm, not a fully programme-adaptive seed or an assertion of PCM identity. Native M11, independent peak and stereo gates remain unchanged. The Fixed graph and its balance scale differ from earlier packages. Compare engines only within a common run; do not directly rank cost values against CI086. The report records the initialization and eligible Fixed cost/domain losses. Rejected anchors remain unverified. Keep older pilot output directories and use distinct output paths for the new package.


### CI088 signed probe experiment
Private profiles preserve CI087's near-neutral Fixed and common anchor, and the same V2 search. V3 changes to signed_neutral_v1: Side and DEQ probes negative, positive compressor ratio radius 0.05, selective includes TS attack rather than threshold. Equal native claim caps 10/8, same protections and fresh verification. Raw and compensated domain contributions are reconciled diagnostics, not ranking. No actual loudness control during search yet. QtTest timeout defaults to the runner subprocess timeout unless QTEST_FUNCTION_TIMEOUT is explicitly set. Preserve old outputs and source commit provenance.


### CI089 controlled-level research replay (optional)
Normal private runs remain CI088 signed search. To enable the extra experiment, set `RGS_V3_CONTROLLED_LEVEL=1` in CMD before starting the existing adapter. Use a new output directory. Both raw admitted candidate banks are re-rendered after their timed searches, at a common level selected before search as min(PREPARED, REFERENCE integrated LUFS). The original reference remains the analysis target. Scalar gain is limited to +/-24 dB; measured level tolerance 0.05 LU, independent M16 ceiling 0 dBTP and all M11 protection/stereo audits repeated. The parser reports raw receipt counts, measured and controlled-eligible counts, minimum eligible weighted TDS for each bank and separate replay duration. Repeated V2 identities remain counted as raw receipts. This is diagnostic only: no changed selection, no actual controlled-level DSP graph or Apply authority, no online constrained search yet. Full-length replay may substantially extend wall time. Unset the variable with `set "RGS_V3_CONTROLLED_LEVEL="` for normal runs.


### CI090 synthetic-only iso-output research
Private runner continues CI088 search with optional CI089 bank replay. CI090 new synthetic rows use anchor-level TDS projection with actual M19 level checking, not the retrospective common level in CI089. No change to private profiles; no additional operator runs required. A controlled V2 comparator is not yet available.


### CI091 shared-prefix iso control
Synthetic only. Same native probe prefix, scalar level solver, TDS objective and final hard gates, with measured-only combination replacing multidimensional TDS prediction. Not canonical V2. No new private runner option; no operator action required.

### CI095 — modalità musicale online a Loudness vincolato (solo development)
Il pacchetto aggiunge una modalità **sperimentale opt-in**, diversa dal replay retrospettivo CI089. Prima del comando dell'adattatore locale Development v0.2 (o del runner generico con `--partition development`), da CMD:

```cmd
set "RGS_V3_CONTROLLED_LEVEL="
set "RGS_V3_ISO_ONLINE=1"
```

Usare una cartella risultati nuova, un pacchetto CI095 qualificato e un timeout adeguato alla durata dei WAV. Il runner generico rifiuta holdout in questa modalità; non utilizzare l'adattatore per partizioni riservate. Le prove sono quattro ricerche native con lo stesso anchor ammesso, target pari al suo LUFS integrato, tolleranza 0,05 LU, costo Fixed-weighted TDS, cap per strategia 10/8 e al massimo un fresh replay: V3 predittivo, controllo con prefisso condiviso, V2.1 iterativo semplice e V2.1 con priorità adattiva dei residui TDS. Ogni correzione di gain è un tentativo reale nel cap. Nessuna normalizzazione post-DSP autorizza un risultato. V2 canonico rimane il quinto braccio, con obiettivo originale non vincolato: NON confrontarlo come se fosse allo stesso Loudness. In questa modalità il campo storico V3 è il V3 vincolato, non il V3 ordinario CI088; i risultati storici non sono intercambiabili. Il campo `iso_online` contiene le quattro ricerche e le eventuali indisponibilità; per giudicare la strategia usare questo campo, non la classifica storica Jbalanced. Nessuna selezione del migliore dopo aver visto il holdout.

La CI verifica l'audit numerico condiviso su tre famiglie sintetiche e il trasporto opt-in con WAV identici che devono rifiutare Fixed. Non qualifica risultati musicali reali, il percorso positivo su WAV privati richiede il pilot locale. Le prove complete saranno più onerose delle precedenti; nessun upload di musica o log. Restituire solo i riepiloghi anonimi che preservano `iso_online` e la provenienza del pacchetto. Per tornare alla modalità ordinaria: `set "RGS_V3_ISO_ONLINE="`.

### CI096 — headroom-aware calibration, new research policy
The same opt-in command now selects `anchor_tds_headroom_v2` in the CI096 package. CI095 remains the frozen baseline `anchor_tds_v1`. The admitted anchor's measured linear peak P gives a tentative gain radius in dB: min(original radius, max(0.05, 0.5*(ceiling dB - 20*log10(P)))). This shrinks the gain coordinate box as well as the calibration step; no increase of the original radius. The 0.05 dB exploratory floor is not a safety guarantee. All native gates, charges, tolerance, original non-gain radii, canonical V2 baseline and fresh verification are unchanged. Identical gain radius across the four online iso arms is checked by native assertions and Python audit; no use of refused observations for learning. The initial policy is heuristic, not a normative headroom estimate or production guarantee. Actual positive private WAV evidence requires a subsequent local repeat. Use a new result directory for CI096; do not overwrite CI095. No independent holdout use.

### CI100 — private terminal gain placement pilot
Development only, Selective only, explicit opt-in:
```cmd
set "RGS_V3_CONTROLLED_LEVEL="
set "RGS_V3_ISO_ONLINE=1"
set "RGS_V3_TERMINAL_ONLINE=1"
```
Use a qualified CI100 package and new output directory. Original CI096 online arms and canonical V2 baseline remain intact. Extra `terminal_online` summary compares V3 predictive and fixed-order iterative using input or terminal gain on the same expanded neutral topology. Each arm has cap 8 and at most one independent fresh replay; extra neutral Fixed setup and baseline research are not part of this cap. Native comparison requires equivalent original Fixed and measured anchor, no P2, no Apply. Retains actual final TDS/LUFS, counts, verification and elapsed time. The ordinary console verified_pair refers to the original V2/V3 pair, not these four arms; inspect `terminal_online` or native TXT. The existing external adapter may not preserve the new field; the native TXT is therefore required for positive pilot evidence. CI transports opt-in identical-WAV Fixed refusal and qualifies positive synthetic host cases; musical positive path remains to be tested locally. Use adequate timeout for the additional four searches. No reserved holdout. To disable only the new comparison, set `RGS_V3_TERMINAL_ONLINE=` in CMD.
