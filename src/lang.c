#include "lang.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* Colonne: italiano, inglese, spagnolo, francese, tedesco, portoghese. I segni %d, %s... devono restare uguali. */
static const char *const words[][LANGS]={
 /* tasti dello schermo */
 {"CARICA BRANO","LOAD TRACK","CARGAR TEMA","CHARGER UN TITRE","TITEL LADEN","CARREGAR FAIXA"},
 {"INSERIMENTO DISCO","INSERTING DISC","PONIENDO EL DISCO","POSE DU DISQUE","PLATTE WIRD AUFGELEGT","COLOCANDO O DISCO"},
 {"CARICAMENTO %d%%","LOADING %d%%","CARGANDO %d%%","CHARGEMENT %d%%","LÄDT %d%%","CARREGANDO %d%%"},
 {"CUFFIA","PHONES","CASCOS","CASQUE","KOPFH.","FONES"},
 {"CUF","PHN","CAS","CAS","KPH","FON"},
 {"CUFF","PHON","CASC","CASQ","KOPF","FONE"},
 {"BASSI A","BASS A","BAJOS A","BASSES A","BASS A","GRAVES A"},
 {"BASSI B","BASS B","BAJOS B","BASSES B","BASS B","GRAVES B"},
 {"FILTRO","FILTER","FILTRO","FILTRE","FILTER","FILTRO"},
 {"TEMPO","TIME","TIEMPO","TEMPS","ZEIT","TEMPO"},
 {"TAGLIO","CUTOFF","CORTE","COUPURE","CUTOFF","CORTE"},
 {"TAGLIO PASS %+.0f%%","CUTOFF %+.0f%%","CORTE %+.0f%%","COUPURE %+.0f%%","CUTOFF %+.0f%%","CORTE %+.0f%%"},
 {"CHIUDI PAD","CLOSE PADS","CERRAR PADS","FERMER LES PADS","PADS SCHLIESSEN","FECHAR PADS"},
 {"APRI PAD","OPEN PADS","ABRIR PADS","OUVRIR LES PADS","PADS ÖFFNEN","ABRIR PADS"},
 {"CAMBIA DECK: %c","SWITCH DECK: %c","CAMBIAR DECK: %c","CHANGER DECK : %c","DECK WECHSELN: %c","TROCAR DECK: %c"},
 {"SCEGLI BRANO","CHOOSE TRACK","ELEGIR TEMA","CHOISIR TITRE","TITEL WÄHLEN","ESCOLHER FAIXA"},
 {"VOLUME CUFFIA %.0f%%","PHONES VOLUME %.0f%%","VOLUMEN CASCOS %.0f%%","VOLUME CASQUE %.0f%%","KOPFHÖRER %.0f%%","VOLUME FONES %.0f%%"},
 {"CUFFIA A / B in basso","PHONES A / B below","CASCOS A / B abajo","CASQUE A / B en bas","KOPFH. A / B unten","FONES A / B abaixo"},
 {"BRANO / L","TRACK / L","TEMA / L","TITRE / L","TITEL / L","FAIXA / L"},
 {"CUFFIA A","PHONES A","CASCOS A","CASQUE A","KOPFH. A","FONES A"},
 {"CUFFIA B","PHONES B","CASCOS B","CASQUE B","KOPFH. B","FONES B"},
 {"AIUTO / F1","HELP / F1","AYUDA / F1","AIDE / F1","HILFE / F1","AJUDA / F1"},
 {"DECK %c ATTIVO","DECK %c ACTIVE","DECK %c ACTIVO","DECK %c ACTIF","DECK %c AKTIV","DECK %c ATIVO"},
 {"Automix attivo","Automix on","Automix activo","Automix actif","Automix aktiv","Automix ativo"},
 {"Pronto","Ready","Listo","Prêt","Bereit","Pronto"},
 {"TAB deck   SPAZIO play   C cue   Y sync","TAB deck   SPACE play   C cue   Y sync","TAB deck   ESPACIO play   C cue   Y sync","TAB deck   ESPACE play   C cue   Y sync","TAB Deck   LEERTASTE Play   C Cue   Y Sync","TAB deck   ESPAÇO play   C cue   Y sync"},
 {"F1 tutti i comandi","F1 all controls","F1 todos los controles","F1 toutes les commandes","F1 alle Befehle","F1 todos os comandos"},
 /* elenco dei brani */
 {"SCEGLI IL BRANO - DECK A","CHOOSE A TRACK - DECK A","ELIGE EL TEMA - DECK A","CHOISIS LE TITRE - DECK A","TITEL WÄHLEN - DECK A","ESCOLHA A FAIXA - DECK A"},
 {"SCEGLI IL BRANO - DECK B","CHOOSE A TRACK - DECK B","ELIGE EL TEMA - DECK B","CHOISIS LE TITRE - DECK B","TITEL WÄHLEN - DECK B","ESCOLHA A FAIXA - DECK B"},
 {"CODA - BRANI: %d","QUEUE - TRACKS: %d","COLA - TEMAS: %d","FILE - TITRES : %d","LISTE - TITEL: %d","FILA - FAIXAS: %d"},
 {"%s CODA (%d)","%s QUEUE (%d)","%s COLA (%d)","%s FILE (%d)","%s LISTE (%d)","%s FILA (%d)"},
 {"BRANI","TRACKS","TEMAS","TITRES","TITEL","FAIXAS"},
 {"AUTO suona la coda, un disco dopo l'altro","AUTO plays the queue, one deck after the other","AUTO toca la cola, un disco tras otro","AUTO joue la file, un disque après l'autre","AUTO spielt die Liste, ein Deck nach dem anderen","AUTO toca a fila, um disco após o outro"},
 {"La coda e' vuota","The queue is empty","La cola está vacía","La file est vide","Die Liste ist leer","A fila está vazia"},
 {"CARICA","LOAD","CARGAR","CHARGER","LADEN","CARREGAR"},
 {"APRI","OPEN","ABRIR","OUVRIR","ÖFFNEN","ABRIR"},
 {"IN CODA","TO QUEUE","A LA COLA","EN FILE","IN DIE LISTE","PÔR NA FILA"},
 {"TUTTI","ALL","TODOS","TOUS","ALLE","TODAS"},
 {"INDIETRO","BACK","ATRÁS","RETOUR","ZURÜCK","VOLTAR"},
 {"TOGLI","REMOVE","QUITAR","ENLEVER","WEG","TIRAR"},
 {"SU","UP","SUBIR","MONTER","HOCH","SUBIR"},
 {"GIU'","DOWN","BAJAR","DESCENDRE","RUNTER","DESCER"},
 {"SVUOTA","CLEAR","VACIAR","VIDER","LEEREN","ESVAZIAR"},
 {"SICURO?","SURE?","¿SEGURO?","SÛR ?","SICHER?","CERTEZA?"},
 {"INVIO","ENTER","INTRO","ENTRÉE","ENTER","ENTER"},
 {"CANC","DEL","SUPR","SUPPR","ENTF","DEL"},
 {"Aggiunti alla coda: %d","Added to the queue: %d","Añadidos a la cola: %d","Ajoutés à la file : %d","Zur Liste hinzugefügt: %d","Adicionadas à fila: %d"},
 {"Il brano e' gia' in coda","The track is already in the queue","El tema ya está en la cola","Le titre est déjà dans la file","Der Titel ist schon in der Liste","A faixa já está na fila"},
 {"MEMORIE DISPONIBILI","AVAILABLE STORAGE","MEMORIAS DISPONIBLES","MÉMOIRES DISPONIBLES","VERFÜGBARE SPEICHER","MEMÓRIAS DISPONÍVEIS"},
 {"Vita DJ - Carica un brano","Vita DJ - Load a track","Vita DJ - Cargar un tema","Vita DJ - Charger un titre","Vita DJ - Titel laden","Vita DJ - Carregar uma faixa"},
 /* righe in basso */
 {"CROCE play   CERCHIO cue   QUADRATO sync   TRIANGOLO brano","CROSS play   CIRCLE cue   SQUARE sync   TRIANGLE track","CRUZ play   CÍRCULO cue   CUADRADO sync   TRIÁNGULO tema","CROIX play   ROND cue   CARRÉ sync   TRIANGLE titre","KREUZ Play   KREIS Cue   QUADRAT Sync   DREIECK Titel","CRUZ play   CÍRCULO cue   QUADRADO sync   TRIÂNGULO faixa"},
 {"START play   CERCHIO cue   QUADRATO sync   TRIANGOLO brano","START play   CIRCLE cue   SQUARE sync   TRIANGLE track","START play   CÍRCULO cue   CUADRADO sync   TRIÁNGULO tema","START play   ROND cue   CARRÉ sync   TRIANGLE titre","START Play   KREIS Cue   QUADRAT Sync   DREIECK Titel","START play   CÍRCULO cue   QUADRADO sync   TRIÂNGULO faixa"},
 {"L deck A   R deck B   START apre i pad   SELECT aiuto   SELECT + tasto: altri comandi","L deck A   R deck B   START opens pads   SELECT help   SELECT + button: more controls","L deck A   R deck B   START abre los pads   SELECT ayuda   SELECT + botón: más controles","L deck A   R deck B   START ouvre les pads   SELECT aide   SELECT + touche : autres","L Deck A   R Deck B   START öffnet Pads   SELECT Hilfe   SELECT + Taste: weitere Befehle","L deck A   R deck B   START abre os pads   SELECT ajuda   SELECT + botão: mais comandos"},
 {"FRECCE scegli   X premi   L+frecce filtro/pitch   R+frecce cross/volume   SELECT aiuto","ARROWS choose   X press   L+arrows filter/pitch   R+arrows cross/volume   SELECT help","FLECHAS elige   X pulsa   L+flechas filtro/pitch   R+flechas cross/volumen   SELECT ayuda","FLÈCHES choisir   X valider   L+flèches filtre/pitch   R+flèches cross/volume   SELECT aide","PFEILE wählen   X drücken   L+Pfeile Filter/Pitch   R+Pfeile Cross/Volume   SELECT Hilfe","SETAS escolhe   X aperta   L+setas filtro/pitch   R+setas cross/volume   SELECT ajuda"},
 /* guida Vita */
 {"Versione %s","Version %s","Versión %s","Version %s","Version %s","Versão %s"},
 {"Console da DJ per PC, PS Vita e PSP","DJ console for PC, PS Vita and PSP","Consola de DJ para PC, PS Vita y PSP","Console DJ pour PC, PS Vita et PSP","DJ-Konsole für PC, PS Vita und PSP","Console de DJ para PC, PS Vita e PSP"},
 {"Realizzato da Stefano Basile","Made by Stefano Basile","Creado por Stefano Basile","Réalisé par Stefano Basile","Entwickelt von Stefano Basile","Criado por Stefano Basile"},
 {"Scopri i nostri prodotti:","Discover our products:","Descubre nuestros productos:","Découvrez nos produits :","Entdecke unsere Produkte:","Conheça os nossos produtos:"},
 {"△ COMANDI","△ CONTROLS","△ CONTROLES","△ COMMANDES","△ BEFEHLE","△ COMANDOS"},
 {"I  COMANDI","I  CONTROLS","I  CONTROLES","I  COMMANDES","I  BEFEHLE","I  COMANDOS"},
 {"VITA DJ - COMANDI","VITA DJ - CONTROLS","VITA DJ - CONTROLES","VITA DJ - COMMANDES","VITA DJ - BEFEHLE","VITA DJ - COMANDOS"},
 {"CROCE play/pausa   CERCHIO cue   QUADRATO sync   TRIANGOLO brano","CROSS play/pause   CIRCLE cue   SQUARE sync   TRIANGLE track","CRUZ play/pausa   CÍRCULO cue   CUADRADO sync   TRIÁNGULO tema","CROIX play/pause   ROND cue   CARRÉ sync   TRIANGLE titre","KREUZ Play/Pause   KREIS Cue   QUADRAT Sync   DREIECK Titel","CRUZ play/pausa   CÍRCULO cue   QUADRADO sync   TRIÂNGULO faixa"},
 {"L deck A   R deck B   START apre e chiude i pad","L deck A   R deck B   START opens and closes the pads","L deck A   R deck B   START abre y cierra los pads","L deck A   R deck B   START ouvre et ferme les pads","L Deck A   R Deck B   START öffnet und schließt die Pads","L deck A   R deck B   START abre e fecha os pads"},
 {"Croce direzionale: su/giu pitch, sinistra/destra salto di 4 battute","D-pad: up/down pitch, left/right jump 4 beats","Cruceta: arriba/abajo pitch, izquierda/derecha salto de 4 tiempos","Croix directionnelle : haut/bas pitch, gauche/droite saut de 4 temps","Steuerkreuz: auf/ab Pitch, links/rechts Sprung um 4 Beats","Direcional: cima/baixo pitch, esquerda/direita salto de 4 batidas"},
 {"CUE: da fermo fissa il punto, mentre suona ci torna","CUE: when stopped sets the point, while playing returns to it","CUE: parado fija el punto, sonando vuelve a él","CUE : à l'arrêt fixe le point, en lecture y revient","CUE: im Stand setzt den Punkt, beim Abspielen springt es zurück","CUE: parado marca o ponto, tocando volta a ele"},
 {"SELECT + QUADRATO bassi, TRIANGOLO eco, CROCE loop, sx/dx lunghezza loop","SELECT + SQUARE bass, TRIANGLE echo, CROSS loop, left/right loop length","SELECT + CUADRADO bajos, TRIÁNGULO eco, CRUZ loop, izq/der duración loop","SELECT + CARRÉ basses, TRIANGLE écho, CROIX boucle, g/d longueur","SELECT + QUADRAT Bass, DREIECK Echo, KREUZ Loop, li/re Loop-Länge","SELECT + QUADRADO graves, TRIÂNGULO eco, CRUZ loop, esq/dir duração"},
 {"SELECT + tocco su un pad: cancella il cue o il campione","SELECT + touch a pad: clears the cue or sample","SELECT + tocar un pad: borra el cue o la muestra","SELECT + toucher un pad : efface le cue ou l'échantillon","SELECT + Pad berühren: löscht Cue oder Sample","SELECT + tocar num pad: apaga o cue ou a amostra"},
 {"Scratch: gira il disco col dito, o usa le due levette","Scratch: spin the record with a finger, or use the two sticks","Scratch: gira el disco con el dedo o usa los dos sticks","Scratch : tourne le disque du doigt, ou utilise les deux sticks","Scratch: Platte mit dem Finger drehen oder beide Sticks nutzen","Scratch: gire o disco com o dedo ou use os dois analógicos"},
 {"LIVE: loop, bassi, uscita con eco e filtro dei due deck","LIVE: loop, bass, echo out and filter for both decks","LIVE: loop, bajos, salida con eco y filtro de los dos decks","LIVE : boucle, basses, sortie en écho et filtre des deux decks","LIVE: Loop, Bass, Echo-Ausstieg und Filter beider Decks","LIVE: loop, graves, saída com eco e filtro dos dois decks"},
 {"GRID: corregge tempo e battute. KEY LOCK blocca la tonalita'","GRID: corrects tempo and beats. KEY LOCK keeps the key","GRID: corrige tempo y compás. KEY LOCK bloquea la tonalidad","GRID : corrige tempo et temps. KEY LOCK garde la tonalité","GRID: korrigiert Tempo und Beats. KEY LOCK hält die Tonart","GRID: corrige tempo e batidas. KEY LOCK mantém o tom"},
 {"Tocca la percentuale sotto il pitch per riportarlo a zero","Touch the percentage under the pitch to reset it to zero","Toca el porcentaje bajo el pitch para ponerlo a cero","Touche le pourcentage sous le pitch pour le remettre à zéro","Prozentzahl unter dem Pitch berühren: zurück auf null","Toque na porcentagem sob o pitch para zerar"},
 {"CUE A / CUE B, o SELECT + L/R: master a sinistra, cuffia a destra","CUE A / CUE B, or SELECT + L/R: master left, phones right","CUE A / CUE B, o SELECT + L/R: master izquierda, cascos derecha","CUE A / CUE B, ou SELECT + L/R : master à gauche, casque à droite","CUE A / CUE B oder SELECT + L/R: Master links, Kopfhörer rechts","CUE A / CUE B, ou SELECT + L/R: master à esquerda, fones à direita"},
 {"Controller PS4: L2/R2 filtro del deck, con SHARE crossfader","PS4 controller: L2/R2 deck filter, with SHARE crossfader","Mando PS4: L2/R2 filtro del deck, con SHARE crossfader","Manette PS4 : L2/R2 filtre du deck, avec SHARE crossfader","PS4-Controller: L2/R2 Deck-Filter, mit SHARE Crossfader","Controle PS4: L2/R2 filtro do deck, com SHARE crossfader"},
 {"Per casse e cuffie separate serve uno sdoppiatore stereo","Separate speakers and phones need a stereo splitter cable","Para altavoces y cascos separados hace falta un divisor estéreo","Pour séparer enceintes et casque, il faut un doubleur stéréo","Für Boxen und Kopfhörer getrennt: Stereo-Splitterkabel nötig","Para caixas e fones separados é preciso um divisor estéreo"},
 {"I mix registrati vanno in data/vitadj/recordings","Recorded mixes go to data/vitadj/recordings","Las mezclas grabadas van a data/vitadj/recordings","Les mix enregistrés vont dans data/vitadj/recordings","Aufnahmen landen in data/vitadj/recordings","As mixagens gravadas vão para data/vitadj/recordings"},
 /* guida PSP */
 {"FRECCE: scegli il comando   X: premi","ARROWS: choose the control   X: press","FLECHAS: elige el control   X: pulsa","FLÈCHES : choisir la commande   X : valider","PFEILE: Befehl wählen   X: drücken","SETAS: escolha o comando   X: aperte"},
 {"Fader e filtri: tieni X e muovi con le frecce","Faders and filters: hold X and move with the arrows","Faders y filtros: mantén X y mueve con las flechas","Faders et filtres : maintiens X et bouge avec les flèches","Fader und Filter: X halten und mit den Pfeilen bewegen","Faders e filtros: segure X e mova com as setas"},
 {"START play/pausa   CERCHIO cue   QUADRATO sync   TRIANGOLO brano","START play/pause   CIRCLE cue   SQUARE sync   TRIANGLE track","START play/pausa   CÍRCULO cue   CUADRADO sync   TRIÁNGULO tema","START play/pause   ROND cue   CARRÉ sync   TRIANGLE titre","START Play/Pause   KREIS Cue   QUADRAT Sync   DREIECK Titel","START play/pausa   CÍRCULO cue   QUADRADO sync   TRIÂNGULO faixa"},
 {"L: deck A   R: deck B","L: deck A   R: deck B","L: deck A   R: deck B","L : deck A   R : deck B","L: Deck A   R: Deck B","L: deck A   R: deck B"},
 {"R + sinistra/destra: crossfader   R + su/giu: volume","R + left/right: crossfader   R + up/down: volume","R + izquierda/derecha: crossfader   R + arriba/abajo: volumen","R + gauche/droite : crossfader   R + haut/bas : volume","R + links/rechts: Crossfader   R + auf/ab: Lautstärke","R + esquerda/direita: crossfader   R + cima/baixo: volume"},
 {"L + sinistra/destra: filtro   L + su/giu: pitch","L + left/right: filter   L + up/down: pitch","L + izquierda/derecha: filtro   L + arriba/abajo: pitch","L + gauche/droite : filtre   L + haut/bas : pitch","L + links/rechts: Filter   L + auf/ab: Pitch","L + esquerda/direita: filtro   L + cima/baixo: pitch"},
 {"SELECT + QUADRATO bassi, TRIANGOLO eco, X loop, sx/dx lunghezza","SELECT + SQUARE bass, TRIANGLE echo, X loop, left/right length","SELECT + CUADRADO bajos, TRIÁNGULO eco, X loop, izq/der duración","SELECT + CARRÉ basses, TRIANGLE écho, X boucle, g/d longueur","SELECT + QUADRAT Bass, DREIECK Echo, X Loop, li/re Länge","SELECT + QUADRADO graves, TRIÂNGULO eco, X loop, esq/dir duração"},
 {"SELECT + su/giu: salto di 4 battute   SELECT + START: apre i pad","SELECT + up/down: jump 4 beats   SELECT + START: opens the pads","SELECT + arriba/abajo: salto de 4 tiempos   SELECT + START: pads","SELECT + haut/bas : saut de 4 temps   SELECT + START : pads","SELECT + auf/ab: Sprung um 4 Beats   SELECT + START: Pads","SELECT + cima/baixo: salto de 4 batidas   SELECT + START: pads"},
 {"SELECT + X su un pad: cancella il cue o il campione","SELECT + X on a pad: clears the cue or sample","SELECT + X en un pad: borra el cue o la muestra","SELECT + X sur un pad : efface le cue ou l'échantillon","SELECT + X auf einem Pad: löscht Cue oder Sample","SELECT + X num pad: apaga o cue ou a amostra"},
 {"SELECT + L/R: cuffia su A o B","SELECT + L/R: phones on A or B","SELECT + L/R: cascos en A o B","SELECT + L/R : casque sur A ou B","SELECT + L/R: Kopfhörer auf A oder B","SELECT + L/R: fones em A ou B"},
 {"Levetta: scratch. Mentre scratchi, QUADRATO taglia il suono","Stick: scratch. While scratching, SQUARE cuts the sound","Stick: scratch. Durante el scratch, CUADRADO corta el sonido","Stick : scratch. Pendant le scratch, CARRÉ coupe le son","Stick: Scratch. Beim Scratchen schaltet QUADRAT den Ton stumm","Analógico: scratch. Durante o scratch, QUADRADO corta o som"},
 {"Solo MP3, nella cartella MUSIC della memory stick","MP3 only, in the MUSIC folder of the memory stick","Solo MP3, en la carpeta MUSIC de la memory stick","MP3 seulement, dans le dossier MUSIC de la memory stick","Nur MP3, im Ordner MUSIC auf dem Memory Stick","Só MP3, na pasta MUSIC do memory stick"},
 /* configurazione PC */
 {"CONFIGURAZIONE PC","PC SETTINGS","CONFIGURACIÓN PC","RÉGLAGES PC","PC-EINSTELLUNGEN","CONFIGURAÇÃO PC"},
 {"LINGUA: %s","LANGUAGE: %s","IDIOMA: %s","LANGUE : %s","SPRACHE: %s","IDIOMA: %s"},
 {"AUTOMATICA","AUTOMATIC","AUTOMÁTICO","AUTOMATIQUE","AUTOMATISCH","AUTOMÁTICO"},
 {"Audio: %s - stereo %d Hz - PCM float","Audio: %s - stereo %d Hz - PCM float","Audio: %s - estéreo %d Hz - PCM float","Audio : %s - stéréo %d Hz - PCM float","Audio: %s - Stereo %d Hz - PCM float","Áudio: %s - estéreo %d Hz - PCM float"},
 {"non disponibile","not available","no disponible","non disponible","nicht verfügbar","não disponível"},
 {"SCHERMO INTERO / F","FULL SCREEN / F","PANTALLA COMPLETA / F","PLEIN ÉCRAN / F","VOLLBILD / F","TELA CHEIA / F"},
 {"FERMA E SALVA REGISTRAZIONE","STOP AND SAVE RECORDING","PARAR Y GUARDAR LA GRABACIÓN","ARRÊTER ET ENREGISTRER LE FICHIER","AUFNAHME STOPPEN UND SPEICHERN","PARAR E SALVAR A GRAVAÇÃO"},
 {"REGISTRA IL MIX IN WAV","RECORD THE MIX TO WAV","GRABAR LA MEZCLA EN WAV","ENREGISTRER LE MIX EN WAV","MIX ALS WAV AUFNEHMEN","GRAVAR O MIX EM WAV"},
 {"SALVA VOLUMI, EQ E CROSSFADER","SAVE VOLUMES, EQ AND CROSSFADER","GUARDAR VOLÚMENES, EQ Y CROSSFADER","SAUVER VOLUMES, EQ ET CROSSFADER","LAUTSTÄRKEN, EQ UND CROSSFADER SPEICHERN","SALVAR VOLUMES, EQ E CROSSFADER"},
 {"RIPRISTINA MIXER","RESET MIXER","RESTABLECER MEZCLADOR","RÉINITIALISER LE MIXEUR","MIXER ZURÜCKSETZEN","RESTAURAR O MIXER"},
 {"Uscita audio: dispositivo predefinito del sistema.","Audio output: system default device.","Salida de audio: dispositivo predeterminado del sistema.","Sortie audio : périphérique par défaut du système.","Audioausgang: Standardgerät des Systems.","Saída de áudio: dispositivo padrão do sistema."},
 {"Clic fuori dal pannello o ESC per chiudere.","Click outside the panel or press ESC to close.","Clic fuera del panel o ESC para cerrar.","Clic hors du panneau ou ESC pour fermer.","Klick außerhalb oder ESC zum Schließen.","Clique fora do painel ou ESC para fechar."},
 /* guida PC */
 {"VITA DJ - COMANDI PC","VITA DJ - PC CONTROLS","VITA DJ - CONTROLES PC","VITA DJ - COMMANDES PC","VITA DJ - PC-BEFEHLE","VITA DJ - COMANDOS PC"},
 {"L / clic sul titolo: scegli il brano. B: elenco music/. V: cuffia.","L / click the title: choose a track. B: music/ list. V: phones.","L / clic en el título: elegir tema. B: lista music/. V: cascos.","L / clic sur le titre : choisir. B : liste music/. V : casque.","L / Klick auf den Titel: Titel wählen. B: Liste music/. V: Kopfhörer.","L / clique no título: escolher faixa. B: lista music/. V: fones."},
 {"TAB: cambia deck. Spazio: play/pausa. S: stop e torna a zero.","TAB: switch deck. Space: play/pause. S: stop and back to start.","TAB: cambiar deck. Espacio: play/pausa. S: parar y volver al inicio.","TAB : changer de deck. Espace : play/pause. S : stop et retour à zéro.","TAB: Deck wechseln. Leertaste: Play/Pause. S: Stopp und zum Anfang.","TAB: trocar deck. Espaço: play/pausa. S: parar e voltar ao início."},
 {"C / CUE: da fermo fissa il punto, mentre suona ci torna. SHIFT+C: fissa.","C / CUE: stopped sets the point, playing returns to it. SHIFT+C: set.","C / CUE: parado fija el punto, sonando vuelve a él. SHIFT+C: fija.","C / CUE : à l'arrêt fixe le point, en lecture y revient. SHIFT+C : fixe.","C / CUE: im Stand Punkt setzen, sonst dorthin zurück. SHIFT+C: setzen.","C / CUE: parado marca o ponto, tocando volta a ele. SHIFT+C: marca."},
 {"1-8: pad. SHIFT+pad: cancella cue/campione; in PAD FX azzera effetti.","1-8: pads. SHIFT+pad: clear cue/sample; in PAD FX reset effects.","1-8: pads. SHIFT+pad: borra cue/muestra; en PAD FX quita efectos.","1-8 : pads. SHIFT+pad : efface cue/échantillon ; PAD FX : remet à zéro.","1-8: Pads. SHIFT+Pad: Cue/Sample löschen; in PAD FX Effekte aus.","1-8: pads. SHIFT+pad: apaga cue/amostra; em PAD FX zera efeitos."},
 {"M / intestazioni colorate: Hot Cue, Pad FX, Beat Jump, Sampler.","M / coloured headers: Hot Cue, Pad FX, Beat Jump, Sampler.","M / cabeceras de color: Hot Cue, Pad FX, Beat Jump, Sampler.","M / en-têtes colorés : Hot Cue, Pad FX, Beat Jump, Sampler.","M / farbige Titel: Hot Cue, Pad FX, Beat Jump, Sampler.","M / títulos coloridos: Hot Cue, Pad FX, Beat Jump, Sampler."},
 {"O: loop a tempo, , e . lo dimezzano e raddoppiano. Frecce: salto 4 beat.","O: loop on the beat, , and . halve and double it. Arrows: jump 4 beats.","O: loop a tempo, , y . lo dividen y doblan. Flechas: salto 4 beats.","O : boucle calée, , et . la divisent et doublent. Flèches : saut 4 temps.","O: Loop im Takt, , und . halbieren/verdoppeln. Pfeile: 4 Beats springen.","O: loop no tempo, , e . dividem e dobram. Setas: salto de 4 batidas."},
 {"Y / SYNC: tempo/fase. T: tap tempo. Ctrl+frecce: correggi beatgrid.","Y / SYNC: tempo/phase. T: tap tempo. Ctrl+arrows: fix the beatgrid.","Y / SYNC: tempo/fase. T: tap tempo. Ctrl+flechas: corregir beatgrid.","Y / SYNC : tempo/phase. T : tap tempo. Ctrl+flèches : corriger la grille.","Y / SYNC: Tempo/Phase. T: Tap-Tempo. Strg+Pfeile: Beatgrid korrigieren.","Y / SYNC: tempo/fase. T: tap tempo. Ctrl+setas: corrigir beatgrid."},
 {"SU/GIU: pitch +/-1%. Trascina pitch, volumi, EQ e crossfader.","UP/DOWN: pitch +/-1%. Drag pitch, volumes, EQ and crossfader.","ARRIBA/ABAJO: pitch +/-1%. Arrastra pitch, volúmenes, EQ y crossfader.","HAUT/BAS : pitch +/-1%. Glisse pitch, volumes, EQ et crossfader.","AUF/AB: Pitch +/-1%. Pitch, Volumes, EQ und Crossfader ziehen.","CIMA/BAIXO: pitch +/-1%. Arraste pitch, volumes, EQ e crossfader."},
 {"Waveform: cerca nel brano. Trascina i piatti (mouse/touch): SCRATCH.","Waveform: seek in the track. Drag the platters (mouse/touch): SCRATCH.","Onda: busca en el tema. Arrastra los platos (ratón/táctil): SCRATCH.","Onde : chercher dans le titre. Glisse les platines (souris/tactile) : SCRATCH.","Wellenform: im Titel suchen. Plattenteller ziehen (Maus/Touch): SCRATCH.","Onda: procurar na faixa. Arraste os pratos (mouse/toque): SCRATCH."},
 {"Levette analogiche: SX controlla A, DX controlla B; centro = rilascio.","Analog sticks: LEFT controls A, RIGHT controls B; centre = release.","Sticks: IZQ controla A, DER controla B; centro = soltar.","Sticks : GAUCHE contrôle A, DROITE contrôle B ; centre = relâcher.","Analogsticks: LINKS steuert A, RECHTS steuert B; Mitte = loslassen.","Analógicos: ESQ controla A, DIR controla B; centro = soltar."},
 {"FX indipendenti A/B: delay, filtri, drive, crush, tremolo, flanger, reverb.","Separate A/B FX: delay, filters, drive, crush, tremolo, flanger, reverb.","FX independientes A/B: delay, filtros, drive, crush, trémolo, flanger, reverb.","FX indépendants A/B : delay, filtres, drive, crush, trémolo, flanger, reverb.","FX getrennt A/B: Delay, Filter, Drive, Crush, Tremolo, Flanger, Reverb.","FX independentes A/B: delay, filtros, drive, crush, tremolo, flanger, reverb."},
 {"R: registra WAV. A: automix a frase. P: config. F: schermo intero.","R: record WAV. A: automix by phrase. P: settings. F: full screen.","R: graba WAV. A: automix por frases. P: configuración. F: pantalla completa.","R : enregistre en WAV. A : automix par phrase. P : réglages. F : plein écran.","R: WAV aufnehmen. A: Automix nach Phrasen. P: Einstellungen. F: Vollbild.","R: grava WAV. A: automix por frase. P: configuração. F: tela cheia."},
 {"CUE A/B: master mono a sinistra, deck in cuffia mono a destra.","CUE A/B: mono master left, mono phones deck right.","CUE A/B: master mono a la izquierda, deck en cascos mono a la derecha.","CUE A/B : master mono à gauche, deck au casque mono à droite.","CUE A/B: Master mono links, Kopfhörer-Deck mono rechts.","CUE A/B: master mono à esquerda, deck nos fones mono à direita."},
 {"K: bassi via. E: uscita con eco. N: tonalita' bloccata. Filtro: scheda LIVE.","K: bass off. E: echo out. N: key lock. Filter: LIVE tab.","K: sin bajos. E: salida con eco. N: tonalidad fija. Filtro: pestaña LIVE.","K : sans basses. E : sortie en écho. N : tonalité fixe. Filtre : onglet LIVE.","K: Bass aus. E: Echo-Ausstieg. N: Tonart halten. Filter: Reiter LIVE.","K: sem graves. E: saída com eco. N: tom fixo. Filtro: aba LIVE."},
 {"La registrazione salva il master stereo, senza includere il cue.","The recording saves the stereo master, without the cue.","La grabación guarda el master estéreo, sin incluir el cue.","L'enregistrement garde le master stéréo, sans le cue.","Die Aufnahme speichert den Stereo-Master, ohne Cue.","A gravação salva o master estéreo, sem incluir o cue."},
 {"Controller: L2/R2 filtro del deck attivo, con SELECT/SHARE crossfader.","Controller: L2/R2 active deck filter, with SELECT/SHARE crossfader.","Mando: L2/R2 filtro del deck activo, con SELECT/SHARE crossfader.","Manette : L2/R2 filtre du deck actif, avec SELECT/SHARE crossfader.","Controller: L2/R2 Filter des aktiven Decks, mit SELECT/SHARE Crossfader.","Controle: L2/R2 filtro do deck ativo, com SELECT/SHARE crossfader."},
 /* messaggi */
 {"Coda piena: massimo 256 brani","Queue full: 256 tracks at most","Cola llena: máximo 256 temas","File pleine : 256 titres maximum","Liste voll: höchstens 256 Titel","Fila cheia: máximo de 256 faixas"},
 {"Brano aggiunto alla coda","Track added to the queue","Tema añadido a la cola","Titre ajouté à la file","Titel zur Liste hinzugefügt","Faixa adicionada à fila"},
 {"Cambio disco in corso","Changing the disc","Cambiando el disco","Changement de disque en cours","Platte wird gewechselt","Trocando o disco"},
 {"Scegli un file MP3","Choose an MP3 file","Elige un archivo MP3","Choisis un fichier MP3","Wähle eine MP3-Datei","Escolha um arquivo MP3"},
 {"Formati: MP3, WAV, AIFF, FLAC, OGG, OPUS","Formats: MP3, WAV, AIFF, FLAC, OGG, OPUS","Formatos: MP3, WAV, AIFF, FLAC, OGG, OPUS","Formats : MP3, WAV, AIFF, FLAC, OGG, OPUS","Formate: MP3, WAV, AIFF, FLAC, OGG, OPUS","Formatos: MP3, WAV, AIFF, FLAC, OGG, OPUS"},
 {"Memoria insufficiente","Not enough memory","Memoria insuficiente","Mémoire insuffisante","Nicht genug Speicher","Memória insuficiente"},
 {"Impossibile avviare il decoder","Cannot start the decoder","No se puede iniciar el decodificador","Impossible de lancer le décodeur","Decoder startet nicht","Não foi possível iniciar o decodificador"},
 {"Caricamento e analisi del brano...","Loading and analysing the track...","Cargando y analizando el tema...","Chargement et analyse du titre...","Titel wird geladen und analysiert...","Carregando e analisando a faixa..."},
 {"Punto CUE fissato qui","CUE point set here","Punto CUE fijado aquí","Point CUE fixé ici","CUE-Punkt hier gesetzt","Ponto CUE marcado aqui"},
 {"Tap tempo: BPM aggiornato","Tap tempo: BPM updated","Tap tempo: BPM actualizado","Tap tempo : BPM mis à jour","Tap-Tempo: BPM aktualisiert","Tap tempo: BPM atualizado"},
 {"Batti il tempo almeno due volte","Tap the beat at least twice","Marca el ritmo al menos dos veces","Tape le tempo au moins deux fois","Mindestens zweimal im Takt tippen","Marque o tempo pelo menos duas vezes"},
 {"Carica un brano per modificare il beatgrid","Load a track to edit the beatgrid","Carga un tema para editar el beatgrid","Charge un titre pour modifier la grille","Zum Ändern des Beatgrids Titel laden","Carregue uma faixa para editar o beatgrid"},
 {"Uscita con eco","Echo out","Salida con eco","Sortie en écho","Echo-Ausstieg","Saída com eco"},
 {"ECHO OUT: il brano deve suonare","ECHO OUT: the track must be playing","ECHO OUT: el tema debe estar sonando","ECHO OUT : le titre doit être en lecture","ECHO OUT: der Titel muss laufen","ECHO OUT: a faixa precisa estar tocando"},
 {"KEY LOCK: non disponibile sulla PSP","KEY LOCK: not available on PSP","KEY LOCK: no disponible en PSP","KEY LOCK : non disponible sur PSP","KEY LOCK: auf der PSP nicht verfügbar","KEY LOCK: não disponível no PSP"},
 {"Tonalita' bloccata: il pitch cambia solo la velocita'","Key locked: pitch changes only the speed","Tonalidad fija: el pitch cambia solo la velocidad","Tonalité fixe : le pitch ne change que la vitesse","Tonart fest: Pitch ändert nur das Tempo","Tom fixo: o pitch muda só a velocidade"},
 {"Tonalita' libera: segue il pitch","Key unlocked: it follows the pitch","Tonalidad libre: sigue al pitch","Tonalité libre : elle suit le pitch","Tonart frei: folgt dem Pitch","Tom livre: segue o pitch"},
 {"SYNC: tempo e battute allineati","SYNC: tempo and beats aligned","SYNC: tempo y compás alineados","SYNC : tempo et temps alignés","SYNC: Tempo und Beats angeglichen","SYNC: tempo e batidas alinhados"},
 {"SYNC: tempi troppo diversi, brano lasciato com'era","SYNC: tempos too different, track left as it was","SYNC: tempos muy distintos, tema sin cambios","SYNC : tempos trop différents, titre inchangé","SYNC: Tempi zu verschieden, Titel unverändert","SYNC: tempos muito diferentes, faixa sem mudança"},
 {"SYNC richiede due brani con BPM rilevabile","SYNC needs two tracks with a detectable BPM","SYNC necesita dos temas con BPM detectable","SYNC exige deux titres au BPM détectable","SYNC braucht zwei Titel mit erkennbaren BPM","SYNC precisa de duas faixas com BPM detectável"},
 {"Errore durante la registrazione","Recording error","Error durante la grabación","Erreur pendant l'enregistrement","Fehler bei der Aufnahme","Erro durante a gravação"},
 {"Registrazione WAV avviata","WAV recording started","Grabación WAV iniciada","Enregistrement WAV démarré","WAV-Aufnahme gestartet","Gravação WAV iniciada"},
 {"Campione di 2 secondi memorizzato","2-second sample stored","Muestra de 2 segundos guardada","Échantillon de 2 secondes mémorisé","2-Sekunden-Sample gespeichert","Amostra de 2 segundos guardada"},
 {"Impossibile salvare le impostazioni","Cannot save the settings","No se pueden guardar los ajustes","Impossible de sauver les réglages","Einstellungen nicht speicherbar","Não foi possível salvar as configurações"},
 {"Impostazioni salvate","Settings saved","Ajustes guardados","Réglages sauvés","Einstellungen gespeichert","Configurações salvas"},
 {"Split cue: master L / anteprima R","Split cue: master L / preview R","Split cue: master L / escucha previa R","Split cue : master L / préécoute R","Split Cue: Master L / Vorhören R","Split cue: master L / prévia R"},
 {"Split cue disattivato","Split cue off","Split cue desactivado","Split cue désactivé","Split Cue aus","Split cue desativado"},
 {"Pitch a zero","Pitch at zero","Pitch a cero","Pitch à zéro","Pitch auf null","Pitch zerado"},
 {"Mixer ripristinato","Mixer reset","Mezclador restablecido","Mixeur réinitialisé","Mixer zurückgesetzt","Mixer restaurado"},
 {"Automix fermato: nessun brano leggibile","Automix stopped: no readable track","Automix parado: ningún tema legible","Automix arrêté : aucun titre lisible","Automix gestoppt: kein lesbarer Titel","Automix parado: nenhuma faixa legível"},
 {"Automix fermato: nessun brano pronto","Automix stopped: no track ready","Automix parado: ningún tema listo","Automix arrêté : aucun titre prêt","Automix gestoppt: kein Titel bereit","Automix parado: nenhuma faixa pronta"},
 {"Brano in riproduzione","Track playing","Tema en reproducción","Titre en lecture","Titel läuft","Faixa tocando"},
 {"Automix: prossimo brano pronto","Automix: next track ready","Automix: siguiente tema listo","Automix : titre suivant prêt","Automix: nächster Titel bereit","Automix: próxima faixa pronta"},
 {"Brano pronto: premi PLAY quando vuoi","Track ready: press PLAY when you like","Tema listo: pulsa PLAY cuando quieras","Titre prêt : appuie sur PLAY quand tu veux","Titel bereit: drück PLAY, wann du willst","Faixa pronta: aperte PLAY quando quiser"},
 {"Errore nel selettore file: trascina un brano o usa B","File picker error: drag a track in or use B","Error del selector: arrastra un tema o usa B","Erreur du sélecteur : glisse un titre ou utilise B","Dateiauswahl-Fehler: Titel hineinziehen oder B","Erro no seletor: arraste uma faixa ou use B"},
 {"Registrazione interrotta: disco o buffer non disponibili","Recording stopped: disk or buffer not available","Grabación interrumpida: disco o búfer no disponible","Enregistrement interrompu : disque ou tampon indisponible","Aufnahme abgebrochen: Speicher oder Puffer fehlt","Gravação interrompida: disco ou buffer indisponível"},
 {"Controller collegato: F1 per i comandi","Controller connected: F1 for the controls","Mando conectado: F1 para los controles","Manette connectée : F1 pour les commandes","Controller verbunden: F1 für die Befehle","Controle conectado: F1 para os comandos"},
 {"Controller scollegato","Controller disconnected","Mando desconectado","Manette déconnectée","Controller getrennt","Controle desconectado"},
 {"Audio non disponibile: controlla l'uscita del sistema","Audio not available: check the system output","Audio no disponible: revisa la salida del sistema","Audio indisponible : vérifie la sortie du système","Kein Audio: Ausgabe des Systems prüfen","Áudio indisponível: verifique a saída do sistema"},
 {"Impossibile creare la registrazione","Cannot create the recording","No se puede crear la grabación","Impossible de créer l'enregistrement","Aufnahme kann nicht angelegt werden","Não foi possível criar a gravação"},
 {"Impossibile aprire il selettore","Cannot open the file picker","No se puede abrir el selector","Impossible d'ouvrir le sélecteur","Dateiauswahl öffnet nicht","Não foi possível abrir o seletor"},
 {"Installa zenity per la selezione file; puoi trascinare un brano","Install zenity to pick files; or drag a track in","Instala zenity para elegir archivos; o arrastra un tema","Installe zenity pour choisir ; ou glisse un titre","Für die Dateiauswahl zenity installieren oder Titel hineinziehen","Instale o zenity para escolher; ou arraste uma faixa"},
 {"Selezione nativa disponibile su Linux; usa elenco interno","Native picker is Linux only; use the built-in list","Selector nativo solo en Linux; usa la lista interna","Sélecteur natif sous Linux seulement ; utilise la liste","Systemauswahl nur unter Linux; interne Liste nutzen","Seletor nativo só no Linux; use a lista interna"},
 /* errori dei brani */
 {"Brano troppo lungo: massimo %u minuti","Track too long: %u minutes at most","Tema demasiado largo: máximo %u minutos","Titre trop long : %u minutes maximum","Titel zu lang: höchstens %u Minuten","Faixa longa demais: máximo de %u minutos"},
 {"Memoria insufficiente per questo brano","Not enough memory for this track","Memoria insuficiente para este tema","Mémoire insuffisante pour ce titre","Nicht genug Speicher für diesen Titel","Memória insuficiente para esta faixa"},
 {"Memoria insufficiente per analizzare il brano","Not enough memory to analyse the track","Memoria insuficiente para analizar el tema","Mémoire insuffisante pour analyser le titre","Nicht genug Speicher für die Analyse","Memória insuficiente para analisar a faixa"},
 {"File audio rovinato","Damaged audio file","Archivo de audio dañado","Fichier audio abîmé","Audiodatei beschädigt","Arquivo de áudio danificado"},
 {"File audio rovinato o di un tipo non supportato","Audio file damaged or of an unsupported type","Archivo de audio dañado o no compatible","Fichier audio abîmé ou non pris en charge","Audiodatei beschädigt oder nicht unterstützt","Arquivo de áudio danificado ou não suportado"},
 {"MP3 non leggibile: %s","Unreadable MP3: %s","MP3 ilegible: %s","MP3 illisible : %s","MP3 nicht lesbar: %s","MP3 ilegível: %s"},
 {"MP3 danneggiato: %s","Damaged MP3: %s","MP3 dañado: %s","MP3 abîmé : %s","MP3 beschädigt: %s","MP3 danificado: %s"},
 {"Formato audio non supportato","Audio format not supported","Formato de audio no compatible","Format audio non pris en charge","Audioformat nicht unterstützt","Formato de áudio não suportado"},
 {"Il file non contiene audio","The file contains no audio","El archivo no contiene audio","Le fichier ne contient pas de son","Die Datei enthält kein Audio","O arquivo não contém áudio"},
 {"Carica un brano prima di campionare","Load a track before sampling","Carga un tema antes de tomar muestras","Charge un titre avant d'échantillonner","Vor dem Samplen einen Titel laden","Carregue uma faixa antes de gravar amostras"},
 {"Impossibile inizializzare il decoder campioni","Cannot start the sample decoder","No se puede iniciar el decodificador de muestras","Impossible de lancer le décodeur d'échantillons","Sample-Decoder startet nicht","Não foi possível iniciar o decodificador de amostras"},
 {"Impossibile leggere il punto del campione","Cannot read the sample position","No se puede leer el punto de la muestra","Impossible de lire le point de l'échantillon","Sample-Stelle nicht lesbar","Não foi possível ler o ponto da amostra"},
 {"Errore durante il caricamento del campione","Error while loading the sample","Error al cargar la muestra","Erreur au chargement de l'échantillon","Fehler beim Laden des Samples","Erro ao carregar a amostra"},
 {"Campione vuoto","Empty sample","Muestra vacía","Échantillon vide","Leeres Sample","Amostra vazia"},
};
enum {ROWS=sizeof(words)/sizeof(words[0])};
static const char *const codes[LANGS]={"it","en","es","fr","de","pt"};
static const char *const names[LANGS]={"Italiano","English","Español","Français","Deutsch","Português"};
static int choice=LANG_IT,now=LANG_IT,sorted;
static unsigned short order[ROWS];
static int by_word(const void *a,const void *b){return strcmp(words[*(const unsigned short*)a][0],words[*(const unsigned short*)b][0]);}
const char *tr(const char *s){
 if(now==LANG_IT||!s||!sorted)return s;
 int lo=0,hi=ROWS-1;while(lo<=hi){int mid=(lo+hi)/2,d=strcmp(s,words[order[mid]][0]);if(!d)return words[order[mid]][now];if(d<0)hi=mid-1;else lo=mid+1;}
 return s;
}
/* La prima lingua del sistema che conosciamo; se non ce n'e' nessuna, inglese. */
int lang_from_system(void){
 int found=LANG_EN;SDL_Locale *list=SDL_GetPreferredLocales();if(!list)return found;
 for(int i=0,ok=0;list[i].language&&!ok;i++)for(int k=0;k<LANGS;k++)if(!SDL_strncasecmp(list[i].language,codes[k],2)){found=k;ok=1;break;}
 SDL_free(list);return found;
}
void lang_set(int wanted){
 if(!sorted){for(int i=0;i<ROWS;i++)order[i]=(unsigned short)i;qsort(order,ROWS,sizeof(order[0]),by_word);sorted=1;}
 choice=wanted>=0&&wanted<LANGS?wanted:-1;now=choice<0?lang_from_system():choice;
}
int lang_choice(void){return choice;}
int lang_now(void){return now;}
const char *lang_label(void){static char s[64];if(choice>=0)return names[choice];snprintf(s,sizeof(s),"%s (%s)",tr("AUTOMATICA"),names[now]);return s;}
const char *lang_code(int lang){return lang>=0&&lang<LANGS?codes[lang]:"auto";}
size_t lang_rows(void){return ROWS;}
const char *lang_row(size_t row,int lang){return words[row][lang];}
