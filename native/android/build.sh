#!/usr/bin/env bash
# Build the native engine and SDLActivity from the same SDL sources.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd)
build="$root/build-android"
sdk=${ANDROID_HOME:?Set ANDROID_HOME to the Android SDK}
ndk=${ANDROID_NDK_HOME:-"$sdk/ndk/28.2.13676358"}
platform="$sdk/platforms/${ANDROID_PLATFORM_NAME:-android-36}/android.jar"
export PATH="$sdk/build-tools/${ANDROID_BUILD_TOOLS:-36.0.0}:$PATH"
version=$(<"$root/../VERSION")
code=$("$root/android/version-code.sh" "$version")
out=${1:-"$root/../dist/SkyRoads-Android.apk"}
mkdir -p "$build" "$(dirname "$out")"
work=$(mktemp -d "$build/package.XXXXXX")
trap 'rm -rf "$work"' EXIT
mkdir -p "$work/classes" "$work/assets"
sdl=${SDL_SOURCE:-"$build/SDL"}
if [[ ! -f "$sdl/CMakeLists.txt" ]]; then
    git clone --depth=1 --branch release-3.4.18 https://github.com/libsdl-org/SDL.git "$sdl"
fi
for abi in arm64-v8a x86_64; do
    obj="$build/$abi"
    cmake -G Ninja -S "$root" -B "$obj" -DCMAKE_TOOLCHAIN_FILE="$ndk/build/cmake/android.toolchain.cmake" \
        -DANDROID_ABI="$abi" -DANDROID_PLATFORM=android-26 -DANDROID_SUPPORT_FLEXIBLE_PAGE_SIZES=ON \
        -DFETCHCONTENT_SOURCE_DIR_SDL3="$sdl" -DCMAKE_BUILD_TYPE=Release
    cmake --build "$obj" --target skyroads --parallel "${JOBS:-4}"
    mkdir -p "$work/lib/$abi"
    cp "$obj/libmain.so" "$obj/_deps/sdl3-build/libSDL3.so" "$work/lib/$abi/"
    "$ndk/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip" --strip-unneeded "$work/lib/$abi/"*.so
done
cp "$root/../LICENSE" "$root/../README.md" "$work/assets/"
cp "$sdl/LICENSE.txt" "$work/assets/LICENSE-SDL3.txt"
cp "$obj/LICENSE-miniz.txt" "$obj/LICENSE-Nuked-OPL3.txt" "$work/assets/"

find "$sdl/android-project/app/src/main/java" -name '*.java' -print0 |
    xargs -0 javac -encoding UTF-8 -source 8 -target 8 -bootclasspath "$platform" -d "$work/classes"
jar cf "$work/classes.jar" -C "$work/classes" .
d8 --min-api 26 --lib "$platform" --output "$work" "$work/classes.jar"
aapt2 compile --dir "$root/android/res" -o "$work/icons.zip"
aapt2 link -I "$platform" --manifest "$root/android/AndroidManifest.xml" -A "$work/assets" \
    --version-name "$version" --version-code "${SR_VERSION_CODE:-$code}" -o "$work/base.apk" "$work/icons.zip"
(cd "$work" && zip -q -0 base.apk classes.dex lib/*/*.so)
zipalign -P 16 -f 4 "$work/base.apk" "$work/aligned.apk"

# CI hands the aligned APK to the protected release job. Local builds use a development key.
if [[ ${SR_ANDROID_UNSIGNED:-0} == 1 ]]; then
    cp "$work/aligned.apk" "$out"
else
    key=${SR_ANDROID_KEYSTORE:-"$HOME/.android/skyroads-debug.jks"}
    if [[ ! -f "$key" ]]; then
        mkdir -p "$(dirname "$key")"
        keytool -genkeypair -keystore "$key" -storepass android -keypass android -alias skyroadsdebug \
            -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=SkyRoads Development"
    fi
    apksigner sign --v4-signing-enabled false --ks "$key" --ks-pass pass:android --out "$out" "$work/aligned.apk"
    apksigner verify --verbose "$out"
fi
zipalign -c -P 16 4 "$out"
unzip -p "$out" assets/LICENSE | cmp "$root/../LICENSE" -
aapt2 dump badging "$out" > "$work/package.txt"
grep -F "versionName='$version'" "$work/package.txt"
for abi in arm64-v8a x86_64; do
    unzip -tq "$out" "lib/$abi/libmain.so" "lib/$abi/libSDL3.so"
done
echo "$out"
