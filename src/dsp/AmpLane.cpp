#include "dsp/AmpLane.h"

#include "dsp/Curves.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace riseit::dsp
{

void applyAmpAndDryGate(StereoAudioBuffer& buffer,
                        const RenderParams& params,
                        std::size_t buildFrames,
                        std::size_t totalFrames)
{
    const std::size_t targetTotal = std::max(buildFrames, totalFrames);
    if (buffer.numFrames() != targetTotal)
        buffer.resize(targetTotal, 0.0f);

    if (buildFrames == 0U)
        return;

    const double invDenom = (buildFrames > 1U) ? 1.0 / static_cast<double>(buildFrames - 1U) : 1.0;
    const double level = std::clamp(params.level, 0.0, 2.0);
    // Intensity blends amp fade-in depth from flat ampEndGain toward [ampStartGain..ampEndGain].
    const double effectiveStart = params.ampEndGain
        + (params.ampStartGain - params.ampEndGain) * std::clamp(params.intensity, 0.0, 1.0);

    for (std::size_t i = 0; i < buildFrames; ++i)
    {
        const double t = static_cast<double>(i) * invDenom;
        const double env = evaluateLane(t, effectiveStart, params.ampEndGain, params.curve, params.curveBend) * level;
        buffer.left[i] = static_cast<float>(buffer.left[i] * env);
        buffer.right[i] = static_cast<float>(buffer.right[i] * env);
    }

    // Apply smooth bar-line raised-cosine fade-out for both Cut and Ring (AD-10).
    if (params.edgeFadeMs > 0.0 && buffer.sampleRate > 0.0)
    {
        const auto gateFade = static_cast<std::size_t>(std::min<double>(
            static_cast<double>(buildFrames) * 0.1,
            std::round(params.edgeFadeMs * 0.001 * buffer.sampleRate)));

        if (gateFade > 0U)
        {
            const std::size_t fadeStart = buildFrames - gateFade;
            for (std::size_t k = 0; k < gateFade; ++k)
            {
                const double u = static_cast<double>(k) / static_cast<double>(gateFade);
                // Smooth raised-cosine fade-out reaching 0 right at the bar line.
                const double w = 0.5 * (1.0 + std::cos(std::numbers::pi_v<double> * u));
                buffer.left[fadeStart + k] = static_cast<float>(buffer.left[fadeStart + k] * w);
                buffer.right[fadeStart + k] = static_cast<float>(buffer.right[fadeStart + k] * w);
            }
            buffer.left[buildFrames - 1U] = 0.0f;
            buffer.right[buildFrames - 1U] = 0.0f;
        }
    }

    // In Ring mode, zero-pad the dry tail region so downstream Space rings out cleanly (AD-10).
    if (params.endBehavior == EndBehavior::Ring && targetTotal > buildFrames)
    {
        std::fill(buffer.left.begin() + static_cast<std::ptrdiff_t>(buildFrames), buffer.left.end(), 0.0f);
        std::fill(buffer.right.begin() + static_cast<std::ptrdiff_t>(buildFrames), buffer.right.end(), 0.0f);
    }
}

} // namespace riseit::dsp
