<div align="center">

# Tomb of the Mask PSP

**Un port hecho por fans de Tomb of the Mask y Tomb of the Mask: Color para Sony PSP**

[English](./README.md) · [Русский](./README_RU.md) · [Deutsch](./README_DE.md) · **Español** · [Français](./README_FR.md) · [Italiano](./README_IT.md) · [Português](./README_PT.md) · [日本語](./README_JA.md) · [한국어](./README_KO.md) · [繁體中文](./README_ZH.md)

<br>

[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-brightgreen)](./LICENSE)

</div>

<br>

Todo el juego funciona de forma nativa en la PSP y está escrito desde cero en
C: los niveles de la historia, el modo arcade infinito, las máscaras y la
tienda, la rueda del cofre, las misiones, las resurrecciones y los ajustes, con
los niveles, el arte, la música y los sonidos del juego original.

Este es un proyecto de fans sin fines comerciales. No está afiliado a
Playgendary ni cuenta con su respaldo. **No hay archivos del juego en este
repositorio ni en las versiones publicadas.** El constructor (builder) crea el
juego a partir de tu propia copia del juego para Android, en tu propio
ordenador.

**Totalmente vibe-coded.** Todo el código de este repositorio (el motor, el constructor y las herramientas) lo escribió un asistente de programación con IA (Claude) bajo la dirección y las pruebas del mantenedor.

## Contenido

- [Características](#características)
- [Qué necesitas](#qué-necesitas)
- [El constructor](#el-constructor)
  - [Descarga](#descarga)
  - [Construir en la ventana](#construir-en-la-ventana)
  - [Construir desde la línea de comandos](#construir-desde-la-línea-de-comandos)
  - [Todas las opciones](#todas-las-opciones)
  - [Qué hace el constructor](#qué-hace-el-constructor)
  - [Problemas](#problemas)
- [Instalación en la PSP](#instalación-en-la-psp)
- [Controles](#controles)
- [Partidas guardadas y ajustes](#partidas-guardadas-y-ajustes)
- [Estado](#estado)
- [Compilar desde el código fuente](#compilar-desde-el-código-fuente)
- [Créditos y fuentes](#créditos-y-fuentes)
- [Licencia](#licencia)

## Características

- **La historia:** todos los niveles de tu versión para Android (550 en
  1.15.1, 300 en 1.2.28) con estrellas, puntos, sus recompensas y
  resurrecciones.
- **El arcade infinito** con sus trampas, monstruos, potenciadores, zonas y las
  puertas de inicio.
- **Máscaras, la tienda y las mejoras de potenciadores**, la rueda del cofre,
  las misiones y los niveles del jugador, con los precios y tiempos leídos de tu
  copia del juego.
- **Diez idiomas:** inglés, ruso, alemán, español, francés, italiano,
  portugués, japonés, coreano y chino tradicional.
- **Partidas guardadas** en la Memory Stick, **60 fps** por defecto (30 fps en
  los ajustes).
- Funciona en todos los modelos de PSP, incluida la PSP-1000 (32 MB), y en
  PPSSPP.

## Versiones del juego probadas

El port se hizo y probó exactamente con estas versiones de Android. **Usa precisamente estas**: el constructor rechaza las demás.

| Juego | Versión | Paquete |
|---|---|---|
| Tomb of the Mask | **1.15.1** (recomendada) | `com.playgendary.tom` |
| Tomb of the Mask | **1.2.28** | `com.happymagenta.fromcore` |
| Tomb of the Mask: Color | **1.10.57** | `com.playgendary.tombpaint` |

## Qué necesitas

1. **Tomb of the Mask para Android**: tu propio archivo `.apk`, `.xapk` o
   `.apkm`. El constructor acepta exactamente estas dos versiones:

   | Versión | Paquete | Notas |
   |---|---|---|
   | **1.15.1** (recomendada) | `com.playgendary.tom` | 550 niveles, 40 máscaras, interruptores de pared |
   | **1.2.28** | `com.happymagenta.fromcore` | 300 niveles, 16 máscaras, sin interruptores de pared; las funciones que le faltan al paquete se ocultan |

   El constructor muestra otras versiones, pero no las usa (la 1.26.1 y
   posteriores guardan parte de sus datos en un servidor).
2. **El constructor** para tu ordenador, desde las
   [versiones publicadas](https://github.com/entitybtw/totm-psp/releases/latest).
3. Una PSP con firmware personalizado o el emulador PPSSPP.

Nada más: ni claves, ni archivos de proyecto adicionales, ni conexión a
internet durante la construcción.

## El constructor

El constructor es un conversor. Lee los niveles, el arte, los sonidos, las
fuentes, los textos y los datos de balance de tu paquete y los empaqueta, junto
con el motor de PSP, en un único `EBOOT.PBP`. El mismo programa tiene una
ventana y una línea de comandos.

### Descarga

| Archivo | Sistema |
|---|---|
| `totm-builder.exe` | Windows 10/11, 64-bit |
| `totm-builder-bin` | Linux x86-64 |
| `totm_builder-<version>-py3-none-any.whl` | cualquier sistema con Python 3.10+ (`pip install`) |

Cada build es un único archivo que no necesita instalar nada más; en Linux primero dale permiso de ejecución (`chmod +x`). Sin argumentos abre la ventana; con `build` / `scan` funciona en la terminal:

```sh
./totm-builder-bin            # GUI
./totm-builder-bin build      # CLI
./totm-builder-bin --help
```

### Construir en la ventana

1. Inicia el constructor (sin argumentos abre la ventana).
2. Pulsa **Find files** («Buscar archivos») y elige la carpeta con tu paquete,
   o elige tú mismo el archivo del paquete. La ventana muestra qué juego y qué
   versión ha encontrado.
3. Opcional: cambia la carpeta de salida, el título en el menú de la PSP, el
   nombre de la carpeta, el icono (`ICON0`, ajustado a 144×80) o el fondo
   (`PIC1`, ajustado a 480×272).
4. Pulsa **BUILD** («Construir»). Los pasos y su progreso se muestran en la
   ventana; una construcción suele tardar menos de un minuto.
5. Pulsa **Open folder** («Abrir carpeta») para ver el resultado: una carpeta
   `TombOfTheMask` con `EBOOT.PBP` dentro.

**Icono y fondo:** con la casilla **Make them from the game logo** activada (por defecto) el constructor toma el logo de tu paquete, lo pone sobre negro y crea `ICON0` y `PIC1` con vista previa. Tus propias imágenes los sustituyen.

### Construir desde la línea de comandos

Pon tu paquete en una carpeta y ejecuta, en esa carpeta:

```sh
totm-builder build
```

o indica el archivo y la carpeta de salida:

```sh
totm-builder build --apk ~/Downloads/com.playgendary.tom_1.15.1.apk -o ~/psp
```

Más ejemplos:

```sh
totm-builder scan ~/Downloads                 # listar los archivos del juego en una carpeta
totm-builder build --dir ~/Downloads          # buscar el paquete ahí
totm-builder build --title "TotM" --icon my_icon.png
totm-builder build --no-input -q              # para scripts: no preguntar nunca, mostrar solo el resultado
totm-builder gui                              # abrir la ventana
```

Si una carpeta contiene más de un paquete utilizable, el constructor pregunta
cuál usar (con `--no-input` termina con un error en su lugar).

### Todas las opciones

`totm-builder build`:

| Opción | Significado | Valor por defecto |
|---|---|---|
| `--apk FILE` | el paquete (`.apk` / `.xapk` / `.apkm`) | se busca en `--dir` |
| `--dir DIR` | dónde buscar el paquete | la carpeta actual |
| `-o`, `--out DIR` | carpeta de salida | la carpeta actual |
| `--game totm\|color` | qué juego construir | el juego al que corresponde el paquete |
| `--title TEXT` | título en el menú de la PSP | `Tomb Of The Mask` |
| `--folder NAME` | nombre de la carpeta en `PSP/GAME` | `TombOfTheMask` |
| `--icon IMAGE` | imagen `ICON0`, ajustada a 144×80 | el logotipo del juego |
| `--background IMAGE` | imagen `PIC1`, ajustada a 480×272 | ninguna |
| `--engine EBOOT` | usar otro motor `EBOOT.PBP` | el motor incluido |
| `--data-file` | escribir también los datos como un `TOTM.DAT` aparte (pruebas en emulador) | desactivado |
| `-v`, `--verbose` | mostrar cada paso de extracción | desactivado |
| `-q`, `--quiet` | mostrar solo los errores y la ruta del resultado | desactivado |
| `--no-input` | no preguntar nunca; error si no se encuentra ningún paquete | desactivado |

Otros comandos: `totm-builder scan [DIR]`, `totm-builder gui`,
`totm-builder --version`, `totm-builder build --help`.

### Qué hace el constructor

1. **Comprueba el paquete**: el juego, la versión y que esté completo.
2. **Niveles**: los niveles de la historia y las secciones del arcade.
3. **Sonidos y música**: decodifica los bancos de sonido del juego y los
   remuestrea para la PSP.
4. **Arte, fuentes y textos**: sprites, atlas de tiles y las fuentes de glifos
   de los diez idiomas, convertidos a texturas de PSP con paletas.
5. **Balance**: precios, potenciadores, experiencia, misiones y máscaras,
   leídos del código y los datos del juego. Las funciones que le faltan a tu
   versión se desactivan.
6. **Empaquetado**: un único archivo de datos dentro del `EBOOT.PBP`, con el
   icono y el título.

Todo ocurre en una carpeta temporal que se borra después; solo queda el
`EBOOT.PBP` terminado. El resultado es para tu propia PSP: no lo compartas,
contiene los archivos del juego.

### Problemas

- **«No game file found»** (no se encontró ningún archivo del juego): indica
  el archivo con `--dir` o `--apk`, o usa **Find files** en la ventana. Los
  paquetes divididos deben ser el `.xapk` / `.apkm` completo, no una de las
  partes `.apk` que contiene.
- **La versión aparece en la lista pero no se usa**: solo se admiten 1.15.1 y
  1.2.28 (ver arriba).
- **Una construcción falla**: vuelve a ejecutarla con `-v` y abre una
  incidencia con la salida.

## Instalación en la PSP

Copia la carpeta `TombOfTheMask` (con `EBOOT.PBP` dentro) a `PSP/GAME/` en la
Memory Stick e inicia el juego desde el menú Juego. En PPSSPP, abre ese
`EBOOT.PBP`.

## Controles

| Botón | Acción |
|---|---|
| Cruceta | Moverse; en los menús, pasar de un botón a otro |
| X | Pulsar; pulsa X dos veces en un nivel para obtener un escudo |
| O | Atrás; en un nivel, pausa |
| START | Pausa |
| L / R | Pestañas del menú |
| TRIANGLE | Cofre |
| Stick analógico | Cursor |

## Partidas guardadas y ajustes

El progreso, las monedas, las máscaras y los ajustes se guardan en la Memory
Stick como una partida guardada normal de PSP. **Settings** («Ajustes»)
contiene: cargar, guardar y reiniciar el progreso; música; efectos de sonido;
60 fps (desactivado = 30 fps); créditos; el idioma (al principio inglés; el
botón recorre los diez idiomas uno tras otro).

## Estado

**Completo.** Todas las pantallas, modos y mecánicas del juego original están
portados; una prueba automática de rutas supera los 550 niveles de la historia,
y el juego se ha jugado de principio a fin en PPSSPP y en una PSP-1000 real.
Algunos detalles son distintos a propósito por la pantalla de la PSP (por
ejemplo, el agua en la pantalla de título). Los errores y las ideas son
bienvenidos en el
[gestor de incidencias](https://github.com/entitybtw/totm-psp/issues).

**Tomb of the Mask: Color** está portado como un motor aparte en el mismo repositorio: niveles, pintura, paletas, máscaras, revivir, menús y ajustes funcionan desde tu copia de Color 1.10.57. Detalles: [docs/COLOR.md](docs/COLOR.md).

## Compilar desde el código fuente

Necesitas la toolchain de [pspdev](https://github.com/pspdev/pspdev), un
compilador de C, Python 3.10+ y, para las pruebas de PSP, PPSSPP.

```sh
python3 -m venv .venv && .venv/bin/pip install -e builder
make engine                  # solo el motor: build/engine/EBOOT.PBP (sin datos del juego)
make game APK=<package>      # el juego completo mediante el constructor
make test                    # pruebas en el host (reglas, niveles, economía, constructor)
make test-psp                # prueba de arranque en PPSSPP sin interfaz (headless)
```

`APK` se busca primero en `~/totm-assets` (se cambia con `ASSETS_DIR`).
Para crear los paquetes independientes del constructor:
`builder/packaging/build.sh`.

Documentación para desarrolladores: [docs/README.md](docs/README.md)
(estructura y arquitectura), [docs/BUILDER.md](docs/BUILDER.md) (el
constructor en detalle), [docs/TESTING.md](docs/TESTING.md) (cada prueba y lo
que demuestra).

## Créditos y fuentes

### Juego y referencias

- **[Tomb of the Mask](https://play.google.com/store/apps/details?id=com.playgendary.tom)** de Playgendary: el juego original. Sus niveles, arte, fuentes, música, sonidos y textos se leen de tu copia de la versión para Android.
- **[Tomb of the Mask](https://scratch.mit.edu/projects/996379166)**, el proyecto de **JloAu** ([TurboWarp](https://turbowarp.org/996379166)): el comportamiento, los menús y el desarrollo de la historia que este port siguió al principio.
- **[NumPlay](https://github.com/Mason363/NumPlay)** de **Mason363** (GPL-3.0): las reglas de los niveles y del arcade en `src/arcade/`.
- **[Tomb of the Mask en Funox](https://funox.com/en/game/tomb-of-the-mask)** (la versión Unity WebGL): una referencia para las disposiciones, ventanas emergentes, la tienda, la rueda del cofre y las transiciones.
- **[Tomb of the Mask: Color en pg.io](https://pg.io/game/totm2)**: la referencia para el port de Color.

### Motor (PSP)

- **[pspdev / PSPSDK](https://github.com/pspdev/pspdev)**: la toolchain, las bibliotecas del SDK (`sceGu`, audio, controles, energía, RTC) y el empaquetado del EBOOT.
- **[stb_vorbis](https://github.com/nothings/stb)** de Sean Barrett (dominio público / MIT): el decodificador de música, incluido en el repositorio como `tools/vendor/stb_vorbis.c`.

### Constructor

- **[UnityPy](https://github.com/K0lb3/UnityPy)** de K0lb3: lee los recursos de Unity del paquete de Android.
- **[fmod_toolkit](https://github.com/K0lb3/fmod_toolkit)** de K0lb3, con la biblioteca FMOD: decodifica los bancos de sonido FSB5 del juego.
- **[Pillow](https://python-pillow.org)**, **[NumPy](https://numpy.org)**: procesamiento de imágenes y de muestras.
- **[python-soundfile](https://github.com/bastibe/python-soundfile)** (libsndfile) y **[python-soxr](https://github.com/dofuuz/python-soxr)** (libsoxr): codificación Vorbis y remuestreo del audio.
- **[Rich](https://github.com/Textualize/rich)**: la salida de la línea de comandos.
- **[PySide6 / Qt for Python](https://doc.qt.io/qtforpython-6/)**: la ventana del constructor.
- **[PyInstaller](https://pyinstaller.org)**: los paquetes independientes del constructor.

### Investigación y pruebas

- **[PPSSPP](https://www.ppsspp.org)**: el emulador usado para el desarrollo y para la prueba de arranque headless (`make test-psp`).

## Licencia

[GNU GPL v3.0](./LICENSE): las reglas del arcade proceden de código GPL-3.0,
por lo que el port en su conjunto es GPL-3.0. Los archivos propios del juego no
están cubiertos y no se distribuyen aquí.

Tomb of the Mask y Tomb of the Mask: Color son marcas de sus respectivos
propietarios y aquí solo se usan para nombrar los juegos con los que funciona
este port. Titulares de derechos con alguna duda: por favor,
[abrid un issue](https://github.com/entitybtw/totm-psp/issues).
