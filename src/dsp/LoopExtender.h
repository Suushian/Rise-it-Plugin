#pragma once

#include "dsp/AudioBuffer.h"

#include <cstddef>

namespace riseit::dsp
{

// Removes DC offset using a gentle 1-pole high-pass filter (~10 Hz) in double precision.
// Leaves digital silence untouched as exact 0.0f.
void removeDcOffset(StereoAudioBuffer& buffer, double cutoffHz = 10.0);

// Loops/extends `source` to exactly `targetFrames` samples using an equal-power
// overlap-add crossfade at each loop seam (capped to <= 25% of source length to
// prevent overlap corruption on very short one-shots — 03-dsp-spec.md).
StereoAudioBuffer loopExtendWithCrossfade(const StereoAudioBuffer& source,
                                          std::size_t targetFrames,
                                          double crossfadeMs = 6.0);

} // namespace riseit::dsp
