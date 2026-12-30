> Historical report from the preceding 8x Lite / experimental-rate investigation. The current private 4x candidate is documented in 4x_PRIVATE_QUALIFICATION.md.

# Lil Slam2 Lite — independent extreme-performance and tone audit
2026-12-29 • official v3.8.0 baseline, commit 4ee6104b73d6e0323e608e4cc8f73027345619cf.
All experiments are isolated; no originals, releases, user presets or installed apps were changed.

## Executive judgment

**Keep the final optimized 8× engine as the sound-identical private candidate.**
It reduces avoidable idle and duplicate-channel calculations without changing
any sample. The 4× experiment is a legitimate lower-CPU alternative: it
preserves palm-muted low-end broadly, but changes some high harmonic content
and generates more non-harmonic distortion products. 6× is an intermediate
option, generally closer to the reference but not universally better on every
alias probe. Neither lower factor is made the default or represented as
identical. A real-guitar blind audition and native laptop benchmark are required
before deciding whether to ship an economy factor.

## What was reverse-audited

- Re-read the complete original and previous Lite engine, router, input
  conditioner, oversampling FIR, waveshaping, gate and limiter.
- Kept the original 8× optimized polyphase FIR and strict floating-point
  evaluation order. New factor variants retain an equivalent 32 host-sample
  oversampling delay: 8× 257 taps, 6× 193 taps, 4× 129 taps, 16× 513 taps
  (diagnostic only). Input conditioning remains 129 taps / 64 samples. Total
  algorithmic latency is **96 samples for every tested factor**.
- Prior router only shared histories for mono→stereo host layouts. Now a
  bit-identical duplicated stereo block can run one engine, but only while
  the two histories are known identical. A later divergent block restores
  the deferred second engine history before rendering. True stereo and
  stereo→mono keep the original arithmetic.
- Exact-zero initial oversampled stages need no calculation. Every control,
  input detector, gate, cabinet and limiter still runs. Once excited, the
  stages continue processing until **every active oversampled filter delay and
  all FIR history values are exactly zero**, checked infrequently. No
  approximate gate/quiet threshold, no truncation of a nonzero decay, and
  no dynamics change.
- Cache identical filter coefficient inputs and unchanged frequency/Q/gain
  terms. Skip the two oversampled shelves exclusive to the disabled desktop
  preamp route. All coefficient arithmetic and signal ordering remain unchanged.
- Previous idle test measured cold silence only; this audit explicitly
  includes long rests *after* loud playing and restarts, plus separate
  duplicated-versus-true stereo timing, one silent stereo channel and
  parameter automation. Timing runs rotate order and use per-thread CPU
  time in addition to wall time.
- The 4× control changes only the oversampling factor. The optimized 4× is
  bit-identical to that control in the expanded routing suite, proving the
  new optimizations themselves are not what cause the 4× tone differences.
- Native open/closed UI benchmarks remain pending; the updated private
  builder adds a 60-second sustained open-interface qualification phase,
  beyond the earlier six-second phases.

## Exact comparisons

The expanded matrix uses 44.1, 48, 96, 192 kHz; 32, 64, 128, 256, 512, 1024
buffers; 10 routing patterns (mono, true stereo, duplicate stereo, one silent
channel, downmix and transitions); centered, extreme, and rapid-automation
settings. Test input includes signed zero, subnormal, NaN/Inf, synthetic
chugs, pinch harmonics, multiple notes, noise, impulses and gate transitions.

| Rate | Cases | Sample comparisons per pair | Blocks |
|---|---:|---:|---:|
| 44.1 kHz | 180 | 3,524,064 | 19,620 |
| 48 kHz | 180 | 3,836,544 | 21,300 |
| 96 kHz | 180 | 7,670,784 | 42,540 |
| 192 kHz | 180 | 15,343,104 | 85,050 |
| **Total** | **720** | **30,374,496** | **168,510** |

All samples match the official v3.8.0 reference, previous Lite, optimized 8×
and final exact-tail 8× **bit-for-bit**. The optimized 4× also exactly matches
the rate-change-only 4× control, but not the official 8×. Both retain
finite outputs and the original 0.95 peak ceiling under these tests.

A separate 90-second 48 kHz test rendered 4,320,000 samples during repeated
severe gain/EQ/Boost/Bite/Scream playing, long rests, automation and restarts.
Final 8× matched the official output bit-for-bit. 4× and 6× remained finite
and protected (peak 0.95). The exact-zero recovery occurred at 11.05 s and
46.34 s (approximately five seconds after playing stopped). This does not
prove real-time DAW or audio-device stability.

A further isolated production-header compilation reran the prior 240-case
null suite: 19,950,232 samples, 117,000 blocks, maximum difference **0**.
The 44.1 kHz extended suite (180 configurations, 3,524,064 samples per
comparison) also passed in a GCC AddressSanitizer + UndefinedBehaviorSanitizer
build with ASAN leak detection disabled, no address/undefined-behavior errors
reported. LeakSanitizer is unavailable under this sandbox's tracing policy;
the first leak-enabled run ended with that tool error, retained in
LeakSanitizer_Unavailable.txt. Native memory/OS validation is still pending.

## Tone, chugs, high harmonics and aliasing

256 matched renders (8 stimulus types × 8 profiles × 4 sample rates),
each 1.2 seconds, are analyzed sample-aligned for 4× and 6× versus original 8×.
80 cases per factor are guitar-relevant 44.1/48 kHz exercises (normal plucks,
Drop A palm mutes, pinch-harmonic sweeps, multiple strings, gate transitions).
Audio is synthesized diagnostics, not a real guitar DI or a listening verdict.

| Metric, 44.1/48 kHz guitar-like cases | 6× | 4× |
|---|---:|---:|
| Median relative RMS null error | -42.97 dB | -41.59 dB |
| Worst relative RMS null error | -28.67 dB | -27.88 dB |
| Largest absolute overall RMS level change | 0.0213 dB | 0.0271 dB |
| Largest 20–100 Hz change on extreme chugs | 0.0439 dB | 0.1019 dB |
| Largest 100–250 Hz change on extreme chugs | 0.0338 dB | 0.0497 dB |
| 95th percentile worst meaningful band change | 0.144 dB | 0.773 dB |
| Worst meaningful band change (pinch harmonic) | 1.092 dB | 1.676 dB |
| Worst p95 10 ms envelope deviation per case | 0.277 dB | 0.376 dB |

A relative RMS error of -41.6 dB corresponds to about 0.83% of reference RMS;
the worst 4× guitar-like case reaches about 4.04%. It is not an audibility
threshold. The low-A chug spectrum is extremely close; the greater change
is in some high-harmonic and intermodulation content. Some diagnostic
impulse/chirp cases are more different (worst full matrix relative null
-20.01 dB for 4×; -23.22 dB for 6×). At 96/192 kHz, most lower-factor
differences are smaller because the internal sample rate is higher.

48 coherent sine probes per factor (8 frequencies × 3 settings × 2 rates),
each 2 seconds, compare the final coherent second. Harmonic FFT bins and
two adjacent bins are excluded; remaining 20 Hz–20 kHz energy relative to
intended harmonic energy is a non-harmonic-spur/alias **proxy**, not a
perfect isolation of all aliasing. A 16× reference helps check the trend.

- Median non-harmonic rise relative to 8×: **+2.08 dB for 6×**,
  **+6.18 dB for 4×**. Worst individual rise: +8.80 dB / +8.64 dB.
- At 44.1 kHz / 997 Hz with max bright gain, non-harmonic energy measured
  −33.15 dBc at 8×, −32.00 dBc at 6×, −24.52 dBc at 4×, −39.58 dBc at 16×.
  This is a real measurable risk for a pure-tone high-gain test, not proof
  that a listener hears a defect in guitar playing.
- At 48 kHz / 1531 Hz centered, 8× measured −45.26 dBc, 6× −36.46 dBc,
  4× −36.66 dBc, 16× −56.76 dBc. 6× is not strictly superior at every
  test frequency.
- None of the variants changed latency or removed/reduced the output limiter.

Raw metric tables: Tone_Comparison.csv, Alias_Probes.csv. Full method and
summary: Tools/AnalyzeRenders.py and Tone_Alias_Summary.txt.
Blind WAV files use the same original artificial test signals, identical
gain (no normalization or master processing) and 24-bit PCM export. Listen
before opening Key.txt. Synthetic diagnostics cannot establish whether a
real user's playing sounds the same.

## CPU test: official vs original Lite vs exact/low-factor variants

Offline Linux/Xeon, one pinned logical CPU, GCC -O3, strict FP, no GUI or
audio driver. Five interleaved repetitions per condition, each processing
one second offline. Timing includes original read-only callback telemetry
for official 8×, and no WebView or renderer for any version. Figures are
median thread CPU time as a percentage of the callback budget, NOT OS
whole-machine CPU usage. Actual laptop hardware may be much slower.

| 48 kHz / 128 buffer | Official 8× | Optimized 8× | 6× | 4× |
|---|---:|---:|---:|---:|
| Mono guitar→stereo, aggressive playing | 6.65% | 6.45% | 5.03% | 3.65% |
| True stereo, playing | 12.94% | 13.12% | 10.60% | 7.48% |
| Bit-identical stereo, playing | 12.79% | 6.32% | 5.03% | 3.68% |
| Mono→stereo, never-excited silence | 1.76% | 0.39% | 0.40% | 0.39% |
| True stereo, never-excited silence | 3.63% | 0.40% | 0.42% | 0.39% |

At 48 kHz / 128–256 buffers, 4× reduced sustained mono DSP time
about **41–45%**, and 6× about **22–24%** relative to official 8×.
The exact optimization before tail recovery reduced identical stereo
playing about **49–51%**, an unused silent stereo channel about **17%**,
and pristine silence about **78–89%**. True stereo sustained and already
optimized mono remain close to official 8×. Do not promise a large 8×
sustained reduction where the original path already shared mono history.
The final-tail optimized 8× has its own separate benchmark, see
Final8_CPU_Comparison.csv; the additional check operates only while input
is exactly zero and the history is not already known quiet. An initial final-tail run
overlapped a sanitizer run on a different logical CPU and had noisier absolute
timings; it is separately retained as Final8_CPU_Comparison_ConcurrentLoad.csv.
The clean follow-up (Final8_CPU_Comparison.csv) measured at 48 kHz / 128:
official mono playing 6.3662% versus final 8× 6.4116%; duplicated-stereo
playing 12.7239% versus 6.2884%; cold mono silence 1.8028% versus 0.3888%.
At 256: official mono playing 6.3277% versus 6.3220%; duplicated-stereo
playing 12.7433% versus 6.2759%; cold mono silence 1.7890% versus 0.3865%.
The duplicate-channel saving is about 50–51%; mono active processing
is essentially unchanged.
The 8× final engine state is 14,792 bytes vs original 12,808 (1,984 extra
bytes per engine because of coefficient caches). The extra DSP state is small,
but overall GUI/host memory savings have not been measured.

At 48 kHz in 18 conditions × five repeats, the first benchmark saw 10
callback-budget-sized wall-clock outliers on official 8×, 12 prior Lite,
6 optimized 8×, 2 optimized 6×, and 0 optimized 4×. All are offline
timing observations, not observed DAW audio dropouts. This shared environment
can exhibit timing variation. In particular, at 192 kHz there were timing
outliers even with 4×. Recommend qualification at 44.1/48 kHz, especially
on low-end laptops.

## Native release limitations

No native macOS or Windows SDK/runner was available here. Native compilation,
actual VST3/standalone UI, pluginval, including original graphics overhead,
real host scheduling and interface operation remain unverified. No claims of
laptop compatibility, final installer readiness, or human-perceived
transparency for 4×/6× are made. Test on the reviewer's laptop (CPU, OS,
interface, DAW, rate and buffer), both open/closed UI and sustained playing.
The private build candidate keeps 8×, separate identity/settings/install
paths, no Studio Compressor, no IR loader and static original art.
No GitHub/KVR updates, installation or publication.
