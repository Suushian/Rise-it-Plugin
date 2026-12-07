#pragma once

#include "dsp/AudioBuffer.h"
#include "dsp/DspParams.h"

#include <atomic>

namespace riseit::dsp
{

// Injects deterministic White or Pink noise (SplitMix64, AD-15) shaped by its own
// dedicated HP/LP sweep filter synced to the build curve, placed after the source
// FilterLane and before Dry Gate so it does not mask the source (FR-19, 03-dsp-spec.md).
bool applyNoiseLane(StereoAudioBuffer& buffer,
                    const RenderParams& params,
                    const std::atomic<bool>* cancelFlag = nullptr);

} // namespace riseit::dsp
