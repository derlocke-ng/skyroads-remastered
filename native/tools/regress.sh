#!/bin/sh
# Regression run: decoders against the Python reference, then a headless
# render of every level (start position) and every top-down map.
#
#   native/tools/regress.sh [build-dir] [gamedir]
#
# Renders go to native/build/regress/ ; compare them with earlier runs or
# with real-game captures (native/tools/groundtruth/diff.py).
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
build=${1:-$root/native/build}
game=${2:-$root/skyroads-dos}
out=$build/regress
mkdir -p "$out"

python3 "$here/verify_extract.py" "$build" "$game"

n=$("$build/lzsinfo" "$game" | head -1 | cut -d' ' -f1)
i=0
while [ "$i" -lt "$n" ]; do
  "$build/dumplevel" "$game" "$i" "$out/level_$(printf %02d "$i").ppm"
  "$build/dumplevel" "$game" --map "$i" "$out/map_$(printf %02d "$i").ppm"
  i=$((i + 1))
done
echo "rendered $n levels to $out"
