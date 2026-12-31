# Vita DJ — versione PC 0.3

Frontend SDL2 basato sull'immagine originale `assets/reference.png`. Il pannello e i dischi derivano dal riferimento; bracci, waveform e indicatori sono dinamici. Fader, manopole, vecchie puntine e relativi indicatori sono rimossi dal fondo: i controlli mobili sono disegnati soltanto dal codice. Interfaccia comune e configurazioni di compilazione per Linux, PSP e PS Vita.

## Schermate

Versione PC, con due brani di prova creati apposta:

![Vita DJ su PC](immagini/pc.png)

| Vista Vita compatta | Vista Vita con il mixer aperto |
|---|---|
| ![Vista compatta](immagini/vita-compatta.png) | ![Mixer aperto](immagini/vita-mixer.png) |

Le due viste Vita sono prese dall'anteprima su PC (`--vita-window`). Questa invece è una PS Vita vera, ripresa a ottobre 2026 con una versione precedente:

![Vita DJ su una PS Vita vera](immagini/vita-vera.jpg)

Configurazione su PC:

![Configurazione](immagini/pc-configurazione.png)

## Avvio Linux

```sh
./avvia-pc.sh
```

Dipendenze: SDL2, SDL2_ttf, libmpg123, CMake, compilatore C e **zenity** per la selezione nativa dei file. Trascinamento MP3 ed elenco interno funzionano anche senza zenity.

```sh
cmake -S . -B build
cmake --build build
./build/vitadj
# Cartella alternativa per l'elenco/playlist:
./build/vitadj /percorso/musica
```

**Clic su CARICA MP3 o L apre il selettore file del PC**, nel deck selezionato all'apertura. La riproduzione continua durante il dialogo e la decodifica. Un file non valido mostra un errore e mantiene il brano precedente. Un nuovo file valido attiva il cambio animato: sollevamento puntina, rimozione disco, inserimento nuovo e riposizionamento. La puntina avanza verso il centro seguendo la durata reale.

## Funzioni audio

- Due deck MP3 stereo indipendenti, play/pausa, stop, cue e ricerca sulla waveform.
- Waveform ricavata dall'audio e durata/posizione reali.
- Pitch tramite ricampionamento (cambia anche la tonalità), gain, volumi dei deck, EQ a tre bande e crossfader a potenza costante.
- Otto hot cue per deck. Loop di 1 o 4 beat e beat jump di ±1/2/4/8 battute.
- Stima BPM, tap tempo, sincronizzazione di tempo/fase e correzione manuale del beatgrid: sul pannello CUES Vita usa BPM-/+, GRID-/+; su PC usa gli stessi pulsanti e Ctrl+frecce (su/giù BPM, sinistra/destra fase). BPM si regola a passi di 0,1 e la fase a 1/16 di beat.
- Cue, hot cue e correzioni BPM/beatgrid vengono salvati per percorso nel database `library.tsv` e ripristinati al prossimo caricamento.
- Otto effetti per **ciascun canale A/B**: delay, passa-basso, passa-alto, drive, bitcrush, tremolo, flanger e riverbero. Drive/crush/tremolo/flanger/riverbero/delay sono combinabili; i due tipi di filtro sono alternativi. I pulsanti sotto ciascun piatto mostrano e controllano il proprio canale, senza cambiare involontariamente l'altro.
- Dry/wet e bypass separati per A/B; reset individuale. Pannello FX: selezione A/B, feedback, tempo delay 40–950 ms e quantità del filtro. EQ centrale: il titolo indica il deck e permette di cambiarlo con un clic.
- **Scratch con mouse, touch e stick analogici**: tieni premuto/defletti e muovi il controllo associato al piatto in senso orario o antiorario; stick sinistro controlla A, destro B, il centro rilascia il disco. Il playhead segue il movimento anche al contrario. Il mapping stick è aggiunto ma va ancora provato sulla Vita reale.
- Otto campioni globali di 2 secondi, indipendenti dal brano sorgente dopo la cattura.
- Automix: prepara il brano seguente sull'altro deck, attende la finestra degli ultimi 16 beat e fa una dissolvenza della durata della frase (accorciata se il brano sta finendo). Allinea BPM e fase quando entrambi i brani hanno una stima valida; altrimenti sfuma senza sincronizzazione. Con elenco interno avanza alla traccia successiva.
- Registrazione WAV stereo a 44,1 kHz in `recordings/`, senza sovrascrivere registrazioni esistenti. I/O fuori dal callback audio, con rilevamento overflow.
- Configurazione: schermo intero, registrazione, salvataggio e ripristino mixer. Impostazioni in `vitadj-settings.txt`.
- Split cue: CUE A o CUE B instrada il master mono sul canale sinistro del jack stereo e l'anteprima mono del deck scelto sul destro. Nel pannello VU puoi regolare livello cuffie e bilanciamento cue/master; su PC usa `[ / ]` per il livello e `; / '` per il blend. Con normali cuffie senti i due segnali separati tra le orecchie; per collegare separatamente master e cuffie serve un cavo sdoppiatore stereo→2 mono e un ingresso/amplificatore per ciascun ramo. La registrazione continua a catturare il master stereo, senza il cue.
- VIDEO attualmente è un visualizzatore audio: non riproduce file video. La Vita offre un jack stereo, quindi questo split cue è un compromesso a due canali e non una seconda uscita fisica dedicata.

## Comandi

F1 mostra la guida nell'app. Il mouse agisce su pulsanti, waveform e fader; la rotella modifica il pitch del deck attivo.

| Comando | Azione |
|---|---|
| L / clic sul titolo | Selettore MP3 del PC |
| B | Elenco della cartella `music/` o della cartella indicata all'avvio |
| TAB | Cambia deck |
| Spazio / S | Play-pausa / stop |
| C / Shift+C | Torna al cue / imposta cue |
| M | Cambia modalità dei pad |
| 1–8 | Attiva pad della modalità corrente |
| Shift+1–8 | Riscrive hot cue/campione; in PAD FX azzera gli effetti del deck |
| O | Attiva/disattiva loop 4 beat |
| Frecce sinistra/destra | Salto di 4 beat |
| Frecce su/giù | Pitch ±1% |
| Y / T | Sync / tap tempo |
| R / A | Registrazione / automix |
| P / F / V | Configurazione / schermo intero / visualizzatore |
| Esc | Chiude pannello; dalla console principale esce |

Su Vita/PSP l'app si apre in vista compatta con i due piatti e i comandi di trasporto; `START` espande o richiude la pulsantiera e riduce i dischi. `TRIANGOLO` apre il selettore. Nel selettore, croce/destra entra in una cartella o carica l'MP3 selezionato, quadrato aggiunge il brano selezionato alla coda, su/giù sposta la selezione, cerchio/sinistra torna alla cartella precedente (alla radice chiude il selettore). Sul PC `Q` aggiunge il brano selezionato. I file caricati dal selettore PC, browser e drag/drop entrano automaticamente nella coda per Automix. Il browser mostra le memorie effettivamente montate: su Vita `ux0:`, `uma0:`, `imc0:`, `xmc0:`, `ur0:` e le altre partizioni accessibili; su PSP `ms0:`/`ef0:`. Il percorso ricordato resta distinto per deck e viene ripristinato al riavvio.

## PSP e PS Vita

Le build PSP e Vita sono state generate con gli SDK locali; a ottobre 2026 una versione precedente è stata avviata su una PS Vita vera (caricamento dell'MP3, disco che gira, mixer). La versione attuale su Vita e quella PSP vanno ancora provate su console. Servono gli SDK con SDL2, SDL2_ttf, libmpg123 e dipendenze. Configurazioni basate sugli esempi ufficiali SDL2:

```sh
cmake -S . -B build-vita -DVITA=ON -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake"
cmake --build build-vita
cmake -S . -B build-psp -DPSP=ON -DCMAKE_TOOLCHAIN_FILE="$PSPDEV/psp/share/pspdev.cmake"
cmake --build build-psp
```

Vita: assets nel VPK, MP3 rilevati nella cartella scelta dal browser oppure in `ux0:/data/vitadj/music/`. PSP: EBOOT.PBP e `assets/` nella stessa cartella `PSP/GAME/VitaDJ/`, MP3 in `ms0:/MUSIC/`. Elenco per cartella, massimo 256 elementi visibili.

Su Vita (960×544) e PSP (480×272) il rendering riempie il 16:9 e le copertine dei dischi mantengono la forma circolare; sulle console la finestra parte a schermo intero senza barra del titolo. Su PSP il decoder analizza l'MP3 senza conservarne tutto il PCM e la riproduzione usa una cache circolare di quattro secondi per deck, alimentata da thread separati; seek e scratch riposizionano il decoder. La memoria PCM non cresce con la durata della traccia. L'analisi iniziale legge comunque l'intero MP3 per durata, waveform e BPM, quindi i tempi dipendono dalla velocità della PSP e della memory stick. Il test automatico PSP simula la cache e il seek; resta da provare il suono sull'hardware o su un emulatore PSP. Su PC il limite è 128 MiB per deck e su Vita 48 MiB. Il selettore nativo Linux usa zenity; sulle console c'è il browser delle memorie. La registrazione console richiede un percorso scrivibile, da configurare e validare sull'hardware.

## Verifiche

```sh
python3 tests/run.py
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/vitadj --smoke
```

I test generano MP3 percussivi/stereo/mono e verificano BPM, audio, pausa, crossfader, pitch, ricerca, loop, EQ, campioni dopo sostituzione del brano, clipping, registrazione WAV e fine brano. Verificano anche ogni effetto su entrambi i canali, combinazioni, dry/wet, bypass, scratch avanti/indietro, arresto e ripresa. I test di geometria controllano che la puntina rimanga nei solchi durante tutta la riproduzione. I test dei controlli coprono multitouch indipendente A/B, parametri di canale, rilascio e coordinate touch nel layout widescreen. Test del selettore con percorsi Unicode, spazi, apostrofi, annullamento ed errore. Il motore è testato con AddressSanitizer e UndefinedBehaviorSanitizer; LeakSanitizer è disattivato perché l'ambiente di esecuzione non lo supporta. Richiede FFmpeg per generare i file di test. Lo smoke test verifica l'animazione e salva `build/preview.bmp`.

Per rigenerare gli asset: `python3 tools/extract_assets.py` (Pillow). Licenza font DejaVu in `assets/font-license.txt`.

Riferimenti: [VitaSDK SDL2 sample](https://github.com/vitasdk/samples/tree/master/sdl2/redrectangle), [SDL2 PSP](https://wiki.libsdl.org/SDL2/README-psp), [mpg123 API](https://www.mpg123.org/api/), [SDL audio locking](https://wiki.libsdl.org/SDL2/SDL_LockAudioDevice), [coordinate touch nel renderer SDL2](https://github.com/libsdl-org/SDL/blob/SDL2/src/render/SDL_render.c).
