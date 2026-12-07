#include "dsp/DspParams.h"
#include "dsp/Fixtures.h"
#include "dsp/RenderEngine.h"

#include <chrono>
#include <cstdio>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#if defined(__linux__) || defined(__APPLE__)
#include <sys/resource.h>
#elif defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <psapi.h>
#endif

namespace
{

double getPeakRssMb()
{
#if defined(__linux__)
    struct rusage ru {};
    if (getrusage(RUSAGE_SELF, &ru) == 0)
        return static_cast<double>(ru.ru_maxrss) / 1024.0;
#elif defined(__APPLE__)
    struct rusage ru {};
    if (getrusage(RUSAGE_SELF, &ru) == 0)
        return static_cast<double>(ru.ru_maxrss) / (1024.0 * 1024.0);
#elif defined(_WIN32)
    PROCESS_MEMORY_COUNTERS pmc {};
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)))
        return static_cast<double>(pmc.PeakWorkingSetSize) / (1024.0 * 1024.0);
#endif
    return 0.0;
}

struct BenchCase
{
    std::string label;
    double sourceSec;
    int bars;
    double bpm;
    riseit::dsp::RiserMode mode;
    double sampleRate;
    double pitchEndSt;
    riseit::EndBehavior endBehavior;
    double level = 1.0;
};

} // namespace

int main()
{
    using namespace riseit;
    using namespace riseit::dsp;

    std::cout << "=== RiseIt Phase 1 Offline DSP Benchmark ===\n";

    // Pre-generate 1s, 10s, 60s, and hot float32 (+6 dBFS) stereo 48 kHz synthetic sources.
    const auto src1s = fixtures::makeHarmonicPad(1.0, 48000.0, 0.7f);
    const auto src10s = fixtures::makeHarmonicPad(10.0, 48000.0, 0.7f);
    const auto src60s = fixtures::makeHarmonicPad(60.0, 48000.0, 0.7f);
    const auto srcHot = fixtures::makeHarmonicPad(4.0, 48000.0, 2.0f);

    const std::vector<BenchCase> cases {
        { "1s src | 1 bar @ 174 | Stretch | 44.1k | +12st",  1.0,  1, 174.0, RiserMode::Stretch, 44100.0, 12.0, EndBehavior::Cut  },
        { "1s src | 4 bar @ 128 | Stretch | 48.0k | +12st",  1.0,  4, 128.0, RiserMode::Stretch, 48000.0, 12.0, EndBehavior::Cut  },
        { "1s src | 4 bar @ 128 | Tape    | 48.0k | +12st",  1.0,  4, 128.0, RiserMode::Tape,    48000.0, 12.0, EndBehavior::Cut  },
        { "10s src| 4 bar @ 128 | Stretch | 48.0k | +12st", 10.0,  4, 128.0, RiserMode::Stretch, 48000.0, 12.0, EndBehavior::Ring },
        { "10s src| 4 bar @ 128 | Tape    | 44.1k | +24st", 10.0,  4, 128.0, RiserMode::Tape,    44100.0, 24.0, EndBehavior::Cut  },
        { "10s src| 16 bar @ 128| Stretch | 48.0k | +12st", 10.0, 16, 128.0, RiserMode::Stretch, 48000.0, 12.0, EndBehavior::Cut  },
        { "10s src| 16 bar @ 128| Tape    | 48.0k | +24st", 10.0, 16, 128.0, RiserMode::Tape,    48000.0, 24.0, EndBehavior::Cut  },
        { "60s src| 4 bar @ 128 | Stretch | 48.0k | +12st", 60.0,  4, 128.0, RiserMode::Stretch, 48000.0, 12.0, EndBehavior::Cut  },
        { "60s src| 4 bar @ 128 | Tape    | 48.0k | +12st", 60.0,  4, 128.0, RiserMode::Tape,    48000.0, 12.0, EndBehavior::Cut  },
        { "60s src| 16 bar @ 70 | Stretch | 48.0k | +12st", 60.0, 16,  70.0, RiserMode::Stretch, 48000.0, 12.0, EndBehavior::Cut, 1.0 },
        { "60s src| 16 bar @ 70 | Tape    | 48.0k | +24st", 60.0, 16,  70.0, RiserMode::Tape,    48000.0, 24.0, EndBehavior::Cut, 1.0 },
        { "4s hot | 4 bar @ 128 | Stretch | 48.0k | limit",  4.0,  4, 128.0, RiserMode::Stretch, 48000.0, 12.0, EndBehavior::Cut, 2.0 },
    };

    std::cout << std::left << std::setw(50) << "Scenario"
              << std::right << std::setw(9) << "Out(s)"
              << std::setw(10) << "Time(ms)"
              << std::setw(9) << "xRT"
              << std::setw(10) << "Peak(dB)"
              << std::setw(10) << "TP(dBTP)"
              << std::setw(10) << "RSS(MB)"
              << "\n"
              << std::string(108, '-') << "\n";

    bool allOk = true;
    for (const auto& c : cases)
    {
        const StereoAudioBuffer& src = (c.level > 1.5)       ? srcHot
                                     : (c.sourceSec >= 59.0) ? src60s
                                     : (c.sourceSec >= 9.0)  ? src10s
                                                             : src1s;

        RenderParams p;
        p.bars = c.bars;
        p.bpm = c.bpm;
        p.mode = c.mode;
        p.outputSampleRate = c.sampleRate;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = c.pitchEndSt;
        p.endBehavior = c.endBehavior;
        p.tailSec = 1.5;
        p.filterAmount = 0.7;
        p.resonance = 0.25;
        p.level = c.level;
        p.seed = 42;

        const auto res = renderOffline(src, p);
        if (!res.ok)
        {
            std::cerr << "FAIL: " << c.label << " -> " << res.error << "\n";
            allOk = false;
            continue;
        }

        const double rtFactor = (res.renderTimeMs > 0.0)
            ? (res.totalDurationSec * 1000.0) / res.renderTimeMs
            : 0.0;

        std::cout << std::left << std::setw(50) << c.label
                  << std::right << std::fixed
                  << std::setw(9) << std::setprecision(2) << res.totalDurationSec
                  << std::setw(10) << std::setprecision(1) << res.renderTimeMs
                  << std::setw(8) << std::setprecision(1) << rtFactor << "x"
                  << std::setw(10) << std::setprecision(2) << res.safety.samplePeakDbfs
                  << std::setw(10) << std::setprecision(2) << res.safety.truePeakDbtp
                  << std::setw(10) << std::setprecision(1) << getPeakRssMb()
                  << "\n";

        if (res.safety.truePeakDbtp > -1.0 + 1e-3 || res.safety.samplePeakDbfs > -1.0 + 1e-3)
        {
            std::cerr << "CEILING VIOLATION on " << c.label << "\n";
            allOk = false;
        }
    }

    std::cout << std::string(108, '-') << "\n";
    std::cout << "Peak process RSS: " << std::fixed << std::setprecision(1)
              << getPeakRssMb() << " MB (NFR-07 target < 300 MB)\n";
    return allOk ? 0 : 1;
}
