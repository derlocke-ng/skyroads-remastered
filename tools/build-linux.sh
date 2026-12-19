#!/usr/bin/env bash
# Stage the standalone executable first. AppImage tooling is optional.
set -euo pipefail
cd "$(dirname "$0")/.."
package=${1:-package}
dist=${2:-dist}
mkdir -p "$dist"
bin=SkyRoads-Linux-x86_64
install -m755 "$package/skyroads" "$dist/$bin"
install -m644 "$package/LICENSE" "$dist/LICENSE"
strip --strip-unneeded "$dist/$bin"
{
    echo "SDL 3.4.18"
    cat "$package/LICENSE-SDL3.txt"
    echo
    echo "miniz 3.1.0"
    cat "$package/LICENSE-miniz.txt"
    echo
    echo "Nuked OPL3, Copyright (C) 2013-2020 Nuke.YKT"
    echo "LGPL 2.1 or later"
    cat "$package/LICENSE-Nuked-OPL3.txt"
} > "$dist/THIRD-PARTY-NOTICES.txt"

version=$(<VERSION)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
cd "$dist"
"./$bin" --version | grep -Fx "SkyRoads Remastered v$version"
"./$bin" --license | grep -F "/releases/tag/v$version"
SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy "./$bin" --saves "$work/prefs" --frames 2 --shot "$work/launcher.bmp"
test -s "$work/launcher.bmp"
sha256sum "$bin" LICENSE THIRD-PARTY-NOTICES.txt > linux.sha256
