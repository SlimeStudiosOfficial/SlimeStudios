# Building and installing Lil Slam2

Lil Slam2 v3.8.0 is a C++17 audio plug-in built with JUCE 8.0.6. Build the tagged release to match the published release version:

```sh
git clone https://github.com/SlimeStudiosOfficial/SlimeStudios.git
cd SlimeStudios
git checkout v3.8.0
```

Requirements: CMake 3.22+, C++17 compiler, Git, Python 3, Node.js for the startup timing test and internet access for dependencies. JUCE is pinned to 8.0.6; use `-DJUCE_PATH=/path/to/JUCE` for an existing checkout.

## Install

- Windows VST3: run the official installer, then rescan plug-ins in your DAW. If using the manual archive, extract the entire `Lil Slam2.vst3` directory to `C:\Program Files\Common Files\VST3`. Microsoft's [WebView2 Evergreen Runtime](https://developer.microsoft.com/en-us/microsoft-edge/webview2/) and [Visual C++ x64 Redistributable](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist) may be required.
- macOS VST3: the official package installs into `/Library/Audio/Plug-Ins/VST3`. Rescan plug-ins in your DAW.
- macOS standalone: extract the ZIP, move `Lil Slam2.app` into Applications, open the app and select your interface and output in Audio/MIDI Settings.

## Verify downloads

Compare the SHA-256 output to the release's `SHA256SUMS.txt` (installer files) or the corresponding per-file `.sha256` (ZIP files).

Windows PowerShell:
```powershell
Get-FileHash -Algorithm SHA256 "Lil_Slam2_3.8.0_Windows_x64_VST3_Setup.exe"
```

macOS Terminal:
```sh
shasum -a 256 Lil_Slam2_3.8.0_macOS_Universal_VST3.pkg
```

The Windows installer is unsigned. The Mac binaries use ad-hoc signing but the installer and app are not Developer ID-signed or notarized. A checksum detects changed bytes compared to the published file; it is not a malware scan or a certificate of safety.

## Native builds

### macOS Universal VST3

Use Xcode or its Command Line Tools, then run:
```sh
bash Packaging/build-mac-vst3.sh
```
Output: `dist/mac/`.

### Windows x64 VST3 installer

Use Visual Studio 2022 with C++ tooling, NuGet, and Inno Setup 6.3 or later. Run from PowerShell:
```powershell
.\Packaging\build-windows-vst3.ps1
```
Output: `dist/windows/`. This script verifies the Microsoft runtime redistributables' publisher signatures before packaging.

### macOS standalone

```sh
bash Packaging/build-mac-standalone.sh
```
Output: `dist/standalone-mac/`. Alternatively, run `bash install-mac.sh` to build and install the app into your local user Applications folder.

## Regression tests

For portable tests without compiling JUCE:
```sh
cmake -S . -B build-tests -DBUILD_PLUGIN=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-tests --config Release --parallel
ctest --test-dir build-tests -C Release --output-on-failure
python3 Tools/VerifyProtected.py
node Tests/SlimeIntroTimingTests.cjs
node Tests/CenteredStartupTests.cjs
```

The Windows and macOS v3.8.0 release builds are required to pass 22 C++ regression tests, native headless pluginval strictness level 5 and startup timing tests before publication. These are not a guarantee of compatibility with every DAW or system. Public builds are tracked in [GitHub Actions](https://github.com/SlimeStudiosOfficial/SlimeStudios/actions). Rebuilds need not be byte-identical to the original installers.

Some internal source and asset filenames retain names from earlier project versions; those identifiers are intentionally unchanged for compatibility. Protected audio-engine and startup file checksums are in [PROTECTED-AUDIO-SHA256.txt](../PROTECTED-AUDIO-SHA256.txt).

## MOD Dwarf and Linux ports

MOD Dwarf uses LV2 plug-ins rather than the desktop VST3 format. The portable processing code is in [Source/Engine.h](../Source/Engine.h); [Source/Plugin.cpp](../Source/Plugin.cpp) shows how the desktop plug-in maps the controls, processing and state. An LV2 port needs target-appropriate parameter ports, state handling, a real-time-safe processing wrapper, cross-compilation and testing on the device. A separate controls interface suited to MOD is preferable to the desktop JUCE WebView editor. No MOD Dwarf build or tested LV2 binary is supplied yet.

Ports and contributions are welcome under AGPLv3. Preserve applicable copyright and third-party notices; credit Slime Studios for the original project. See [LICENSE](../LICENSE) and [NOTICE](../NOTICE).
