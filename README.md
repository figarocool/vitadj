# Vita DJ

Una console da DJ con due piatti per **PS Vita**, **PSP** e **PC Linux**: scratch, sync, loop, cue, effetti, mixer, registrazione e automix con la coda dei brani. In sei lingue: italiano, inglese, spagnolo, francese, tedesco, portoghese.

**[Scarica l'ultima versione](https://github.com/figarocool/vitadj/releases/latest)**

*English: a two-deck DJ console for PS Vita, PSP and Linux PC, with scratch, sync, loops, hot cues, effects, mixer, recording and an automix queue. The menus follow the language of your system. Install steps are below.*

| PS Vita | PSP |
|---|---|
| ![Vita DJ su Vita](immagini/vita-compatta.png) | ![Vita DJ su PSP](immagini/psp.png) |
| **La coda dei brani** | **I pad** |
| ![Coda](immagini/vita-coda.png) | ![Pad aperti](immagini/vita-mixer.png) |
| **Scheda GRID** | **Anteprima sulla Vita** |
| ![Scheda GRID](immagini/vita-grid.png) | ![Anteprima](immagini/vita-anteprima.jpg) |

![Vita DJ su PC](immagini/pc.png)

L'anteprima è fotografata da una Vita vera. Le altre schermate Vita vengono dalla stessa grafica aperta sul PC (`--vita-window`), quella PSP dall'emulatore PPSSPP. Brani e copertine nelle foto sono creati apposta.

## Installazione

**PS Vita** (con HENkaku/Ensō): nelle impostazioni di HENkaku attiva "Enable Unsafe Homebrew", copia `VitaDJ.vpk` sulla console e installalo con VitaShell. I brani vanno in `ux0:data/vitadj/music`, ma si può entrare in qualsiasi cartella. Formati: MP3, WAV, AIFF, FLAC, OGG, OPUS.

**PSP** (con custom firmware) **o Adrenaline sulla Vita**: apri `VitaDJ-PSP.zip` e copia le cartelle `PSP` e `MUSIC` nella memory stick (con Adrenaline: in `ux0:pspemu`). Solo MP3, nella cartella `MUSIC`. Finora è provata in emulatore.

**PC Linux**: si compila dai sorgenti, vedi sotto.

*English. **PS Vita**: turn on "Enable Unsafe Homebrew" in the HENkaku settings, copy `VitaDJ.vpk` to the console and install it with VitaShell; music goes in `ux0:data/vitadj/music`. **PSP / Adrenaline**: unzip `VitaDJ-PSP.zip` and copy `PSP` and `MUSIC` to the memory stick (`ux0:pspemu` for Adrenaline); MP3 only. So far the PSP version has been tested in an emulator.*

## Aggiornamenti

Sulla Vita il programma si aggiorna da solo: all'avvio guarda se qui c'è una versione nuova, la scarica, ne controlla l'impronta e la installa. Parte al prossimo avvio, oppure subito da About con croce. Lo fa soltanto quando i due dischi sono fermi, mai durante la musica. Si spegne in About (SELECT, triangolo, poi quadrato). Sul PC avvisa e apre questa pagina; sulla PSP si aggiorna a mano. Alla rete chiede solo questo: nessun altro dato viene inviato.

## Autore

Realizzato da **Stefano Basile** · [8byte.it](https://8byte.it)

## Avvio Linux

```sh
./avvia-pc.sh
```

Dipendenze: SDL2, SDL2_ttf, libmpg123, libvorbisfile, libFLAC, libopus, libogg, libjpeg, libpng, CMake, libcurl (facoltativa, per l'avviso delle versioni nuove), compilatore C e **zenity** per la selezione nativa dei file. Trascinamento dei brani ed elenco interno funzionano anche senza zenity.

```sh
cmake -S . -B build
cmake --build build
./build/vitadj
# Cartella alternativa per l'elenco/playlist:
./build/vitadj /percorso/musica
```

**Clic su CARICA BRANO o L apre il selettore file del PC**, nel deck selezionato all'apertura. La riproduzione continua durante il dialogo e la decodifica. Un file non valido mostra un errore e mantiene il brano precedente. Un nuovo file valido attiva il cambio animato: sollevamento puntina, rimozione disco, inserimento nuovo e riposizionamento. La puntina avanza verso il centro seguendo la durata reale.

## Funzioni audio

- **Formati**: MP3, WAV, AIFF, FLAC, OGG Vorbis e OPUS su PC e Vita, a qualsiasi frequenza; sulla PSP solo MP3. M4A/AAC e WMA non sono supportati.
- **Brani lunghi**: sulla Vita fino a 8 minuti e mezzo in stereo; oltre, fino a 17 minuti, il brano viene caricato in mono. Su PC circa 50 minuti in stereo.
- **Limitatore** sul master: quando brani, effetti e campioni si sommano il volume si abbassa da solo invece di distorcere.
- **Filtro** di ogni deck (scheda LIVE): a sinistra toglie gli alti, a destra i bassi, al centro non tocca niente.
- **BASSI A/B**: un tocco toglie i bassi, un altro li rimette. **ECHO A/B**: ferma il brano lasciando una coda di eco a tempo.
- **Lingue**: italiano, inglese, spagnolo, francese, tedesco e portoghese. All'avvio prende quella del sistema (inglese se non è fra queste). Si cambia dall'aiuto con sinistra/destra su Vita e PSP (o toccandola sulla Vita), e da CONFIG sul PC; la scelta resta salvata. Le frasi sono in `src/lang.c`.
- **KEY LOCK** (scheda GRID): cambia la velocità senza cambiare la tonalità. Non c'è sulla PSP.
- Due deck stereo indipendenti, play/pausa, stop, cue e ricerca sulla waveform.
- Waveform ricavata dall'audio e durata/posizione reali.
- Pitch tramite ricampionamento (cambia anche la tonalità, se KEY LOCK è spento), gain, volumi dei deck, EQ a tre bande e crossfader a potenza costante.
- Otto hot cue per deck. Loop da mezzo a 16 beat, che parte sempre sulla battuta più vicina e resta attivo durante lo scratch; beat jump di ±1/2/4/8 battute.
- **BPM e battute**: l'analisi usa tutto il brano e sbaglia di pochi centesimi di BPM sui brani a tempo fisso. Un ritmo veloce può essere letto a metà (174 come 87): SYNC funziona lo stesso. Se non c'è un ritmo chiaro non inventa un valore.
- SYNC allinea tempo e battute fino al 20% di differenza, anche fra tempi doppi; oltre, lascia il brano com'è. Se un brano con molto levare si aggancia a mezza battuta, si corregge con GRID.
- Tap tempo, sincronizzazione di tempo/fase e correzione manuale del beatgrid: nella scheda GRID con BPM-/+ e GRID-/+; su PC anche Ctrl+frecce (su/giù BPM, sinistra/destra fase). BPM si regola a passi di 0,1 e la fase a 1/16 di beat.
- Un brano caricato mentre l'altro suona aspetta PLAY; se non suona niente parte subito.
- L'anteprima in cuffia si sente anche con il volume del canale a zero.
- Cue, hot cue e correzioni BPM/beatgrid vengono salvati per percorso nel database `library.tsv` e ripristinati al prossimo caricamento.
- Otto effetti per **ciascun canale A/B**: delay, passa-basso, passa-alto, drive, bitcrush, tremolo, flanger e riverbero. Drive/crush/tremolo/flanger/riverbero/delay sono combinabili; i due tipi di filtro sono alternativi. I pulsanti sotto ciascun piatto mostrano e controllano il proprio canale, senza cambiare involontariamente l'altro.
- Dry/wet e bypass separati per A/B; reset individuale. Scheda FX: selezione A/B, feedback, tempo delay 40–950 ms e TAGLIO, la frequenza degli effetti passa-basso e passa-alto. EQ centrale: il titolo indica il deck e permette di cambiarlo con un clic.
- **Scratch con mouse, touch e stick analogici**: tieni premuto/defletti e muovi il controllo associato al piatto in senso orario o antiorario; stick sinistro controlla A, destro B, il centro rilascia il disco. Il playhead segue il movimento anche al contrario. Il mapping stick è aggiunto ma va ancora provato sulla Vita reale.
- Otto campioni globali di 2 secondi, indipendenti dal brano sorgente dopo la cattura. Un tocco lo fa partire, un altro lo ferma.
- Automix: prepara il brano seguente con almeno un minuto di anticipo, poi negli ultimi 16 beat lo fa entrare a tempo. Dopo la dissolvenza il brano torna piano alla sua velocità. Se i tempi distano più del 12% fa una dissolvenza di 6 secondi a velocità naturale. Segue l'ordine della coda e in fondo ricomincia. Se i dischi sono fermi parte da solo; se la coda è vuota usa i brani della cartella di quello che suona.
- Coda: una scaletta di al massimo 256 brani, da riordinare, che si ritrova riaccendendo. Il triangolino verde segna il prossimo brano.
- **Registrare la serata**: REC salva il mix come lo sente il pubblico, e accanto un file di testo con l'ora e il titolo di ogni brano suonato (entra in scaletta chi si sente per almeno otto secondi). Su Vita e PC in MP3 a 192 kbit, circa 86 MB all'ora, un file solo per tutta la serata; su PSP in WAV, circa 600 MB all'ora, diviso ogni 3 ore e 20. Mentre registra si leggono tempo, spazio rimasto e numero di brani. Il file viene messo al sicuro ogni 5 secondi; quando lo spazio finisce la registrazione si chiude da sola, salvata. I file stanno in `ux0:data/vitadj/recordings` (Vita), `ms0:/PSP/GAME/VitaDJ/recordings` (PSP) e `recordings/` (PC, dove l'MP3 richiede libmp3lame, altrimenti WAV).
- Configurazione: schermo intero, registrazione, salvataggio e ripristino mixer. Impostazioni in `vitadj-settings.txt`.
- Split cue: CUE A o CUE B instrada il master mono sul canale sinistro del jack stereo e l'anteprima mono del deck scelto sul destro. Nella scheda CUFFIA puoi regolare livello cuffie e bilanciamento cue/master; su PC usa `[ / ]` per il livello e `; / '` per il blend. Con normali cuffie senti i due segnali separati tra le orecchie; per collegare separatamente master e cuffie serve un cavo sdoppiatore stereo→2 mono e un ingresso/amplificatore per ciascun ramo. La registrazione continua a catturare il master stereo, senza il cue.
- La Vita offre un jack stereo, quindi questo split cue è un compromesso a due canali e non una seconda uscita fisica dedicata.

## Comandi

F1 mostra la guida nell'app. Il mouse agisce su pulsanti, waveform e fader; la rotella modifica il pitch del deck attivo.

| Comando | Azione |
|---|---|
| L / clic sul titolo | Selettore dei brani del PC |
| B | Elenco della cartella `music/` o della cartella indicata all'avvio |
| TAB | Cambia deck |
| Spazio / S | Play-pausa / stop |
| C / Shift+C | Da fermo fissa il punto CUE, mentre suona ci torna / lo fissa sempre |
| M | Cambia modalità dei pad |
| 1–8 | Attiva pad della modalità corrente |
| Shift+1–8 | Cancella hot cue/campione (poi il pad è libero per uno nuovo); in PAD FX azzera gli effetti del deck |
| O / , / . | Loop sì-no / lunghezza dimezzata / raddoppiata |
| K / E / N | Bassi via / uscita con eco / key lock del deck attivo |
| Frecce sinistra/destra | Salto di 4 beat |
| Frecce su/giù | Pitch ±1% |
| Y / T | Sync / tap tempo |
| R / A | Registra la serata / automix |
| F1, poi I | Aiuto, poi About (su Vita e PSP: SELECT, poi triangolo) |
| P / F / V | Configurazione / schermo intero / scheda CUFFIA |
| Esc | Chiude pannello; dalla console principale esce |

### Tasti su Vita

| Tasto | Azione |
|---|---|
| Croce | Play / pausa |
| Cerchio | CUE (non chiude il programma: si esce dal tasto PS) |
| Quadrato | SYNC |
| Triangolo | Scegli il brano |
| L / R | Deck A / deck B |
| Su, giù / sinistra, destra | Pitch ±1% / salto di 4 beat |
| START | Apre e chiude i pad |
| SELECT | Aiuto; tenuto premuto, un tocco su CUE lo riscrive e su un pad lo cancella |
| SELECT + croce | Loop sì-no |
| SELECT + sinistra, destra | Loop lungo la metà / il doppio |
| SELECT + quadrato / triangolo | Bassi via / uscita con eco |
| Levette | Scratch sui due piatti (Vita) |
| SELECT + L / R | CUE A / CUE B: anteprima in cuffia |

### Tasti su PSP

La PSP non ha il touch: un comando è sempre evidenziato in giallo.

| Tasto | Azione |
|---|---|
| Frecce | Passano al comando vicino |
| X | Preme il comando; su fader e filtri si tiene premuto e si muove con le frecce |
| START | Play / pausa |
| Cerchio / quadrato / triangolo | CUE / SYNC / scegli il brano |
| L / R | Deck A / deck B |
| R + sinistra, destra / su, giù | Crossfader / volume del deck attivo |
| L + sinistra, destra / su, giù | Filtro / pitch del deck attivo |
| SELECT | Aiuto |
| SELECT + START | Apre e chiude i pad |
| SELECT + su, giù | Salto di 4 battute |
| SELECT + X | Loop; su un pad cancella il cue o il campione |
| SELECT + sinistra, destra | Loop lungo la metà / il doppio |
| SELECT + quadrato / triangolo | Bassi via / uscita con eco |
| SELECT + L / R | CUE A / CUE B: anteprima in cuffia |
| Levetta | Scratch del deck attivo, ruotandola |
| Quadrato durante lo scratch | Taglia il suono finché resta premuto |

Crossfader, filtro, pitch ed equalizzatore si fermano un attimo sul centro: per passare oltre si ripreme la freccia.

### Controller PS4 (facoltativo)

Con un DualShock 4 la Vita resta appoggiata come schermo e si mixa dal controller. Su una Vita modificata serve il plugin [ds4vita](https://github.com/xerpi/ds4vita); su PlayStation TV e PC si collega senza aggiungere niente. Senza controller non cambia nulla. I tasti sono quelli della tabella sopra (SHARE è SELECT, OPTIONS è START), più questi:

| Tasto | Azione |
|---|---|
| L2 / R2 | Filtro del deck attivo: L2 toglie gli alti, R2 i bassi, quanto più si preme. Lasciando torna dov'era |
| SHARE + L2 / R2 | Crossfader verso A / verso B, più veloce se si preme di più |
| Touchpad | Su Vita, con ds4vita, vale come lo schermo touch |
| Luce | Verde quando i tasti comandano il deck A, arancio per il B |

Si può collegare e scollegare a programma aperto. Provato con un controller simulato: su un DualShock 4 vero è ancora da provare.

Toccando la percentuale sotto il pitch si torna a zero. Nel selettore, croce/destra entra in una cartella o carica il brano selezionato, quadrato aggiunge il brano selezionato alla coda, START aggiunge tutti quelli della cartella (non le sottocartelle), triangolo apre la coda, L/R saltano una pagina, su/giù sposta la selezione (su Vita e PSP tenendo premuto si scorre), cerchio/sinistra torna alla cartella precedente (alla radice chiude il selettore). Sul PC: `Q` aggiunge il brano, `A` tutta la cartella, `C` apre la coda.

Nella coda: croce carica il brano sul deck attivo, quadrato lo toglie, L/R lo spostano su e giù, START premuto due volte svuota tutto, triangolo o cerchio tornano ai brani. Sul PC: `Invio`, `Canc`, `PagSu`/`PagGiù`, `X` due volte, `C`. Sulla Vita si può anche toccare. I brani caricati a mano non entrano nella coda da soli.

Il browser mostra le memorie effettivamente montate: su Vita `ux0:`, `uma0:`, `imc0:`, `xmc0:` e `ur0:`, senza le partizioni di sistema; su PSP `ms0:`/`ef0:`. Il percorso ricordato resta distinto per deck e viene ripristinato al riavvio.

## PSP e PS Vita

La versione 0.4 è stata collaudata su una PS Vita vera il 1° gennaio 2027: 264 controlli sui tasti dello schermo, tasti fisici e touch simulati dalla console, e un mix registrato con tutte le funzioni. Quella PSP gira nell'emulatore PPSSPP, ma non è ancora stata provata su una PSP vera.

| Sulla Vita vera | Immagini al secondo | Motore audio, punta massima | Buchi nell'audio |
|---|---|---|---|
| Due brani a tempo | 60 | 14% | 0 |
| Tutti gli effetti, key lock, bassi, filtro, 8 campioni e registrazione insieme | 59 | 51% | 0 |

Un MP3 di tre minuti e mezzo è pronto in circa 10 secondi, mentre l'altro brano continua a suonare.

 Servono gli SDK con SDL2, SDL2_ttf, libmpg123 e dipendenze. Configurazioni basate sugli esempi ufficiali SDL2:

```sh
# SDL2_TTF_DIR serve solo se SDL2_ttf non è nel VitaSDK
cmake -S . -B build-vita -DVITA=ON -DCMAKE_TOOLCHAIN_FILE="$VITASDK/share/vita.toolchain.cmake" -DSDL2_TTF_DIR=/cartella/con/include-e-lib
cmake --build build-vita
cmake -S . -B build-psp -DPSP=ON -DCMAKE_TOOLCHAIN_FILE="$PSPDEV/psp/share/pspdev.cmake"
cmake --build build-psp
```

Vita: assets nel VPK, brani rilevati nella cartella scelta dal browser oppure in `ux0:/data/vitadj/music/`. PSP: EBOOT.PBP e `assets/` nella stessa cartella `PSP/GAME/VitaDJ/`, MP3 in `ms0:/MUSIC/`. Elenco per cartella, massimo 256 elementi visibili.

Su Vita (960×544) e PSP (480×272) il rendering riempie il 16:9 e le copertine dei dischi mantengono la forma circolare; sulle console la finestra parte a schermo intero senza barra del titolo. Su PSP il decoder analizza l'MP3 senza conservarne tutto il PCM e la riproduzione usa una cache circolare di sei secondi per deck (due e mezzo già suonati, per loop e scratch), alimentata da thread separati; seek e scratch riposizionano il decoder. La memoria PCM non cresce con la durata della traccia. L'analisi iniziale legge comunque l'intero MP3 per durata, waveform e BPM, quindi i tempi dipendono dalla velocità della PSP e della memory stick. Il test automatico PSP simula la cache e il seek; nell'emulatore, a 333 MHz, il motore audio usa circa il 15% del tempo con due brani e il 29% con filtro e 8 effetti, ma i tempi di una PSP vera possono essere diversi e vanno misurati. La lettura della musica ha la precedenza su schermo e caricamenti: caricando un brano mentre due suonano non manca nessun campione. Un MP3 di tre minuti e mezzo si carica in circa 20 secondi, circa 35 se l'altro deck suona. Su PC il limite è 512 MiB per deck e su Vita 88 MiB; il VPK chiede alla console la memoria estesa e il programma la velocità massima. Il selettore nativo Linux usa zenity; sulle console c'è il browser delle memorie. Le registrazioni vanno in `ux0:/data/vitadj/recordings` su Vita e in `ms0:/PSP/GAME/VitaDJ/recordings` su PSP.

## Verifiche

```sh
python3 tests/run.py
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy ./build/vitadj --smoke
```

`tests/dj_test.c` simula una serata: sei brani con BPM e battute noti, mix a mano e automix, anche con un caricamento lento come sulla Vita. Un altro controllo verifica che nessun tasto ne copra un altro.

I test girano in parallelo. `tests/features_test.c` legge la stessa nota in ogni formato e misura limitatore, key lock, bassi, filtro ed eco; `tests/buttons_test.c` preme ogni tasto della vista Vita.

I test generano MP3 percussivi/stereo/mono e verificano BPM, audio, pausa, crossfader, pitch, ricerca, loop, EQ, campioni dopo sostituzione del brano, clipping, registrazione WAV e fine brano. Verificano anche ogni effetto su entrambi i canali, combinazioni, dry/wet, bypass, scratch avanti/indietro, arresto e ripresa. I test di geometria controllano che la puntina rimanga nei solchi durante tutta la riproduzione. I test dei controlli coprono multitouch indipendente A/B, parametri di canale, rilascio e coordinate touch nel layout widescreen. Test del selettore con percorsi Unicode, spazi, apostrofi, annullamento ed errore. Il motore è testato con AddressSanitizer e UndefinedBehaviorSanitizer; LeakSanitizer è disattivato perché l'ambiente di esecuzione non lo supporta. Richiede FFmpeg per generare i file di test. Lo smoke test verifica l'animazione e salva `build/preview.bmp`.

Per rigenerare gli asset: `python3 tools/extract_assets.py` (Pillow). Licenza font DejaVu in `assets/font-license.txt`.

Riferimenti: [VitaSDK SDL2 sample](https://github.com/vitasdk/samples/tree/master/sdl2/redrectangle), [SDL2 PSP](https://wiki.libsdl.org/SDL2/README-psp), [mpg123 API](https://www.mpg123.org/api/), [SDL audio locking](https://wiki.libsdl.org/SDL2/SDL_LockAudioDevice), [coordinate touch nel renderer SDL2](https://github.com/libsdl-org/SDL/blob/SDL2/src/render/SDL_render.c).

## Licenza

Codice sotto [GNU GPL 3](LICENSE). Il carattere DejaVu in `assets/font.ttf` ha la sua licenza, in `assets/font-license.txt`.
