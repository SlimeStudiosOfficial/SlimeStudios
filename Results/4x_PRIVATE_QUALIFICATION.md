> Historical qualification of the byte-identical audio engine in the private 4x Test; Windows release-candidate results are produced by CI.

# Lil Slam2 Lite 4x Test — private qualification results

2026-12-29. Source-level qualification completed on Linux, Intel Xeon
Platinum 8573C, using optimized C++17 and strict floating point evaluation.
These are actual measurements of the candidate's portable audio path, not
measurements of a physical laptop, a native app or DAW.

## Decision and audio fidelity

Matt selected A before the blind key was revealed: A (4x), B (official 8x),
C (6x), in that preference order. The previous 8x candidate remains intact.
4x is deliberately not a bit-exact match for official 8x; the goal is now
a bit-exact match to the selected audio. The 96-sample processing latency,
129-tap input conditioner, 33 taps per oversampling phase, stock cabinet,
distortion, EQ, gate, gain and output protection are retained. Output
protection is not the Studio Compressor, which is removed.

| Verified test | Result |
|---|---|
| Pinned official 3.8.0 full regression suite | 22/22 passed |
| Expanded exact production4 vs independent raw4 and selected4 | 720 cases, 30,374,496 output samples per reference, 168,510 blocks; exact bits |
| Frozen float32 renders underlying previous Blind A | 256 cases, 29,191,680 samples; exact bits |
| Supplemental exact routing/control matrix | 240 cases, 19,950,232 output samples, 117,000 blocks; exact bits |
| 90-second long-tail/restart stress, max controls and repeated automation | 4,320,000 samples, exact to both 4x references; quiet-state reentry observed twice |
| 120-second stress (4 x 30-second conditions) and pinned repeat | All samples exact; peaks protected; timing outliers reported below |
| Native comparison guard model, portable | 384 cases, 27,439,104 samples; worst RMS level delta 0.00483 dB; worst relative RMS residual -34.925 dBr |
| C++ ASan and UBSan | 180 cases, 44.1 kHz, 3,524,064 samples per reference; passed with no diagnostics (leak detection disabled) |
| Defaults and parameter ranges | 18 original IDs/defaults, centered continuous knobs; no Studio Comp |
| Official protected audio file hashes and pinned Git blobs | Verified |
| Output ceiling during full matrix | 0.95 linear peak (~-0.45 dBFS), no nonfinite samples; no limiter regression |

The matrices cover 44.1/48/96/192 kHz, representative 32-1024 sample blocks,
synthetic normal guitar plucks, palm-muted low-A chugs, pinch-harmonic and
intermodulation probes, extreme bass/bright gain, gate, block automation
and mono/stereo/duplicate and silent-channel transitions. No physical guitar
DI was used in these synthetic exercises. The previous official 8x tone
comparison and aliasing probes are retained in Qualification/ExtremeAudit.
In the 80 guitar-like 44.1/48 kHz cases, maximum overall RMS level change
versus official 8x was 0.0271 dB, maximum 20-100 Hz chug-band change 0.1019 dB,
and maximum pinch-harmonic meaningful-band change 1.676 dB. The synthetic
sine-test non-harmonic-spur/alias proxy was 6.18 dB higher at median than 8x.
These are real differences; audibility cannot be inferred solely from
them. Matt preferred the 4x blind sample nevertheless. Final candidate
matches the frozen A renders exactly.

## Measured DSP CPU

Same Linux machine, one logical CPU pinned; 5 one-second equivalent-audio
repetitions per variant per condition, median thread-CPU time divided by
audio duration. These are offline DSP budget percentages, **not** total
system CPU or DAW CPU. Source-level reference includes original audio
callback telemetry/tuner simulation, **not** the original WebView/UI.

| 48 kHz scenario | Buffer | Original 8x | Private 4x | Relative reduction |
|---|---:|---:|---:|---:|
| Mono -> stereo playing | 128 | 6.3337% | 3.8163% | 39.7% |
| Mono -> stereo playing | 256 | 6.3407% | 3.6029% | 43.2% |
| True stereo playing | 128 | 12.5671% | 7.4383% | 40.8% |
| True stereo playing | 256 | 12.6498% | 7.3084% | 42.2% |
| Duplicated stereo playing | 128 | 13.1012% | 3.6673% | 72.0% |
| Duplicated stereo playing | 256 | 12.4363% | 3.6859% | 70.4% |
| Pristine mono silence | 128 | 1.8284% | 0.3850% | 78.9% |
| Pristine mono silence | 256 | 1.7681% | 0.3886% | 78.0% |
| Pristine stereo silence | 256 | 3.4623% | 0.3804% | 89.0% |
| Mono extreme automation | 128 | 7.3779% | 4.0879% | 44.6% |

At 44.1/96/192 kHz, the 256-sample mono-playing reductions were
42.4%/41.2%/43.4%. The engine state measured 11,656 bytes, versus 12,808
bytes in official 8x; this is not total application memory. The new static
artwork is a 395,996-byte JPEG. Native editor has no animation timer,
WebView, tuner or live DSP telemetry. Total GUI/DAW CPU and memory
improvements have not been measured.

### Timing caveats

The first 120-second offline stress run had one callback-budget outlier
at 48 kHz/256, with zero sample differences. Pinned retest had zero
outliers at that condition (p99 thread CPU budget 13.526%), but nine at
44.1/128, two at 44.1/256, and 18 at 48/128. The multi-condition five-run
benchmark also saw occasional budget-sized timing outliers (official
8x 68 vs candidate 4x 40 at 48 kHz; full rates 81 vs 54). These are preserved
in the CSVs; the shared environment cannot establish real-time reliability,
and no actual audio-device dropouts were measured. The sustained mono
playing 48 kHz/128 and /256 median benchmark had zero candidate callback
overruns. Further real-hardware qualification is mandatory.

## Native qualification still required

No native macOS or Windows SDK, pluginval, host, or user's connected
computer was available. No macOS/Windows executables, installers, actual
UI screenshot, pluginval result, DAW/audio-device result, or target-laptop
compatibility claim is made. The included private builder will build a
native reference and candidate, enforce 384-case exact native VST3 null
against 4x and 384-case tonal comparison against official 8x, verify state
and editor controls, run strictness-10 pluginval, measure open/closed
editor process CPU/RSS and callback timings, and require no callback
overruns and at most 50% p99 callback budget at 48 kHz/256, including a
separate 60-second playing test. External WebView helper process CPU/RSS
is not counted by the native process-only benchmark. Actual user playing,
device/DAW and low-spec laptop tests are still necessary.

Native builds are newly isolated and packages are only staged if the
platform tests succeed. Separate name, plugin and bundle ID, preset bank,
settings, installer paths and IDs protect the regular and prior 8x Lite
editions. The prior source and builds are not overwritten. No installation,
GitHub update, KVR update, or release publication was performed.
