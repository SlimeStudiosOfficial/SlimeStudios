> Historical report from the preceding 8x Lite / experimental-rate investigation. The current private 4x candidate is documented in 4x_PRIVATE_QUALIFICATION.md.

> Historical prior Lite qualification. The newer Results/EXTREME-AUDIT.md and Optimized_Production_Null.txt supersede the earlier DSP timing and core revision. Native build and laptop validation are still pending.

# Qualification status — 2026-12-29

## Verified in this workspace
- Exact official release commit: 4ee6104b73d6e0323e608e4cc8f73027345619cf
  (SlimeStudiosOfficial/SlimeStudios, v3.8.0).
- Official protected source hashes verified, original portable regression suite:
  **22/22 passed**. See Official-Regression-Suite.txt.
- Final Lite core: **240/240** sample-aligned bitwise tests, **19,950,232**
  sample comparisons, 117,000 blocks, maximum difference **0**; 44.1, 48, 96,
  192 kHz; 32, 64, 128, 256, 512, 1024 blocks. Centered and automated extreme
  settings, aggressive synthetic chugs, high harmonics, bass +/-16 dB,
  Boost/Bite/Scream, gate/silence, nonfinite input, mono and stereo
  routing and transitions. Output ceiling 0.95. See Portable-Digital-Null.txt.
- Parameter midpoint/default test passed: all 18 original IDs preserved
  except the removed Studio Comp. Cab fixed on/preamp fixed off.
- Final longer run: 120 seconds total of synthetic mono-to-stereo input,
  chugs, silence and repeated automation at 44.1 and 48 kHz / 128 and 256
  sample buffers. Every output bit still matched the reference, peak 0.95.

| Rate | Buffer | Mean callback time vs budget | p99 thread CPU vs budget | Wall-clock deadline overruns | Thread CPU overruns |
|---|---:|---:|---:|---:|---:|
| 44.1 kHz | 128 | 6.96% | 16.43% | 0 | 0 |
| 44.1 kHz | 256 | 7.31% | 15.58% | 9 | 9 |
| 48 kHz | 128 | 7.25% | 15.72% | 2 | 2 |
| 48 kHz | 256 | 7.44% | 14.92% | 5 | 5 |

These are **offline synthetic callback measurements** in a shared Intel Xeon
Platinum 8573C Linux environment, not a real-time laptop/device benchmark.
16 rare deadline-sized outliers occurred in 32,377 callbacks; the cause is
not established. Do not interpret p99 as zero-dropout certification. The
offline samples were still identical and no numerical clipping occurred.
Native qualification must measure actual callback deadlines.
See Portable-Laptop-Target-Stress.csv.

## DSP-only comparison
Portable-DSP-Benchmark.csv reports three-run median callback time as a
percentage of the nominal real-time budget for both editions, including
original read-only audio telemetry but excluding UI and external processes.
Results are mixed: some workloads are slightly faster; some slower in this
shared environment. For example, 48 kHz / 256 stereo sustained is 14.045%
original versus 14.278% Lite; mono sustained in the same configuration
was 7.179% versus 9.855%. There is no defensible dramatic DSP-only improvement.
The expected major savings are from deleting the WebView and graphics work,
but that has not been measured with a native interface.
Engine state sizeof 12,808 → 12,616 bytes (per engine on this compiler).
Static runtime artwork: one 395,996-byte JPEG; the full original animation
assets are absent from the Lite production build.

## Reference fork reviewed
https://github.com/danimourinho/SlimeStudios-MOD — HLG Audio Labs.
Their LV2/MOD Lite port uses fewer visual resources, omits tuner, and separates
the product identity. The reported substantial DSP reduction depends in part
on lowering oversampling from 8x to 4x, shortening FIR and changing latency
to 48 samples. Its tolerance-based tests allow nonzero audio differences and
its UI retains moving controls/meters/valve effects. We adopted the useful
design principles (not fork code), removed graphics overhead more completely,
and refused the lower-quality audio trade-offs. No fork CPU claim is reused
to describe our desktop edition.

## Not yet verified
- Compilation/execution of the native JUCE Windows or macOS UI and wrappers.
- Real binary-to-binary null, VST3 host state/preset UI, pluginval, native
  interface open/closed CPU, memory, UI responsiveness, standalone live audio,
  audio-interface drivers, actual laptop performance.
- macOS universal signing/packaging, Windows signing/packaging and
  installation/uninstallation coexistence in the operating systems.
- No physical guitar DI supplied for this qualification; tests use synthesized
  guitar-like exercises. No live crackle/dropout/wobble guarantee is made.

The native build kit deliberately stops if the native validation fails.
Final installers are not supplied, because this Linux environment has no
native Apple or Windows toolchains. The regular edition, published releases
and presets were not changed. No GitHub/KVR writes or publication occurred.
