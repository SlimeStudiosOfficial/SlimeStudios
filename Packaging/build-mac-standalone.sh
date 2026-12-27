#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
[[ "$(uname -s)" == Darwin ]] || { echo "Run on macOS"; exit 1; }
VERSION=3.8.0
BUILD="$PWD/build-standalone-release"
DIST="$PWD/dist/standalone-mac"
python3 Tools/VerifyProtected.py
cmake -S . -B "$BUILD" -DCMAKE_BUILD_TYPE=Release '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64' -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 -DLIL_SLAM2_FORMATS=Standalone
cmake --build "$BUILD" --config Release --parallel 3
ctest --test-dir "$BUILD" -C Release --output-on-failure
APP="$BUILD/LilSlam2App_artefacts/Release/Standalone/Lil Slam2.app"
test -d "$APP"
PLIST="$APP/Contents/Info.plist"
EXE="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' "$PLIST")"
/usr/libexec/PlistBuddy -c 'Print :NSMicrophoneUsageDescription' "$PLIST" >/dev/null
ARCHS="$(lipo -archs "$APP/Contents/MacOS/$EXE")"
echo "Universal binary architectures: $ARCHS"
[[ " $ARCHS " == *" arm64 "* && " $ARCHS " == *" x86_64 "* ]]
codesign --force --deep --sign - --timestamp=none "$APP"
codesign --verify --deep --strict "$APP"
mkdir -p "$DIST"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
STAGE="$TMP/Lil Slam2"
mkdir -p "$STAGE"
ditto "$APP" "$STAGE/Lil Slam2.app"
cp LICENSE NOTICE "$STAGE/"
cat > "$STAGE/Read me.txt" <<'README'
Lil Slam2 — version 3.8.0
by Slime Studios
macOS Universal standalone app (Intel and Apple Silicon, macOS 11+)

Move Lil Slam2.app into your Applications folder and open it.
Select your guitar interface and output under Audio/MIDI Settings.
No DAW or VST3 installation is required.

The application is ad-hoc signed, not Developer ID signed or notarized.
macOS may display a security warning. Verify the download hash before opening.
Source, license and releases: https://github.com/SlimeStudiosOfficial/SlimeStudios
README
ZIP="$DIST/Lil_Slam2_${VERSION}_macOS_Universal_Standalone.zip"
/usr/bin/ditto -c -k --sequesterRsrc --keepParent "$STAGE" "$ZIP"
test -s "$ZIP"
unzip -tq "$ZIP"
(cd "$DIST" && shasum -a 256 "$(basename "$ZIP")" > "$(basename "$ZIP").sha256")
