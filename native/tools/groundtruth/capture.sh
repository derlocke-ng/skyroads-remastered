#!/bin/sh
# Run the ground-truth rig in the devcontainer image via podman (from the host).
#
#   native/tools/groundtruth/capture.sh setup          # game dir -> native/re/gt/game
#   native/tools/groundtruth/capture.sh boot           # one screenshot per boot step (intro, menu) -> native/re/gt/out
#   native/tools/groundtruth/capture.sh demo           # let the attract-mode demo (DEMO.REC) run, shoot every 2 s
#   native/tools/groundtruth/capture.sh run TAG STEPS...   # arbitrary gt.py step list
#
set -eu
root=$(cd "$(dirname "$0")/../.." && pwd)/..
root=$(cd "$root" && pwd)
gt=$root/native/re/gt
img=${SKYROADS_IMAGE:-localhost/skyroads-dev}

setup() {
  mkdir -p "$gt/game" "$gt/out" "$gt/ref"
  cp "$root"/skyroads-dos/*.LZS "$root"/skyroads-dos/*.DAT "$root"/skyroads-dos/*.SND "$root"/skyroads-dos/*.PCX \
     "$root"/skyroads-dos/*.REC "$root"/skyroads-dos/SKYROADS.EXE "$gt/game/"
  # Fresh config: VGA, keyboard, no roads completed (progress flags are in the CFG).
  cp "$root/skyroads-dos/SKYROADS.CFG" "$gt/game/SKYROADS.CFG"
}

run() {
  tag=$1; shift
  podman run --rm --userns=keep-id --user "$(id -u):$(id -g)" -e HOME=/tmp \
    -v "$gt/game:/game:z" -v "$gt/out:/out:z" -v "$root:/ws:z" -w /ws "$img" \
    python3 native/tools/groundtruth/gt.py --tag "$tag" "$@"
}

boot() {
  # Logo -> intro/credits -> main menu. Any key skips the intro.
  run boot wait:3 shot:logo wait:4 shot:intro key:space wait:2 shot:menu
}

demo() {
  # Wait on the main menu without input: the game plays DEMO.REC on the demo road.
  steps="wait:3 key:space wait:2 shot:menu"
  i=0
  while [ $i -lt 40 ]; do steps="$steps wait:2 shot:demo$i"; i=$((i + 1)); done
  # shellcheck disable=SC2086
  run demo $steps
}

case ${1:-} in
  setup) setup ;;
  boot) boot ;;
  demo) demo ;;
  run) shift; run "$@" ;;
  *) sed -n 2,8p "$0"; exit 2 ;;
esac
