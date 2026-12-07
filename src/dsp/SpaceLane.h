#pragma once

#include "dsp/AudioBuffer.h"
#include "dsp/DspParams.h"

#include <atomic>
#include <cstddef>

namespace riseit::dsp
{

// Applies increasing stereo Space (8-line orthogonal Hadamard FDN Reverb with input
// allpass diffusion + tempo-synced stereo ping-pong Delay) across [0, totalFrames).
// Placed AFTER Dry Gate so Ring mode captures natural reverb/delay tails across
// [buildFrames, totalFrames) while Cut mode terminates on buildFrames (FR-16, AD-10).
bool applySpaceLane(StereoAudioBuffer& buffer,
                    const RenderParams& params,
                    std::size_t buildFrames,
                    const std::atomic<bool>* cancelFlag = nullptr);

} // namespace riseit::dsp
