# Lil Slam2 — Slime Studios

**Free, open-source high-gain guitar distortion and cabinet simulation.**

https://github.com/user-attachments/assets/05f192f1-a424-4f84-9d38-157a9225310a

[Download the original full-quality MP4](docs/lil-slam2-showcase.mp4)

Created by **Slime Studios** for heavy guitar tones, with a reactive amplifier interface and the Studio Master audio engine.

## Downloads

v3.8.0 is a full-quality audio processing performance update. The 8× oversampling, cabinet voicing, latency, and original artwork are retained; fresh instances start with centered knobs and no selected preset. Existing projects and saved presets are compatible. The [v3.7.6 release](https://github.com/SlimeStudiosOfficial/SlimeStudios/releases/tag/v3.7.6) and [v3.7.5 release](https://github.com/SlimeStudiosOfficial/SlimeStudios/releases/tag/v3.7.5) remain available.

**[Download the latest Lil Slam2 release](https://github.com/SlimeStudiosOfficial/SlimeStudios/releases/latest)**

| Platform | Format | Download |
|---|---|---|
| Windows 10/11 x64 | VST3 installer | [Windows installer (.exe)](https://github.com/SlimeStudiosOfficial/SlimeStudios/releases/download/v3.8.0/Lil_Slam2_3.8.0_Windows_x64_VST3_Setup.exe) |
| macOS 11+ (Intel & Apple Silicon) | Universal VST3 installer | [Mac VST3 (.pkg)](https://github.com/SlimeStudiosOfficial/SlimeStudios/releases/download/v3.8.0/Lil_Slam2_3.8.0_macOS_Universal_VST3.pkg) |
| macOS 11+ (Intel & Apple Silicon) | Universal standalone app | [Standalone ZIP](https://github.com/SlimeStudiosOfficial/SlimeStudios/releases/download/v3.8.0/Lil_Slam2_3.8.0_macOS_Universal_Standalone.zip) |
| Windows 10/11 x64 | Manual VST3 bundle | [Manual ZIP](https://github.com/SlimeStudiosOfficial/SlimeStudios/releases/download/v3.8.0/Lil_Slam2_3.8.0_Windows_x64_VST3_Manual.zip) |
| Developers | Current complete source | [Source ZIP](https://github.com/SlimeStudiosOfficial/SlimeStudios/archive/refs/heads/main.zip) |
| Developers | v3.8.0 release snapshot | [Tagged source ZIP](https://github.com/SlimeStudiosOfficial/SlimeStudios/archive/refs/tags/v3.8.0.zip) |

Use the installers for the simplest setup. Rescan VST3 plug-ins in your DAW afterward. The macOS standalone application runs without a DAW; extract it and move it to Applications.

<!-- LIL-SLAM2-LITE-DOWNLOADS-BEGIN -->
### Lil Slam2 Lite — lighter edition

**[Download Lil Slam2 Lite 3.8.0](https://github.com/SlimeStudiosOfficial/SlimeStudios/releases/tag/v3.8.0-lite)** — a separate, free edition designed for lower processing demands, using a static native amplifier interface and 4× oversampling. The original 8× Lil Slam2 remains available above. Both can coexist with separate settings and presets.

| Platform | Format | Download |
|---|---|---|
| Windows 10/11 x64 | VST3 installer | [Lite Windows installer (.exe)](https://github.com/SlimeStudiosOfficial/SlimeStudios/releases/download/v3.8.0-lite/Lil_Slam2_Lite_3.8.0_Windows_x64_VST3_Setup.exe) |
| macOS 11+ (Intel & Apple Silicon) | Universal VST3 installer | [Lite Mac VST3 (.pkg)](https://github.com/SlimeStudiosOfficial/SlimeStudios/releases/download/v3.8.0-lite/Lil_Slam2_Lite_3.8.0_macOS_Universal_VST3.pkg) |
| macOS 11+ (Intel & Apple Silicon) | Universal standalone | [Lite standalone ZIP](https://github.com/SlimeStudiosOfficial/SlimeStudios/releases/download/v3.8.0-lite/Lil_Slam2_Lite_3.8.0_macOS_Universal_Standalone_IconFix.zip) |
| Windows 10/11 x64 | Manual VST3 bundle | [Lite manual ZIP](https://github.com/SlimeStudiosOfficial/SlimeStudios/releases/download/v3.8.0-lite/Lil_Slam2_Lite_3.8.0_Windows_x64_VST3_Manual.zip) |
| Developers | Exact corresponding source | [Lite source ZIP](https://github.com/SlimeStudiosOfficial/SlimeStudios/releases/download/v3.8.0-lite/Lil_Slam2_Lite_ReleaseCandidate_Source.zip) |

The Lite release page contains its own SHA-256 checksums and testing notes. Performance depends on the host and hardware.
<!-- LIL-SLAM2-LITE-DOWNLOADS-END -->

### Download verification

The release includes SHA-256 checksums for the downloads. The Windows installer is not Authenticode-signed; the macOS packages are not Developer ID-signed or notarized (Mac binaries have ad-hoc signatures). Operating-system warnings are therefore possible. Check your download against the published checksum and verify its provenance before opening. Matching checksums do not certify that software is safe.

- [Release checksums](https://github.com/SlimeStudiosOfficial/SlimeStudios/releases/latest)
- [Public build and validation history](https://github.com/SlimeStudiosOfficial/SlimeStudios/actions)
- [Installation, source builds and testing](docs/BUILDING.md)

## Features

- High-gain distortion, cabinet simulation, EQ, presence, Scream, Boost, Bite and Gate.
- Built-in cabinet simulation tuned for heavy guitar tones. No external IR files required; custom IR loading is not supported.
- Input/output signal meters, guitar tuner and preset management.
- Reactive purple tube lighting, green slime and velvet textures.
- Three-second Slime Studios startup animation.

## Source code and ports

The complete C++ source, JUCE integration, graphics, presets, tests and packaging scripts are here. The [release tag](https://github.com/SlimeStudiosOfficial/SlimeStudios/tree/v3.8.0) identifies the source used for v3.8.0.

| Path | Purpose |
|---|---|
| [Source/Engine.h](Source/Engine.h), [Source/PerformanceEngine.h](Source/PerformanceEngine.h) | Original reference engine and optimized full-quality portable C++17 engine |
| [Source/Plugin.cpp](Source/Plugin.cpp) | JUCE processor, parameters and host integration |
| [Source/ChugEditor.h](Source/ChugEditor.h), [Assets/](Assets/) | User interface and artwork |
| [CMakeLists.txt](CMakeLists.txt), [Packaging/](Packaging/) | Build and packaging |
| [Tests/](Tests/), [Presets/](Presets/) | Regression tests and factory reference preset |

**MOD Dwarf / LV2:** Ports are welcome. Start with the C++ engine in `Source/Engine.h` and implement the target platform's LV2 wrapper and controls. MOD Dwarf is not an officially tested or supported platform yet. See the [developer notes](docs/BUILDING.md#mod-dwarf-and-linux-ports).

## Community acknowledgment

Thanks to [danimourinho (HLG Audio Labs)](https://github.com/danimourinho/SlimeStudios-MOD) for the MOD/LV2 fork that inspired us to investigate faster processing. The v3.8.0 desktop optimizations were independently implemented from Slime Studios’ original audio engine; no fork code was incorporated.

## License

Copyright © 2026 Slime Studios. Licensed under the [GNU Affero General Public License v3.0](LICENSE) (AGPL-3.0-only). Third-party components retain their own licenses; see [NOTICE](NOTICE). Contributions and ports are welcome under the license. Please preserve copyright notices and credit Slime Studios.

## Official and Unofficial Releases

Forks, modifications and community contributions are welcome. Modified releases should be clearly identified as unofficial and must not imply endorsement by Slime Studios. Please retain the original project credits and applicable license notices.

*Lil Slam2 was developed with AI assistance.*

## ⚠️ WARNING: LIL’ SLAM ⚠️

**Please read before chugging.**

Side effects may include:

- Involuntary stank face
- Sudden onset of neck thickness
- Forgetting every note above the lowest string
- Neighbors learning what a breakdown is against their will
- Spontaneous two-stepping in the kitchen
- Pig-squealing during work meetings

Do not use Lil’ Slam if you are allergic to fun.

If your chug lasts longer than four hours, congratulations.

*This warning is 100% fake. No doctors were consulted. Well, one was, but he started moshing.*
