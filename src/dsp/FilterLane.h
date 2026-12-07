#pragma once

#include "dsp/AudioBuffer.h"
#include "dsp/DspParams.h"

#include <atomic>

namespace riseit::dsp
{

// Series HP + LP Cytomic Zero-Delay-Feedback State-Variable Filter (double precision).
// Unconditionally stable under fast cutoff modulation with safe resonance gain compensation
// (03-dsp-spec.md, FR-15). Returns false if canceled.
bool applyFilterLane(StereoAudioBuffer& buffer,
                     const RenderParams& params,
                     const std::atomic<bool>* cancelFlag = nullptr);

} // namespace riseit::dsp
