#pragma once

#include "dsp/AudioBuffer.h"
#include "dsp/DspParams.h"

#include <atomic>
#include <cstddef>

namespace riseit::dsp
{

// Applies Mid/Side stereo width automation (mono/near-mono -> wide) across the build
// (holding the endpoint width smoothly across any Ring tail), plus optional 24 dB/oct
// Butterworth High-Pass Filter on the Side channel for Low-End Mono Safety (~120 Hz).
// Preserves trailing digital silence exactly as 0.0f (FR-17, 03-dsp-spec.md).
bool applyWidthLane(StereoAudioBuffer& buffer,
                    const RenderParams& params,
                    std::size_t buildFrames,
                    const std::atomic<bool>* cancelFlag = nullptr);

} // namespace riseit::dsp
