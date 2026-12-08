#include "dsp/PresetLibrary.h"

#include "common/ExportNaming.h"
#include "common/RiseItConfig.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iterator>
#include <locale>
#include <sstream>
#include <system_error>

namespace riseit::dsp
{
namespace
{

bool iequals(std::string_view a, std::string_view b) noexcept
{
    if (a.size() != b.size())
        return false;
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        if (std::tolower(static_cast<unsigned char>(a[i]))
            != std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return true;
}

std::string jsonEscape(std::string_view s)
{
    std::string out;
    out.reserve(s.size() + 8U);
    for (char rawCh : s)
    {
        const auto c = static_cast<unsigned char>(rawCh);
        switch (c)
        {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c >= 0x20U)
                    out.push_back(static_cast<char>(c));
                break;
        }
    }
    return out;
}

const char* curveToKey(CurveType c) noexcept
{
    switch (c)
    {
        case CurveType::Linear:      return "linear";
        case CurveType::SCurve:      return "scurve";
        case CurveType::Exponential:
        default:                     return "exponential";
    }
}

CurveType curveFromKey(std::string_view s) noexcept
{
    if (iequals(s, "linear")) return CurveType::Linear;
    if (iequals(s, "scurve") || iequals(s, "s-curve")) return CurveType::SCurve;
    return CurveType::Exponential;
}

const char* delayDivToKey(DelayDivision d) noexcept
{
    switch (d)
    {
        case DelayDivision::Quarter:      return "quarter";
        case DelayDivision::Eighth:       return "eighth";
        case DelayDivision::DottedEighth:
        default:                          return "dotted_eighth";
    }
}

DelayDivision delayDivFromKey(std::string_view s) noexcept
{
    if (iequals(s, "quarter") || s == "1/4") return DelayDivision::Quarter;
    if (iequals(s, "eighth") || s == "1/8")  return DelayDivision::Eighth;
    return DelayDivision::DottedEighth;
}

std::vector<PresetDefinition> buildFactoryPresets()
{
    std::vector<PresetDefinition> list;
    list.reserve(112U);

    // 1. Vocal Lift - classic in-key 0.75s reverse-reverb vocal pull with airy shimmer
    {
        RenderParams p;
        p.presetName = "Vocal Lift";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Ring;
        p.tailSec = 1.4;
        p.intensity = 0.82;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 0.0;
        p.sliceSec = 0.75;
        p.skipLeadingSilence = true;
        p.revTone = 0.70;
        p.revShimmer = 0.14;
        p.revDensity = 0.68;
        p.stutterAmount = 0.0;
        p.stutterMaxRate = StutterRate::Sixteenth;
        p.filterAmount = 0.38;
        p.hpEnabled = true;
        p.hpStartHz = 95.0;
        p.hpEndHz = 360.0;
        p.lpEnabled = true;
        p.lpStartHz = 2800.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.12;
        p.spaceAmount = 0.44;
        p.spaceMixBalance = 0.48;
        p.reverbDecay = 0.66;
        p.delayDivision = DelayDivision::DottedEighth;
        p.delayFeedback = 0.36;
        p.widthAmount = 0.64;
        p.widthStart = 0.45;
        p.widthEnd = 1.68;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = false;
        p.noiseType = NoiseType::Pink;
        p.noiseAmount = 0.10;
        p.curve = CurveType::Exponential;
        p.curveBend = -0.10;
        p.ampStartGain = 0.36;
        p.ampEndGain = 1.0;
        p.level = 1.02;
        list.push_back({ p.presetName, "Vocal", "Classic in-key 0.75s reverse-reverb vocal pull with airy shimmer and lush Ring tail.", p.sanitized() });
    }

    // 2. Lead Rise - bright resonant reverse-reverb sweep with octave pitch climb
    {
        RenderParams p;
        p.presetName = "Lead Rise";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Cut;
        p.tailSec = 1.5;
        p.intensity = 0.86;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 12.0;
        p.sliceSec = 0.70;
        p.skipLeadingSilence = true;
        p.revTone = 0.78;
        p.revShimmer = 0.22;
        p.revDensity = 0.66;
        p.stutterAmount = 0.0;
        p.filterAmount = 0.76;
        p.hpEnabled = true;
        p.hpStartHz = 60.0;
        p.hpEndHz = 780.0;
        p.lpEnabled = true;
        p.lpStartHz = 950.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.34;
        p.spaceAmount = 0.48;
        p.spaceMixBalance = 0.56;
        p.reverbDecay = 0.62;
        p.delayDivision = DelayDivision::DottedEighth;
        p.delayFeedback = 0.42;
        p.widthAmount = 0.72;
        p.widthStart = 0.35;
        p.widthEnd = 1.75;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = false;
        p.noiseType = NoiseType::White;
        p.noiseAmount = 0.18;
        p.curve = CurveType::Exponential;
        p.curveBend = 0.10;
        p.ampStartGain = 0.30;
        p.ampEndGain = 1.0;
        p.level = 1.02;
        list.push_back({ p.presetName, "Synth", "Reverse-reverb chord cloud lifted +12 st with bright resonant filter open.", p.sanitized() });
    }

    // 3. Drum Roll - tight 0.42s slice reverse cloud chopped with 1/4->1/64 stutter
    {
        RenderParams p;
        p.presetName = "Drum Roll";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Cut;
        p.tailSec = 1.0;
        p.intensity = 0.90;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 7.0;
        p.sliceSec = 0.42;
        p.skipLeadingSilence = true;
        p.revTone = 0.66;
        p.revShimmer = 0.0;
        p.revDensity = 0.60;
        p.stutterAmount = 0.92;
        p.stutterMaxRate = StutterRate::SixtyFourth;
        p.stutterSource = StutterSource::Moving;
        p.stutterCrossfadeMs = 2.8;
        p.filterAmount = 0.44;
        p.hpEnabled = true;
        p.hpStartHz = 45.0;
        p.hpEndHz = 420.0;
        p.lpEnabled = true;
        p.lpStartHz = 3400.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.18;
        p.spaceAmount = 0.22;
        p.spaceMixBalance = 0.32;
        p.reverbDecay = 0.36;
        p.delayDivision = DelayDivision::Eighth;
        p.delayFeedback = 0.28;
        p.widthAmount = 0.36;
        p.widthStart = 0.75;
        p.widthEnd = 1.35;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = false;
        p.noiseType = NoiseType::White;
        p.noiseAmount = 0.12;
        p.curve = CurveType::Exponential;
        p.curveBend = 0.16;
        p.ampStartGain = 0.34;
        p.ampEndGain = 1.0;
        p.level = 1.06;
        list.push_back({ p.presetName, "Drums", "Tight 0.42s reverse-reverb transient cloud gated from 1/4 to 1/64 into clean Cut.", p.sanitized() });
    }

    // 4. Tape Up - climax-aligned zero-loop tape acceleration over reverse reverb
    {
        RenderParams p;
        p.presetName = "Tape Up";
        p.mode = RiserMode::Tape;
        p.endBehavior = EndBehavior::Cut;
        p.tailSec = 1.2;
        p.intensity = 0.84;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 12.0;
        p.sliceSec = 0.80;
        p.skipLeadingSilence = true;
        p.revTone = 0.54;
        p.revShimmer = 0.0;
        p.revDensity = 0.68;
        p.stutterAmount = 0.0;
        p.filterAmount = 0.46;
        p.hpEnabled = true;
        p.hpStartHz = 50.0;
        p.hpEndHz = 520.0;
        p.lpEnabled = true;
        p.lpStartHz = 1600.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.20;
        p.spaceAmount = 0.32;
        p.spaceMixBalance = 0.46;
        p.reverbDecay = 0.48;
        p.delayDivision = DelayDivision::DottedEighth;
        p.delayFeedback = 0.34;
        p.widthAmount = 0.52;
        p.widthStart = 0.55;
        p.widthEnd = 1.55;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = true;
        p.noiseType = NoiseType::Pink;
        p.noiseAmount = 0.14;
        p.curve = CurveType::SCurve;
        p.curveBend = 0.12;
        p.ampStartGain = 0.34;
        p.ampEndGain = 1.0;
        p.level = 1.02;
        list.push_back({ p.presetName, "Tape", "Climax-locked +12 st tape motor sweep over a warm reverse-reverb tail.", p.sanitized() });
    }

    // 5. Air Wash - pure in-key cathedral reverse-reverb + angelic octave shimmer
    {
        RenderParams p;
        p.presetName = "Air Wash";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Ring;
        p.tailSec = 2.6;
        p.intensity = 0.80;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 0.0;
        p.sliceSec = 1.15;
        p.skipLeadingSilence = true;
        p.revTone = 0.86;
        p.revShimmer = 0.48;
        p.revDensity = 0.84;
        p.stutterAmount = 0.0;
        p.filterAmount = 0.54;
        p.hpEnabled = true;
        p.hpStartHz = 160.0;
        p.hpEndHz = 920.0;
        p.lpEnabled = true;
        p.lpStartHz = 3400.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.10;
        p.spaceAmount = 0.78;
        p.spaceMixBalance = 0.24;
        p.reverbDecay = 0.88;
        p.delayDivision = DelayDivision::Quarter;
        p.delayFeedback = 0.44;
        p.widthAmount = 0.86;
        p.widthStart = 0.32;
        p.widthEnd = 1.84;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = true;
        p.noiseType = NoiseType::Pink;
        p.noiseAmount = 0.24;
        p.curve = CurveType::SCurve;
        p.curveBend = -0.10;
        p.ampStartGain = 0.44;
        p.ampEndGain = 1.0;
        p.level = 0.96;
        list.push_back({ p.presetName, "Atmosphere", "In-key 1.15s angelic reverse-reverb shimmer swell with pink air and Ring tail.", p.sanitized() });
    }

    // 6. Dark Tension - velvet low-damped reverse cloud bending from -5 to +7 st
    {
        RenderParams p;
        p.presetName = "Dark Tension";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Cut;
        p.tailSec = 1.6;
        p.intensity = 0.86;
        p.pitchStartSemitones = -5.0;
        p.pitchEndSemitones = 7.0;
        p.sliceSec = 0.95;
        p.skipLeadingSilence = true;
        p.revTone = 0.26;
        p.revShimmer = 0.0;
        p.revDensity = 0.76;
        p.stutterAmount = 0.46;
        p.stutterMaxRate = StutterRate::Sixteenth;
        p.stutterSource = StutterSource::Moving;
        p.stutterCrossfadeMs = 3.5;
        p.filterAmount = 0.78;
        p.hpEnabled = true;
        p.hpStartHz = 55.0;
        p.hpEndHz = 820.0;
        p.lpEnabled = true;
        p.lpStartHz = 620.0;
        p.lpEndHz = 11000.0;
        p.resonance = 0.42;
        p.spaceAmount = 0.50;
        p.spaceMixBalance = 0.64;
        p.reverbDecay = 0.68;
        p.delayDivision = DelayDivision::DottedEighth;
        p.delayFeedback = 0.48;
        p.widthAmount = 0.60;
        p.widthStart = 0.30;
        p.widthEnd = 1.60;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = true;
        p.noiseType = NoiseType::Pink;
        p.noiseAmount = 0.18;
        p.curve = CurveType::Exponential;
        p.curveBend = 0.28;
        p.ampStartGain = 0.32;
        p.ampEndGain = 1.0;
        p.level = 1.02;
        list.push_back({ p.presetName, "Tension", "Dark velvety reverse-reverb climb (-5 to +7 st) with resonant pulse and delay.", p.sanitized() });
    }

    // 7. Wide Bloom - in-key mono-to-huge 3D reverse-reverb expansion
    {
        RenderParams p;
        p.presetName = "Wide Bloom";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Ring;
        p.tailSec = 2.0;
        p.intensity = 0.84;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 0.0;
        p.sliceSec = 1.00;
        p.skipLeadingSilence = true;
        p.revTone = 0.72;
        p.revShimmer = 0.28;
        p.revDensity = 0.78;
        p.stutterAmount = 0.0;
        p.filterAmount = 0.52;
        p.hpEnabled = true;
        p.hpStartHz = 70.0;
        p.hpEndHz = 560.0;
        p.lpEnabled = true;
        p.lpStartHz = 1800.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.20;
        p.spaceAmount = 0.64;
        p.spaceMixBalance = 0.38;
        p.reverbDecay = 0.78;
        p.delayDivision = DelayDivision::DottedEighth;
        p.delayFeedback = 0.42;
        p.widthAmount = 0.96;
        p.widthStart = 0.12;
        p.widthEnd = 1.92;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = true;
        p.noiseType = NoiseType::White;
        p.noiseAmount = 0.12;
        p.curve = CurveType::SCurve;
        p.curveBend = -0.04;
        p.ampStartGain = 0.40;
        p.ampEndGain = 1.0;
        p.level = 0.98;
        list.push_back({ p.presetName, "Stereo", "In-key reverse-reverb blooming from near-mono into huge wide stereo (<120 Hz mono).", p.sanitized() });
    }

    // 8. Snare Build - crisp 0.32s slice frozen gated reverse-reverb snare roll
    {
        RenderParams p;
        p.presetName = "Snare Build";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Cut;
        p.tailSec = 0.8;
        p.intensity = 0.92;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 0.0;
        p.sliceSec = 0.32;
        p.skipLeadingSilence = true;
        p.revTone = 0.74;
        p.revShimmer = 0.0;
        p.revDensity = 0.56;
        p.stutterAmount = 0.96;
        p.stutterMaxRate = StutterRate::SixtyFourth;
        p.stutterSource = StutterSource::Frozen;
        p.stutterFrozenPos = 0.76;
        p.stutterCrossfadeMs = 2.5;
        p.filterAmount = 0.44;
        p.hpEnabled = true;
        p.hpStartHz = 90.0;
        p.hpEndHz = 680.0;
        p.lpEnabled = true;
        p.lpStartHz = 4800.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.22;
        p.spaceAmount = 0.24;
        p.spaceMixBalance = 0.24;
        p.reverbDecay = 0.38;
        p.delayDivision = DelayDivision::Eighth;
        p.delayFeedback = 0.24;
        p.widthAmount = 0.42;
        p.widthStart = 0.70;
        p.widthEnd = 1.45;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = true;
        p.noiseType = NoiseType::White;
        p.noiseAmount = 0.14;
        p.curve = CurveType::Exponential;
        p.curveBend = 0.22;
        p.ampStartGain = 0.36;
        p.ampEndGain = 1.0;
        p.level = 1.06;
        list.push_back({ p.presetName, "Drums", "Crisp 0.32s reverse-reverb snare wash with frozen 1/64 roll into the drop.", p.sanitized() });
    }

    // 9. Noise Climb - in-key bright reverse reverb layered with swept white noise
    {
        RenderParams p;
        p.presetName = "Noise Climb";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Ring;
        p.tailSec = 1.4;
        p.intensity = 0.86;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 0.0;
        p.sliceSec = 0.65;
        p.skipLeadingSilence = true;
        p.revTone = 0.82;
        p.revShimmer = 0.12;
        p.revDensity = 0.64;
        p.stutterAmount = 0.0;
        p.filterAmount = 0.68;
        p.hpEnabled = true;
        p.hpStartHz = 160.0;
        p.hpEndHz = 1400.0;
        p.lpEnabled = true;
        p.lpStartHz = 1200.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.30;
        p.spaceAmount = 0.48;
        p.spaceMixBalance = 0.42;
        p.reverbDecay = 0.62;
        p.delayDivision = DelayDivision::DottedEighth;
        p.delayFeedback = 0.38;
        p.widthAmount = 0.78;
        p.widthStart = 0.25;
        p.widthEnd = 1.78;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = true;
        p.noiseType = NoiseType::White;
        p.noiseAmount = 0.60;
        p.curve = CurveType::Exponential;
        p.curveBend = 0.06;
        p.ampStartGain = 0.30;
        p.ampEndGain = 1.0;
        p.level = 0.98;
        list.push_back({ p.presetName, "Noise", "Bright swept white noise glued seamlessly onto an in-key reverse-reverb lift.", p.sanitized() });
    }

    // 10. Subtle Transition - pure neutral Edison-style in-key ghost swell
    {
        RenderParams p;
        p.presetName = "Subtle Transition";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Ring;
        p.tailSec = 1.0;
        p.intensity = 0.62;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 0.0;
        p.sliceSec = 0.60;
        p.skipLeadingSilence = true;
        p.revTone = 0.58;
        p.revShimmer = 0.0;
        p.revDensity = 0.56;
        p.stutterAmount = 0.0;
        p.filterAmount = 0.32;
        p.hpEnabled = true;
        p.hpStartHz = 45.0;
        p.hpEndHz = 340.0;
        p.lpEnabled = true;
        p.lpStartHz = 3600.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.08;
        p.spaceAmount = 0.26;
        p.spaceMixBalance = 0.48;
        p.reverbDecay = 0.46;
        p.delayDivision = DelayDivision::Quarter;
        p.delayFeedback = 0.28;
        p.widthAmount = 0.34;
        p.widthStart = 0.78;
        p.widthEnd = 1.32;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = false;
        p.noiseType = NoiseType::Pink;
        p.noiseAmount = 0.10;
        p.curve = CurveType::SCurve;
        p.curveBend = 0.0;
        p.ampStartGain = 0.46;
        p.ampEndGain = 1.0;
        p.level = 0.96;
        list.push_back({ p.presetName, "Utility", "Pure transparent in-key reverse-reverb pull for effortless transitions and intros.", p.sanitized() });
    }

    // 11. Hyper Tape - extreme +24 st climax-aligned tape jet over reverse reverb
    {
        RenderParams p;
        p.presetName = "Hyper Tape";
        p.mode = RiserMode::Tape;
        p.endBehavior = EndBehavior::Cut;
        p.tailSec = 1.0;
        p.intensity = 0.92;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 24.0;
        p.sliceSec = 0.55;
        p.skipLeadingSilence = true;
        p.revTone = 0.70;
        p.revShimmer = 0.18;
        p.revDensity = 0.70;
        p.stutterAmount = 0.66;
        p.stutterMaxRate = StutterRate::ThirtySecond;
        p.stutterSource = StutterSource::Moving;
        p.stutterCrossfadeMs = 2.8;
        p.filterAmount = 0.62;
        p.hpEnabled = true;
        p.hpStartHz = 75.0;
        p.hpEndHz = 1000.0;
        p.lpEnabled = true;
        p.lpStartHz = 1400.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.28;
        p.spaceAmount = 0.36;
        p.spaceMixBalance = 0.54;
        p.reverbDecay = 0.52;
        p.delayDivision = DelayDivision::Eighth;
        p.delayFeedback = 0.42;
        p.widthAmount = 0.68;
        p.widthStart = 0.40;
        p.widthEnd = 1.70;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = true;
        p.noiseType = NoiseType::White;
        p.noiseAmount = 0.26;
        p.curve = CurveType::Exponential;
        p.curveBend = 0.16;
        p.ampStartGain = 0.34;
        p.ampEndGain = 1.0;
        p.level = 1.02;
        list.push_back({ p.presetName, "Bass", "Two-octave (+24 st) climax-locked tape turbine reverse reverb with 1/32 stutter.", p.sanitized() });
    }

    // 12. Trap Chopper - crisp 0.48s frozen reverse chop + dotted-1/8 delay Ring tail
    {
        RenderParams p;
        p.presetName = "Trap Chopper";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Ring;
        p.tailSec = 1.2;
        p.intensity = 0.86;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 12.0;
        p.sliceSec = 0.48;
        p.skipLeadingSilence = true;
        p.revTone = 0.64;
        p.revShimmer = 0.08;
        p.revDensity = 0.62;
        p.stutterAmount = 0.78;
        p.stutterMaxRate = StutterRate::ThirtySecond;
        p.stutterSource = StutterSource::Frozen;
        p.stutterFrozenPos = 0.72;
        p.stutterCrossfadeMs = 3.0;
        p.filterAmount = 0.54;
        p.hpEnabled = true;
        p.hpStartHz = 85.0;
        p.hpEndHz = 820.0;
        p.lpEnabled = true;
        p.lpStartHz = 1800.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.26;
        p.spaceAmount = 0.46;
        p.spaceMixBalance = 0.60;
        p.reverbDecay = 0.55;
        p.delayDivision = DelayDivision::DottedEighth;
        p.delayFeedback = 0.46;
        p.widthAmount = 0.62;
        p.widthStart = 0.50;
        p.widthEnd = 1.65;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = false;
        p.noiseType = NoiseType::White;
        p.noiseAmount = 0.15;
        p.curve = CurveType::Exponential;
        p.curveBend = 0.14;
        p.ampStartGain = 0.36;
        p.ampEndGain = 1.0;
        p.level = 1.02;
        list.push_back({ p.presetName, "Trap", "Frozen 0.48s reverse-reverb chop with +12 st rise and dotted-1/8 delay tail.", p.sanitized() });
    }

    // =========================================================================
    // 100 Curated Additional Factory Presets (#013..#112) across 13 categories:
    //   Vocal (9), Synth (9), Drums (8), Tape (9), Atmosphere (9), Tension (9),
    //   Stereo (7), Noise (7), Bass (8), Trap (6), Utility (5), Cinematic (7),
    //   Downlifter (7)  ->  12 core classics + 100 new = 112 unique presets.
    // =========================================================================
    struct CuratedSpec
    {
        const char* name;
        const char* category;
        const char* description;
        RiserMode mode;
        EndBehavior end;
        double tailSec;
        double intensity;
        double pitchStart;
        double pitchEnd;
        double stutAmt;
        StutterRate stutRate;
        StutterSource stutSrc;
        double stutPos;
        double stutXfadeMs;
        double filtAmt;
        double hpStart;
        double hpEnd;
        double lpStart;
        double lpEnd;
        double res;
        double spaceAmt;
        double spaceBal;
        double revDecay;
        DelayDivision dlyDiv;
        double dlyFb;
        double widthAmt;
        double widthStart;
        double widthEnd;
        double monoHz;
        bool noiseOn;
        NoiseType noiseType;
        double noiseAmt;
        CurveType curve;
        double bend;
        double ampStart;
        double ampEnd;
        double level;
    };

    constexpr auto Str  = RiserMode::Stretch;
    constexpr auto Tape = RiserMode::Tape;
    constexpr auto Cut  = EndBehavior::Cut;
    constexpr auto Ring = EndBehavior::Ring;
    constexpr auto ROff = StutterRate::Off;
    constexpr auto R4   = StutterRate::Quarter;
    constexpr auto R8   = StutterRate::Eighth;
    constexpr auto R16  = StutterRate::Sixteenth;
    constexpr auto R32  = StutterRate::ThirtySecond;
    constexpr auto R64  = StutterRate::SixtyFourth;
    constexpr auto Mov  = StutterSource::Moving;
    constexpr auto Frz  = StutterSource::Frozen;
    constexpr auto D8d  = DelayDivision::DottedEighth;
    constexpr auto D4   = DelayDivision::Quarter;
    constexpr auto D8   = DelayDivision::Eighth;
    constexpr auto Wht  = NoiseType::White;
    constexpr auto Pnk  = NoiseType::Pink;
    constexpr auto Lin  = CurveType::Linear;
    constexpr auto Exp  = CurveType::Exponential;
    constexpr auto SCrv = CurveType::SCurve;

    const CuratedSpec kCurated100[] = {
        // ---- Vocal (9) ----
        { "Angel Choir Swell", "Vocal", "Celestial -5 to +7 st inverted fifth climb in lush hall with warm pink breath.",
          Str, Ring, 3.4, 0.78, -5,  7, 0.00, ROff, Mov, 0.25, 3.0, 0.60, 140, 1020, 2100, 17800, 0.14,
          0.90, 0.34, 0.94, D8d, 0.44, 0.90, 0.24, 1.94, 140, true,  Pnk, 0.18, SCrv, -0.14, 0.02, 1.00, 0.92 },
        { "Formant Chopper", "Vocal", "Tight frozen 1/32 vocal syllable chop rising +12 st into dotted-1/8 echo.",
          Str, Cut,  1.2, 0.88,  0, 12, 0.86, R32,  Frz, 0.34, 2.2, 0.64, 150, 1080, 1400, 19000, 0.36,
          0.44, 0.72, 0.46, D8d, 0.48, 0.66, 0.45, 1.72, 130, false, Wht, 0.10, Exp,   0.22, 0.12, 1.00, 1.02 },
        { "Whisper to Scream", "Vocal", "Extreme dynamic +19 st surge with late rush concavity and airy white edge.",
          Str, Cut,  1.4, 0.96,  0, 19, 0.00, ROff, Mov, 0.25, 3.0, 0.82, 190, 1420,  900, 19500, 0.42,
          0.54, 0.38, 0.68, D8,  0.42, 0.80, 0.20, 1.88, 150, true,  Wht, 0.34, Exp,   0.46, 0.01, 1.00, 1.08 },
        { "Siren Echoes", "Vocal", "Minor-tenth (+15 st) delay-dominant vocal siren spiraling into a long Ring.",
          Str, Ring, 2.8, 0.84,  0, 15, 0.00, ROff, Mov, 0.25, 3.0, 0.70, 260, 1350, 1100, 11800, 0.46,
          0.78, 0.86, 0.60, D8d, 0.66, 0.76, 0.30, 1.82, 160, false, Pnk, 0.12, Exp,   0.08, 0.04, 1.00, 0.95 },
        { "Helium Tape Pull", "Vocal", "Fast +18 st tape pitch pull with late 1/16 stutter burst and sharp Cut.",
          Tape, Cut, 1.0, 0.90,  0, 18, 0.54, R16,  Mov, 0.25, 2.4, 0.48, 110,  940, 2200, 19000, 0.22,
          0.30, 0.50, 0.40, D8,  0.30, 0.56, 0.60, 1.62, 120, false, Wht, 0.14, Exp,   0.30, 0.08, 1.00, 0.98 },
        { "Radio Vox Static", "Vocal", "Lo-fi telephone bandpass vocal lift laced with crisp white radio static.",
          Str, Cut,  1.0, 0.78,  0,  9, 0.26, R8,   Mov, 0.25, 3.6, 0.92, 420, 1650, 2400,  5200, 0.56,
          0.28, 0.64, 0.34, D4,  0.38, 0.24, 0.20, 0.85, 200, true,  Wht, 0.42, Lin,   0.00, 0.14, 1.00, 1.04 },
        { "Ghost Harmony", "Vocal", "Two-octave (-12 to +12 st) spectral morph emerging from deep ghostly hall.",
          Str, Ring, 3.2, 0.86, -12, 12, 0.00, ROff, Mov, 0.25, 3.0, 0.66, 95, 1120,  680, 16800, 0.24,
          0.92, 0.28, 0.92, D8d, 0.52, 0.90, 0.16, 1.94, 130, true,  Pnk, 0.22, SCrv,  0.10, 0.02, 1.00, 0.94 },
        { "Gospel Halo", "Vocal", "Warm fourth (+5 st) lift expanding from focused mono to huge velvet stereo.",
          Str, Ring, 2.8, 0.68,  0,  5, 0.00, ROff, Mov, 0.25, 3.0, 0.56, 120,  780, 1400,  8200, 0.12,
          0.74, 0.26, 0.84, D4,  0.32, 0.98, 0.08, 1.98, 120, false, Pnk, 0.08, Exp,  -0.34, 0.10, 1.00, 0.95 },
        { "Glitch Diva Roll", "Vocal", "Hyper-clean 1/64 moving micro-stutter vocal climb with bright resonance.",
          Str, Cut,  0.8, 0.93,  0, 12, 0.95, R64,  Mov, 0.25, 1.6, 0.72, 170, 1280, 1900, 19500, 0.48,
          0.38, 0.58, 0.44, D8,  0.40, 0.72, 0.40, 1.78, 140, true,  Wht, 0.16, Exp,   0.34, 0.10, 1.00, 1.04 },

        // ---- Synth (9) ----
        { "Trance Anthem Sweep", "Synth", "Euphoric +12 st uplifting sweep with wide dotted-1/8 echoes and long Ring.",
          Str, Ring, 2.4, 0.90,  0, 12, 0.00, ROff, Mov, 0.25, 3.0, 0.86, 110, 1020,  520, 19500, 0.42,
          0.80, 0.56, 0.84, D8d, 0.58, 0.92, 0.18, 1.90, 120, true,  Wht, 0.20, SCrv,  0.16, 0.03, 1.00, 0.96 },
        { "Acid 303 Scream", "Synth", "Aggressive high-resonance LP sweep opening hard into a dry bar-line Cut.",
          Str, Cut,  0.8, 0.92,  0,  7, 0.00, ROff, Mov, 0.25, 3.0, 0.96,  65,  520,  280, 14500, 0.78,
          0.16, 0.68, 0.28, D8,  0.34, 0.34, 0.70, 1.38, 130, false, Wht, 0.10, Exp,   0.38, 0.12, 1.00, 1.06 },
        { "Festival Horn Climb", "Synth", "Big-room punchy +12 st S-curve swell backed by bright white hype air.",
          Str, Cut,  1.1, 0.94,  0, 12, 0.00, ROff, Mov, 0.25, 3.0, 0.62, 120,  680, 1350, 19200, 0.26,
          0.52, 0.26, 0.68, D4,  0.32, 0.82, 0.38, 1.84, 120, true,  Wht, 0.30, SCrv,  0.24, 0.10, 1.00, 1.14 },
        { "Arp Accelerator", "Synth", "Tempo-locked 1/32 moving synth chop cascading into crisp 1/8 stereo delay.",
          Str, Cut,  1.2, 0.86,  0, 12, 0.76, R32,  Mov, 0.25, 2.5, 0.60,  90,  860, 1200, 19500, 0.32,
          0.56, 0.76, 0.50, D8,  0.50, 0.78, 0.32, 1.80, 120, false, Wht, 0.12, Exp,   0.18, 0.08, 1.00, 0.98 },
        { "Hypersaw Bloom", "Synth", "Minimal +3 st minor-third lift focused on giant mono-to-wide saw bloom.",
          Str, Ring, 2.0, 0.82,  0,  3, 0.00, ROff, Mov, 0.25, 3.0, 0.76,  85,  640,  460, 19500, 0.20,
          0.66, 0.30, 0.78, D8d, 0.36, 1.00, 0.10, 1.98, 130, true,  Pnk, 0.16, SCrv, -0.06, 0.04, 1.00, 0.95 },
        { "Fifth Interval Surge", "Synth", "Steady linear +7 st harmonic climb with delay-forward rhythmic sparkle.",
          Str, Cut,  1.0, 0.80,  0,  7, 0.00, ROff, Mov, 0.25, 3.0, 0.64,  70,  780,  880, 18200, 0.30,
          0.60, 0.74, 0.54, D8d, 0.46, 0.64, 0.45, 1.66, 120, false, Pnk, 0.10, Lin,   0.00, 0.08, 1.00, 0.97 },
        { "Minor Ninth Cry", "Synth", "Haunting +2 to +14 st melodic rise with resonant edge and silky Ring.",
          Str, Ring, 2.6, 0.84,  2, 14, 0.00, ROff, Mov, 0.25, 3.0, 0.80, 140, 1180,  640, 16200, 0.52,
          0.74, 0.42, 0.82, D8d, 0.50, 0.76, 0.26, 1.84, 140, true,  Pnk, 0.20, Exp,   0.14, 0.03, 1.00, 0.94 },
        { "Laser Pluck Jet", "Synth", "Two-octave +24 st stretch fused with razor 1/64 frozen synth blip roll.",
          Str, Cut,  0.9, 0.96,  0, 24, 0.84, R64,  Frz, 0.12, 1.5, 0.74, 160, 1500, 1600, 19500, 0.46,
          0.46, 0.78, 0.42, D8,  0.52, 0.74, 0.35, 1.82, 150, true,  Wht, 0.22, Exp,   0.26, 0.06, 1.00, 1.02 },
        { "Retro Polysynth", "Synth", "Warm analog Tape +5 st glide with mellow early curve and soft hall.",
          Tape, Ring, 2.2, 0.70, 0,  5, 0.00, ROff, Mov, 0.25, 3.0, 0.68,  55,  380,  450,  9500, 0.28,
          0.62, 0.34, 0.74, D4,  0.38, 0.60, 0.52, 1.64, 110, true,  Pnk, 0.14, SCrv, -0.26, 0.08, 1.00, 0.94 },

        // ---- Drums (8) ----
        { "Machine Gun 1/64", "Drums", "Relentless 100% frozen transient roll to 1/64 with punchy dry Cut.",
          Str, Cut,  0.6, 0.96,  0,  5, 1.00, R64,  Frz, 0.08, 1.4, 0.32,  60,  340, 5200, 19500, 0.14,
          0.08, 0.15, 0.24, D8,  0.14, 0.22, 0.85, 1.22, 120, false, Wht, 0.08, Exp,   0.32, 0.26, 1.00, 1.20 },
        { "Tech House Fill", "Drums", "Groove-tight 1/16 moving percussion ramp with club HP sweep and dry Cut.",
          Str, Cut,  0.8, 0.82,  0,  3, 0.66, R16,  Mov, 0.25, 3.2, 0.74,  65,  980, 4200, 18500, 0.28,
          0.18, 0.42, 0.30, D8d, 0.24, 0.32, 0.78, 1.32, 140, false, Wht, 0.10, Exp,   0.14, 0.22, 1.00, 1.06 },
        { "DnB Break Turbo", "Drums", "Coupled Tape +12 st speed-up breakbeat chop up to 1/32 for fast drops.",
          Tape, Cut, 0.7, 0.94,  0, 12, 0.82, R32,  Mov, 0.25, 2.0, 0.56,  80,  820, 2800, 19500, 0.24,
          0.22, 0.55, 0.34, D8,  0.30, 0.54, 0.58, 1.58, 130, true,  Wht, 0.18, Exp,   0.26, 0.16, 1.00, 1.08 },
        { "Clap Sprint", "Drums", "Crisp frozen clap burst to 1/32 opening into bright 1/8 slap echo tail.",
          Str, Ring, 1.1, 0.86,  0,  9, 0.88, R32,  Frz, 0.14, 2.2, 0.68, 180, 1220, 2600, 19200, 0.22,
          0.48, 0.70, 0.46, D8,  0.44, 0.78, 0.35, 1.82, 180, true,  Wht, 0.16, Exp,   0.20, 0.18, 1.00, 1.04 },
        { "Tom Tunnel Roll", "Drums", "Deep -5 to +4 st resonant moving 1/16 roll inside a dark cavern reverb.",
          Str, Cut,  1.2, 0.88, -5,  4, 0.78, R16,  Mov, 0.25, 3.8, 0.72,  45,  460,  720,  9200, 0.38,
          0.68, 0.22, 0.76, D4,  0.36, 0.58, 0.45, 1.62, 150, false, Pnk, 0.14, SCrv,  0.12, 0.14, 1.00, 1.05 },
        { "Hi-Hat Sizzle Ramp", "Drums", "Sparkling high-passed 1/64 metallic rush with ultra-wide white hiss.",
          Str, Ring, 0.9, 0.80,  0,  6, 0.74, R64,  Mov, 0.25, 1.8, 0.84, 380, 1950, 3800, 19800, 0.30,
          0.42, 0.48, 0.52, D8d, 0.36, 0.92, 0.30, 1.92, 220, true,  Wht, 0.28, Exp,   0.16, 0.08, 1.00, 0.96 },
        { "Kick Pitch Punch", "Drums", "No-stutter Tape +14 st pitch kick rush with late bend and tight HP clear.",
          Tape, Cut, 0.6, 0.92,  0, 14, 0.00, ROff, Mov, 0.25, 3.0, 0.60,  35,  620, 3200, 18000, 0.22,
          0.14, 0.20, 0.28, D4,  0.18, 0.16, 0.90, 1.15, 160, false, Pnk, 0.08, Exp,   0.48, 0.24, 1.00, 1.16 },
        { "Double-Time Ratchet", "Drums", "Steady linear frozen 1/64 ratchet climbing +9 st with dotted echo Ring.",
          Str, Ring, 1.3, 0.89,  0,  9, 0.90, R64,  Frz, 0.32, 2.0, 0.52, 100,  780, 2400, 19000, 0.32,
          0.50, 0.66, 0.50, D8d, 0.48, 0.66, 0.48, 1.68, 130, false, Wht, 0.12, Lin,   0.00, 0.16, 1.00, 1.04 },

        // ---- Tape (9) ----
        { "Vinyl Spin-Up", "Tape", "Classic turntable motor start-up from -12 st rising right to normal pitch.",
          Tape, Cut, 1.0, 0.88, -12, 0, 0.00, ROff, Mov, 0.25, 3.0, 0.56,  40,  220,  580, 16800, 0.16,
          0.22, 0.25, 0.42, D4,  0.22, 0.38, 0.68, 1.35, 110, true,  Pnk, 0.16, Exp,  -0.36, 0.14, 1.00, 1.02 },
        { "Cassette Fast-Forward", "Tape", "Vintage +20 st tape fast-forward scrub through warm bandpass + pink hiss.",
          Tape, Cut, 0.9, 0.90,  0, 20, 0.00, ROff, Mov, 0.25, 3.0, 0.88, 260, 1500, 1200,  7800, 0.44,
          0.26, 0.40, 0.38, D8,  0.28, 0.44, 0.45, 1.28, 160, true,  Pnk, 0.36, Lin,   0.08, 0.12, 1.00, 1.00 },
        { "Reel-to-Reel Surge", "Tape", "Silky +7 st studio reel acceleration into lush vintage hall Ring tail.",
          Tape, Ring, 2.1, 0.78, 0,  7, 0.00, ROff, Mov, 0.25, 3.0, 0.48,  60,  460, 1600, 15200, 0.14,
          0.64, 0.26, 0.74, D4,  0.34, 0.64, 0.48, 1.66, 120, true,  Pnk, 0.12, SCrv, -0.10, 0.06, 1.00, 0.96 },
        { "Turbine Spool", "Tape", "Massive 26-semitone (-7 to +19 st) jet turbine tape acceleration with air.",
          Tape, Cut, 1.2, 0.95, -7, 19, 0.00, ROff, Mov, 0.25, 3.0, 0.76,  75, 1180,  760, 19200, 0.40,
          0.46, 0.48, 0.58, D8d, 0.42, 0.78, 0.28, 1.82, 130, true,  Wht, 0.32, Exp,   0.22, 0.04, 1.00, 1.02 },
        { "VHS Flutter Lift", "Tape", "Nostalgic lo-fi +4 st tape drift with gentle 1/8 warble and pink warmth.",
          Tape, Ring, 1.9, 0.68, 0,  4, 0.28, R8,   Mov, 0.25, 4.8, 0.80, 140,  620,  600,  5400, 0.26,
          0.56, 0.46, 0.68, D8d, 0.44, 0.52, 0.40, 1.48, 140, true,  Pnk, 0.30, SCrv, -0.18, 0.10, 1.00, 0.94 },
        { "Varispeed Quarter", "Tape", "Ultra-clean studio +5 st linear varispeed climb with zero noise.",
          Tape, Ring, 1.4, 0.72, 0,  5, 0.00, ROff, Mov, 0.25, 3.0, 0.28,  40,  280, 4000, 19200, 0.06,
          0.34, 0.38, 0.48, D4,  0.26, 0.36, 0.76, 1.32, 100, false, Pnk, 0.05, Lin,   0.00, 0.16, 1.00, 0.96 },
        { "Jet Afterburner", "Tape", "Screaming +24 st late-rush tape rocket with high resonance and white roar.",
          Tape, Ring, 1.7, 0.98, 0, 24, 0.00, ROff, Mov, 0.25, 3.0, 0.88, 130, 1620,  680, 19800, 0.58,
          0.58, 0.36, 0.66, D8,  0.46, 0.86, 0.20, 1.90, 140, true,  Wht, 0.48, Exp,   0.42, 0.03, 1.00, 1.04 },
        { "Analog Deck Revive", "Tape", "Dramatic two-octave (-24 to 0 st) deck revive climbing from sub mud to sync.",
          Tape, Cut, 1.0, 0.94, -24, 0, 0.00, ROff, Mov, 0.25, 3.0, 0.68,  30,  180,  340, 17800, 0.22,
          0.32, 0.30, 0.52, D4,  0.28, 0.46, 0.52, 1.45, 120, false, Pnk, 0.10, SCrv, -0.32, 0.10, 1.00, 1.04 },
        { "Tape Echo Runaway", "Tape", "Dub-style +12 st tape speed lift flooding high-feedback dotted-1/8 delay.",
          Tape, Ring, 3.4, 0.86, 0, 12, 0.00, ROff, Mov, 0.25, 3.0, 0.72, 120,  960,  860, 10800, 0.36,
          0.86, 0.90, 0.56, D8d, 0.72, 0.82, 0.32, 1.86, 150, true,  Pnk, 0.18, Exp,   0.12, 0.06, 1.00, 0.94 },

        // ---- Atmosphere (9) ----
        { "Cathedral Cloud", "Atmosphere", "Vast reverb-only +12 st halo with maximum decay and 4.0 s Ring tail.",
          Str, Ring, 4.0, 0.74,  0, 12, 0.00, ROff, Mov, 0.25, 3.0, 0.54, 150,  960, 1800, 16000, 0.08,
          0.98, 0.05, 0.98, D4,  0.24, 0.90, 0.28, 1.92, 130, true,  Pnk, 0.16, SCrv, -0.16, 0.02, 1.00, 0.88 },
        { "Arctic Breeze", "Atmosphere", "Icy high-passed +7 st crystalline wind with shimmering wide white air.",
          Str, Ring, 3.3, 0.78,  0,  7, 0.00, ROff, Mov, 0.25, 3.0, 0.82, 280, 1850, 2600, 19800, 0.20,
          0.88, 0.24, 0.90, D8d, 0.40, 0.94, 0.22, 1.94, 180, true,  Wht, 0.38, SCrv, -0.04, 0.02, 1.00, 0.90 },
        { "Solar Eclipse", "Atmosphere", "Dark mysterious -7 to +5 st deep swell under a low-passed warm veil.",
          Str, Ring, 3.6, 0.82, -7,  5, 0.00, ROff, Mov, 0.25, 3.0, 0.86,  60,  420,  320,  4200, 0.24,
          0.92, 0.20, 0.92, D4,  0.42, 0.80, 0.25, 1.78, 140, true,  Pnk, 0.32, Exp,   0.04, 0.02, 1.00, 0.92 },
        { "Oceanic Swell", "Atmosphere", "Zero pitch shift pure surf: pink wave noise + huge lush reverb bloom.",
          Str, Ring, 3.8, 0.80,  0,  0, 0.00, ROff, Mov, 0.25, 3.0, 0.74,  90,  860,  580, 14500, 0.12,
          0.94, 0.12, 0.94, D4,  0.30, 0.92, 0.18, 1.92, 120, true,  Pnk, 0.46, SCrv, -0.20, 0.01, 1.00, 0.90 },
        { "Nebula Shimmer", "Atmosphere", "Celestial +19 st octave-and-fifth wash trailing into quarter-note clouds.",
          Str, Ring, 3.9, 0.84,  0, 19, 0.00, ROff, Mov, 0.25, 3.0, 0.66, 200, 1480, 1600, 19200, 0.16,
          0.96, 0.36, 0.96, D4,  0.54, 0.96, 0.14, 1.98, 150, true,  Pnk, 0.20, Exp,   0.08, 0.02, 1.00, 0.88 },
        { "Mist Clearing", "Atmosphere", "Gentle +2 st whole-tone lift slowly unveiling brightness from fog.",
          Str, Ring, 2.7, 0.62,  0,  2, 0.00, ROff, Mov, 0.25, 3.0, 0.80,  75,  540,  400, 16500, 0.10,
          0.74, 0.30, 0.80, D8d, 0.32, 0.72, 0.42, 1.72, 110, true,  Pnk, 0.22, SCrv, -0.18, 0.05, 1.00, 0.92 },
        { "Velvet Horizon", "Atmosphere", "Balanced reverb & quarter-note delay swell climbing +7 st with smooth lows.",
          Str, Ring, 2.9, 0.72,  0,  7, 0.00, ROff, Mov, 0.25, 3.0, 0.50,  95,  620, 1100, 13800, 0.08,
          0.82, 0.48, 0.82, D4,  0.46, 0.80, 0.36, 1.76, 120, false, Pnk, 0.10, SCrv,  0.00, 0.04, 1.00, 0.92 },
        { "Glass Pavilion", "Atmosphere", "Delicate resonant high-register +12 st crystal haze with 1/8d sparkle.",
          Str, Ring, 3.1, 0.76,  0, 12, 0.00, ROff, Mov, 0.25, 3.0, 0.88, 460, 1900, 2800, 19500, 0.38,
          0.86, 0.58, 0.84, D8d, 0.56, 0.88, 0.24, 1.90, 220, false, Wht, 0.12, Exp,   0.06, 0.02, 1.00, 0.90 },
        { "Dreamstate Drift", "Atmosphere", "Hypnotic slow Tape +3 st drift washed inside deeply diffused ambient space.",
          Tape, Ring, 3.5, 0.66, 0,  3, 0.00, ROff, Mov, 0.25, 3.0, 0.62, 110,  720,  900, 11200, 0.12,
          0.94, 0.26, 0.94, D4,  0.44, 0.86, 0.32, 1.88, 130, true,  Pnk, 0.20, SCrv, -0.24, 0.02, 1.00, 0.89 },

        // ---- Tension (9) ----
        { "Tritone Dread", "Tension", "Sinister +6 st tritone climb with late bend and brooding resonant filter.",
          Str, Cut,  1.2, 0.90,  0,  6, 0.00, ROff, Mov, 0.25, 3.0, 0.88,  75,  940,  380,  8200, 0.60,
          0.54, 0.48, 0.70, D8d, 0.48, 0.62, 0.35, 1.66, 130, true,  Pnk, 0.24, Exp,   0.46, 0.04, 1.00, 0.98 },
        { "Heartbeat Pulse", "Tension", "Brooding 1/4-note moving throb slowly lifting +3 st beneath dark LP.",
          Str, Cut,  1.0, 0.82,  0,  3, 0.68, R4,   Mov, 0.25, 4.4, 0.84,  35,  320,  260,  3400, 0.34,
          0.42, 0.28, 0.62, D4,  0.34, 0.30, 0.65, 1.25, 160, false, Pnk, 0.14, Exp,   0.20, 0.12, 1.00, 1.06 },
        { "Late Rush Panic", "Tension", "Extreme late concavity (+0.82) erupting into +16 st 1/32 stutter chaos.",
          Str, Cut,  0.9, 0.98,  0, 16, 0.80, R32,  Mov, 0.25, 2.0, 0.78, 120, 1520,  960, 19500, 0.48,
          0.44, 0.56, 0.54, D8,  0.46, 0.84, 0.25, 1.90, 140, true,  Wht, 0.38, Exp,   0.82, 0.03, 1.00, 1.06 },
        { "Semitone Creep", "Tension", "Unsettling +1 st micro-climb maximizing dissonant suspense and resonance.",
          Str, Ring, 2.0, 0.78,  0,  1, 0.00, ROff, Mov, 0.25, 3.0, 0.82, 110, 1180,  520,  9600, 0.54,
          0.66, 0.36, 0.82, D8d, 0.44, 0.70, 0.30, 1.78, 140, true,  Pnk, 0.26, Lin,   0.18, 0.04, 1.00, 0.96 },
        { "Claustrophobe", "Tension", "Reverse-width squeeze collapsing from wide stereo into tight tense mono.",
          Str, Cut,  1.0, 0.88,  0,  9, 0.38, R16,  Mov, 0.25, 3.0, 0.86, 160, 1340,  900, 12800, 0.58,
          0.48, 0.30, 0.64, D8,  0.36, 0.96, 1.46, 0.14, 130, true,  Pnk, 0.20, Exp,   0.28, 0.06, 1.00, 1.02 },
        { "Techno Siren", "Tension", "Hypnotic warehouse +12 st resonant bandpass fed into dark 1/8d dub delay.",
          Str, Ring, 2.4, 0.90,  0, 12, 0.00, ROff, Mov, 0.25, 3.0, 0.94, 240, 1480,  720,  9400, 0.72,
          0.74, 0.80, 0.68, D8d, 0.64, 0.74, 0.34, 1.76, 150, true,  Wht, 0.16, Exp,   0.16, 0.05, 1.00, 0.98 },
        { "Razor Scrape", "Tension", "Metallic frozen 1/64 mid-slice scrape with screaming high-pass resonance.",
          Str, Cut,  0.8, 0.94,  0, 14, 0.90, R64,  Frz, 0.45, 1.6, 0.92, 300, 1950, 1800, 17200, 0.76,
          0.36, 0.44, 0.52, D8,  0.42, 0.68, 0.40, 1.74, 190, true,  Wht, 0.24, Exp,   0.36, 0.08, 1.00, 1.00 },
        { "Underground Rumble", "Tension", "Dark sub-octave (-12 to 0 st) 1/8 pulse rumble staying under 1.8 kHz.",
          Str, Cut,  1.2, 0.86, -12, 0, 0.56, R8,   Mov, 0.25, 4.2, 0.94,  28,  160,  240,  1800, 0.36,
          0.52, 0.24, 0.72, D4,  0.38, 0.34, 0.40, 1.20, 180, true,  Pnk, 0.36, SCrv,  0.14, 0.06, 1.00, 1.08 },
        { "Alarm Escalation", "Tension", "Major-seventh (+11 st) urgent 1/16 frozen stutter pulse with crisp echo.",
          Str, Cut,  1.0, 0.91,  0, 11, 0.82, R16,  Frz, 0.26, 2.2, 0.76, 180, 1260, 1500, 16800, 0.50,
          0.50, 0.68, 0.48, D8,  0.50, 0.64, 0.46, 1.68, 150, false, Wht, 0.14, Lin,   0.12, 0.12, 1.00, 1.04 },

        // ---- Stereo (7) ----
        { "Mono Collapse Drop", "Stereo", "Starts huge stereo and collapses to pinpoint mono for maximum drop impact.",
          Str, Cut,  0.9, 0.88,  0,  7, 0.00, ROff, Mov, 0.25, 3.0, 0.60,  80,  760, 1600, 19000, 0.20,
          0.50, 0.32, 0.62, D8d, 0.34, 1.00, 1.50, 0.05, 120, true,  Wht, 0.14, Exp,   0.26, 0.08, 1.00, 1.02 },
        { "Ping-Pong Horizon", "Stereo", "Delay-drenched dotted-1/8 horizon expanding wide into a 2.6 s Ring tail.",
          Str, Ring, 2.6, 0.84,  0, 12, 0.00, ROff, Mov, 0.25, 3.0, 0.64, 120,  940, 1300, 18800, 0.24,
          0.82, 0.88, 0.58, D8d, 0.60, 0.96, 0.20, 1.96, 130, false, Wht, 0.10, SCrv,  0.04, 0.05, 1.00, 0.94 },
        { "Halo Expander", "Stereo", "Subtle +4 st lift turning narrow mono sources into an ultra-wide halo.",
          Str, Ring, 2.2, 0.74,  0,  4, 0.00, ROff, Mov, 0.25, 3.0, 0.56, 160, 1100, 2200, 19400, 0.12,
          0.62, 0.22, 0.76, D4,  0.28, 1.00, 0.00, 2.00, 150, false, Pnk, 0.08, SCrv, -0.08, 0.06, 1.00, 0.95 },
        { "Super-Wide Noise Fan", "Stereo", "Mono-to-maximum stereo white noise fan opening briskly over +7 st source.",
          Str, Ring, 1.8, 0.86,  0,  7, 0.00, ROff, Mov, 0.25, 3.0, 0.72, 180, 1380, 1000, 19500, 0.26,
          0.56, 0.34, 0.68, D8,  0.36, 1.00, 0.08, 2.00, 160, true,  Wht, 0.52, Exp,   0.14, 0.03, 1.00, 0.94 },
        { "Tunnel to Stadium", "Stereo", "Dry claustrophobic mono bursting into wide stadium reverb at climax.",
          Str, Ring, 3.1, 0.90,  0, 12, 0.00, ROff, Mov, 0.25, 3.0, 0.76, 140,  860,  720, 19000, 0.28,
          0.88, 0.16, 0.92, D4,  0.34, 0.98, 0.10, 1.94, 130, true,  Pnk, 0.18, Exp,   0.32, 0.04, 1.00, 0.93 },
        { "Side-Band Shimmer", "Stereo", "High-passed +15 st shimmer with elevated 240 Hz mono safety for clean lows.",
          Str, Ring, 2.4, 0.80,  0, 15, 0.00, ROff, Mov, 0.25, 3.0, 0.78, 240, 1420, 1900, 19600, 0.22,
          0.74, 0.62, 0.78, D8,  0.48, 0.94, 0.25, 1.92, 240, true,  Wht, 0.16, SCrv,  0.08, 0.04, 1.00, 0.94 },
        { "Stutter Panorama", "Stereo", "Frozen 1/32 chop spreading smoothly from dead-center mono to full stereo.",
          Str, Cut,  1.0, 0.89,  0,  7, 0.84, R32,  Frz, 0.24, 2.4, 0.54, 110,  920, 1800, 19200, 0.26,
          0.44, 0.54, 0.52, D8d, 0.40, 1.00, 0.05, 1.95, 140, false, Wht, 0.10, Exp,   0.18, 0.10, 1.00, 1.00 },

        // ---- Noise (7) ----
        { "Pure White Jet", "Noise", "Bold dominant white noise jet sweep with sharp resonance and crisp Ring.",
          Str, Ring, 1.6, 0.94,  0, 12, 0.00, ROff, Mov, 0.25, 3.0, 0.86, 200, 1900,  780, 19800, 0.52,
          0.56, 0.36, 0.64, D8d, 0.38, 0.88, 0.22, 1.88, 160, true,  Wht, 0.95, Exp,   0.18, 0.02, 1.00, 0.92 },
        { "Warm Pink Waterfall", "Noise", "Silky pink noise ocean cascading through low-resonance hall and 2.8 s Ring.",
          Str, Ring, 2.8, 0.82,  0,  5, 0.00, ROff, Mov, 0.25, 3.0, 0.68, 100, 1100,  640, 16200, 0.14,
          0.76, 0.18, 0.84, D4,  0.30, 0.84, 0.30, 1.84, 130, true,  Pnk, 0.88, SCrv, -0.10, 0.02, 1.00, 0.90 },
        { "Steam Valve Burst", "Noise", "Late-rushing high-frequency white steam release snapping to dry silence.",
          Str, Cut,  0.7, 0.96,  0,  9, 0.00, ROff, Mov, 0.25, 3.0, 0.90, 500, 2000, 2400, 19800, 0.34,
          0.18, 0.25, 0.32, D8,  0.20, 0.72, 0.40, 1.78, 220, true,  Wht, 0.82, Exp,   0.62, 0.01, 1.00, 1.02 },
        { "Pumping Side-Hiss", "Noise", "Rhythmic 1/16 chopped white noise climb adding instant groove to builds.",
          Str, Cut,  0.9, 0.88,  0,  5, 0.72, R16,  Mov, 0.25, 2.8, 0.76, 180, 1420, 1200, 19200, 0.36,
          0.34, 0.48, 0.44, D8,  0.34, 0.76, 0.35, 1.76, 150, true,  Wht, 0.76, Exp,   0.14, 0.06, 1.00, 0.96 },
        { "Phased Whistle Wash", "Noise", "Ultra-resonant 0.82 whistling filter sweeping across dense white wash.",
          Str, Ring, 2.0, 0.90,  0, 14, 0.00, ROff, Mov, 0.25, 3.0, 0.96, 220, 1680,  420, 16500, 0.82,
          0.62, 0.54, 0.70, D8d, 0.52, 0.82, 0.28, 1.84, 160, true,  Wht, 0.68, Exp,   0.10, 0.03, 1.00, 0.90 },
        { "Sandstorm Sweep", "Noise", "Gritty dark pink noise storm shifting -3 to +5 st beneath a 7.2 kHz cap.",
          Str, Cut,  1.0, 0.88, -3,  5, 0.00, ROff, Mov, 0.25, 3.0, 0.84,  85,  880,  340,  7200, 0.28,
          0.44, 0.32, 0.58, D4,  0.34, 0.86, 0.20, 1.86, 140, true,  Pnk, 0.80, SCrv,  0.22, 0.04, 1.00, 0.96 },
        { "Laser Static Gate", "Noise", "Frozen 1/64 gated white static tearing up +18 st into a razor drop Cut.",
          Str, Cut,  0.8, 0.95,  0, 18, 0.88, R64,  Frz, 0.16, 1.5, 0.82, 320, 1800, 1600, 19800, 0.46,
          0.32, 0.62, 0.40, D8,  0.42, 0.80, 0.32, 1.82, 180, true,  Wht, 0.84, Exp,   0.30, 0.05, 1.00, 0.98 },

        // ---- Bass (8) ----
        { "Riddim Cyber Ramp", "Bass", "Metallic frozen 1/32 slice ramp with fierce 0.68 resonance and 1/8 delay.",
          Str, Cut,  0.8, 0.94,  0, 12, 0.90, R32,  Frz, 0.28, 1.8, 0.88,  90, 1100,  520, 15800, 0.68,
          0.42, 0.78, 0.36, D8,  0.54, 0.66, 0.38, 1.72, 150, false, Wht, 0.16, Exp,   0.26, 0.14, 1.00, 1.10 },
        { "Neurofunk Twist", "Bass", "Twisting Tape -7 to +14 st ramp with screaming res and 1/16 movement.",
          Tape, Cut, 0.9, 0.96, -7, 14, 0.62, R16,  Mov, 0.25, 2.2, 0.92,  65,  880,  360, 11800, 0.74,
          0.34, 0.52, 0.44, D8d, 0.40, 0.72, 0.30, 1.78, 160, true,  Pnk, 0.20, Exp,   0.24, 0.10, 1.00, 1.08 },
        { "Submarine Octave", "Bass", "Two-octave (-12 to +12 st) deep bass swell kept dark under 2.2 kHz.",
          Str, Cut,  1.0, 0.88, -12, 12, 0.00, ROff, Mov, 0.25, 3.0, 0.94, 24,  140,  220,  2200, 0.30,
          0.20, 0.22, 0.46, D4,  0.22, 0.24, 0.50, 1.15, 180, false, Pnk, 0.08, SCrv,  0.10, 0.10, 1.00, 1.14 },
        { "Dubstep Growl Lift", "Bass", "Filthy -4 to +16 st frozen 1/16 growl climb with wide resonant upper mids.",
          Str, Cut,  1.0, 0.95, -4, 16, 0.76, R16,  Frz, 0.40, 2.6, 0.90,  70,  960,  420, 16200, 0.66,
          0.46, 0.42, 0.56, D8,  0.42, 0.82, 0.24, 1.86, 150, true,  Wht, 0.24, Exp,   0.28, 0.10, 1.00, 1.10 },
        { "Reese Warp Up", "Bass", "Liquid Tape +10 st Reese glide with smooth early curve and tight sub floor.",
          Tape, Ring, 1.2, 0.84, 0, 10, 0.00, ROff, Mov, 0.25, 3.0, 0.70,  40,  420,  380, 10500, 0.32,
          0.40, 0.36, 0.58, D8d, 0.36, 0.80, 0.25, 1.76, 150, false, Pnk, 0.12, SCrv, -0.14, 0.08, 1.00, 1.04 },
        { "Tearout Shredder", "Bass", "Brutal +24 st moving 1/64 shredder fused with dense white noise wall.",
          Str, Cut,  0.7, 1.00,  0, 24, 0.96, R64,  Mov, 0.25, 1.5, 0.80,  95, 1340,  900, 19800, 0.56,
          0.32, 0.46, 0.42, D8,  0.38, 0.78, 0.32, 1.84, 140, true,  Wht, 0.40, Exp,   0.34, 0.14, 1.00, 1.18 },
        { "Jump-Up Wobble Climb", "Bass", "Snappy +19 st frozen 1/32 bouncy jump-up climb with bright dry Cut.",
          Str, Cut,  0.6, 0.92,  0, 19, 0.84, R32,  Frz, 0.36, 2.0, 0.84,  85, 1040,  600, 15200, 0.62,
          0.14, 0.60, 0.26, D8,  0.26, 0.50, 0.55, 1.52, 150, false, Wht, 0.10, Exp,   0.20, 0.18, 1.00, 1.12 },
        { "808 Glide Rocket", "Bass", "Pure punchy Tape +12 st glide keeping full low-end weight and mono sub.",
          Tape, Cut, 0.7, 0.90,  0, 12, 0.00, ROff, Mov, 0.25, 3.0, 0.38,  25,  260, 1800, 14000, 0.16,
          0.12, 0.24, 0.28, D4,  0.18, 0.18, 0.85, 1.16, 140, false, Pnk, 0.06, Exp,   0.36, 0.22, 1.00, 1.16 },

        // ---- Trap (6) ----
        { "Atlanta Roll 1/32", "Trap", "Tight frozen 1/32 transient roll lifting +5 st with crisp clean bar Cut.",
          Str, Cut,  0.8, 0.88,  0,  5, 0.90, R32,  Frz, 0.12, 2.0, 0.56, 110,  920, 2400, 19000, 0.20,
          0.32, 0.64, 0.40, D8d, 0.42, 0.52, 0.58, 1.54, 130, false, Wht, 0.10, Exp,   0.24, 0.20, 1.00, 1.06 },
        { "Drill Slide Rise", "Trap", "Dark UK drill +15 st Tape glide with late curve surge and short Ring.",
          Tape, Ring, 1.1, 0.90, 0, 15, 0.00, ROff, Mov, 0.25, 3.0, 0.68,  55,  640,  500, 11500, 0.30,
          0.42, 0.38, 0.58, D8d, 0.38, 0.58, 0.42, 1.62, 140, false, Pnk, 0.12, Exp,   0.34, 0.12, 1.00, 1.06 },
        { "Phonk Cowbell Ramp", "Trap", "Gritty Tape +7 st mid-bandpass chop with moving 1/16 roll and pink grit.",
          Tape, Cut, 0.8, 0.86,  0,  7, 0.64, R16,  Mov, 0.25, 2.8, 0.86, 220, 1100, 1500,  6800, 0.42,
          0.36, 0.34, 0.50, D8,  0.32, 0.46, 0.52, 1.44, 160, true,  Pnk, 0.28, Exp,   0.18, 0.16, 1.00, 1.08 },
        { "Rage Synth Surge", "Trap", "Hyper-bright +12 st moving 1/32 glitch climb exploding into wide stereo.",
          Str, Cut,  0.9, 0.95,  0, 12, 0.72, R32,  Mov, 0.25, 1.9, 0.74, 100, 1060, 1100, 19800, 0.46,
          0.48, 0.52, 0.58, D8,  0.44, 0.94, 0.22, 1.92, 130, true,  Wht, 0.26, Exp,   0.28, 0.10, 1.00, 1.08 },
        { "Chant Freeze Build", "Trap", "Mid-word frozen vocal/horn slice accelerating to 1/64 in bright hall.",
          Str, Ring, 1.6, 0.90,  0,  9, 0.94, R64,  Frz, 0.50, 2.2, 0.62, 140, 1080, 1800, 18500, 0.28,
          0.62, 0.32, 0.72, D8d, 0.40, 0.72, 0.40, 1.76, 140, false, Wht, 0.12, Exp,   0.22, 0.14, 1.00, 1.02 },
        { "Halftime Reverse Pull", "Trap", "Moody -12 to 0 st octave lift wrapped in hazy quarter-note echoes.",
          Str, Ring, 2.3, 0.80, -12, 0, 0.00, ROff, Mov, 0.25, 3.0, 0.66,  70,  580,  620, 14200, 0.24,
          0.74, 0.72, 0.70, D4,  0.58, 0.78, 0.30, 1.80, 130, true,  Pnk, 0.16, SCrv, -0.06, 0.04, 1.00, 0.96 },

        // ---- Utility (5) ----
        { "Clean Filter Open", "Utility", "Transparent dry low-pass open (350 Hz to 19.5 kHz) with zero pitch shift.",
          Str, Cut,  0.8, 1.00,  0,  0, 0.00, ROff, Mov, 0.25, 3.0, 1.00,  20,   20,  350, 19500, 0.14,
          0.00, 0.50, 0.40, D4,  0.20, 0.00, 1.00, 1.00, 120, false, Wht, 0.00, Exp,   0.00, 0.18, 1.00, 1.00 },
        { "High-Pass Sweep", "Utility", "Pure DJ-style high-pass sweep clearing lows up to 1.6 kHz, no pitch shift.",
          Str, Cut,  0.8, 1.00,  0,  0, 0.00, ROff, Mov, 0.25, 3.0, 1.00,  30, 1600, 19500, 19500, 0.18,
          0.00, 0.50, 0.40, D4,  0.20, 0.00, 1.00, 1.00, 120, false, Wht, 0.00, Exp,   0.10, 0.32, 1.00, 1.00 },
        { "Dry Octave Pure", "Utility", "Clean Signalsmith Stretch +12 st climb with all extra FX bypassed.",
          Str, Cut,  0.8, 1.00,  0, 12, 0.00, ROff, Mov, 0.25, 3.0, 0.00,  20,   20, 19500, 19500, 0.00,
          0.00, 0.50, 0.40, D4,  0.20, 0.00, 1.00, 1.00, 120, false, Wht, 0.00, Lin,   0.00, 0.12, 1.00, 1.00 },
        { "Gentle Volume Swell", "Utility", "Uncolored S-curve volume fade-in with just a whisper of natural room.",
          Str, Ring, 1.0, 0.70,  0,  0, 0.00, ROff, Mov, 0.25, 3.0, 0.14,  30,  120, 8000, 19500, 0.04,
          0.18, 0.15, 0.46, D4,  0.16, 0.16, 0.90, 1.14, 100, false, Pnk, 0.00, SCrv,  0.00, 0.00, 1.00, 0.98 },
        { "DJ Echo Out", "Utility", "Clean transition building into tempo-synced quarter-note delay throws.",
          Str, Ring, 2.8, 0.76,  0,  2, 0.00, ROff, Mov, 0.25, 3.0, 0.36,  45,  520, 4200, 18500, 0.12,
          0.78, 0.94, 0.44, D4,  0.62, 0.44, 0.70, 1.48, 120, false, Wht, 0.00, Exp,   0.18, 0.25, 1.00, 0.96 },

        // ---- Cinematic (7) ----
        { "Trailer Braam Rise", "Cinematic", "Colossal -12 to +7 st brassy trailer swell in a cavernous dark hall.",
          Str, Ring, 3.5, 0.94, -12, 7, 0.00, ROff, Mov, 0.25, 3.0, 0.82,  35,  380,  300,  9800, 0.34,
          0.86, 0.18, 0.90, D4,  0.38, 0.88, 0.22, 1.90, 140, true,  Pnk, 0.30, Exp,   0.30, 0.02, 1.00, 1.04 },
        { "IMAX Tension Wall", "Cinematic", "Enormous +19 st sound wall surging with white air into dead silence Cut.",
          Str, Cut,  1.2, 1.00,  0, 19, 0.00, ROff, Mov, 0.25, 3.0, 0.86,  70, 1180,  540, 19800, 0.44,
          0.84, 0.26, 0.92, D4,  0.42, 0.98, 0.14, 1.98, 120, true,  Wht, 0.54, Exp,   0.44, 0.01, 1.00, 1.08 },
        { "Sci-Fi Hyperdrive", "Cinematic", "Interstellar Tape -5 to +24 st warp jump with 1/64 shimmer pulse.",
          Tape, Ring, 2.6, 0.96, -5, 24, 0.58, R64, Mov, 0.25, 2.4, 0.84, 110, 1620,  680, 19600, 0.56,
          0.74, 0.58, 0.78, D8d, 0.54, 0.92, 0.18, 1.94, 150, true,  Wht, 0.34, Exp,   0.34, 0.02, 1.00, 0.98 },
        { "Horror Bow Scrape", "Cinematic", "Chilling +13 st minor-ninth scrape with razor 0.80 resonance and hall.",
          Str, Ring, 3.8, 0.90,  0, 13, 0.00, ROff, Mov, 0.25, 3.0, 0.94, 260, 1750,  820, 14600, 0.80,
          0.90, 0.22, 0.94, D8d, 0.48, 0.84, 0.24, 1.88, 170, true,  Pnk, 0.28, Exp,   0.22, 0.01, 1.00, 0.92 },
        { "Epic String Swell", "Cinematic", "Orchestral +7 st velvet S-curve crescendo with warm hall and wide stage.",
          Str, Ring, 3.2, 0.78,  0,  7, 0.00, ROff, Mov, 0.25, 3.0, 0.58,  65,  480,  860, 16200, 0.08,
          0.86, 0.14, 0.88, D4,  0.28, 0.86, 0.38, 1.88, 110, false, Pnk, 0.08, SCrv, -0.10, 0.02, 1.00, 0.94 },
        { "Clockwork Countdown", "Cinematic", "Suspenseful frozen ticking slice (1/16 max) rising +4 st into hard Cut.",
          Str, Cut,  0.8, 0.86,  0,  4, 0.92, R16,  Frz, 0.06, 1.5, 0.68, 220, 1240, 2200, 16500, 0.34,
          0.48, 0.74, 0.54, D4,  0.46, 0.56, 0.50, 1.58, 180, false, Wht, 0.08, Lin,   0.00, 0.16, 1.00, 1.04 },
        { "Portal Open", "Cinematic", "Two-octave (-12 to +12 st) resonant vortex trailing dotted-1/8 echoes.",
          Str, Ring, 3.4, 0.90, -12, 12, 0.00, ROff, Mov, 0.25, 3.0, 0.88, 140, 1320,  460, 13800, 0.58,
          0.86, 0.68, 0.84, D8d, 0.62, 0.94, 0.12, 1.96, 140, true,  Pnk, 0.24, SCrv,  0.08, 0.02, 1.00, 0.94 },

        // ---- Downlifter (7) ----
        { "Tape Stop Brake", "Downlifter", "Classic turntable power-off brake plunging 0 to -24 st into silence.",
          Tape, Cut, 0.8, 0.96,  0, -24, 0.00, ROff, Mov, 0.25, 3.0, 0.64,  30,  140, 16500,  460, 0.18,
          0.20, 0.25, 0.38, D4,  0.22, 0.34, 1.18, 0.45, 120, false, Pnk, 0.08, Exp,   0.36, 1.00, 0.06, 1.04 },
        { "Reverse Air Fall", "Downlifter", "Post-drop +12 to -7 st descent closing LP from 18 kHz with lush hall.",
          Str, Ring, 3.2, 0.88, 12,  -7, 0.00, ROff, Mov, 0.25, 3.0, 0.86, 110,  260, 18000,  420, 0.22,
          0.84, 0.22, 0.88, D8d, 0.44, 0.88, 1.48, 0.32, 130, true,  Pnk, 0.48, Exp,  -0.28, 0.96, 0.06, 0.94 },
        { "Sub Drop Dive", "Downlifter", "Heavy Tape 0 to -19 st bass impact dive locking tight in mono sub.",
          Tape, Cut, 0.9, 0.94,  0, -19, 0.00, ROff, Mov, 0.25, 3.0, 0.88,  22,   35,  4800,  220, 0.24,
          0.18, 0.20, 0.42, D4,  0.18, 0.20, 0.95, 0.25, 160, false, Pnk, 0.10, Exp,  -0.34, 1.00, 0.08, 1.14 },
        { "White Noise Fall", "Downlifter", "Classic EDM downlifter sweeping dense white noise from 19 kHz down.",
          Str, Ring, 2.8, 0.90,  0,  -5, 0.00, ROff, Mov, 0.25, 3.0, 0.92, 140,  180, 19000,  380, 0.30,
          0.66, 0.34, 0.78, D8d, 0.40, 0.90, 1.46, 0.40, 140, true,  Wht, 0.86, Exp,  -0.30, 1.00, 0.08, 0.94 },
        { "Siren Crash Down", "Downlifter", "Two-octave (+12 to -12 st) resonant plunge trailing dotted-1/8 echoes.",
          Str, Ring, 2.6, 0.92, 12, -12, 0.00, ROff, Mov, 0.25, 3.0, 0.84, 160,  340, 15500,  560, 0.52,
          0.74, 0.76, 0.66, D8d, 0.58, 0.78, 1.38, 0.38, 150, true,  Wht, 0.22, SCrv, -0.12, 0.95, 0.08, 0.96 },
        { "Glitch Shutdown", "Downlifter", "Tape 0 to -18 st power-down drop with frozen 1/32 stuttering collapse.",
          Tape, Cut, 0.8, 0.92,  0, -18, 0.72, R32,  Frz, 0.22, 2.2, 0.78,  80,  240, 14000,  600, 0.38,
          0.32, 0.58, 0.42, D8,  0.38, 0.62, 1.30, 0.30, 140, false, Wht, 0.14, Exp,   0.18, 0.96, 0.08, 1.04 },
        { "Velvet Aftermath", "Downlifter", "Warm +5 to -7 st ambient fallout melting into a 4.0 s dark cathedral tail.",
          Str, Ring, 4.0, 0.80,  5,  -7, 0.00, ROff, Mov, 0.25, 3.0, 0.76,  85,  190, 12000,  520, 0.12,
          0.94, 0.16, 0.94, D4,  0.36, 0.86, 1.42, 0.58, 120, true,  Pnk, 0.28, SCrv, -0.24, 0.92, 0.08, 0.90 },
    };

    static_assert(std::size(kCurated100) == 100U, "Expected exactly 100 additional curated presets.");

    for (std::size_t idx = 0; idx < std::size(kCurated100); ++idx)
    {
        const auto& s = kCurated100[idx];
        const std::string_view cat = s.category;
        const double spread = static_cast<double>(idx % 5U) * 0.25; // [0..1] deterministic diversity

        RenderParams p;
        p.presetName = s.name;
        p.mode = s.mode;
        p.endBehavior = s.end;
        p.tailSec = s.tailSec;
        p.intensity = s.intensity;
        p.pitchStartSemitones = s.pitchStart;
        p.pitchEndSemitones = s.pitchEnd;
        p.stutterAmount = s.stutAmt;
        p.stutterMaxRate = s.stutRate;
        p.stutterSource = s.stutSrc;
        // For frozen stutter on a reversed reverb cloud, anchor near the lush upper half
        // so repeated chops stay full-bodied instead of grabbing near-silent tail head.
        p.stutterFrozenPos = (s.stutSrc == StutterSource::Frozen)
                                 ? std::clamp(0.56 + 0.30 * s.stutPos, 0.50, 0.86)
                                 : s.stutPos;
        p.stutterCrossfadeMs = s.stutXfadeMs;
        p.filterAmount = s.filtAmt;
        p.hpEnabled = (s.filtAmt > 0.0 && (s.hpStart > 20.5 || s.hpEnd > 20.5));
        p.hpStartHz = s.hpStart;
        p.hpEndHz = s.hpEnd;
        p.lpEnabled = (s.filtAmt > 0.0 && (s.lpStart < 19400.0 || s.lpEnd < 19400.0));
        p.lpStartHz = s.lpStart;
        p.lpEndHz = s.lpEnd;
        p.resonance = s.res;
        p.spaceAmount = s.spaceAmt;
        p.spaceMixBalance = s.spaceBal;
        p.reverbDecay = s.revDecay;
        p.delayDivision = s.dlyDiv;
        p.delayFeedback = s.dlyFb;
        p.widthAmount = s.widthAmt;
        p.widthStart = s.widthStart;
        p.widthEnd = s.widthEnd;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = s.monoHz;
        p.noiseEnabled = s.noiseOn;
        p.noiseType = s.noiseType;
        p.noiseAmount = s.noiseAmt;
        p.curve = s.curve;
        p.curveBend = s.bend;
        // Lift gentle rising ampStartGain so the reverse-reverb tail's natural exponential
        // growth remains rich and audible instead of double-choking bars 1-2.
        p.ampStartGain = (s.ampStart < s.ampEnd)
                             ? std::clamp(0.24 + s.ampStart * 0.85, 0.24, 0.62)
                             : s.ampStart;
        p.ampEndGain = s.ampEnd;
        p.level = std::clamp(s.level * 1.04, 0.65, 1.30);

        // Category-crafted Reverse-Reverb Base voicing (v1.1+):
        p.skipLeadingSilence = true;
        if (cat == "Vocal")
        {
            p.sliceSec = 0.55 + 0.50 * spread;
            p.revTone = 0.62 + 0.24 * spread;
            p.revShimmer = (s.end == EndBehavior::Ring) ? (0.18 + 0.34 * spread) : (0.06 * spread);
            p.revDensity = 0.58 + 0.24 * spread;
            // Pure gentle harmonic vocal swells lock to in-key 0 st; expressive sirens/rolls keep sweep.
            if (s.mode == RiserMode::Stretch && s.pitchStart == 0.0 && s.pitchEnd > 0.0 && s.pitchEnd <= 9.0)
                p.pitchEndSemitones = 0.0;
        }
        else if (cat == "Atmosphere")
        {
            p.sliceSec = 0.90 + 0.70 * spread;
            p.revTone = 0.42 + 0.48 * spread;
            p.revShimmer = 0.22 + 0.46 * spread;
            p.revDensity = 0.72 + 0.24 * spread;
            if (s.mode == RiserMode::Stretch && s.pitchStart == 0.0 && s.pitchEnd > 0.0 && s.pitchEnd <= 7.0)
                p.pitchEndSemitones = 0.0;
        }
        else if (cat == "Utility")
        {
            p.sliceSec = 0.45 + 0.55 * spread;
            p.revTone = 0.50 + 0.26 * spread;
            p.revShimmer = (idx % 2U == 0U) ? 0.0 : 0.10;
            p.revDensity = 0.48 + 0.26 * spread;
            if (s.mode == RiserMode::Stretch && s.pitchStart == 0.0 && s.pitchEnd > 0.0 && s.pitchEnd <= 7.0)
                p.pitchEndSemitones = 0.0;
        }
        else if (cat == "Stereo")
        {
            p.sliceSec = 0.75 + 0.55 * spread;
            p.revTone = 0.58 + 0.30 * spread;
            p.revShimmer = 0.14 + 0.30 * spread;
            p.revDensity = 0.66 + 0.24 * spread;
            if (s.mode == RiserMode::Stretch && s.pitchStart == 0.0 && s.pitchEnd > 0.0 && s.pitchEnd <= 7.0)
                p.pitchEndSemitones = 0.0;
        }
        else if (cat == "Drums" || cat == "Trap")
        {
            p.sliceSec = 0.28 + 0.34 * spread;
            p.revTone = 0.56 + 0.28 * spread;
            p.revShimmer = (cat == "Trap" && s.end == EndBehavior::Ring) ? 0.14 : 0.0;
            p.revDensity = 0.48 + 0.24 * spread;
        }
        else if (cat == "Tension" || cat == "Bass")
        {
            p.sliceSec = 0.65 + 0.55 * spread;
            p.revTone = 0.22 + 0.36 * spread;
            p.revShimmer = (s.pitchEnd >= 18.0) ? 0.16 : 0.0;
            p.revDensity = 0.62 + 0.26 * spread;
        }
        else if (cat == "Cinematic")
        {
            p.sliceSec = 1.05 + 0.75 * spread;
            p.revTone = 0.36 + 0.44 * spread;
            p.revShimmer = 0.18 + 0.44 * spread;
            p.revDensity = 0.76 + 0.22 * spread;
        }
        else if (cat == "Noise")
        {
            p.sliceSec = 0.55 + 0.45 * spread;
            p.revTone = 0.72 + 0.24 * spread;
            p.revShimmer = 0.10 + 0.22 * spread;
            p.revDensity = 0.56 + 0.24 * spread;
        }
        else if (cat == "Downlifter")
        {
            p.sliceSec = 0.85 + 0.65 * spread;
            p.revTone = 0.24 + 0.34 * spread;
            p.revShimmer = (s.end == EndBehavior::Ring) ? 0.16 : 0.0;
            // Full sustained reverse-reverb cloud + early falling curve so downlifters drop decisively.
            p.revDensity = 0.96 + 0.04 * spread;
            p.curve = (s.curve == CurveType::Exponential) ? CurveType::Linear : s.curve;
            p.curveBend = std::min(s.bend, -0.50);
            p.ampStartGain = 1.0;
            p.ampEndGain = 0.0;
            p.spaceAmount = std::min(s.spaceAmt, 0.38);
            p.noiseAmount = std::min(s.noiseAmt, 0.14);
        }
        else // Synth, Tape
        {
            p.sliceSec = 0.60 + 0.50 * spread;
            p.revTone = 0.52 + 0.36 * spread;
            p.revShimmer = (cat == "Synth" && s.end == EndBehavior::Ring) ? (0.16 + 0.24 * spread) : (0.08 * spread);
            p.revDensity = 0.58 + 0.26 * spread;
        }

        list.push_back({ p.presetName, s.category, s.description, p.sanitized() });
    }

    return list;
}

// Minimal recursive-descent JSON reader for flat/nested preset objects (pure C++20, locale-independent).
class MiniJsonReader final
{
public:
    explicit MiniJsonReader(std::string_view text) noexcept : text_(text) {}

    void skipWs() noexcept
    {
        while (pos_ < text_.size())
        {
            const char c = text_[pos_];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
                ++pos_;
            else
                break;
        }
    }

    bool consume(char expected) noexcept
    {
        skipWs();
        if (pos_ < text_.size() && text_[pos_] == expected)
        {
            ++pos_;
            return true;
        }
        return false;
    }

    char peek() noexcept
    {
        skipWs();
        return (pos_ < text_.size()) ? text_[pos_] : '\0';
    }

    bool readString(std::string& out)
    {
        skipWs();
        if (pos_ >= text_.size() || text_[pos_] != '"')
            return false;
        ++pos_;
        out.clear();
        while (pos_ < text_.size())
        {
            const char c = text_[pos_++];
            if (c == '"')
                return true;
            if (c == '\\')
            {
                if (pos_ >= text_.size())
                    return false;
                const char esc = text_[pos_++];
                switch (esc)
                {
                    case '"':  out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/':  out.push_back('/'); break;
                    case 'b':  out.push_back('\b'); break;
                    case 'f':  out.push_back('\f'); break;
                    case 'n':  out.push_back('\n'); break;
                    case 'r':  out.push_back('\r'); break;
                    case 't':  out.push_back('\t'); break;
                    case 'u':
                        if (pos_ + 4U > text_.size())
                            return false;
                        pos_ += 4U;
                        out.push_back('?');
                        break;
                    default:
                        return false;
                }
            }
            else
            {
                out.push_back(c);
            }
        }
        return false;
    }

    bool readNumber(double& out)
    {
        skipWs();
        const std::size_t start = pos_;
        if (pos_ < text_.size() && text_[pos_] == '-')
            ++pos_;
        bool digits = false;
        while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_])))
        {
            digits = true;
            ++pos_;
        }
        if (pos_ < text_.size() && text_[pos_] == '.')
        {
            ++pos_;
            while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_])))
            {
                digits = true;
                ++pos_;
            }
        }
        if (pos_ < text_.size() && (text_[pos_] == 'e' || text_[pos_] == 'E'))
        {
            ++pos_;
            if (pos_ < text_.size() && (text_[pos_] == '+' || text_[pos_] == '-'))
                ++pos_;
            while (pos_ < text_.size() && std::isdigit(static_cast<unsigned char>(text_[pos_])))
                ++pos_;
        }
        if (!digits)
            return false;

        std::string token(text_.substr(start, pos_ - start));
        std::istringstream iss(token);
        iss.imbue(std::locale::classic());
        double val = 0.0;
        iss >> val;
        if (iss.fail() || !std::isfinite(val))
            return false;
        out = val;
        return true;
    }

    bool readBool(bool& out)
    {
        skipWs();
        if (text_.substr(pos_, 4U) == "true")
        {
            pos_ += 4U;
            out = true;
            return true;
        }
        if (text_.substr(pos_, 5U) == "false")
        {
            pos_ += 5U;
            out = false;
            return true;
        }
        return false;
    }

    bool skipValue(int depth = 0)
    {
        if (depth > 32)
            return false;
        const char c = peek();
        if (c == '"')
        {
            std::string dummy;
            return readString(dummy);
        }
        if (c == 't' || c == 'f')
        {
            bool dummy = false;
            return readBool(dummy);
        }
        if (c == 'n' && text_.substr(pos_, 4U) == "null")
        {
            pos_ += 4U;
            return true;
        }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c)))
        {
            double dummy = 0.0;
            return readNumber(dummy);
        }
        if (c == '{')
        {
            ++pos_;
            if (consume('}'))
                return true;
            for (;;)
            {
                std::string k;
                if (!readString(k) || !consume(':') || !skipValue(depth + 1))
                    return false;
                if (consume('}'))
                    return true;
                if (!consume(','))
                    return false;
            }
        }
        if (c == '[')
        {
            ++pos_;
            if (consume(']'))
                return true;
            for (;;)
            {
                if (!skipValue(depth + 1))
                    return false;
                if (consume(']'))
                    return true;
                if (!consume(','))
                    return false;
            }
        }
        return false;
    }

    template <typename Fn>
    bool readObject(Fn&& onField)
    {
        if (!consume('{'))
            return false;
        if (consume('}'))
            return true;
        for (;;)
        {
            std::string key;
            if (!readString(key) || !consume(':'))
                return false;
            if (!onField(key, *this))
                return false;
            if (consume('}'))
                return true;
            if (!consume(','))
                return false;
        }
    }

private:
    std::string_view text_;
    std::size_t pos_ = 0;
};

} // namespace

const std::vector<PresetDefinition>& getFactoryPresets()
{
    static const std::vector<PresetDefinition> presets = buildFactoryPresets();
    return presets;
}

int findFactoryPresetIndex(std::string_view name)
{
    const auto& presets = getFactoryPresets();
    for (std::size_t i = 0; i < presets.size(); ++i)
    {
        if (iequals(presets[i].name, name))
            return static_cast<int>(i);
    }
    return -1;
}

void applyPresetToParams(const PresetDefinition& preset, RenderParams& target)
{
    const int keepBars = target.bars;
    const double keepBpm = target.bpm;
    const int keepBeats = target.beatsPerBar;
    const double keepSr = target.outputSampleRate;
    const double keepStart = target.regionStartSec;
    const double keepEnd = target.regionEndSec;
    const int keepBatch = target.batchCount;
    const std::uint32_t keepSeed = target.seed;

    target = preset.params.sanitized();
    target.presetName = preset.name;
    target.bars = keepBars;
    target.bpm = keepBpm;
    target.beatsPerBar = keepBeats;
    target.outputSampleRate = keepSr;
    target.regionStartSec = keepStart;
    target.regionEndSec = keepEnd;
    target.batchCount = keepBatch;
    target.seed = keepSeed;
    target = target.sanitized();
}

std::string serializePresetJson(const RenderParams& rawParams, std::string_view presetName)
{
    const RenderParams p = rawParams.sanitized();
    const std::string name = presetName.empty() ? p.presetName : std::string(presetName);

    std::ostringstream oss;
    oss.imbue(std::locale::classic());
    oss << std::setprecision(6);

    oss << "{\n";
    oss << "  \"format\": \"riseit-preset\",\n";
    oss << "  \"schemaVersion\": " << kStateSchemaVersion << ",\n";
    oss << "  \"pluginVersion\": \"" << jsonEscape(kPluginVersion) << "\",\n";
    oss << "  \"name\": \"" << jsonEscape(name) << "\",\n";
    oss << "  \"mode\": \"" << (p.mode == RiserMode::Tape ? "tape" : "stretch") << "\",\n";
    oss << "  \"endBehavior\": \"" << (p.endBehavior == EndBehavior::Ring ? "ring" : "cut") << "\",\n";
    oss << "  \"tailSec\": " << p.tailSec << ",\n";
    oss << "  \"params\": {\n";
    oss << "    \"intensity\": " << p.intensity << ",\n";
    oss << "    \"pitchStart\": " << p.pitchStartSemitones << ",\n";
    oss << "    \"pitch\": " << p.pitchEndSemitones << ",\n";
    oss << "    \"stutter\": " << p.stutterAmount << ",\n";
    oss << "    \"filter\": " << p.filterAmount << ",\n";
    oss << "    \"space\": " << p.spaceAmount << ",\n";
    oss << "    \"width\": " << p.widthAmount << ",\n";
    oss << "    \"noiseEnabled\": " << (p.noiseEnabled ? "true" : "false") << ",\n";
    oss << "    \"level\": " << p.level << ",\n";
    oss << "    \"advanced\": {\n";
    oss << "      \"sliceSec\": " << p.sliceSec << ",\n";
    oss << "      \"skipLeadingSilence\": " << (p.skipLeadingSilence ? "true" : "false") << ",\n";
    oss << "      \"revTone\": " << p.revTone << ",\n";
    oss << "      \"revShimmer\": " << p.revShimmer << ",\n";
    oss << "      \"revDensity\": " << p.revDensity << ",\n";
    oss << "      \"curve\": \"" << curveToKey(p.curve) << "\",\n";
    oss << "      \"curveBend\": " << p.curveBend << ",\n";
    oss << "      \"stutterMaxRate\": " << static_cast<int>(p.stutterMaxRate) << ",\n";
    oss << "      \"stutterSource\": \"" << (p.stutterSource == StutterSource::Frozen ? "frozen" : "moving") << "\",\n";
    oss << "      \"stutterFrozenPos\": " << p.stutterFrozenPos << ",\n";
    oss << "      \"stutterCrossfadeMs\": " << p.stutterCrossfadeMs << ",\n";
    oss << "      \"hpEnabled\": " << (p.hpEnabled ? "true" : "false") << ",\n";
    oss << "      \"hpStartHz\": " << p.hpStartHz << ",\n";
    oss << "      \"hpEndHz\": " << p.hpEndHz << ",\n";
    oss << "      \"lpEnabled\": " << (p.lpEnabled ? "true" : "false") << ",\n";
    oss << "      \"lpStartHz\": " << p.lpStartHz << ",\n";
    oss << "      \"lpEndHz\": " << p.lpEndHz << ",\n";
    oss << "      \"resonance\": " << p.resonance << ",\n";
    oss << "      \"noiseType\": \"" << (p.noiseType == NoiseType::Pink ? "pink" : "white") << "\",\n";
    oss << "      \"noiseAmount\": " << p.noiseAmount << ",\n";
    oss << "      \"spaceMixBalance\": " << p.spaceMixBalance << ",\n";
    oss << "      \"reverbDecay\": " << p.reverbDecay << ",\n";
    oss << "      \"delayDivision\": \"" << delayDivToKey(p.delayDivision) << "\",\n";
    oss << "      \"delayFeedback\": " << p.delayFeedback << ",\n";
    oss << "      \"widthStart\": " << p.widthStart << ",\n";
    oss << "      \"widthEnd\": " << p.widthEnd << ",\n";
    oss << "      \"lowEndMonoSafety\": " << (p.lowEndMonoSafety ? "true" : "false") << ",\n";
    oss << "      \"lowEndMonoHz\": " << p.lowEndMonoHz << ",\n";
    oss << "      \"ampStartGain\": " << p.ampStartGain << ",\n";
    oss << "      \"ampEndGain\": " << p.ampEndGain << ",\n";
    oss << "      \"loopCrossfadeMs\": " << p.loopCrossfadeMs << ",\n";
    oss << "      \"edgeFadeMs\": " << p.edgeFadeMs << ",\n";
    oss << "      \"enableDcRemoval\": " << (p.enableDcRemoval ? "true" : "false") << ",\n";
    oss << "      \"enableDither\": " << (p.enableDither ? "true" : "false") << "\n";
    oss << "    }\n";
    oss << "  }\n";
    oss << "}\n";
    return oss.str();
}

bool parsePresetJson(std::string_view jsonText,
                     RenderParams& inOutParams,
                     std::string* outName,
                     int* outSchemaVersion)
{
    if (jsonText.empty())
        return false;

    // Start from neutral RenderParams preserving timing/region/batch/seed context,
    // so schemaVersion=1 payloads automatically get clean bypass defaults for Phase 3 lanes.
    RenderParams restored;
    restored.bars = inOutParams.bars;
    restored.bpm = inOutParams.bpm;
    restored.beatsPerBar = inOutParams.beatsPerBar;
    restored.outputSampleRate = inOutParams.outputSampleRate;
    restored.regionStartSec = inOutParams.regionStartSec;
    restored.regionEndSec = inOutParams.regionEndSec;
    restored.batchCount = inOutParams.batchCount;
    restored.seed = inOutParams.seed;

    int schemaVer = 1;
    std::string parsedName;
    bool sawAnyKnownField = false;

    MiniJsonReader reader(jsonText);
    const bool ok = reader.readObject([&](const std::string& key, MiniJsonReader& r) -> bool
    {
        double num = 0.0;
        bool flag = false;
        std::string str;

        if (key == "schemaVersion" && r.peek() != '"')
        {
            if (!r.readNumber(num)) return false;
            schemaVer = static_cast<int>(std::llround(num));
            sawAnyKnownField = true;
            return true;
        }
        if (key == "name" || key == "presetName")
        {
            if (!r.readString(str)) return false;
            parsedName = str;
            restored.presetName = str;
            sawAnyKnownField = true;
            return true;
        }
        if (key == "mode")
        {
            if (!r.readString(str)) return false;
            restored.mode = iequals(str, "tape") ? RiserMode::Tape : RiserMode::Stretch;
            sawAnyKnownField = true;
            return true;
        }
        if (key == "endBehavior")
        {
            if (!r.readString(str)) return false;
            restored.endBehavior = iequals(str, "ring") ? EndBehavior::Ring : EndBehavior::Cut;
            sawAnyKnownField = true;
            return true;
        }
        if (key == "tailSec")
        {
            if (!r.readNumber(num)) return false;
            restored.tailSec = num;
            sawAnyKnownField = true;
            return true;
        }
        if (key == "params")
        {
            sawAnyKnownField = true;
            return r.readObject([&](const std::string& pk, MiniJsonReader& pr) -> bool
            {
                if (pk == "intensity")    { if (!pr.readNumber(num)) return false; restored.intensity = num; return true; }
                if (pk == "pitchStart")   { if (!pr.readNumber(num)) return false; restored.pitchStartSemitones = num; return true; }
                if (pk == "pitch")        { if (!pr.readNumber(num)) return false; restored.pitchEndSemitones = num; return true; }
                if (pk == "stutter")      { if (!pr.readNumber(num)) return false; restored.stutterAmount = num; return true; }
                if (pk == "filter")       { if (!pr.readNumber(num)) return false; restored.filterAmount = num; return true; }
                if (pk == "space")        { if (!pr.readNumber(num)) return false; restored.spaceAmount = num; return true; }
                if (pk == "width")        { if (!pr.readNumber(num)) return false; restored.widthAmount = num; return true; }
                if (pk == "noiseEnabled") { if (!pr.readBool(flag)) return false; restored.noiseEnabled = flag; return true; }
                if (pk == "level")        { if (!pr.readNumber(num)) return false; restored.level = num; return true; }
                if (pk == "advanced")
                {
                    return pr.readObject([&](const std::string& ak, MiniJsonReader& ar) -> bool
                    {
                        if (ak == "sliceSec")          { if (!ar.readNumber(num)) return false; restored.sliceSec = num; return true; }
                        if (ak == "skipLeadingSilence"){ if (!ar.readBool(flag)) return false; restored.skipLeadingSilence = flag; return true; }
                        if (ak == "revTone")           { if (!ar.readNumber(num)) return false; restored.revTone = num; return true; }
                        if (ak == "revShimmer")        { if (!ar.readNumber(num)) return false; restored.revShimmer = num; return true; }
                        if (ak == "revDensity")        { if (!ar.readNumber(num)) return false; restored.revDensity = num; return true; }
                        if (ak == "curve")             { if (!ar.readString(str)) return false; restored.curve = curveFromKey(str); return true; }
                        if (ak == "curveBend")         { if (!ar.readNumber(num)) return false; restored.curveBend = num; return true; }
                        if (ak == "stutterMaxRate")    { if (!ar.readNumber(num)) return false; restored.stutterMaxRate = sanitizeStutterRate(static_cast<int>(std::llround(num))); return true; }
                        if (ak == "stutterSource")     { if (!ar.readString(str)) return false; restored.stutterSource = iequals(str, "frozen") ? StutterSource::Frozen : StutterSource::Moving; return true; }
                        if (ak == "stutterFrozenPos")  { if (!ar.readNumber(num)) return false; restored.stutterFrozenPos = num; return true; }
                        if (ak == "stutterCrossfadeMs"){ if (!ar.readNumber(num)) return false; restored.stutterCrossfadeMs = num; return true; }
                        if (ak == "hpEnabled")         { if (!ar.readBool(flag)) return false; restored.hpEnabled = flag; return true; }
                        if (ak == "hpStartHz")         { if (!ar.readNumber(num)) return false; restored.hpStartHz = num; return true; }
                        if (ak == "hpEndHz")           { if (!ar.readNumber(num)) return false; restored.hpEndHz = num; return true; }
                        if (ak == "lpEnabled")         { if (!ar.readBool(flag)) return false; restored.lpEnabled = flag; return true; }
                        if (ak == "lpStartHz")         { if (!ar.readNumber(num)) return false; restored.lpStartHz = num; return true; }
                        if (ak == "lpEndHz")           { if (!ar.readNumber(num)) return false; restored.lpEndHz = num; return true; }
                        if (ak == "resonance")         { if (!ar.readNumber(num)) return false; restored.resonance = num; return true; }
                        if (ak == "noiseType")         { if (!ar.readString(str)) return false; restored.noiseType = iequals(str, "pink") ? NoiseType::Pink : NoiseType::White; return true; }
                        if (ak == "noiseAmount")       { if (!ar.readNumber(num)) return false; restored.noiseAmount = num; return true; }
                        if (ak == "spaceMixBalance")   { if (!ar.readNumber(num)) return false; restored.spaceMixBalance = num; return true; }
                        if (ak == "reverbDecay")       { if (!ar.readNumber(num)) return false; restored.reverbDecay = num; return true; }
                        if (ak == "delayDivision")     { if (!ar.readString(str)) return false; restored.delayDivision = delayDivFromKey(str); return true; }
                        if (ak == "delayFeedback")     { if (!ar.readNumber(num)) return false; restored.delayFeedback = num; return true; }
                        if (ak == "widthStart")        { if (!ar.readNumber(num)) return false; restored.widthStart = num; return true; }
                        if (ak == "widthEnd")          { if (!ar.readNumber(num)) return false; restored.widthEnd = num; return true; }
                        if (ak == "lowEndMonoSafety")  { if (!ar.readBool(flag)) return false; restored.lowEndMonoSafety = flag; return true; }
                        if (ak == "lowEndMonoHz")      { if (!ar.readNumber(num)) return false; restored.lowEndMonoHz = num; return true; }
                        if (ak == "ampStartGain")      { if (!ar.readNumber(num)) return false; restored.ampStartGain = num; return true; }
                        if (ak == "ampEndGain")        { if (!ar.readNumber(num)) return false; restored.ampEndGain = num; return true; }
                        if (ak == "loopCrossfadeMs")   { if (!ar.readNumber(num)) return false; restored.loopCrossfadeMs = num; return true; }
                        if (ak == "edgeFadeMs")        { if (!ar.readNumber(num)) return false; restored.edgeFadeMs = num; return true; }
                        if (ak == "enableDcRemoval")   { if (!ar.readBool(flag)) return false; restored.enableDcRemoval = flag; return true; }
                        if (ak == "enableDither")      { if (!ar.readBool(flag)) return false; restored.enableDither = flag; return true; }
                        return ar.skipValue();
                    });
                }
                return pr.skipValue();
            });
        }
        return r.skipValue();
    });

    if (!ok || !sawAnyKnownField)
        return false;

    reader.skipWs();
    inOutParams = restored.sanitized();
    if (outName != nullptr)
        *outName = parsedName.empty() ? inOutParams.presetName : parsedName;
    if (outSchemaVersion != nullptr)
        *outSchemaVersion = schemaVer;
    return true;
}

PresetIoResult saveUserPresetFile(const std::filesystem::path& filePath,
                                  const RenderParams& params,
                                  std::string_view presetName)
{
    PresetIoResult res;
    if (filePath.empty())
    {
        res.error = "Preset file path is empty.";
        return res;
    }

    const auto stemU8 = filePath.stem().u8string();
    std::string stem;
    stem.reserve(stemU8.size());
    for (auto ch : stemU8)
        stem.push_back(static_cast<char>(ch));
    const std::string chosenName = !presetName.empty()
                                       ? std::string(presetName)
                                       : (!stem.empty() ? stem : params.presetName);
    const std::string json = serializePresetJson(params, chosenName);

    std::error_code ec;
    if (filePath.has_parent_path())
        std::filesystem::create_directories(filePath.parent_path(), ec);

    const std::span<const std::uint8_t> bytes(
        reinterpret_cast<const std::uint8_t*>(json.data()),
        json.size());
    const auto wr = writeFileAtomic(filePath, bytes, /*allowOverwrite=*/true);
    res.ok = wr.ok;
    res.error = wr.error;
    return res;
}

PresetIoResult loadUserPresetFile(const std::filesystem::path& filePath,
                                  RenderParams& inOutParams,
                                  std::string* outName)
{
    PresetIoResult res;
    std::ifstream ifs(filePath, std::ios::binary);
    if (!ifs.is_open())
    {
        res.error = "Could not open preset file.";
        return res;
    }

    std::string content((std::istreambuf_iterator<char>(ifs)),
                        std::istreambuf_iterator<char>());
    if (content.size() > 1024U * 1024U)
    {
        res.error = "Preset file is too large.";
        return res;
    }

    if (!parsePresetJson(content, inOutParams, outName))
    {
        res.error = "Invalid or corrupted RiseIt preset file.";
        return res;
    }

    res.ok = true;
    return res;
}

} // namespace riseit::dsp
