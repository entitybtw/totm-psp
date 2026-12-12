<div align="center">

# Tomb of the Mask PSP

**Un port amatoriale di Tomb of the Mask e Tomb of the Mask: Color per Sony PSP**

[English](./README.md) · [Русский](./README_RU.md) · [Deutsch](./README_DE.md) · [Español](./README_ES.md) · [Français](./README_FR.md) · **Italiano** · [Português](./README_PT.md) · [日本語](./README_JA.md) · [한국어](./README_KO.md) · [繁體中文](./README_ZH.md)

<br>

[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-brightgreen)](./LICENSE)

</div>

<br>

L'intero gioco gira in modo nativo sulla PSP, scritto da zero in C: i livelli
della storia, l'arcade infinita, le maschere e il negozio, la ruota del
forziere, le missioni, le resurrezioni e le impostazioni, con i livelli, la
grafica, la musica e i suoni del gioco originale.

Questo è un progetto amatoriale senza scopo di lucro. Non è affiliato a
Playgendary né approvato da essa. **Nessun file del gioco si trova in questo
repository o nelle release.** Il builder crea il gioco a partire dalla tua
copia del gioco Android, sul tuo computer.

**Interamente vibe-coded.** Tutto il codice di questo repository (il motore, il builder e gli strumenti) è stato scritto da un assistente di programmazione IA (Claude) sotto la guida e con i test del maintainer.

## Indice

- [Funzionalità](#funzionalità)
- [Cosa serve](#cosa-serve)
- [Il builder](#il-builder)
  - [Download](#download)
  - [Creare la build dalla finestra](#creare-la-build-dalla-finestra)
  - [Creare la build da riga di comando](#creare-la-build-da-riga-di-comando)
  - [Tutte le opzioni](#tutte-le-opzioni)
  - [Cosa fa il builder](#cosa-fa-il-builder)
  - [Problemi](#problemi)
- [Installazione sulla PSP](#installazione-sulla-psp)
- [Comandi](#comandi)
- [Salvataggi e impostazioni](#salvataggi-e-impostazioni)
- [Stato](#stato)
- [Compilare dai sorgenti](#compilare-dai-sorgenti)
- [Riconoscimenti e fonti](#riconoscimenti-e-fonti)
- [Licenza](#licenza)

## Funzionalità

- **La storia:** tutti i livelli della tua versione Android (550 nella 1.15.1,
  300 nella 1.2.28) con stelle, punti, le loro ricompense e le resurrezioni.
- **L'arcade infinita** con trappole, mostri, potenziamenti, zone e i cancelli
  di partenza.
- **Maschere, negozio e miglioramenti dei potenziamenti**, la ruota del
  forziere, le missioni e i livelli di esperienza, con prezzi e tempi letti
  dalla tua copia del gioco.
- **Dieci lingue:** inglese, russo, tedesco, spagnolo, francese, italiano,
  portoghese, giapponese, coreano e cinese tradizionale.
- **Salvataggi** sulla memory stick, **60 fps** di default (30 fps nelle
  impostazioni).
- Funziona su tutti i modelli di PSP, compresa la PSP-1000 (32 MB), e in
  PPSSPP.

## Versioni del gioco testate

Il port è stato fatto e testato esattamente con queste versioni Android. **Usa proprio queste**: il builder rifiuta le altre.

| Gioco | Versione | Pacchetto |
|---|---|---|
| Tomb of the Mask | **1.15.1** (consigliata) | `com.playgendary.tom` |
| Tomb of the Mask | **1.2.28** | `com.happymagenta.fromcore` |
| Tomb of the Mask: Color | **1.10.57** | `com.playgendary.tombpaint` |

## Cosa serve

1. **Tomb of the Mask per Android**: il tuo file `.apk`, `.xapk` o `.apkm`.
   Il builder accetta esattamente queste due versioni:

   | Versione | Pacchetto | Note |
   |---|---|---|
   | **1.15.1** (consigliata) | `com.playgendary.tom` | 550 livelli, 40 maschere, interruttori a parete |
   | **1.2.28** | `com.happymagenta.fromcore` | 300 livelli, 16 maschere, niente interruttori a parete; le funzioni che mancano nel pacchetto sono nascoste |

   Le altre versioni vengono mostrate dal builder ma non usate (dalla 1.26.1
   in poi una parte dei dati sta su un server).
2. **Il builder** per il tuo computer, dalle
   [release](https://github.com/entitybtw/totm-psp/releases/latest).
3. Una PSP con custom firmware, oppure l'emulatore PPSSPP.

Nient'altro: niente chiavi, niente file di progetto aggiuntivi, nessuna
connessione a internet durante la build.

## Il builder

Il builder è un convertitore. Legge i livelli, la grafica, i suoni, i font, i
testi e i dati di bilanciamento dal tuo pacchetto e li impacchetta, insieme al
motore PSP, in un unico `EBOOT.PBP`. Lo stesso programma ha una finestra e una
riga di comando.

### Download

| File | Sistema |
|---|---|
| `totm-builder.exe` | Windows 10/11, 64-bit |
| `totm-builder-bin` | Linux x86-64 |
| `totm_builder-<version>-py3-none-any.whl` | qualsiasi sistema con Python 3.10+ (`pip install`) |

Ogni build è un singolo file che non richiede altro; su Linux rendilo prima eseguibile (`chmod +x`). Senza argomenti apre la finestra; con `build` / `scan` funziona nel terminale:

```sh
./totm-builder-bin            # GUI
./totm-builder-bin build      # CLI
./totm-builder-bin --help
```

### Creare la build dalla finestra

1. Avvia il builder (senza argomenti apre la finestra).
2. Premi **Find files** (trova file) e scegli la cartella con il tuo
   pacchetto, oppure scegli tu il file del pacchetto. La finestra mostra quale
   gioco e quale versione ha trovato.
3. Facoltativo: cambia la cartella di destinazione, il titolo nel menu della
   PSP, il nome della cartella, l'icona (`ICON0`, adattata a 144×80) o lo
   sfondo (`PIC1`, adattato a 480×272).
4. Premi **BUILD**. I passaggi e il loro avanzamento compaiono nella finestra;
   una build di solito richiede meno di un minuto.
5. Premi **Open folder** per vedere il risultato: una cartella
   `TombOfTheMask` con dentro `EBOOT.PBP`.

**Icona e sfondo:** con la casella **Make them from the game logo** attiva (predefinita) il builder prende il logo dal tuo pacchetto, lo mette sul nero e crea `ICON0` e `PIC1` con anteprima. Le tue immagini li sostituiscono.

### Creare la build da riga di comando

Metti il tuo pacchetto in una cartella ed esegui, in quella cartella:

```sh
totm-builder build
```

oppure indica il file e la cartella di destinazione:

```sh
totm-builder build --apk ~/Downloads/com.playgendary.tom_1.15.1.apk -o ~/psp
```

Altri esempi:

```sh
totm-builder scan ~/Downloads                 # elenca i file del gioco in una cartella
totm-builder build --dir ~/Downloads          # cerca il pacchetto lì
totm-builder build --title "TotM" --icon my_icon.png
totm-builder build --no-input -q              # per gli script: non chiede mai, stampa solo il risultato
totm-builder gui                              # apre la finestra
```

Quando una cartella contiene più di un pacchetto utilizzabile, il builder
chiede quale usare (con `--no-input` invece termina con un errore).

### Tutte le opzioni

`totm-builder build`:

| Opzione | Significato | Default |
|---|---|---|
| `--apk FILE` | il pacchetto (`.apk` / `.xapk` / `.apkm`) | cercato in `--dir` |
| `--dir DIR` | dove cercare il pacchetto | la cartella corrente |
| `-o`, `--out DIR` | cartella di destinazione | la cartella corrente |
| `--game totm\|color` | quale gioco creare | il gioco del pacchetto |
| `--title TEXT` | titolo nel menu della PSP | `Tomb Of The Mask` |
| `--folder NAME` | nome della cartella in `PSP/GAME` | `TombOfTheMask` |
| `--icon IMAGE` | immagine `ICON0`, adattata a 144×80 | il logo del gioco |
| `--background IMAGE` | immagine `PIC1`, adattata a 480×272 | nessuna |
| `--engine EBOOT` | usa un altro motore `EBOOT.PBP` | il motore incluso |
| `--data-file` | scrive i dati anche in un `TOTM.DAT` separato (test su emulatore) | disattivato |
| `-v`, `--verbose` | mostra ogni passaggio dell'estrazione | disattivato |
| `-q`, `--quiet` | stampa solo gli errori e il percorso del risultato | disattivato |
| `--no-input` | non chiede mai; termina con un errore se non trova un pacchetto | disattivato |

Altri comandi: `totm-builder scan [DIR]`, `totm-builder gui`,
`totm-builder --version`, `totm-builder build --help`.

### Cosa fa il builder

1. **Controlla il pacchetto**: gioco, versione, e che sia completo.
2. **Livelli**: i livelli della storia e le sezioni dell'arcade.
3. **Suoni e musica**: decodifica i banchi sonori del gioco e li ricampiona per
   la PSP.
4. **Grafica, font e testi**: sprite, atlanti di tile e i font a glifi di tutte
   e dieci le lingue, convertiti in texture PSP con palette.
5. **Bilanciamento**: prezzi, potenziamenti, esperienza, missioni e maschere,
   letti dal codice e dai dati del gioco. Le funzioni che mancano nella tua
   versione vengono disattivate.
6. **Impacchettamento**: un unico file di dati dentro l'`EBOOT.PBP`, con
   l'icona e il titolo.

Tutto avviene in una cartella temporanea che poi viene eliminata; resta solo
l'`EBOOT.PBP` finito. Il risultato è per la tua PSP: non condividerlo, contiene
i file del gioco.

### Problemi

- **"No game file found"** (nessun file del gioco trovato): indica il file con
  `--dir` o `--apk`, oppure usa **Find files** nella finestra. I pacchetti
  divisi devono essere l'intero `.xapk` / `.apkm`, non una delle parti `.apk`
  al suo interno.
- **La versione compare nell'elenco ma non viene usata**: sono supportate solo
  la 1.15.1 e la 1.2.28 (vedi sopra).
- **Una build fallisce**: eseguila di nuovo con `-v` e apri una segnalazione
  con l'output.

## Installazione sulla PSP

Copia la cartella `TombOfTheMask` (con dentro `EBOOT.PBP`) in `PSP/GAME/`
sulla memory stick e avviala dal menu Gioco. In PPSSPP, apri quell'
`EBOOT.PBP`.

## Comandi

| Tasto | Azione |
|---|---|
| Croce direzionale | Muoversi; nei menu, spostarsi tra i pulsanti |
| X | Premere; premi X due volte in un livello per uno scudo |
| O | Indietro; in un livello, pausa |
| START | Pausa |
| L / R | Schede dei menu |
| TRIANGOLO | Forziere |
| Levetta analogica | Cursore |

## Salvataggi e impostazioni

Progressi, monete, maschere e impostazioni vengono salvati sulla memory stick
come un normale salvataggio PSP. **Settings** (impostazioni) contiene: carica,
salva e azzera i progressi; musica; effetti sonori; 60 fps (disattivato = 30
fps); riconoscimenti; la lingua (all'inizio inglese; il pulsante passa a turno
tra le dieci lingue).

## Stato

**Completo.** Ogni schermata, modalità e meccanica del gioco originale è stata
portata; tutti i 550 livelli della storia vengono completati da un test
automatico dei percorsi, e il gioco è stato giocato dall'inizio alla fine in
PPSSPP e su una vera PSP-1000. Alcuni dettagli sono diversi di proposito a
causa dello schermo della PSP (per esempio l'acqua nella schermata del
titolo). Bug e idee sono i benvenuti nel
[tracker delle segnalazioni](https://github.com/entitybtw/totm-psp/issues).

**Tomb of the Mask: Color** è portato come motore separato nello stesso repository: livelli, pittura, palette, maschere, resurrezione, menu e impostazioni funzionano dalla tua copia di Color 1.10.57. Dettagli: [docs/COLOR.md](docs/COLOR.md).

## Compilare dai sorgenti

Servono la toolchain [pspdev](https://github.com/pspdev/pspdev), un
compilatore C, Python 3.10+ e, per i test PSP, PPSSPP.

```sh
python3 -m venv .venv && .venv/bin/pip install -e builder
make engine                  # solo il motore: build/engine/EBOOT.PBP (senza dati del gioco)
make game APK=<package>      # il gioco completo tramite il builder
make test                    # test sull'host (regole, livelli, economia, builder)
make test-psp                # test di avvio in PPSSPP headless
```

`APK` viene cercato prima in `~/totm-assets` (si cambia con `ASSETS_DIR`).
Per creare i pacchetti autonomi del builder: `builder/packaging/build.sh`.

Documentazione per sviluppatori: [docs/README.md](docs/README.md) (struttura e
architettura), [docs/BUILDER.md](docs/BUILDER.md) (il builder nel dettaglio),
[docs/TESTING.md](docs/TESTING.md) (ogni test e cosa dimostra).

## Riconoscimenti e fonti

### Gioco e riferimenti

- **[Tomb of the Mask](https://play.google.com/store/apps/details?id=com.playgendary.tom)** di Playgendary: il gioco originale. I suoi livelli, grafica, font, musica, suoni e testi vengono letti dalla tua copia della versione Android.
- **[Tomb of the Mask](https://scratch.mit.edu/projects/996379166)**, il progetto di **JloAu** ([TurboWarp](https://turbowarp.org/996379166)): il comportamento, i menu e lo svolgimento della storia che questo port ha seguito all'inizio.
- **[NumPlay](https://github.com/Mason363/NumPlay)** di **Mason363** (GPL-3.0): le regole dei livelli e dell'arcade in `src/arcade/`.
- **[Tomb of the Mask su Funox](https://funox.com/en/game/tomb-of-the-mask)** (la versione Unity WebGL): un riferimento per i layout, i popup, il negozio, la ruota del forziere e le transizioni.
- **[Tomb of the Mask: Color su pg.io](https://pg.io/game/totm2)**: il riferimento per il port di Color.

### Motore (PSP)

- **[pspdev / PSPSDK](https://github.com/pspdev/pspdev)**: la toolchain, le librerie dell'SDK (`sceGu`, audio, comandi, alimentazione, RTC) e l'impacchettamento dell'EBOOT.
- **[stb_vorbis](https://github.com/nothings/stb)** di Sean Barrett (pubblico dominio / MIT): il decoder della musica, incluso come `tools/vendor/stb_vorbis.c`.

### Builder

- **[UnityPy](https://github.com/K0lb3/UnityPy)** di K0lb3: legge gli asset Unity del pacchetto Android.
- **[fmod_toolkit](https://github.com/K0lb3/fmod_toolkit)** di K0lb3, con la libreria FMOD: decodifica i banchi sonori FSB5 del gioco.
- **[Pillow](https://python-pillow.org)**, **[NumPy](https://numpy.org)**: elaborazione di immagini e campioni.
- **[python-soundfile](https://github.com/bastibe/python-soundfile)** (libsndfile) e **[python-soxr](https://github.com/dofuuz/python-soxr)** (libsoxr): codifica Vorbis e ricampionamento dell'audio.
- **[Rich](https://github.com/Textualize/rich)**: l'output a riga di comando.
- **[PySide6 / Qt for Python](https://doc.qt.io/qtforpython-6/)**: la finestra del builder.
- **[PyInstaller](https://pyinstaller.org)**: i pacchetti autonomi del builder.

### Ricerca e test

- **[PPSSPP](https://www.ppsspp.org)**: l'emulatore usato per lo sviluppo e per il test di avvio headless (`make test-psp`).

## Licenza

[GNU GPL v3.0](./LICENSE): le regole dell'arcade provengono da codice
GPL-3.0, quindi il port nel suo insieme è GPL-3.0. I file del gioco non sono
coperti e non vengono distribuiti qui.

Tomb of the Mask e Tomb of the Mask: Color sono marchi dei rispettivi
proprietari e qui sono usati solo per indicare i giochi con cui funziona
questo port. Titolari di diritti con dubbi: per favore
[aprite una issue](https://github.com/entitybtw/totm-psp/issues).
