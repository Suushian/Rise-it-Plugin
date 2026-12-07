#pragma once

#include "dsp/AudioBuffer.h"
#include "dsp/DspParams.h"

#include <atomic>
#include <cstddef>
#include <functional>

namespace riseit::dsp
{

using ProgressCallback = std::function<void(double)>; // normalized [0.0 .. 1.0]

// Computes the required pre-looped source frame count for Tape mode by integrating
// speed(t) = 2^(semitones(t) / 12) over the entire build length (03-dsp-spec.md).
std::size_t computeTapeRequiredSourceFrames(const RenderParams& params,
                                            std::size_t buildFrames) noexcept;

// Renders Tape mode (coupled speed + pitch) into `outBuffer` of exact length `buildFrames`.
// Uses zero-copy modulo equal-power crossfade sampling and 4-point Catmull-Rom interpolation.
// Returns false if canceled.
bool renderTapeMode(const StereoAudioBuffer& source,
                    const RenderParams& params,
                    std::size_t buildFrames,
                    StereoAudioBuffer& outBuffer,
                    const std::atomic<bool>* cancelFlag = nullptr,
                    const ProgressCallback& onProgress = {});

// Renders Stretch mode (Signalsmith Stretch spectral/phase-vocoder — AD-06) with exact
// input/output latency & pre-roll compensation into `outBuffer` of exact length `buildFrames`.
// Returns false if canceled.
bool renderStretchMode(const StereoAudioBuffer& source,
                       const RenderParams& params,
                       std::size_t buildFrames,
                       StereoAudioBuffer& outBuffer,
                       const std::atomic<bool>* cancelFlag = nullptr,
                       const ProgressCallback& onProgress = {});

} // namespace riseit::dsp
