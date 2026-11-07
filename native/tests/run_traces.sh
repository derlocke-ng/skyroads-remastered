#!/bin/sh
# Replay DEMO.REC and a fixed set of smoke runs through the ported physics
# and compare the outcome lines with tests/expected.txt.
#
#   native/tests/run_traces.sh [build-dir] [gamedir]
set -eu
here=$(cd "$(dirname "$0")" && pwd)
root=$(cd "$here/../.." && pwd)
build=${1:-$root/native/build}
game=${2:-$root/skyroads-dos}
out=$(mktemp)
trap 'rm -f "$out"' EXIT
"$build/simtrace" "$game" demo > "$out" || true
for l in 1 5 11 20 27 30; do "$build/simtrace" "$game" run $l --max 20000 >> "$out" || true; done
if diff -u "$here/expected.txt" "$out"; then
  echo "traces OK"
else
  echo "traces DIFFER"; exit 1
fi
