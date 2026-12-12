#!/bin/sh
# Move the user's own game packages and key files out of the repository tree.
#
# They are already git-ignored, so git is unaffected. Keeping them outside the
# tree keeps them out of the editor/agent context and out of `make`'s default
# search path. Nothing is deleted: files are moved to $TOTM_ASSETS_DIR
# (default: ~/totm-assets), which the Makefile reads first.
#
#   tools/isolate_assets.sh --dry-run   show what would move
#   tools/isolate_assets.sh             move
set -eu

dest="${TOTM_ASSETS_DIR:-$HOME/totm-assets}"
repo="$(cd "$(dirname "$0")/.." && pwd)"
dry=""

if [ "${1:-}" = "--dry-run" ]; then
    dry=1
fi

mkdir -p "$dest"

find "$repo" -maxdepth 1 -type f \
    \( -iname '*.apk' -o -iname '*.xapk' -o -iname '*.apks' -o -iname '*.obb' \
       -o -iname '*.nsp' -o -iname '*.xci' -o -iname '*.ipa' \
       -o -iname '*.sb3' -o -iname '*.keys' \) -print | while IFS= read -r f; do
    name="$(basename "$f")"
    if [ -n "$dry" ]; then
        echo "would move: $name -> $dest/"
    else
        echo "moving: $name -> $dest/"
        mv -n "$f" "$dest/"
    fi
done

echo "assets dir: $dest"
