#pragma once

#include "dsp/AudioBuffer.h"
#include "dsp/DspParams.h"
#include "dsp/StretchPitch.h"

#include <atomic>
#include <cstddef>

namespace riseit::dsp
{

struct AutoSliceWindow
{
    std::size_t startFrame = 0;
    std::size_t lengthFrames = 0;
    double startSec = 0.0;
    double endSec = 0.0;
    bool skippedSilence = false;
};

// Detects the automatic capture window inside `audio` (bounded by [regionStartSec, regionEndSec]):
// - When `skipLeadingSilence` is true, skips quiet lead-in below an adaptive threshold (~ -48 dBFS)
//   and steps back by an 8 ms pre-roll so natural vocal breath / synth attack stays intact.
// - Clamps slice duration (`sliceSec`, 0.20..2.00 s) cleanly to available region frames.
AutoSliceWindow detectAutoSliceWindow(const StereoAudioBuffer& audio,
                                      double sliceSec,
                                      bool skipLeadingSilence = true,
                                      double regionStartSec = 0.0,
                                      double regionEndSec = -1.0);

// Generates the core 100%-wet, climax-aligned Reverse-Reverb Riser base (v1.1+):
//  1. Auto-slices initial `params.sliceSec` (default 0.75 s, skipping leading silence).
//  2. Applies silky anti-click windowing + gentle pre-reverb low-end shelf + mono stereoizer.
//  3. Feeds 6 cascaded stereo Schroeder allpass diffusers into an 8-line modulated
//     orthogonal Walsh-Hadamard FDN reverb tank (+ optional dual-grain octave-up shimmer).
//  4. Aligns the forward wet bloom peak so that after sample-exact reversal the climax
//     lands straight onto the final frame (`targetFrames - 1`) with seamless fade-in at 0.
//  5. Softly normalizes the wet cloud to a consistent musical reference level (-2.85 dBFS peak).
bool generateReverseReverbBase(const StereoAudioBuffer& region,
                               const RenderParams& params,
                               std::size_t targetFrames,
                               StereoAudioBuffer& out,
                               const std::atomic<bool>* cancelFlag = nullptr,
                               const ProgressCallback& onProgress = {});

// Applies coupled speed/pitch Tape sweep over an already-reversed reverb buffer of length
// `reversedCloud.numFrames() >= buildFrames`, anchored strictly to the final climax sample
// so there is zero loop wrap-around or drop-off before the downbeat.
bool applyClimaxAlignedTapeSweep(const StereoAudioBuffer& reversedCloud,
                                 const RenderParams& params,
                                 std::size_t buildFrames,
                                 StereoAudioBuffer& out,
                                 const std::atomic<bool>* cancelFlag = nullptr,
                                 const ProgressCallback& onProgress = {});

// Computes exact input cloud frame count needed by applyClimaxAlignedTapeSweep()
// (clamped safely so extreme +24 st / 16-bar Tape builds stay well within memory budget).
std::size_t computeTapeCloudFrames(const RenderParams& params, std::size_t buildFrames);

} // namespace riseit::dsp
