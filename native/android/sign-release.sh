#!/usr/bin/env bash
# Only the protected publish job receives these credentials.
set -euo pipefail
umask 077
[[ $# == 2 ]] || { echo "Usage: $0 unsigned.apk signed.apk" >&2; exit 2; }
: "${ANDROID_KEYSTORE_BASE64:?Missing Android release keystore}"
: "${ANDROID_KEYSTORE_PASSWORD:?Missing Android release password}"
here=$(cd "$(dirname "$0")" && pwd)
export PATH="${ANDROID_HOME:?Set ANDROID_HOME}/build-tools/${ANDROID_BUILD_TOOLS:-36.0.0}:$PATH"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

printf '%s' "$ANDROID_KEYSTORE_BASE64" | base64 --decode > "$work/release.p12"
unset ANDROID_KEYSTORE_BASE64
apksigner sign --v4-signing-enabled false --ks "$work/release.p12" --ks-type PKCS12 \
    --ks-key-alias skyroads-release --ks-pass env:ANDROID_KEYSTORE_PASSWORD \
    --out "$work/signed.apk" "$1"
unset ANDROID_KEYSTORE_PASSWORD

apksigner verify --verbose --print-certs "$work/signed.apk" > "$work/cert.txt"
actual=$(sed -n 's/^Signer #[0-9]* certificate SHA-256 digest: //p' "$work/cert.txt")
expected=$(<"$here/release-cert.sha256")
if [[ ! $expected =~ ^[0-9a-f]{64}$ || $actual != "$expected" ]]; then
    echo "Unexpected Android signing certificate. Refusing to publish an incompatible update." >&2
    exit 1
fi
zipalign -c -P 16 4 "$work/signed.apk"
version=$(<"$here/../../VERSION")
code=$("$here/version-code.sh" "$version")
aapt2 dump badging "$work/signed.apk" > "$work/package.txt"
if ! grep -F "package: name='io.github.derlockeng.skyroads' versionCode='$code' versionName='$version'" "$work/package.txt"; then
    echo "Expected io.github.derlockeng.skyroads v$version ($code). Refusing to publish this APK." >&2
    exit 1
fi
echo "Verified Android certificate SHA-256: $actual"
install -m 644 "$work/signed.apk" "$2"
