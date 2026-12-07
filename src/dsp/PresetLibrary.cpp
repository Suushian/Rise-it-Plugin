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
    list.reserve(12U);

    // 1. Vocal Lift - airy +12 st spectral climb with lush reverb Ring tail
    {
        RenderParams p;
        p.presetName = "Vocal Lift";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Ring;
        p.tailSec = 1.8;
        p.intensity = 0.80;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 12.0;
        p.stutterAmount = 0.0;
        p.stutterMaxRate = StutterRate::Sixteenth;
        p.filterAmount = 0.56;
        p.hpEnabled = true;
        p.hpStartHz = 85.0;
        p.hpEndHz = 760.0;
        p.lpEnabled = true;
        p.lpStartHz = 1800.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.18;
        p.spaceAmount = 0.62;
        p.spaceMixBalance = 0.36;
        p.reverbDecay = 0.72;
        p.delayDivision = DelayDivision::DottedEighth;
        p.delayFeedback = 0.40;
        p.widthAmount = 0.68;
        p.widthStart = 0.42;
        p.widthEnd = 1.70;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = true;
        p.noiseType = NoiseType::Pink;
        p.noiseAmount = 0.14;
        p.curve = CurveType::Exponential;
        p.curveBend = 0.0;
        p.ampStartGain = 0.06;
        p.ampEndGain = 1.0;
        p.level = 0.96;
        list.push_back({ p.presetName, "Vocal", "Airy octave stretch with lush reverb wash and Ring tail.", p.sanitized() });
    }

    // 2. Lead Rise - bright resonant synth sweep with dotted-1/8 delay + hall
    {
        RenderParams p;
        p.presetName = "Lead Rise";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Cut;
        p.tailSec = 1.5;
        p.intensity = 0.85;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 12.0;
        p.stutterAmount = 0.0;
        p.filterAmount = 0.78;
        p.hpEnabled = true;
        p.hpStartHz = 60.0;
        p.hpEndHz = 880.0;
        p.lpEnabled = true;
        p.lpStartHz = 750.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.34;
        p.spaceAmount = 0.55;
        p.spaceMixBalance = 0.54;
        p.reverbDecay = 0.65;
        p.delayDivision = DelayDivision::DottedEighth;
        p.delayFeedback = 0.44;
        p.widthAmount = 0.72;
        p.widthStart = 0.35;
        p.widthEnd = 1.75;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = false;
        p.noiseType = NoiseType::White;
        p.noiseAmount = 0.18;
        p.curve = CurveType::Exponential;
        p.curveBend = 0.12;
        p.ampStartGain = 0.05;
        p.ampEndGain = 1.0;
        p.level = 0.96;
        list.push_back({ p.presetName, "Synth", "Resonant filter open and octave pitch rise for leads and stabs.", p.sanitized() });
    }

    // 3. Drum Roll - quantized stepped grid stutter up to 1/64, moving playhead
    {
        RenderParams p;
        p.presetName = "Drum Roll";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Cut;
        p.tailSec = 1.0;
        p.intensity = 0.90;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 7.0;
        p.stutterAmount = 0.92;
        p.stutterMaxRate = StutterRate::SixtyFourth;
        p.stutterSource = StutterSource::Moving;
        p.stutterCrossfadeMs = 2.8;
        p.filterAmount = 0.46;
        p.hpEnabled = true;
        p.hpStartHz = 40.0;
        p.hpEndHz = 420.0;
        p.lpEnabled = true;
        p.lpStartHz = 3200.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.18;
        p.spaceAmount = 0.24;
        p.spaceMixBalance = 0.25;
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
        p.curveBend = 0.18;
        p.ampStartGain = 0.10;
        p.ampEndGain = 1.0;
        p.level = 1.04;
        list.push_back({ p.presetName, "Drums", "Grid-locked stepped acceleration (1/4 to 1/64) with clean bar-line Cut.", p.sanitized() });
    }

    // 4. Tape Up - classic coupled speed + pitch tape climb
    {
        RenderParams p;
        p.presetName = "Tape Up";
        p.mode = RiserMode::Tape;
        p.endBehavior = EndBehavior::Cut;
        p.tailSec = 1.2;
        p.intensity = 0.84;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 12.0;
        p.stutterAmount = 0.0;
        p.filterAmount = 0.50;
        p.hpEnabled = true;
        p.hpStartHz = 50.0;
        p.hpEndHz = 540.0;
        p.lpEnabled = true;
        p.lpStartHz = 1400.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.20;
        p.spaceAmount = 0.36;
        p.spaceMixBalance = 0.44;
        p.reverbDecay = 0.50;
        p.delayDivision = DelayDivision::DottedEighth;
        p.delayFeedback = 0.35;
        p.widthAmount = 0.52;
        p.widthStart = 0.55;
        p.widthEnd = 1.55;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = true;
        p.noiseType = NoiseType::Pink;
        p.noiseAmount = 0.14;
        p.curve = CurveType::SCurve;
        p.curveBend = 0.14;
        p.ampStartGain = 0.08;
        p.ampEndGain = 1.0;
        p.level = 0.96;
        list.push_back({ p.presetName, "Tape", "Coupled tape motor pitch and speed acceleration with subtle pink air.", p.sanitized() });
    }

    // 5. Air Wash - atmospheric +7 st shimmer with deep Ring reverb tail
    {
        RenderParams p;
        p.presetName = "Air Wash";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Ring;
        p.tailSec = 2.5;
        p.intensity = 0.78;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 7.0;
        p.stutterAmount = 0.0;
        p.filterAmount = 0.68;
        p.hpEnabled = true;
        p.hpStartHz = 140.0;
        p.hpEndHz = 1250.0;
        p.lpEnabled = true;
        p.lpStartHz = 2200.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.12;
        p.spaceAmount = 0.86;
        p.spaceMixBalance = 0.22;
        p.reverbDecay = 0.88;
        p.delayDivision = DelayDivision::Quarter;
        p.delayFeedback = 0.45;
        p.widthAmount = 0.84;
        p.widthStart = 0.32;
        p.widthEnd = 1.82;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = true;
        p.noiseType = NoiseType::Pink;
        p.noiseAmount = 0.28;
        p.curve = CurveType::SCurve;
        p.curveBend = -0.08;
        p.ampStartGain = 0.04;
        p.ampEndGain = 1.0;
        p.level = 0.92;
        list.push_back({ p.presetName, "Atmosphere", "Lush high-passed reverb swell and pink noise with long Ring tail.", p.sanitized() });
    }

    // 6. Dark Tension - delayed moody rise from -5 to +7 st with dark delay & 1/16 pulse
    {
        RenderParams p;
        p.presetName = "Dark Tension";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Cut;
        p.tailSec = 1.6;
        p.intensity = 0.86;
        p.pitchStartSemitones = -5.0;
        p.pitchEndSemitones = 7.0;
        p.stutterAmount = 0.50;
        p.stutterMaxRate = StutterRate::Sixteenth;
        p.stutterSource = StutterSource::Moving;
        p.stutterCrossfadeMs = 3.5;
        p.filterAmount = 0.82;
        p.hpEnabled = true;
        p.hpStartHz = 55.0;
        p.hpEndHz = 920.0;
        p.lpEnabled = true;
        p.lpStartHz = 480.0;
        p.lpEndHz = 10500.0;
        p.resonance = 0.44;
        p.spaceAmount = 0.58;
        p.spaceMixBalance = 0.62;
        p.reverbDecay = 0.68;
        p.delayDivision = DelayDivision::DottedEighth;
        p.delayFeedback = 0.50;
        p.widthAmount = 0.60;
        p.widthStart = 0.30;
        p.widthEnd = 1.60;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = true;
        p.noiseType = NoiseType::Pink;
        p.noiseAmount = 0.18;
        p.curve = CurveType::Exponential;
        p.curveBend = 0.32;
        p.ampStartGain = 0.06;
        p.ampEndGain = 1.0;
        p.level = 0.96;
        list.push_back({ p.presetName, "Tension", "Late-bending moody climb with resonant filter and dotted-1/8 delay.", p.sanitized() });
    }

    // 7. Wide Bloom - dramatic mono-to-wide stereo expansion with 120 Hz mono safety
    {
        RenderParams p;
        p.presetName = "Wide Bloom";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Ring;
        p.tailSec = 2.0;
        p.intensity = 0.82;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 12.0;
        p.stutterAmount = 0.0;
        p.filterAmount = 0.62;
        p.hpEnabled = true;
        p.hpStartHz = 70.0;
        p.hpEndHz = 700.0;
        p.lpEnabled = true;
        p.lpStartHz = 1100.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.22;
        p.spaceAmount = 0.70;
        p.spaceMixBalance = 0.35;
        p.reverbDecay = 0.78;
        p.delayDivision = DelayDivision::DottedEighth;
        p.delayFeedback = 0.42;
        p.widthAmount = 0.95;
        p.widthStart = 0.15;
        p.widthEnd = 1.88;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = true;
        p.noiseType = NoiseType::White;
        p.noiseAmount = 0.12;
        p.curve = CurveType::SCurve;
        p.curveBend = 0.0;
        p.ampStartGain = 0.05;
        p.ampEndGain = 1.0;
        p.level = 0.94;
        list.push_back({ p.presetName, "Stereo", "Opens smoothly from near-mono to wide stereo with <120 Hz mono safety.", p.sanitized() });
    }

    // 8. Snare Build - aggressive frozen-slice transient roll up to 1/64
    {
        RenderParams p;
        p.presetName = "Snare Build";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Cut;
        p.tailSec = 0.8;
        p.intensity = 0.92;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 7.0;
        p.stutterAmount = 0.96;
        p.stutterMaxRate = StutterRate::SixtyFourth;
        p.stutterSource = StutterSource::Frozen;
        p.stutterFrozenPos = 0.20;
        p.stutterCrossfadeMs = 2.5;
        p.filterAmount = 0.48;
        p.hpEnabled = true;
        p.hpStartHz = 90.0;
        p.hpEndHz = 720.0;
        p.lpEnabled = true;
        p.lpStartHz = 4500.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.22;
        p.spaceAmount = 0.28;
        p.spaceMixBalance = 0.20;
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
        p.noiseAmount = 0.12;
        p.curve = CurveType::Exponential;
        p.curveBend = 0.24;
        p.ampStartGain = 0.20;
        p.ampEndGain = 1.0;
        p.level = 1.05;
        list.push_back({ p.presetName, "Drums", "Transient-locked frozen slice snare roll accelerating into the drop.", p.sanitized() });
    }

    // 9. Noise Climb - dedicated filtered white noise sweep blended over pitched source
    {
        RenderParams p;
        p.presetName = "Noise Climb";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Ring;
        p.tailSec = 1.4;
        p.intensity = 0.86;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 12.0;
        p.stutterAmount = 0.0;
        p.filterAmount = 0.72;
        p.hpEnabled = true;
        p.hpStartHz = 160.0;
        p.hpEndHz = 1500.0;
        p.lpEnabled = true;
        p.lpStartHz = 900.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.32;
        p.spaceAmount = 0.52;
        p.spaceMixBalance = 0.40;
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
        p.noiseAmount = 0.62;
        p.curve = CurveType::Exponential;
        p.curveBend = 0.10;
        p.ampStartGain = 0.04;
        p.ampEndGain = 1.0;
        p.level = 0.95;
        list.push_back({ p.presetName, "Noise", "Bright swept white noise layer glued smoothly over your pitched sample.", p.sanitized() });
    }

    // 10. Subtle Transition - gentle transparent lift for full-mix excerpts & breaks
    {
        RenderParams p;
        p.presetName = "Subtle Transition";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Ring;
        p.tailSec = 1.0;
        p.intensity = 0.58;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 5.0;
        p.stutterAmount = 0.0;
        p.filterAmount = 0.44;
        p.hpEnabled = true;
        p.hpStartHz = 40.0;
        p.hpEndHz = 440.0;
        p.lpEnabled = true;
        p.lpStartHz = 2800.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.10;
        p.spaceAmount = 0.36;
        p.spaceMixBalance = 0.45;
        p.reverbDecay = 0.48;
        p.delayDivision = DelayDivision::Quarter;
        p.delayFeedback = 0.30;
        p.widthAmount = 0.38;
        p.widthStart = 0.78;
        p.widthEnd = 1.32;
        p.lowEndMonoSafety = true;
        p.lowEndMonoHz = 120.0;
        p.noiseEnabled = false;
        p.noiseType = NoiseType::Pink;
        p.noiseAmount = 0.10;
        p.curve = CurveType::SCurve;
        p.curveBend = 0.0;
        p.ampStartGain = 0.15;
        p.ampEndGain = 1.0;
        p.level = 0.92;
        list.push_back({ p.presetName, "Utility", "Gentle, mix-friendly lift ideal for full-mix excerpts and subtle breaks.", p.sanitized() });
    }

    // 11. Hyper Tape - extreme +24 st tape jet climb for DnB / Dubstep
    {
        RenderParams p;
        p.presetName = "Hyper Tape";
        p.mode = RiserMode::Tape;
        p.endBehavior = EndBehavior::Cut;
        p.tailSec = 1.0;
        p.intensity = 0.92;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 24.0;
        p.stutterAmount = 0.68;
        p.stutterMaxRate = StutterRate::ThirtySecond;
        p.stutterSource = StutterSource::Moving;
        p.stutterCrossfadeMs = 2.8;
        p.filterAmount = 0.66;
        p.hpEnabled = true;
        p.hpStartHz = 75.0;
        p.hpEndHz = 1100.0;
        p.lpEnabled = true;
        p.lpStartHz = 1200.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.28;
        p.spaceAmount = 0.42;
        p.spaceMixBalance = 0.52;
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
        p.curveBend = 0.18;
        p.ampStartGain = 0.08;
        p.ampEndGain = 1.0;
        p.level = 0.96;
        list.push_back({ p.presetName, "Bass", "Two-octave (+24 st) tape turbine acceleration with 1/32 stutter.", p.sanitized() });
    }

    // 12. Trap Chopper - crisp frozen-slice rhythmic roll + dotted-1/8 delay tail
    {
        RenderParams p;
        p.presetName = "Trap Chopper";
        p.mode = RiserMode::Stretch;
        p.endBehavior = EndBehavior::Ring;
        p.tailSec = 1.2;
        p.intensity = 0.86;
        p.pitchStartSemitones = 0.0;
        p.pitchEndSemitones = 12.0;
        p.stutterAmount = 0.78;
        p.stutterMaxRate = StutterRate::ThirtySecond;
        p.stutterSource = StutterSource::Frozen;
        p.stutterFrozenPos = 0.18;
        p.stutterCrossfadeMs = 3.0;
        p.filterAmount = 0.58;
        p.hpEnabled = true;
        p.hpStartHz = 85.0;
        p.hpEndHz = 880.0;
        p.lpEnabled = true;
        p.lpStartHz = 1600.0;
        p.lpEndHz = 19000.0;
        p.resonance = 0.26;
        p.spaceAmount = 0.48;
        p.spaceMixBalance = 0.58;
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
        p.curveBend = 0.15;
        p.ampStartGain = 0.14;
        p.ampEndGain = 1.0;
        p.level = 0.98;
        list.push_back({ p.presetName, "Trap", "Frozen rhythmic vocal/synth chop with tempo-synced delay Ring tail.", p.sanitized() });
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
