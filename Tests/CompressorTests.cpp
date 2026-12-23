#include "../Source/Engine.h"
#include "../Source/StartupPreset.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

static void require(bool ok, const char* msg) {
    if (!ok) throw std::runtime_error(msg);
    std::cout << "PASS: " << msg << '\n';
}

static death::Settings makeRefSettings(bool compOn) {
    death::Settings s;
    s.input = purepreset::value("input");
    s.gain = purepreset::value("gain");
    s.boostGain = purepreset::value("boostGain");
    s.scream = purepreset::value("scream");
    s.bass = purepreset::value("bass");
    s.mid = purepreset::value("mid");
    s.treble = purepreset::value("treble");
    s.presence = purepreset::value("presence");
    s.depth = purepreset::value("depth");
    s.volume = purepreset::value("volume");
    s.output = purepreset::value("output");
    s.gateThreshold = purepreset::value("gateThreshold");
    s.boost = purepreset::value("boost") > .5f;
    s.bite = purepreset::value("bite") > .5f;
    s.contour = false;
    s.preamp = false;
    s.cab = true;
    s.gate = true;
    s.comp = compOn;
    return s;
}

int main() {
    try {
        // 1. Exact silence & stability + gain-reduction behavior across 4 sample rates
        for (double fs : {44100., 48000., 96000., 192000.}) {
            auto sOff = makeRefSettings(false);
            auto sOn  = makeRefSettings(true);
            death::Engine eOff, eOn;
            eOff.prepare(fs, sOff, true);
            eOn.prepare(fs, sOn, true);

            double rmsOffSq = 0, rmsOnSq = 0, pkOff = 0, pkOn = 0, maxGrDb = 0, maxGrNorm = 0;
            const int n = int(fs * 0.65);
            const int skip = int(fs * 0.10);
            for (int i = 0; i < n; ++i) {
                const double t = i / fs;
                const double beat = std::fmod(t, 0.14);
                const double env = beat < 0.095 ? std::exp(-beat * 11.0) : 0.0;
                const double x = 0.12 * env * (
                    0.60 * std::sin(2 * death::pi * 82.4 * t) +
                    0.35 * std::sin(2 * death::pi * 164.8 * t) +
                    0.25 * std::sin(2 * death::pi * 329.6 * t)
                );
                const double yOff = eOff.run(x);
                const double yOn  = eOn.run(x);
                if (!std::isfinite(yOff) || !std::isfinite(yOn)) throw std::runtime_error("non-finite output");
                if (std::abs(yOn) > 0.950000001) throw std::runtime_error("output exceeded peak ceiling");
                if (eOff.compGr != 0.0) throw std::runtime_error("compGr non-zero while comp OFF");
                if (i >= skip) {
                    rmsOffSq += yOff * yOff;
                    rmsOnSq  += yOn * yOn;
                    pkOff = std::max(pkOff, std::abs(yOff));
                    pkOn  = std::max(pkOn, std::abs(yOn));
                    maxGrDb = std::max(maxGrDb, eOn.studioComp.grDb);
                    maxGrNorm = std::max(maxGrNorm, eOn.compGr);
                }
            }
            const int m = n - skip;
            const double rmsOffDb = 20.0 * std::log10(std::sqrt(rmsOffSq / m) + 1e-12);
            const double rmsOnDb  = 20.0 * std::log10(std::sqrt(rmsOnSq  / m) + 1e-12);
            const double pkOffDb  = 20.0 * std::log10(pkOff + 1e-12);
            const double pkOnDb   = 20.0 * std::log10(pkOn  + 1e-12);
            const double crestOff = pkOffDb - rmsOffDb;
            const double crestOn  = pkOnDb  - rmsOnDb;
            std::cout << fs << " Hz | OFF rms=" << rmsOffDb << " pk=" << pkOffDb << " crest=" << crestOff
                      << " dB | ON rms=" << rmsOnDb << " pk=" << pkOnDb << " crest=" << crestOn
                      << " dB | maxGR=" << maxGrDb << " dB (norm=" << maxGrNorm << ")\n";

            if (maxGrDb < 2.0 || maxGrDb > 10.5)
                throw std::runtime_error("bus gain reduction outside studio sweet spot (2.0..10.5 dB)");
            if (std::abs(rmsOnDb - rmsOffDb) > 2.2)
                throw std::runtime_error("compressor loudness shift > 2.2 dB");
            if (crestOn >= crestOff)
                throw std::runtime_error("compressor did not tighten crest factor");
        }
        require(true, "studio compressor delivers 2-10 dB GR, matched loudness, and tightened crest across 4 sample rates");

        // 2. Dynamic range leveling check (soft DI vs loud DI spread narrows cleanly with comp ON)
        {
            const double fs = 48000.0;
            auto measureOutRms = [&](double amp, bool compOn) {
                auto s = makeRefSettings(compOn);
                s.gain = 0.45; s.boost = false; s.scream = 0.0; // Mid-gain crunch where DI dynamics are wide
                death::Engine e; e.prepare(fs, s, true);
                double sq = 0; int n = int(fs * 0.4), sk = int(fs * 0.1);
                for (int i = 0; i < n; ++i) {
                    double t = i / fs;
                    double y = e.run(amp * (std::sin(2*death::pi*110*t) + 0.4*std::sin(2*death::pi*220*t)));
                    if (i >= sk) sq += y * y;
                }
                return 20.0 * std::log10(std::sqrt(sq / (n - sk)) + 1e-12);
            };
            const double spreadOff = measureOutRms(0.28, false) - measureOutRms(0.035, false);
            const double spreadOn  = measureOutRms(0.28, true)  - measureOutRms(0.035, true);
            std::cout << "Mid-gain dynamic spread (soft vs loud): OFF=" << spreadOff << " dB -> ON=" << spreadOn << " dB\n";
            require(spreadOn < spreadOff - 0.5, "studio compressor measurably evens out soft vs loud playing dynamics");
        }

        // 3. Clickless live toggle OFF -> ON -> OFF test (no NaN, bounded step, clean return to 0 GR)
        {
            const double fs = 48000.0;
            auto s = makeRefSettings(false);
            death::Engine e; e.prepare(fs, s, true);
            double prev = 0, maxToggleDelta = 0;
            for (int i = 0; i < int(fs * 0.6); ++i) {
                if (i == int(fs * 0.15)) { s.comp = true;  e.settings(s); }
                if (i == int(fs * 0.35)) { s.comp = false; e.settings(s); }
                double t = i / fs;
                double y = e.run(0.10 * std::sin(2*death::pi*110*t));
                if (!std::isfinite(y)) throw std::runtime_error("non-finite during live toggle");
                if (std::abs(i - int(fs * 0.15)) < 256 || std::abs(i - int(fs * 0.35)) < 256)
                    maxToggleDelta = std::max(maxToggleDelta, std::abs(y - prev));
                prev = y;
            }
            std::cout << "Live toggle max sample delta: " << maxToggleDelta << " | final compGr=" << e.compGr << '\n';
            require(maxToggleDelta < 0.12 && e.compGr == 0.0, "clickless live OFF->ON->OFF toggle verified");
        }

        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "FAIL: " << ex.what() << '\n';
        return 1;
    }
}
