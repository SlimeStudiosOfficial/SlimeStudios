#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
[[ "$(uname -s)" == Darwin ]] || { echo "Run on a Mac or macOS CI runner"; exit 1; }
VERSION=3.8.0
BUILD="$PWD/build-vst3-mac"
DIST="$PWD/dist/mac"
shasum -a 256 -c PROTECTED-AUDIO-SHA256.txt
cmake -S . -B "$BUILD" -DCMAKE_BUILD_TYPE=Release '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 -DLIL_SLAM2_FORMATS=VST3
cmake --build "$BUILD" --config Release --parallel 3
ctest --test-dir "$BUILD" -C Release --output-on-failure
PLUGIN="$BUILD/LilSlam2App_artefacts/Release/VST3/Lil Slam2.vst3"
BIN="$PLUGIN/Contents/MacOS/Lil Slam2"
test -f "$BIN"
ARCHS="$(lipo -archs "$BIN")"
echo "Universal binary architectures: $ARCHS"
[[ " $ARCHS " == *" arm64 "* && " $ARCHS " == *" x86_64 "* ]]
codesign --force --sign "${MAC_APP_SIGN_IDENTITY:--}" --timestamp=none "$PLUGIN"
codesign --verify --deep --strict "$PLUGIN"
mkdir -p "$DIST"
# The package contains only the plug-in bundle, in the standard system VST3 path.
PKG="$DIST/Lil_Slam2_3.8.0_macOS_Universal_VST3.pkg"
ARGS=(--component "$PLUGIN" --identifier com.independentaudio.lilslam2.vst3.pkg --version "$VERSION" --install-location /Library/Audio/Plug-Ins/VST3)
if [[ -n "${MAC_INSTALLER_SIGN_IDENTITY:-}" ]]; then ARGS+=(--sign "$MAC_INSTALLER_SIGN_IDENTITY"); fi
pkgbuild "${ARGS[@]}" "$PKG"
pkgutil --payload-files "$PKG" > "$DIST/Package-contents.txt"
grep -q 'Lil Slam2.vst3' "$DIST/Package-contents.txt"
(cd "$DIST" && shasum -a 256 "$(basename "$PKG")" > SHA256.txt)
