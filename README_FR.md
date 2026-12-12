<div align="center">

# Tomb of the Mask PSP

**Un portage de Tomb of the Mask et Tomb of the Mask: Color sur Sony PSP, fait par un fan**

[English](./README.md) · [Русский](./README_RU.md) · [Deutsch](./README_DE.md) · [Español](./README_ES.md) · **Français** · [Italiano](./README_IT.md) · [Português](./README_PT.md) · [日本語](./README_JA.md) · [한국어](./README_KO.md) · [繁體中文](./README_ZH.md)

<br>

[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-brightgreen)](./LICENSE)

</div>

<br>

Tout le jeu tourne nativement sur la PSP, écrit de zéro en C : les niveaux de
l'histoire, l'arcade sans fin, les masques et la boutique, la roue du coffre,
les missions, les résurrections et les réglages, avec les niveaux, les
graphismes, la musique et les sons du jeu original.

C'est un projet de fan non commercial. Il n'est ni affilié à Playgendary ni
approuvé par elle. **Aucun fichier du jeu ne se trouve dans ce dépôt ni dans
les versions publiées.** Le constructeur fabrique le jeu à partir de votre
propre copie du jeu Android, sur votre propre ordinateur.

**Entièrement vibe-codé.** Tout le code de ce dépôt (le moteur, le constructeur et les outils) a été écrit par un assistant de programmation IA (Claude), sous la direction et avec les tests du mainteneur.

## Sommaire

- [Fonctionnalités](#fonctionnalités)
- [Ce qu'il vous faut](#ce-quil-vous-faut)
- [Le constructeur](#le-constructeur)
  - [Téléchargement](#téléchargement)
  - [Construire dans la fenêtre](#construire-dans-la-fenêtre)
  - [Construire en ligne de commande](#construire-en-ligne-de-commande)
  - [Toutes les options](#toutes-les-options)
  - [Ce que fait le constructeur](#ce-que-fait-le-constructeur)
  - [Problèmes](#problèmes)
- [Installation sur la PSP](#installation-sur-la-psp)
- [Commandes](#commandes)
- [Sauvegardes et réglages](#sauvegardes-et-réglages)
- [État](#état)
- [Compiler depuis les sources](#compiler-depuis-les-sources)
- [Crédits et sources](#crédits-et-sources)
- [Licence](#licence)

## Fonctionnalités

- **L'histoire :** tous les niveaux de votre version Android (550 dans la
  1.15.1, 300 dans la 1.2.28) avec les étoiles, les points, leurs récompenses
  et les résurrections.
- **L'arcade sans fin** avec ses pièges, ses monstres, ses bonus, ses zones et
  les portes de départ.
- **Les masques, la boutique et les améliorations des bonus**, la roue du
  coffre, les missions et les niveaux d'expérience, avec les prix et les durées
  lus dans votre copie du jeu.
- **Dix langues :** anglais, russe, allemand, espagnol, français, italien,
  portugais, japonais, coréen et chinois traditionnel.
- **Sauvegardes** sur la memory stick, **60 fps** par défaut (30 fps dans les
  réglages).
- Fonctionne sur tous les modèles de PSP, y compris la PSP-1000 (32 Mo), et
  dans PPSSPP.

## Versions du jeu testées

Le portage a été fait et testé avec exactement ces versions Android. **Utilisez précisément celles-ci** : le constructeur refuse les autres.

| Jeu | Version | Paquet |
|---|---|---|
| Tomb of the Mask | **1.15.1** (recommandée) | `com.playgendary.tom` |
| Tomb of the Mask | **1.2.28** | `com.happymagenta.fromcore` |
| Tomb of the Mask: Color | **1.10.57** | `com.playgendary.tombpaint` |

## Ce qu'il vous faut

1. **Tomb of the Mask pour Android** : votre propre fichier `.apk`, `.xapk` ou
   `.apkm`. Le constructeur accepte exactement ces deux versions :

   | Version | Paquet | Remarques |
   |---|---|---|
   | **1.15.1** (recommandée) | `com.playgendary.tom` | 550 niveaux, 40 masques, interrupteurs muraux |
   | **1.2.28** | `com.happymagenta.fromcore` | 300 niveaux, 16 masques, pas d'interrupteurs muraux ; les fonctions absentes du paquet sont masquées |

   Les autres versions sont affichées par le constructeur mais pas utilisées
   (la 1.26.1 et les suivantes gardent une partie de leurs données sur un
   serveur).
2. **Le constructeur** pour votre ordinateur, depuis les
   [versions publiées](https://github.com/entitybtw/totm-psp/releases/latest).
3. Une PSP avec un firmware modifié (custom firmware), ou l'émulateur PPSSPP.

Rien d'autre : pas de clés, pas de fichiers de projet supplémentaires, pas de
connexion internet pendant la construction.

## Le constructeur

Le constructeur est un convertisseur. Il lit les niveaux, les graphismes, les
sons, les polices, les textes et les données d'équilibrage de votre paquet et
les emballe, avec le moteur PSP, dans un seul `EBOOT.PBP`. Le même programme
a une fenêtre et une ligne de commande.

### Téléchargement

| Fichier | Système |
|---|---|
| `totm-builder.exe` | Windows 10/11, 64-bit |
| `totm-builder-bin` | Linux x86-64 |
| `totm_builder-<version>-py3-none-any.whl` | tout système avec Python 3.10+ (`pip install`) |

Chaque build est un seul fichier, sans rien à installer ; sous Linux, rendez-le d'abord exécutable (`chmod +x`). Sans argument il ouvre la fenêtre ; avec `build` / `scan` il fonctionne dans le terminal :

```sh
./totm-builder-bin            # GUI
./totm-builder-bin build      # CLI
./totm-builder-bin --help
```

### Construire dans la fenêtre

1. Lancez le constructeur (sans arguments, il ouvre la fenêtre).
2. Appuyez sur **Find files** (chercher les fichiers) et choisissez le dossier
   qui contient votre paquet, ou choisissez vous-même le fichier du paquet. La
   fenêtre indique quel jeu et quelle version ont été trouvés.
3. Facultatif : changez le dossier de sortie, le titre dans le menu de la PSP,
   le nom du dossier, l'icône (`ICON0`, ajustée à 144×80) ou le fond (`PIC1`,
   ajusté à 480×272).
4. Appuyez sur **BUILD**. Les étapes et leur progression s'affichent dans la
   fenêtre ; une construction prend en général moins d'une minute.
5. Appuyez sur **Open folder** pour voir le résultat : un dossier
   `TombOfTheMask` avec `EBOOT.PBP` dedans.

**Icône et fond :** avec la case **Make them from the game logo** cochée (par défaut), le constructeur prend le logo de votre paquet, le pose sur du noir et crée `ICON0` et `PIC1` avec un aperçu. Vos propres images les remplacent.

### Construire en ligne de commande

Placez votre paquet dans un dossier et lancez, dans ce dossier :

```sh
totm-builder build
```

ou indiquez le fichier et le dossier de sortie :

```sh
totm-builder build --apk ~/Downloads/com.playgendary.tom_1.15.1.apk -o ~/psp
```

Autres exemples :

```sh
totm-builder scan ~/Downloads                 # lister les fichiers du jeu dans un dossier
totm-builder build --dir ~/Downloads          # chercher le paquet à cet endroit
totm-builder build --title "TotM" --icon my_icon.png
totm-builder build --no-input -q              # pour les scripts : ne jamais demander, n'afficher que le résultat
totm-builder gui                              # ouvrir la fenêtre
```

Quand un dossier contient plus d'un paquet utilisable, le constructeur demande
lequel utiliser (`--no-input` le fait échouer à la place).

### Toutes les options

`totm-builder build` :

| Option | Signification | Par défaut |
|---|---|---|
| `--apk FILE` | le paquet (`.apk` / `.xapk` / `.apkm`) | cherché dans `--dir` |
| `--dir DIR` | où chercher le paquet | le dossier courant |
| `-o`, `--out DIR` | dossier de sortie | le dossier courant |
| `--game totm\|color` | quel jeu construire | le jeu du paquet |
| `--title TEXT` | titre dans le menu de la PSP | `Tomb Of The Mask` |
| `--folder NAME` | nom du dossier dans `PSP/GAME` | `TombOfTheMask` |
| `--icon IMAGE` | image `ICON0`, ajustée à 144×80 | le logo du jeu |
| `--background IMAGE` | image `PIC1`, ajustée à 480×272 | aucune |
| `--engine EBOOT` | utiliser un autre moteur `EBOOT.PBP` | le moteur fourni |
| `--data-file` | écrire aussi les données dans un `TOTM.DAT` séparé (tests sur émulateur) | désactivé |
| `-v`, `--verbose` | afficher chaque étape de l'extraction | désactivé |
| `-q`, `--quiet` | n'afficher que les erreurs et le chemin du résultat | désactivé |
| `--no-input` | ne jamais demander ; échouer si aucun paquet n'est trouvé | désactivé |

Autres commandes : `totm-builder scan [DIR]`, `totm-builder gui`,
`totm-builder --version`, `totm-builder build --help`.

### Ce que fait le constructeur

1. **Vérifie le paquet** : le jeu, la version, et qu'il est complet.
2. **Niveaux** : les niveaux de l'histoire et les sections de l'arcade.
3. **Sons et musique** : décode les banques de sons du jeu et les rééchantillonne
   pour la PSP.
4. **Graphismes, polices et textes** : sprites, atlas de tuiles et polices de
   glyphes des dix langues, convertis en textures PSP avec palettes.
5. **Équilibrage** : prix, bonus, expérience, missions et masques, lus dans le
   code et les données du jeu. Les fonctions absentes de votre version sont
   désactivées.
6. **Emballage** : un seul fichier de données dans l'`EBOOT.PBP`, avec l'icône
   et le titre.

Tout se passe dans un dossier temporaire supprimé ensuite ; seul l'`EBOOT.PBP`
terminé reste. Le résultat est pour votre propre PSP : ne le partagez pas, il
contient les fichiers du jeu.

### Problèmes

- **« No game file found »** (aucun fichier du jeu trouvé) : indiquez le
  fichier avec `--dir` ou `--apk`, ou utilisez **Find files** dans la fenêtre.
  Les paquets fractionnés doivent être le `.xapk` / `.apkm` entier, pas l'une
  des parties `.apk` qu'il contient.
- **La version est listée mais pas utilisée** : seules la 1.15.1 et la 1.2.28
  sont prises en charge (voir plus haut).
- **Une construction échoue** : relancez-la avec `-v` et ouvrez un ticket avec
  la sortie.

## Installation sur la PSP

Copiez le dossier `TombOfTheMask` (avec `EBOOT.PBP` dedans) dans `PSP/GAME/`
sur la memory stick et lancez-le depuis le menu Jeu. Dans PPSSPP, ouvrez cet
`EBOOT.PBP`.

## Commandes

| Bouton | Action |
|---|---|
| Croix directionnelle | Se déplacer ; dans les menus, passer d'un bouton à l'autre |
| X | Appuyer ; appuyer deux fois sur X dans un niveau pour un bouclier |
| O | Retour ; dans un niveau, pause |
| START | Pause |
| L / R | Onglets des menus |
| TRIANGLE | Coffre |
| Stick analogique | Curseur |

## Sauvegardes et réglages

La progression, les pièces, les masques et les réglages sont enregistrés sur
la memory stick comme une sauvegarde PSP normale. **Settings** (réglages)
contient : charger, sauvegarder et réinitialiser la progression ; la musique ;
les effets sonores ; 60 fps (désactivé = 30 fps) ; les crédits ; la langue
(l'anglais au départ ; le bouton passe d'une langue à l'autre parmi les dix).

## État

**Terminé.** Chaque écran, mode et mécanique du jeu original est porté ; les
550 niveaux de l'histoire sont terminés par un test automatique de parcours,
et le jeu a été joué du début à la fin dans PPSSPP et sur une vraie PSP-1000.
Quelques détails diffèrent volontairement à cause de l'écran de la PSP (par
exemple l'eau sur l'écran titre). Les bugs et les idées sont les bienvenus sur
le [gestionnaire de tickets](https://github.com/entitybtw/totm-psp/issues).

**Tomb of the Mask: Color** est porté comme moteur séparé dans le même dépôt : niveaux, peinture, palettes, masques, réanimation, menus et réglages fonctionnent à partir de votre copie de Color 1.10.57. Détails : [docs/COLOR.md](docs/COLOR.md).

## Compiler depuis les sources

Il vous faut la chaîne d'outils [pspdev](https://github.com/pspdev/pspdev), un
compilateur C, Python 3.10+ et, pour les tests PSP, PPSSPP.

```sh
python3 -m venv .venv && .venv/bin/pip install -e builder
make engine                  # le moteur seul : build/engine/EBOOT.PBP (sans données du jeu)
make game APK=<package>      # le jeu complet via le constructeur
make test                    # tests sur l'hôte (règles, niveaux, économie, constructeur)
make test-psp                # test de démarrage dans PPSSPP sans interface
```

`APK` est d'abord cherché dans `~/totm-assets` (modifiable avec `ASSETS_DIR`).
Pour créer les paquets autonomes du constructeur : `builder/packaging/build.sh`.

Documentation pour les développeurs : [docs/README.md](docs/README.md)
(organisation et architecture), [docs/BUILDER.md](docs/BUILDER.md) (le
constructeur en détail), [docs/TESTING.md](docs/TESTING.md) (chaque test et ce
qu'il prouve).

## Crédits et sources

### Jeu et références

- **[Tomb of the Mask](https://play.google.com/store/apps/details?id=com.playgendary.tom)** de Playgendary : le jeu original. Ses niveaux, graphismes, polices, musiques, sons et textes sont lus dans votre copie de la version Android.
- **[Tomb of the Mask](https://scratch.mit.edu/projects/996379166)**, le projet de **JloAu** ([TurboWarp](https://turbowarp.org/996379166)) : le comportement, les menus et le déroulement de l'histoire que ce portage a suivis au départ.
- **[NumPlay](https://github.com/Mason363/NumPlay)** de **Mason363** (GPL-3.0) : les règles des niveaux et de l'arcade dans `src/arcade/`.
- **[Tomb of the Mask sur Funox](https://funox.com/en/game/tomb-of-the-mask)** (la version Unity WebGL) : une référence pour les mises en page, les fenêtres, la boutique, la roue du coffre et les transitions.
- **[Tomb of the Mask: Color sur pg.io](https://pg.io/game/totm2)** : la référence pour le portage de Color.

### Moteur (PSP)

- **[pspdev / PSPSDK](https://github.com/pspdev/pspdev)** : la chaîne d'outils, les bibliothèques du SDK (`sceGu`, audio, commandes, alimentation, RTC) et l'emballage de l'EBOOT.
- **[stb_vorbis](https://github.com/nothings/stb)** de Sean Barrett (domaine public / MIT) : le décodeur de musique, inclus sous `tools/vendor/stb_vorbis.c`.

### Constructeur

- **[UnityPy](https://github.com/K0lb3/UnityPy)** de K0lb3 : lit les ressources Unity du paquet Android.
- **[fmod_toolkit](https://github.com/K0lb3/fmod_toolkit)** de K0lb3, avec la bibliothèque FMOD : décode les banques de sons FSB5 du jeu.
- **[Pillow](https://python-pillow.org)**, **[NumPy](https://numpy.org)** : traitement des images et des échantillons.
- **[python-soundfile](https://github.com/bastibe/python-soundfile)** (libsndfile) et **[python-soxr](https://github.com/dofuuz/python-soxr)** (libsoxr) : encodage Vorbis et rééchantillonnage de l'audio.
- **[Rich](https://github.com/Textualize/rich)** : l'affichage en ligne de commande.
- **[PySide6 / Qt for Python](https://doc.qt.io/qtforpython-6/)** : la fenêtre du constructeur.
- **[PyInstaller](https://pyinstaller.org)** : les paquets autonomes du constructeur.

### Recherche et tests

- **[PPSSPP](https://www.ppsspp.org)** : l'émulateur utilisé pour le développement et le test de démarrage sans interface (`make test-psp`).

## Licence

[GNU GPL v3.0](./LICENSE) : les règles de l'arcade viennent de code GPL-3.0,
donc le portage dans son ensemble est sous GPL-3.0. Les fichiers propres au
jeu ne sont pas couverts et ne sont pas distribués ici.

Tomb of the Mask et Tomb of the Mask: Color sont des marques de leurs
propriétaires respectifs, citées ici uniquement pour désigner les jeux avec
lesquels ce portage fonctionne. Ayants droit : merci
[d'ouvrir une issue](https://github.com/entitybtw/totm-psp/issues).
