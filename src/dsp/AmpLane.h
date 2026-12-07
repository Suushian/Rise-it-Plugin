#pragma once

#include "dsp/AudioBuffer.h"
#include "dsp/DspParams.h"

#include <cstddef>

namespace riseit::dsp
{

// Applies amplitude fade-in curve and linear output level, then enforces the bar-line
// Dry Gate (AD-10):
//  - Cut : trims/keeps exact `buildFrames` with an end micro-fade.
//  - Ring: fades dry signal out cleanly at `buildFrames` and appends zero-padded `tailFrames`
//          so downstream Space reverb/delay (Phase 3) rings out naturally past the drop.
void applyAmpAndDryGate(StereoAudioBuffer& buffer,
                        const RenderParams& params,
                        std::size_t buildFrames,
                        std::size_t totalFrames);

} // namespace riseit::dsp
