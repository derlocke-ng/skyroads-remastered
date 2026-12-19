#!/usr/bin/env bash
# Package the same static SDL build that passed CTest. Only stage release files.
set -euo pipefail
cd "$(dirname "$0")/.."
package=${1:-package}
dist=${2:-dist}
version=$(<VERSION)
image=SkyRoads-x86_64.AppImage
repo=${GITHUB_REPOSITORY:-derlocke-ng/skyroads-remastered}
update="gh-releases-zsync|${repo%/*}|${repo#*/}|latest|$image.zsync"
mkdir -p "$dist"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

# appimagetool bundles mksquashfs, desktop-file-validate and zsyncmake.
stage_tool() {
    local source=$1 release=$2 digest=$3 target="$work/${2##*/}"
    if [[ -n "$source" ]]; then
        cp "$source" "$target"
    else
        curl --fail --location --retry 3 --silent --show-error \
            "https://github.com/AppImage/$release" -o "$target"
    fi
    printf '%s  %s\n' "$digest" "$target" | sha256sum --check
}
stage_tool "${APPIMAGETOOL:-}" appimagetool/releases/download/1.9.1/appimagetool-x86_64.AppImage \
    ed4ce84f0d9caff66f50bcca6ff6f35aae54ce8135408b3fa33abfc3cb384eb0
stage_tool "${APPIMAGE_RUNTIME:-}" type2-runtime/releases/download/20251108/runtime-x86_64 \
    2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d

app=$work/AppDir
mkdir "$app"
install -m755 "$dist/SkyRoads-Linux-x86_64" "$app/skyroads"
install -m644 "$package"/{README.md,LICENSE,LICENSE-SDL3.txt,LICENSE-miniz.txt,LICENSE-Nuked-OPL3.txt} \
    tools/LICENSE-AppImage-runtime.txt native/skyroads.svg "$app/"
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

(
    cd "$work"
    chmod +x appimagetool-x86_64.AppImage
    # Keep the zsync URL relative to the release asset, even inside another AppImage.
    OWD="$PWD" ARCH=x86_64 VERSION="$version" ./appimagetool-x86_64.AppImage \
        --appimage-extract-and-run --runtime-file "$PWD/runtime-x86_64" -u "$update" AppDir "$image"

    "./$image" --appimage-updateinformation | grep -Fx "$update"
    "./$image" --appimage-extract
    cmp AppDir/LICENSE squashfs-root/LICENSE
    cmp AppDir/LICENSE-AppImage-runtime.txt squashfs-root/LICENSE-AppImage-runtime.txt
    grep -Fx "X-AppImage-Version=$version" squashfs-root/skyroads.desktop
    sha1=$(sha1sum "$image")
    grep -aFx "Filename: $image" "$image.zsync"
    grep -aFx "URL: $image" "$image.zsync"
    grep -aFx "SHA-1: ${sha1%% *}" "$image.zsync"

    "./$image" --appimage-extract-and-run --version | grep -Fx "SkyRoads Remastered v$version"
    SDL_VIDEO_DRIVER=dummy SDL_AUDIO_DRIVER=dummy "./$image" --appimage-extract-and-run \
        --saves prefs --frames 2 --shot launcher.bmp
    test -s launcher.bmp
)
install -m755 "$work/$image" "$dist/"
install -m644 "$work/$image.zsync" "$dist/"
