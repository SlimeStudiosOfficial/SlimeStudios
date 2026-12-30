# Isolated extreme audit
The full portable tests and audio diagnostics use original project source
frozen from the official v3.8.0 release and prior (unmodified) Lite source.
Production defaults remain exact 8×. The 4×, 6× and 16× cores are independent
diagnostics, not production plug-ins.

Read Results/EXTREME-AUDIT.md. To reproduce on a C++17/GCC environment:
```sh
python3 Tools/GenerateVariants.py
g++ -std=c++17 -O3 -ffp-contract=off -fno-fast-math -pthread Tests/Audit.cpp -o audit
g++ -std=c++17 -O3 -ffp-contract=off -fno-fast-math Tests/LongStress.cpp -o stress
for rate in 44100 48000 96000 192000; do ./audit exact "$rate"; done
./stress
mkdir renders
for rate in 44100 48000 96000 192000; do ./audit tone "$rate" renders; done
for rate in 44100 48000; do ./audit alias "$rate" renders; done
OPENBLAS_NUM_THREADS=1 OMP_NUM_THREADS=1 python3 Tools/AnalyzeRenders.py renders
taskset -c 3 ./audit bench
taskset -c 3 ./audit final8bench
```
On platforms without taskset omit it. The CSV benchmark's layout IDs are
1=mono input/stereo output, 2=true stereo, 4=duplicated stereo, 6=left input
active/right exact-zero. Signal 0=cold silence, 1=aggressive chugs,
2=pinch/automation. Each first benchmark cell uses five interleaved trials.
The separate final8bench compares official with the final exact-tail candidate.
Do not compare benchmarks taken under different system load as if they were
precise hardware speed ratings. Native actual-device tests are mandatory.

The Listening folder is generated from artificial diagnostic signals
(no music from external works). The separate comparison archive includes
three 24-bit mono 48 kHz WAVs and a key. Listen without opening the key
first. No gain matching/mastering was done.
