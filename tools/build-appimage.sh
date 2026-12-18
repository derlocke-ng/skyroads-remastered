#!/usr/bin/env bash
# Package the same static SDL build that passed CTest. Only stage release files.
set -euo pipefail
cd "$(dirname "$0")/.."
package=${1:-package}
dist=${2:-dist}
version=$(<VERSION)
mkdir -p "$dist"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

runtime=${APPIMAGE_RUNTIME:-$work/runtime-x86_64}
if [[ -z ${APPIMAGE_RUNTIME:-} ]]; then
    curl --fail --location --retry 3 --silent --show-error \
        https://github.com/AppImage/type2-runtime/releases/download/continuous/runtime-x86_64 \
        -o "$runtime"
fi
printf '%s  %s\n' 617aa77314d57c8b8e4fae9c3f0b35af7b30d5529cb69e98f64f92510ed98a46 "$runtime" | sha256sum --check

app=$work/AppDir
mkdir "$app"
install -m755 "$package/skyroads" "$app/skyroads"
strip --strip-unneeded "$app/skyroads"
install -m644 "$package"/{README.md,LICENSE-SDL3.txt,LICENSE-Nuked-OPL3.txt} native/skyroads.svg "$app/"
ln -s skyroads "$app/AppRun"
ln -s skyroads.svg "$app/.DirIcon"
cat > "$app/skyroads.desktop" <<'DESKTOP'
[Desktop Entry]
Type=Application
Name=SkyRoads Remastered
Icon=skyroads
Exec=skyroads %f
Categories=Game;ArcadeGame;
Terminal=false
DESKTOP

output="$dist/SkyRoads-x86_64.AppImage"
mksquashfs "$app" "$work/game.squashfs" -noappend -root-owned -comp zstd -no-progress -quiet
cat "$runtime" "$work/game.squashfs" > "$work/game.AppImage"
chmod +x "$work/game.AppImage"
(
    cd "$work"
    ./game.AppImage --appimage-extract-and-run --version | grep -Fx "SkyRoads Remastered v$version"
    SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy ./game.AppImage --appimage-extract-and-run \
        --saves prefs --frames 2 --shot launcher.bmp
    test -s launcher.bmp
)
install -m755 "$work/game.AppImage" "$output"
