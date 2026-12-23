#!/bin/bash
set -euo pipefail
cd "$(cd "$(dirname "$0")" && pwd)"

if [[ "$(uname -s)" != Darwin ]]; then echo 'This installer is for macOS.' >&2; exit 1; fi
if ! command -v python3 >/dev/null; then echo 'Python 3 is required for the standalone channel-picker patch.' >&2; exit 1; fi
if ! command -v cmake >/dev/null; then echo 'CMake is required (install via: brew install cmake).' >&2; exit 1; fi
if ! xcode-select -p >/dev/null 2>&1; then echo 'Install Apple command line tools first: xcode-select --install' >&2; exit 1; fi

echo "1/4 Verifying protected Studio Master audio core checksums..."
shasum -a 256 -c PROTECTED-AUDIO-SHA256.txt

if [[ ! -f Assets/lil_slam2_ui.html || ! -f Assets/slime_studios_intro.webp || ! -f Assets/lil_slam2_chassis.webp || ! -f Assets/slime_00.webp || ! -f Assets/slime_43.webp || ! -f Assets/pipes_00.webp || ! -f Assets/pipes_glow.webp || ! -f Assets/pipes_mask.webp || ! -f Assets/logo_cohesive_hi.webp || ! -f Assets/logo_mask.webp || ! -f Assets/cavity_tubes_hi.webp || ! -f Assets/cavity_res_hi.webp || ! -f Assets/cavity_velvet_bounce.webp || ! -f Assets/crackles_v4.webp ]]; then
  echo "Missing Lil Slam2 visual assets in Assets/." >&2
  exit 1
fi

BUILD="$PWD/build-standalone-mac"
ARCH="${PB_ARCH:-arm64}"
ARGS=(-S "$PWD" -B "$BUILD" -DCMAKE_BUILD_TYPE=Release "-DCMAKE_OSX_ARCHITECTURES=$ARCH" -DBUILD_PLUGIN=ON)

if [[ -z "${JUCE_PATH:-}" && -f "$HOME/Downloads/Pure_Brutality_Preamp 2/build-standalone-mac/_deps/juce-src/CMakeLists.txt" ]]; then
  JUCE_PATH="$HOME/Downloads/Pure_Brutality_Preamp 2/build-standalone-mac/_deps/juce-src"
fi
if [[ -z "${JUCE_PATH:-}" && -f "$HOME/Downloads/eb/build-mac/_deps/juce-src/CMakeLists.txt" ]]; then
  JUCE_PATH="$HOME/Downloads/eb/build-mac/_deps/juce-src"
fi
if [[ -n "${JUCE_PATH:-}" ]]; then ARGS+=("-DJUCE_PATH=$JUCE_PATH"); fi

echo "2/4 Configuring & building Lil Slam2 + all 19 audio core tests..."
cmake "${ARGS[@]}"
cmake --build "$BUILD" --config Release --target \
  studio_compressor_tests studio_master_tests tone_master_tests winter_master_tests winter_motion_tests \
  chugzilla_integrity_tests pure_tuner_tests pure_bass_tests death_dsp_tests \
  pure_clip_visual_tests pure_startup_visual_tests pure_scream_tests pure_noise_tests \
  pure_headroom_tests pure_input_tests pure_cabinet_tests pure_forward_tests \
  pure_song_cab_tests pure_startup_preset_tests LilSlam2App_Standalone --parallel 4

echo "3/4 Running all 19 audio regression tests..."
ctest --test-dir "$BUILD" -C Release --output-on-failure

APP="$(find "$BUILD/LilSlam2App_artefacts" -type d -name 'Lil Slam2.app' -print -quit)"
if [[ -z "$APP" || ! -d "$APP" ]]; then echo 'Standalone application bundle not found.' >&2; exit 1; fi

echo "4/4 Signing & installing ~/Applications/Lil Slam2.app..."
TARGET="$HOME/Applications"
mkdir -p "$TARGET"
STAGE="$(mktemp -d "$TARGET/.lilslam2.XXXXXX")"
trap 'rm -rf "$STAGE"' EXIT

COPY="$STAGE/Lil Slam2.app"
ditto "$APP" "$COPY"

PLIST="$COPY/Contents/Info.plist"
EXE=$(/usr/libexec/PlistBuddy -c 'Print :CFBundleExecutable' "$PLIST")
/usr/libexec/PlistBuddy -c 'Print :NSMicrophoneUsageDescription' "$PLIST" >/dev/null
lipo -verify_arch "$ARCH" "$COPY/Contents/MacOS/$EXE"

codesign --force --deep --sign - --timestamp=none "$COPY"
codesign --verify --deep --strict "$COPY"

DEST="$TARGET/Lil Slam2.app"
BACKUP=""
if [[ -e "$DEST" ]]; then
  BACKUP_DIR="$HOME/Library/Application Support/Lil Slam2/backups"
  mkdir -p "$BACKUP_DIR"
  BACKUP="$(mktemp -d "$BACKUP_DIR/$(date +%Y%m%d-%H%M%S).XXXXXX")/Lil Slam2.app"
  mv "$DEST" "$BACKUP"
fi
if ! mv "$COPY" "$DEST"; then
  if [[ -n "$BACKUP" && -e "$BACKUP" ]]; then mv "$BACKUP" "$DEST"; fi
  exit 1
fi
codesign --verify --deep --strict "$DEST"

echo ""
echo "=================================================="
echo "  Installed: $DEST"
echo "=================================================="
echo "Winter Rampage, VST3 plugins, and ~/Library/Application Support/CHUGZILLA 2/Presets/ were untouched."
echo "Opening Lil Slam2..."
open "$DEST"
