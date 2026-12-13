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
