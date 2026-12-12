<div align="center">

# Tomb of the Mask PSP

**Eine Fan-Portierung von Tomb of the Mask und Tomb of the Mask: Color für die Sony PSP**

[English](./README.md) · [Русский](./README_RU.md) · **Deutsch** · [Español](./README_ES.md) · [Français](./README_FR.md) · [Italiano](./README_IT.md) · [Português](./README_PT.md) · [日本語](./README_JA.md) · [한국어](./README_KO.md) · [繁體中文](./README_ZH.md)

<br>

[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-brightgreen)](./LICENSE)

</div>

<br>

Das ganze Spiel läuft nativ auf der PSP und ist von Grund auf in C geschrieben:
die Story-Level, die endlose Arcade, die Masken und der Shop, das Truhenrad,
Missionen, Wiederbelebungen und die Einstellungen, mit den Levels, der Grafik,
der Musik und den Sounds des Originalspiels.

Dies ist ein nicht-kommerzielles Fanprojekt. Es steht in keiner Verbindung zu
Playgendary und wird nicht von Playgendary unterstützt. **In diesem Repository
und in den Releases sind keine Spieldateien enthalten.** Der Builder erstellt
das Spiel aus deiner eigenen Kopie des Android-Spiels, auf deinem eigenen
Computer.

**Vollständig vibe-coded.** Der gesamte Code in diesem Repository (Engine, Builder und Werkzeuge) wurde von einem KI-Programmierassistenten (Claude) unter der Anleitung und mit den Tests des Maintainers geschrieben.

## Inhalt

- [Funktionen](#funktionen)
- [Was du brauchst](#was-du-brauchst)
- [Der Builder](#der-builder)
  - [Download](#download)
  - [Bauen im Fenster](#bauen-im-fenster)
  - [Bauen über die Kommandozeile](#bauen-über-die-kommandozeile)
  - [Alle Optionen](#alle-optionen)
  - [Was der Builder macht](#was-der-builder-macht)
  - [Probleme](#probleme)
- [Installation auf der PSP](#installation-auf-der-psp)
- [Steuerung](#steuerung)
- [Spielstände und Einstellungen](#spielstände-und-einstellungen)
- [Stand](#stand)
- [Aus dem Quellcode bauen](#aus-dem-quellcode-bauen)
- [Danksagungen und Quellen](#danksagungen-und-quellen)
- [Lizenz](#lizenz)

## Funktionen

- **Die Story:** alle Level deiner Android-Version (550 in 1.15.1, 300 in
  1.2.28) mit Sternen, Punkten, deren Belohnungen und Wiederbelebungen.
- **Die endlose Arcade** mit ihren Fallen, Monstern, Power-ups, Zonen und den
  Starttoren.
- **Masken, der Shop und Power-up-Upgrades**, das Truhenrad, Missionen und
  Spielerstufen, mit Preisen und Zeiten aus deiner Kopie des Spiels.
- **Zehn Sprachen:** Englisch, Russisch, Deutsch, Spanisch, Französisch,
  Italienisch, Portugiesisch, Japanisch, Koreanisch und traditionelles
  Chinesisch.
- **Spielstände** auf dem Memory Stick, standardmäßig **60 fps** (30 fps in
  den Einstellungen).
- Läuft auf jedem PSP-Modell, auch auf der PSP-1000 (32 MB), und in PPSSPP.

## Getestete Spielversionen

Die Portierung wurde mit genau diesen Android-Versionen gebaut und getestet. **Verwende genau diese**: andere lehnt der Builder ab.

| Spiel | Version | Paket |
|---|---|---|
| Tomb of the Mask | **1.15.1** (empfohlen) | `com.playgendary.tom` |
| Tomb of the Mask | **1.2.28** | `com.happymagenta.fromcore` |
| Tomb of the Mask: Color | **1.10.57** | `com.playgendary.tombpaint` |

## Was du brauchst

1. **Tomb of the Mask für Android**: deine eigene `.apk`-, `.xapk`- oder
   `.apkm`-Datei. Der Builder akzeptiert genau diese zwei Versionen:

   | Version | Paket | Hinweise |
   |---|---|---|
   | **1.15.1** (empfohlen) | `com.playgendary.tom` | 550 Level, 40 Masken, Wandschalter |
   | **1.2.28** | `com.happymagenta.fromcore` | 300 Level, 16 Masken, keine Wandschalter; Funktionen, die dem Paket fehlen, werden ausgeblendet |

   Andere Versionen zeigt der Builder an, verwendet sie aber nicht (1.26.1 und
   neuer halten einen Teil ihrer Daten auf einem Server).
2. **Den Builder** für deinen Computer, aus den
   [Releases](https://github.com/entitybtw/totm-psp/releases/latest).
3. Eine PSP mit Custom Firmware oder den Emulator PPSSPP.

Sonst nichts: keine Schlüssel, keine zusätzlichen Projektdateien, keine
Internetverbindung während des Bauens.

## Der Builder

Der Builder ist ein Konverter. Er liest die Level, Grafiken, Sounds,
Schriftarten, Texte und Balancedaten aus deinem Paket und packt sie zusammen
mit der PSP-Engine in eine einzige `EBOOT.PBP`. Dasselbe Programm hat ein
Fenster und eine Kommandozeile.

### Download

| Datei | System |
|---|---|
| `totm-builder.exe` | Windows 10/11, 64-bit |
| `totm-builder-bin` | Linux x86-64 |
| `totm_builder-<version>-py3-none-any.whl` | jedes System mit Python 3.10+ (`pip install`) |

Jeder Build ist eine einzelne Datei ohne weitere Installation; unter Linux zuerst ausführbar machen (`chmod +x`). Ohne Argumente öffnet sich das Fenster, mit `build` / `scan` läuft er im Terminal:

```sh
./totm-builder-bin            # GUI
./totm-builder-bin build      # CLI
./totm-builder-bin --help
```

### Bauen im Fenster

1. Starte den Builder (ohne Argumente öffnet er das Fenster).
2. Klicke auf **Find files** („Dateien suchen“) und wähle den Ordner mit
   deinem Paket, oder wähle die Paketdatei selbst aus. Das Fenster zeigt, welches
   Spiel und welche Version gefunden wurden.
3. Optional: Ändere den Ausgabeordner, den Titel im PSP-Menü, den Ordnernamen,
   das Icon (`ICON0`, eingepasst in 144×80) oder den Hintergrund (`PIC1`,
   eingepasst in 480×272).
4. Klicke auf **BUILD** („Bauen“). Die Schritte und ihr Fortschritt werden im
   Fenster angezeigt; ein Build dauert meist weniger als eine Minute.
5. Klicke auf **Open folder** („Ordner öffnen“), um das Ergebnis zu sehen:
   einen Ordner `TombOfTheMask` mit `EBOOT.PBP` darin.

**Symbol und Hintergrund:** Mit dem (standardmäßig aktiven) Haken **Make them from the game logo** nimmt der Builder das Logo aus deinem Paket, setzt es auf Schwarz und erzeugt `ICON0` und `PIC1` mit Vorschau. Eigene Bilder ersetzen sie.

### Bauen über die Kommandozeile

Lege dein Paket in einen Ordner und führe in diesem Ordner aus:

```sh
totm-builder build
```

oder gib die Datei und den Ausgabeordner an:

```sh
totm-builder build --apk ~/Downloads/com.playgendary.tom_1.15.1.apk -o ~/psp
```

Weitere Beispiele:

```sh
totm-builder scan ~/Downloads                 # die Spieldateien in einem Ordner auflisten
totm-builder build --dir ~/Downloads          # das Paket dort suchen
totm-builder build --title "TotM" --icon my_icon.png
totm-builder build --no-input -q              # für Skripte: nie nachfragen, nur das Ergebnis ausgeben
totm-builder gui                              # das Fenster öffnen
```

Enthält ein Ordner mehr als ein verwendbares Paket, fragt der Builder, welches
er nehmen soll (mit `--no-input` bricht er stattdessen mit einem Fehler ab).

### Alle Optionen

`totm-builder build`:

| Option | Bedeutung | Standard |
|---|---|---|
| `--apk FILE` | das Paket (`.apk` / `.xapk` / `.apkm`) | wird in `--dir` gesucht |
| `--dir DIR` | wo nach dem Paket gesucht wird | der aktuelle Ordner |
| `-o`, `--out DIR` | Ausgabeordner | der aktuelle Ordner |
| `--game totm\|color` | welches Spiel gebaut wird | das Spiel, zu dem das Paket gehört |
| `--title TEXT` | Titel im PSP-Menü | `Tomb Of The Mask` |
| `--folder NAME` | Ordnername in `PSP/GAME` | `TombOfTheMask` |
| `--icon IMAGE` | `ICON0`-Bild, eingepasst in 144×80 | das Spiellogo |
| `--background IMAGE` | `PIC1`-Bild, eingepasst in 480×272 | keiner |
| `--engine EBOOT` | eine andere Engine-`EBOOT.PBP` verwenden | die mitgelieferte Engine |
| `--data-file` | die Daten zusätzlich als separate `TOTM.DAT` schreiben (Emulatortests) | aus |
| `-v`, `--verbose` | jeden Extraktionsschritt anzeigen | aus |
| `-q`, `--quiet` | nur Fehler und den Ergebnispfad ausgeben | aus |
| `--no-input` | nie nachfragen; Fehler, wenn kein Paket gefunden wird | aus |

Weitere Befehle: `totm-builder scan [DIR]`, `totm-builder gui`,
`totm-builder --version`, `totm-builder build --help`.

### Was der Builder macht

1. **Prüft das Paket**: Spiel, Version und ob es vollständig ist.
2. **Level**: die Story-Level und die Arcade-Abschnitte.
3. **Sounds und Musik**: dekodiert die Soundbanks des Spiels und resampelt sie
   für die PSP.
4. **Grafik, Schriftarten und Texte**: Sprites, Tile-Atlanten und die
   Glyphen-Schriftarten aller zehn Sprachen, umgewandelt in PSP-Texturen mit
   Paletten.
5. **Balance**: Preise, Power-ups, Erfahrung, Missionen und Masken, gelesen aus
   dem Code und den Daten des Spiels. Funktionen, die deiner Version fehlen,
   werden abgeschaltet.
6. **Packen**: eine Datendatei in der `EBOOT.PBP`, mit Icon und Titel.

Alles passiert in einem temporären Ordner, der danach gelöscht wird; übrig
bleibt nur die fertige `EBOOT.PBP`. Das Ergebnis ist für deine eigene PSP:
Gib es nicht weiter, es enthält die Dateien des Spiels.

### Probleme

- **„No game file found“** (keine Spieldatei gefunden): Gib die Datei mit
  `--dir` oder `--apk` an, oder nutze **Find files** im Fenster. Geteilte
  Pakete müssen als ganze `.xapk` / `.apkm` vorliegen, nicht als einer der
  `.apk`-Teile darin.
- **Die Version wird angezeigt, aber nicht verwendet**: Nur 1.15.1 und 1.2.28
  werden unterstützt (siehe oben).
- **Ein Build schlägt fehl**: Führe ihn erneut mit `-v` aus und eröffne ein
  Issue mit der Ausgabe.

## Installation auf der PSP

Kopiere den Ordner `TombOfTheMask` (mit `EBOOT.PBP` darin) nach `PSP/GAME/`
auf dem Memory Stick und starte das Spiel über das Spielmenü. In PPSSPP öffnest
du diese `EBOOT.PBP`.

## Steuerung

| Taste | Aktion |
|---|---|
| Steuerkreuz | Bewegen; in Menüs zwischen Schaltflächen wechseln |
| X | Drücken; im Level zweimal X für einen Schild |
| O | Zurück; im Level Pause |
| START | Pause |
| L / R | Menü-Tabs |
| TRIANGLE | Truhe |
| Analogstick | Cursor |

## Spielstände und Einstellungen

Fortschritt, Münzen, Masken und Einstellungen werden als normaler
PSP-Spielstand auf dem Memory Stick gespeichert. **Settings**
(„Einstellungen“) enthält: Fortschritt laden, speichern und zurücksetzen;
Musik; Soundeffekte; 60 fps (aus = 30 fps); Credits; die Sprache (anfangs
Englisch; die Schaltfläche schaltet reihum durch die zehn Sprachen).

## Stand

**Fertig.** Jeder Bildschirm, jeder Modus und jede Mechanik des Originalspiels
ist portiert; alle 550 Story-Level werden von einem automatischen Routentest
geschafft, und das Spiel wurde in PPSSPP und auf einer echten PSP-1000 von
Anfang bis Ende durchgespielt. Einige Details weichen wegen des PSP-Bildschirms
absichtlich ab (zum Beispiel das Wasser auf dem Titelbildschirm). Fehler und
Ideen sind im [Issue-Tracker](https://github.com/entitybtw/totm-psp/issues)
willkommen.

**Tomb of the Mask: Color** ist als eigene Engine im selben Repository portiert: Level, Bemalen, Paletten, Masken, Wiederbelebung, Menüs und Einstellungen laufen aus deiner Kopie von Color 1.10.57. Details: [docs/COLOR.md](docs/COLOR.md).

## Aus dem Quellcode bauen

Du brauchst die [pspdev](https://github.com/pspdev/pspdev)-Toolchain, einen
C-Compiler, Python 3.10+ und für die PSP-Tests PPSSPP.

```sh
python3 -m venv .venv && .venv/bin/pip install -e builder
make engine                  # nur die Engine: build/engine/EBOOT.PBP (ohne Spieldaten)
make game APK=<package>      # das vollständige Spiel über den Builder
make test                    # Host-Tests (Regeln, Level, Ökonomie, Builder)
make test-psp                # Boot-Test in PPSSPP ohne Oberfläche (headless)
```

`APK` wird zuerst in `~/totm-assets` gesucht (änderbar mit `ASSETS_DIR`).
Die eigenständigen Builder-Pakete erstellst du mit `builder/packaging/build.sh`.

Entwicklerdokumentation: [docs/README.md](docs/README.md) (Aufbau und
Architektur), [docs/BUILDER.md](docs/BUILDER.md) (der Builder im Detail),
[docs/TESTING.md](docs/TESTING.md) (jeder Test und was er belegt).

## Danksagungen und Quellen

### Spiel und Referenzen

- **[Tomb of the Mask](https://play.google.com/store/apps/details?id=com.playgendary.tom)** von Playgendary: das Originalspiel. Seine Level, Grafiken, Schriftarten, Musik, Sounds und Texte werden aus deiner Kopie der Android-Version gelesen.
- **[Tomb of the Mask](https://scratch.mit.edu/projects/996379166)**, das Projekt von **JloAu** ([TurboWarp](https://turbowarp.org/996379166)): das Verhalten, die Menüs und der Story-Ablauf, an denen sich diese Portierung zuerst orientiert hat.
- **[NumPlay](https://github.com/Mason363/NumPlay)** von **Mason363** (GPL-3.0): die Level- und Arcade-Regeln in `src/arcade/`.
- **[Tomb of the Mask auf Funox](https://funox.com/en/game/tomb-of-the-mask)** (die Unity-WebGL-Version): eine Referenz für Layouts, Pop-ups, Shop, Truhenrad und Übergänge.
- **[Tomb of the Mask: Color auf pg.io](https://pg.io/game/totm2)**: die Referenz für die Color-Portierung.

### Engine (PSP)

- **[pspdev / PSPSDK](https://github.com/pspdev/pspdev)**: die Toolchain, die SDK-Bibliotheken (`sceGu`, Audio, Steuerung, Energie, RTC) und das EBOOT-Packen.
- **[stb_vorbis](https://github.com/nothings/stb)** von Sean Barrett (Public Domain / MIT): der Musikdecoder, eingebunden als `tools/vendor/stb_vorbis.c`.

### Builder

- **[UnityPy](https://github.com/K0lb3/UnityPy)** von K0lb3: liest die Unity-Assets des Android-Pakets.
- **[fmod_toolkit](https://github.com/K0lb3/fmod_toolkit)** von K0lb3, mit der FMOD-Bibliothek: dekodiert die FSB5-Soundbanks des Spiels.
- **[Pillow](https://python-pillow.org)**, **[NumPy](https://numpy.org)**: Bild- und Sample-Verarbeitung.
- **[python-soundfile](https://github.com/bastibe/python-soundfile)** (libsndfile) und **[python-soxr](https://github.com/dofuuz/python-soxr)** (libsoxr): Vorbis-Kodierung und Resampling des Audios.
- **[Rich](https://github.com/Textualize/rich)**: die Kommandozeilenausgabe.
- **[PySide6 / Qt for Python](https://doc.qt.io/qtforpython-6/)**: das Builder-Fenster.
- **[PyInstaller](https://pyinstaller.org)**: die eigenständigen Builder-Pakete.

### Analyse und Tests

- **[PPSSPP](https://www.ppsspp.org)**: der Emulator für die Entwicklung und den Headless-Boot-Test (`make test-psp`).

## Lizenz

[GNU GPL v3.0](./LICENSE): Die Arcade-Regeln stammen aus GPL-3.0-Code, daher
steht die Portierung als Ganzes unter GPL-3.0. Die eigenen Dateien des Spiels
fallen nicht darunter und werden hier nicht verbreitet.

Tomb of the Mask und Tomb of the Mask: Color sind Marken ihrer jeweiligen
Inhaber und werden hier nur genannt, um die Spiele zu bezeichnen, mit denen
diese Portierung arbeitet. Rechteinhaber mit Anliegen: bitte
[ein Issue eröffnen](https://github.com/entitybtw/totm-psp/issues).
