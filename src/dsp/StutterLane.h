#pragma once

#include "dsp/AudioBuffer.h"
#include "dsp/DspParams.h"

#include <atomic>
#include <cstddef>
#include <vector>

namespace riseit::dsp
{

struct StutterSlice
{
    std::size_t startFrame = 0;
    std::size_t endFrame = 0;
    int divisor = 0;               // 0 = un-stuttered pass-through, or 4/8/16/32/64
    std::size_t crossfadeFrames = 0;
    std::size_t sourceAnchor = 0;  // start frame in source buffer for slice capture
};

// Builds a deterministic quantized stepped acceleration schedule across [0, buildFrames).
// Guarantees:
//  - Every slice boundary aligns strictly to the musical BPM grid.
//  - The final slice ends at EXACTLY `buildFrames` (the drop / bar line).
//  - Crossfade length for every stuttered slice is <= floor(sliceFrames * 0.25).
std::vector<StutterSlice> buildStutterSchedule(std::size_t buildFrames,
                                               double sampleRate,
                                               const RenderParams& params);

// Applies quantized stepped grid-locked Stutter/retrigger in-place on `buffer`
// (expected length == buildFrames). Returns false only if canceled cooperatively.
bool applyStutterLane(StereoAudioBuffer& buffer,
                      const RenderParams& params,
                      const std::atomic<bool>* cancelFlag = nullptr);

} // namespace riseit::dsp
