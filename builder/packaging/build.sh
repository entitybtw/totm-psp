#!/usr/bin/env bash
# Builds the builder for the OS it runs on -> dist/ (one file, CLI and window in one):
#   Linux:   dist/totm-builder-bin
#   macOS:   dist/totm-builder-macos
#   Windows: dist/totm-builder.exe          (run from Git Bash / MSYS)
#   all:     the Python wheel and source archive (pip install)
# Without a command the binary opens the window; `build`, `scan` work in a terminal.
# Needs: Python 3.10+ with venv, the engine EBOOT.PBP (ENGINE=..., default
# build/engine/EBOOT.PBP from `make engine`) and the Color engine EBOOT.PBP
# (COLOR_ENGINE=..., default build/color/EBOOT.PBP from `make engine-color`).
set -euo pipefail
ROOT=$(cd "$(dirname "$0")/../.." && pwd)
cd "$ROOT"
ENGINE=${ENGINE:-build/engine/EBOOT.PBP}
COLOR_ENGINE=${COLOR_ENGINE:-build/color/EBOOT.PBP}
PY=${PYTHON:-python3}
VER=$(sed -n 's/^__version__ = .\(.*\).$/\1/p' builder/totm_builder/__init__.py)
WORK=build/pkg
DIST=dist
[ -f "$ENGINE" ] || { echo "engine missing: $ENGINE (run make engine)" >&2; exit 1; }
[ -f "$COLOR_ENGINE" ] || { echo "Color engine missing: $COLOR_ENGINE (run make engine-color)" >&2; exit 1; }
mkdir -p "$WORK" "$DIST" builder/totm_builder/resources/engine builder/totm_builder/resources/engine-color
cp "$ENGINE" builder/totm_builder/resources/engine/EBOOT.PBP
cp "$COLOR_ENGINE" builder/totm_builder/resources/engine-color/EBOOT.PBP

if [ ! -x "$WORK/venv/bin/python" ] && [ ! -x "$WORK/venv/Scripts/python.exe" ]; then
  "$PY" -m venv "$WORK/venv"
fi
VPY="$WORK/venv/bin/python"; [ -x "$VPY" ] || VPY="$WORK/venv/Scripts/python.exe"
"$VPY" -m pip install -q --upgrade pip build pyinstaller
"$VPY" -m pip install -q ./builder

# the wheel and the source archive
"$VPY" -m build -q --outdir "$DIST" builder

case "$(uname -s)" in
  Linux*) OS=linux ;; Darwin*) OS=macos ;; MINGW*|MSYS*|CYGWIN*) OS=windows ;; *) OS=unknown ;;
esac
EXCLUDES=()
for m in QtNetwork QtQml QtQuick QtPdf QtSvg QtOpenGL QtDBus QtSql QtTest QtXml QtConcurrent QtPrintSupport \
         QtDesigner QtHelp QtMultimedia QtUiTools QtWebEngineCore tkinter; do
  EXCLUDES+=(--exclude-module "PySide6.$m"); done
case "$OS" in linux) NAME=totm-builder-bin ;; macos) NAME=totm-builder-macos ;; *) NAME=totm-builder ;; esac
"$VPY" -m PyInstaller --noconfirm --clean --log-level WARN --onefile \
  --name "$NAME" --distpath "$DIST" --workpath "$WORK/pyi" --specpath "$WORK" \
  --paths builder \
  --collect-all UnityPy --collect-all fmod_toolkit --collect-all archspec --collect-data soundfile \
  --collect-binaries soundfile --collect-binaries soxr --collect-data rich \
  --add-data "$ROOT/builder/totm_builder/port_strings.json:totm_builder" \
  --add-data "$ROOT/builder/totm_builder/fan_translations.json:totm_builder" \
  --add-data "$ROOT/builder/totm_builder/color_strings.json:totm_builder" \
  --add-data "$ROOT/builder/totm_builder/resources:totm_builder/resources" \
  --hidden-import totm_builder.gui --hidden-import totm_builder.gui_window --hidden-import totm_builder.cli --hidden-import totm_builder.detect --hidden-import totm_builder.build \
  --hidden-import totm_builder.assets --hidden-import totm_builder.audio --hidden-import totm_builder.container --hidden-import totm_builder.pbp \
  --hidden-import totm_builder.totm.extract --hidden-import totm_builder.totm.unity --hidden-import totm_builder.totm.levels \
  --hidden-import totm_builder.totm.sprites --hidden-import totm_builder.totm.font --hidden-import totm_builder.totm.pak \
  --hidden-import totm_builder.totm.preview --hidden-import totm_builder.totm.audio --hidden-import totm_builder.totm.lang_art --hidden-import totm_builder.totm.roulette_art \
  --hidden-import totm_builder.totm.splash_logos --hidden-import totm_builder.totm.level_versions --hidden-import totm_builder.il2cpp.enums \
  --hidden-import totm_builder.apk_manifest --hidden-import totm_builder.package --hidden-import totm_builder.banner --hidden-import totm_builder.totm.economy \
  --hidden-import totm_builder.il2cpp.consts --hidden-import totm_builder.il2cpp.methods --hidden-import totm_builder.il2cpp.serial \
  --hidden-import totm_builder.color.extract --hidden-import totm_builder.devtools \
  "${EXCLUDES[@]}" \
  builder/packaging/entry.py
chmod +x "$DIST/$NAME"* 2>/dev/null || true
rm -f builder/totm_builder/resources/engine/EBOOT.PBP builder/totm_builder/resources/engine-color/EBOOT.PBP
ls -la "$DIST"
