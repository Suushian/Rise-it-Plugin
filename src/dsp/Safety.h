#pragma once

#include "dsp/AudioBuffer.h"
#include "dsp/DspParams.h"

#include <cstdint>
#include <vector>

namespace riseit::dsp
{

struct SafetyStats
{
    float samplePeakLinear = 0.0f;
    double samplePeakDbfs = -180.0;
    float truePeakLinear = 0.0f;
    double truePeakDbtp = -180.0;
    double maxGainReductionDb = 0.0;
    bool limiterEngaged = false;
    bool wasSilent = false;
};

// Measures 4x oversampled true peak using a 48-tap (12 taps/phase) Kaiser-windowed sinc
// polyphase FIR interpolator (ITU-R BS.1770-4 style inter-sample peak estimation).
float measureTruePeak4x(const StereoAudioBuffer& buffer);

// Downward-only safety stage (03-dsp-spec.md, NFR-05, NFR-06):
//  1. DC removal (optional, skipped on silence)
//  2. Edge raised-cosine micro-fades (exact 0.0 at first & last sample)
//  3. Stereo-linked smooth lookahead limiter (NEVER boosts quiet signals or silence)
//  4. Final exact 4x true-peak downward trim guaranteeing samplePeak <= ceiling & truePeak <= ceiling
SafetyStats applySafety(StereoAudioBuffer& buffer, const RenderParams& params);

// Encodes stereo float32 buffer to standard 24-bit signed little-endian PCM RIFF/WAVE
// with deterministic SplitMix64 TPDF dither and silence auto-mute (AD-15, 03-dsp-spec.md).
std::vector<std::uint8_t> encodeStereoWav24Dithered(const StereoAudioBuffer& buffer,
                                                    bool enableDither,
                                                    std::uint32_t seed);

} // namespace riseit::dsp
