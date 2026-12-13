#!/bin/sh
# Boot-test frame dumps against a reference, for refactors that must not
# change a pixel. The dumps hold game art: they stay in build/ (git-ignored).
#   test/frames.sh ref    record build/frames/ref
#   test/frames.sh cmp    record build/frames/new, compare byte for byte
# Time sources (dt, seeds, vcount stripe phase, congrats pick) are pinned in
# the boot-test builds, so two runs of one tree give identical dumps.
set -e
mode=${1:?usage: test/frames.sh ref|cmp}
lang=${TEST_LANG:-ru}
case $mode in ref) out=build/frames/ref ;; cmp) out=build/frames/new ;; *) echo "usage: $0 ref|cmp" >&2; exit 2 ;; esac
rm -rf "$out"; mkdir -p "$out/totm" "$out/lang" "$out/color"
rm -f build/test/*.raw build/color/test/*.raw
${MAKE:-make} -s test-psp
mv build/test/*.raw "$out/totm/"
${MAKE:-make} -s test-lang TEST_LANG="$lang"
mv build/test/*.raw "$out/lang/"
${MAKE:-make} -s test-psp-color
mv build/color/test/*.raw "$out/color/"
[ "$mode" = ref ] && { echo "reference: $(find "$out" -name '*.raw' | wc -l) frames"; exit 0; }
n=0
for f in $(cd build/frames/ref && find . -name '*.raw' | sort); do
    cmp -s "build/frames/ref/$f" "$out/$f" || { echo "differs: $f"; n=$((n + 1)); }
done
for f in $(cd "$out" && find . -name '*.raw' | sort); do
    [ -e "build/frames/ref/$f" ] || { echo "new: $f"; n=$((n + 1)); }
done
echo "frames: $(find "$out" -name '*.raw' | wc -l), mismatches: $n"
[ $n -eq 0 ]
