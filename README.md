# Slime Studios — Lil Slam2

**Created by Matt Belcher / Slime Studios**

Lil Slam2 is a high-gain guitar distortion and cabinet simulation effect for tight, heavy guitar tones. Its original Studio Master audio engine is paired with a reactive black, purple and slime-green amplifier interface.

## Download Lil Slam2 3.7.5

Official installers are available on the [Releases page](https://github.com/matthewcbelcher-cmd/SlimeStudios/releases).

| Platform | Download file | Plug-in format |
|---|---|---|
| Windows 10/11 (64-bit) | `Lil_Slam2_3.7.5_Windows_x64_VST3_Setup.exe` | VST3 |
| macOS 11+ (Apple Silicon and Intel) | `Lil_Slam2_3.7.5_macOS_Universal_VST3.pkg` | Universal VST3 |
| macOS 11+ (Apple Silicon and Intel) | `Lil_Slam2_3.7.5_macOS_Universal_Standalone.zip` | Standalone app, no DAW required |

For the standalone ZIP, extract the app and move it to Applications. No DAW is required. For VST3, run the installer, then rescan VST3 plug-ins in your compatible DAW. Windows installs into the standard system VST3 directory; macOS uses `/Library/Audio/Plug-Ins/VST3`. The Windows installer includes Microsoft runtime prerequisites.

**Signing:** The Windows installer is not Authenticode-signed and the Mac packages are not Developer ID-signed or notarized (the plugin and standalone app use ad-hoc signatures). Operating-system warnings are possible. Verify your download against [SHA256SUMS.txt](SHA256SUMS.txt). GitHub hosting and matching checksums are not a malware safety guarantee. Do not override a warning unless you trust the file and its provenance.

## What's in 3.7.5

- High-gain distortion, always-on cabinet simulation, EQ, Boost, Bite, Gate, Scream, input/output metering and tuner.
- Approved original middle-tube animation, enhanced slime and velvet, and clean logo glow.
- Three-second Slime Studios opening: 2.5 seconds stationary, then a half-second fade.
- Same protected DSP and native plug-in identifiers as the approved version.

## Source code

This repository contains the complete current application's buildable source and artwork, including:

- [Source/Engine.h](Source/Engine.h) — original DSP/audio core (standard C++17).
- [Source/Plugin.cpp](Source/Plugin.cpp) — JUCE audio processor, parameters and host integration.
- [Source/ChugEditor.h](Source/ChugEditor.h) and [Assets/](Assets/) — editor, GUI and graphics.
- [CMakeLists.txt](CMakeLists.txt) — build configuration, pinning JUCE 8.0.6.
- [Packaging/](Packaging/) — native installer build scripts.
- [Tests/](Tests/) — DSP, integrity, and visual regression tests.
- [Presets/](Presets/) — factory reference preset.

The protected audio sources are byte-identical to the approved release; the six original checksums are in [PROTECTED-AUDIO-SHA256.txt](PROTECTED-AUDIO-SHA256.txt).

## Build from source

Requirements: CMake 3.22 or later, C++17 compiler, Python 3, Git and internet access to fetch pinned dependencies. For Windows, use Visual Studio 2022 with C++ tooling, NuGet, and Inno Setup 6.3+. For macOS, use Xcode or Command Line Tools. JUCE is fetched at tag 8.0.6; a local checkout can also be supplied with `-DJUCE_PATH=/path/to/JUCE`.

### macOS Universal VST3 package

```sh
bash Packaging/build-mac-vst3.sh
```

Installer output: `dist/mac/`.

### Windows x64 VST3 installer

From a Visual Studio-compatible PowerShell:

```powershell
.\Packaging\build-windows-vst3.ps1
```

Installer output: `dist/windows/`.

### Standalone macOS application

```sh
bash install-mac.sh
```

This builds and installs a standalone application in your user Applications folder, preserving existing presets. To create a distributable Universal standalone app ZIP without installing it, run `bash Packaging/build-mac-standalone.sh`. Output: `dist/standalone-mac/`. The official release workflow builds and attaches the standalone ZIP and its separate SHA-256 checksum.

### Regression tests (without JUCE)

```sh
cmake -S . -B build-tests -DBUILD_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-tests --parallel
ctest --test-dir build-tests --output-on-failure
python3 Tools/VerifyProtected.py
node Tests/SlimeIntroTimingTests.cjs
```

The official macOS and Windows builds passed 19 C++ regression tests and native headless pluginval strictness level 5. The startup timing test also passed. These results are not a certification of all hosts or configurations.

## MOD Dwarf and other Linux ports

Ports and contributions are welcome! The MOD Dwarf uses LV2 plug-ins, rather than the desktop VST3 packages. Start with the portable C++ DSP engine in `Source/Engine.h`, then wrap its parameters, state, latency and processing in an LV2 plug-in suited to the target's architecture and real-time constraints. The JUCE WebView desktop interface is not required to reuse the DSP; a device-appropriate control UI can be built separately. MOD Dwarf/LV2 is not yet implemented or tested in this release.

Please credit **Matt Belcher / Slime Studios** as the original developer, preserve applicable notices, and comply with the license for any distributed port.

## License

Copyright (C) 2026 Matt Belcher / Slime Studios.

The Lil Slam2 project is licensed under the [GNU Affero General Public License v3.0](LICENSE) (AGPL-3.0-only). Third-party components have their own licenses; see [NOTICE](NOTICE). There is no warranty. Contributions and modifications are welcome under the license.
