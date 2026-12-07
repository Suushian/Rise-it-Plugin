#include "dsp/DspParams.h"
#include "dsp/Fixtures.h"
#include "dsp/PresetLibrary.h"
#include "dsp/RenderEngine.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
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

double rangeRms(const riseit::dsp::StereoAudioBuffer& buf, std::size_t start, std::size_t end)
{
    const std::size_t hi = std::min(end, buf.numFrames());
    if (hi <= start)
        return 0.0;
    double sum = 0.0;
    for (std::size_t i = start; i < hi; ++i)
    {
        const double l = buf.left[i];
        const double r = buf.right[i];
        sum += l * l + r * r;
    }
    return std::sqrt(sum / static_cast<double>((hi - start) * 2U));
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
    const char* presetName = nullptr;
};

int runMatrixMode()
{
    using namespace riseit;
    using namespace riseit::dsp;

    constexpr double sr = 48000.0;
    const auto srcVocal = fixtures::makeVocalPhrase(2.0, sr);
    const auto srcSynth = fixtures::makeSynthStab(2.0, sr);
    const auto srcDrums = fixtures::makePercussiveLoop(2.0, sr, 4.0);
    const auto srcNoise = fixtures::makeTextureField(2.0, sr);
    const auto srcMix   = fixtures::makeFullMixExcerpt(2.0, sr);

    const std::array<const char*, 5> sourceLabels {
        "Vocal phrase", "Synth lead/stab", "Drum loop", "Noise/texture", "Full-mix excerpt"
    };
    const std::array<const StereoAudioBuffer*, 5> sources {
        &srcVocal, &srcSynth, &srcDrums, &srcNoise, &srcMix
    };

    struct GenreRow
    {
        const char* name;
        double bpm;
        int bars;
        std::array<const char*, 5> presets;
    };

    // Exact realistic 6x5 = 30-scenario representative coverage matrix (06-test-plan.md).
    const std::array<GenreRow, 6> genres {{
        { "House / Tech House",    126.0, 4, {{ "Vocal Lift",   "Lead Rise",    "Drum Roll",   "Noise Climb", "Subtle Transition" }} },
        { "Melodic Techno / Prog", 124.0, 8, {{ "Air Wash",     "Dark Tension", "Drum Roll",   "Wide Bloom",  "Subtle Transition" }} },
        { "Trance",                138.0, 8, {{ "Vocal Lift",   "Lead Rise",    "Snare Build", "Air Wash",    "Wide Bloom"        }} },
        { "Hip-hop / Trap",        140.0, 2, {{ "Trap Chopper", "Tape Up",      "Snare Build", "Noise Climb", "Subtle Transition" }} },
        { "Drum & Bass",           174.0, 4, {{ "Vocal Lift",   "Hyper Tape",   "Drum Roll",   "Noise Climb", "Tape Up"           }} },
        { "Dubstep / Bass Music",  150.0, 4, {{ "Dark Tension", "Hyper Tape",   "Snare Build", "Noise Climb", "Trap Chopper"      }} },
    }};

    const auto& presets = getFactoryPresets();
    std::cout << "=== RiseIt Phase 3 - 30-Scenario Representative Matrix (6 Genres x 5 Sources) ===\n";
    std::cout << std::left
              << std::setw(4)  << "#"
              << std::setw(23) << "Genre"
              << std::setw(18) << "Source"
              << std::setw(19) << "Preset"
              << std::right
              << std::setw(7)  << "BPM/B"
              << std::setw(7)  << "Out(s)"
              << std::setw(9)  << "Time(ms)"
              << std::setw(8)  << "Peak"
              << std::setw(8)  << "TP"
              << std::setw(7)  << "Corr"
              << std::setw(7)  << "Rise"
              << std::setw(7)  << "Stat"
              << "\n"
              << std::string(124, '-') << "\n";

    int idx = 0;
    int passed = 0;
    for (std::size_t g = 0; g < genres.size(); ++g)
    {
        for (std::size_t s = 0; s < sources.size(); ++s)
        {
            ++idx;
            const int pIdx = findFactoryPresetIndex(genres[g].presets[s]);
            if (pIdx < 0)
                return 1;

            RenderParams p;
            p.bars = genres[g].bars;
            p.bpm = genres[g].bpm;
            p.outputSampleRate = sr;
            p.seed = static_cast<std::uint32_t>(idx);
            applyPresetToParams(presets[static_cast<std::size_t>(pIdx)], p);

            const auto res = renderOffline(*sources[s], p);
            const auto expBuild = static_cast<std::size_t>(buildSampleCount(p.bars, p.bpm, sr));
            const auto expTotal = static_cast<std::size_t>(
                totalSampleCount(p.bars, p.bpm, sr, p.endBehavior, p.tailSec));

            const double corr = res.buffer.monoCorrelation();
            const double q1 = rangeRms(res.buffer, 0U, expBuild / 4U);
            const double q4 = rangeRms(res.buffer, (expBuild * 3U) / 4U, expBuild);
            const double riseRatio = (q1 > 1e-6) ? (q4 / q1) : 99.9;

            bool ok = res.ok
                      && res.buildFrames == expBuild
                      && res.totalFrames == expTotal
                      && res.buffer.allFinite()
                      && !res.buffer.isSilent()
                      && res.safety.samplePeakDbfs <= -1.0 + 1e-3
                      && res.safety.truePeakDbtp <= -1.0 + 1e-3
                      && res.buffer.meanDcOffset() < 0.015
                      && res.buffer.left.front() == 0.0f
                      && res.buffer.left.back() == 0.0f
                      && corr >= 0.0
                      && q4 > q1 * 1.15;

            if (p.endBehavior == EndBehavior::Ring && p.spaceAmount > 0.1)
            {
                const double tEarly = rangeRms(res.buffer, expBuild + 256U, std::min(expTotal, expBuild + 16000U));
                const double tEnd = rangeRms(res.buffer, expTotal - std::min<std::size_t>(8000U, expTotal - expBuild), expTotal);
                ok = ok && (tEarly > 0.002) && (tEnd < tEarly);
            }
            if (ok)
                ++passed;

            const std::string bpmBars = std::to_string(static_cast<int>(p.bpm)) + "/" + std::to_string(p.bars);
            std::cout << std::left
                      << std::setw(4)  << idx
                      << std::setw(23) << genres[g].name
                      << std::setw(18) << sourceLabels[s]
                      << std::setw(19) << p.presetName
                      << std::right << std::fixed
                      << std::setw(7)  << bpmBars
                      << std::setw(7)  << std::setprecision(2) << res.totalDurationSec
                      << std::setw(9)  << std::setprecision(1) << res.renderTimeMs
                      << std::setw(8)  << std::setprecision(2) << res.safety.samplePeakDbfs
                      << std::setw(8)  << std::setprecision(2) << res.safety.truePeakDbtp
                      << std::setw(7)  << std::setprecision(2) << corr
                      << std::setw(6)  << std::setprecision(1) << std::min(riseRatio, 99.9) << "x"
                      << std::setw(7)  << (ok ? "PASS" : "FAIL")
                      << "\n";
        }
    }

    std::cout << std::string(124, '-') << "\n";
    std::cout << "Matrix Result: " << passed << "/30 PASS (target >= 27/30) | Peak RSS: "
              << std::fixed << std::setprecision(1) << getPeakRssMb() << " MB\n";
    return (passed >= 27) ? 0 : 1;
}

} // namespace

int main(int argc, char** argv)
{
    for (int i = 1; i < argc; ++i)
    {
        if (std::strcmp(argv[i], "--matrix") == 0)
            return runMatrixMode();
    }

    using namespace riseit;
    using namespace riseit::dsp;

    std::cout << "=== RiseIt Phase 3 Offline DSP Benchmark ===\n";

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
        { "10s src| 4 bar @ 128 | Preset: Vocal Lift",      10.0,  4, 128.0, RiserMode::Stretch, 48000.0, 12.0, EndBehavior::Ring, 1.0, "Vocal Lift" },
        { "10s src| 4 bar @ 174 | Preset: Drum Roll 1/64",  10.0,  4, 174.0, RiserMode::Stretch, 48000.0,  7.0, EndBehavior::Cut,  1.0, "Drum Roll"  },
        { "10s src| 8 bar @ 124 | Preset: Air Wash Ring",   10.0,  8, 124.0, RiserMode::Stretch, 48000.0,  7.0, EndBehavior::Ring, 1.0, "Air Wash"   },
        { "10s src| 4 bar @ 150 | Preset: Hyper Tape +24",  10.0,  4, 150.0, RiserMode::Tape,    48000.0, 24.0, EndBehavior::Cut,  1.0, "Hyper Tape" },
    };

    const auto& presets = getFactoryPresets();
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

        if (c.presetName != nullptr)
        {
            const int pIdx = findFactoryPresetIndex(c.presetName);
            if (pIdx >= 0)
                applyPresetToParams(presets[static_cast<std::size_t>(pIdx)], p);
        }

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
