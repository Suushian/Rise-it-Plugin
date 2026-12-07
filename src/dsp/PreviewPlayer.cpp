#include "dsp/PreviewPlayer.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace riseit::dsp
{
namespace
{

constexpr std::uint64_t packToken(std::uint64_t generation, int slotIndex) noexcept
{
    return (generation << 8U) | (static_cast<std::uint64_t>(slotIndex) & 0xFFU);
}

constexpr int unpackSlot(std::uint64_t token) noexcept
{
    return (token == 0U) ? -1 : static_cast<int>(token & 0xFFU);
}

constexpr std::uint64_t unpackGen(std::uint64_t token) noexcept
{
    return token >> 8U;
}

} // namespace

PreviewPlayer::~PreviewPlayer()
{
    stop();
    std::lock_guard<std::mutex> lock(slotMutex_);
    publishedToken_.store(0U, std::memory_order_release);
    for (auto& s : slots_)
    {
        s.buffer.reset();
        s.occupied = false;
    }
}

bool PreviewPlayer::start(std::shared_ptr<const StereoAudioBuffer> clip,
                          PreviewKind kind,
                          double startSec,
                          double endSec,
                          float gain)
{
    if (!clip || clip->empty() || clip->sampleRate <= 0.0)
        return false;

    const std::size_t total = clip->numFrames();
    const double sr = clip->sampleRate;
    const double clampedStart = std::max(0.0, std::isfinite(startSec) ? startSec : 0.0);
    const auto sFrame = std::min(total, static_cast<std::size_t>(std::llround(clampedStart * sr)));

    std::size_t eFrame = total;
    if (std::isfinite(endSec) && endSec >= 0.0)
        eFrame = std::min(total, static_cast<std::size_t>(std::llround(endSec * sr)));

    if (eFrame <= sFrame)
        return false;

    std::lock_guard<std::mutex> lock(slotMutex_);
    const int curPublished = unpackSlot(publishedToken_.load(std::memory_order_acquire));

    // Round-robin search avoids reusing a recently published slot immediately.
    int chosen = -1;
    for (std::size_t offset = 0; offset < kSlotCount; ++offset)
    {
        const std::size_t i = (nextSlotCursor_ + offset) % kSlotCount;
        const int idx = static_cast<int>(i);
        if (idx == curPublished)
            continue;
        if (!slots_[i].inAudioUse.load(std::memory_order_seq_cst))
        {
            chosen = idx;
            nextSlotCursor_ = (i + 1U) % kSlotCount;
            break;
        }
    }

    if (chosen < 0)
        return false;

    auto& slot = slots_[static_cast<std::size_t>(chosen)];
    slot.buffer = std::move(clip);
    slot.startFrame = sFrame;
    slot.endFrame = eFrame;
    slot.sampleRate = sr;
    slot.gain = std::clamp(std::isfinite(gain) ? gain : 1.0f, 0.0f, 1.5f);
    slot.kind = kind;
    slot.generation = nextGeneration_++;
    slot.occupied = true;

    const std::uint64_t token = packToken(slot.generation, chosen);
    stopRequested_.store(false, std::memory_order_release);
    publishedToken_.store(token, std::memory_order_seq_cst);

    playing_.store(true, std::memory_order_release);
    activeKind_.store(static_cast<int>(kind), std::memory_order_relaxed);
    normalizedPos_.store(static_cast<double>(sFrame) / static_cast<double>(total),
                         std::memory_order_relaxed);
    return true;
}

void PreviewPlayer::stop() noexcept
{
    stopRequested_.store(true, std::memory_order_release);
    publishedToken_.store(0U, std::memory_order_release);
    playing_.store(false, std::memory_order_release);
    activeKind_.store(static_cast<int>(PreviewKind::None), std::memory_order_relaxed);
    normalizedPos_.store(-1.0, std::memory_order_relaxed);
    peakLeft_.store(0.0f, std::memory_order_relaxed);
    peakRight_.store(0.0f, std::memory_order_relaxed);
}

void PreviewPlayer::collectRetired()
{
    std::lock_guard<std::mutex> lock(slotMutex_);
    const int curPublished = unpackSlot(publishedToken_.load(std::memory_order_acquire));
    for (std::size_t i = 0; i < kSlotCount; ++i)
    {
        if (static_cast<int>(i) == curPublished)
            continue;
        auto& slot = slots_[i];
        if (slot.occupied && !slot.inAudioUse.load(std::memory_order_acquire))
        {
            slot.buffer.reset();
            slot.occupied = false;
        }
    }
}

void PreviewPlayer::processAndMix(float* leftChannel,
                                  float* rightChannel,
                                  std::size_t numSamples,
                                  double hostSampleRate) noexcept
{
    if (numSamples == 0U || (leftChannel == nullptr && rightChannel == nullptr))
        return;

    const double safeHostSr = (hostSampleRate > 0.0) ? hostSampleRate : 48000.0;
    const auto fadeSamples = static_cast<std::size_t>(std::max<double>(8.0, std::round(safeHostSr * 0.003)));

    const std::uint64_t targetToken = publishedToken_.load(std::memory_order_acquire);
    const int targetSlot = unpackSlot(targetToken);

    if (targetToken != 0U && targetToken != currentToken_
        && targetSlot >= 0 && targetSlot < static_cast<int>(kSlotCount))
    {
        if (currentSlot_ >= 0 && currentSlot_ < static_cast<int>(kSlotCount))
            slots_[static_cast<std::size_t>(currentSlot_)].inAudioUse.store(false, std::memory_order_release);

        auto& nextSlot = slots_[static_cast<std::size_t>(targetSlot)];
        nextSlot.inAudioUse.store(true, std::memory_order_seq_cst);

        // Verify token unchanged after pinning slot in case message thread superseded it.
        if (publishedToken_.load(std::memory_order_seq_cst) == targetToken
            && nextSlot.generation == unpackGen(targetToken)
            && nextSlot.buffer != nullptr)
        {
            currentSlot_ = targetSlot;
            currentToken_ = targetToken;
            readPos_ = static_cast<double>(nextSlot.startFrame);
            stopping_ = false;
            fadeOutRemaining_ = 0;
            fadeOutTotal_ = fadeSamples;
            samplesPlayed_ = 0;
            playing_.store(true, std::memory_order_release);
            activeKind_.store(static_cast<int>(nextSlot.kind), std::memory_order_relaxed);
        }
        else
        {
            nextSlot.inAudioUse.store(false, std::memory_order_release);
            currentSlot_ = -1;
            currentToken_ = 0U;
        }
    }
    else if (stopRequested_.load(std::memory_order_acquire) && currentSlot_ >= 0 && !stopping_)
    {
        stopping_ = true;
        fadeOutTotal_ = fadeSamples;
        fadeOutRemaining_ = fadeSamples;
    }

    if (currentSlot_ < 0)
    {
        peakLeft_.store(0.0f, std::memory_order_relaxed);
        peakRight_.store(0.0f, std::memory_order_relaxed);
        return;
    }

    auto& slot = slots_[static_cast<std::size_t>(currentSlot_)];
    const StereoAudioBuffer* buf = slot.buffer.get();
    if (buf == nullptr || slot.endFrame <= slot.startFrame)
    {
        slot.inAudioUse.store(false, std::memory_order_release);
        currentSlot_ = -1;
        currentToken_ = 0U;
        playing_.store(false, std::memory_order_release);
        activeKind_.store(static_cast<int>(PreviewKind::None), std::memory_order_relaxed);
        normalizedPos_.store(-1.0, std::memory_order_relaxed);
        return;
    }

    const double step = slot.sampleRate / safeHostSr;
    const auto endPos = static_cast<double>(slot.endFrame);
    const std::size_t totalFrames = buf->numFrames();
    const double tailFadeFrames = static_cast<double>(fadeSamples) * step;
    constexpr double kPi = std::numbers::pi_v<double>;
    constexpr float kSafetyClamp = 0.9885f; // ~ -0.1 dBFS last-resort safety ceiling on mixed bus

    bool finished = false;
    float blockPeakL = 0.0f;
    float blockPeakR = 0.0f;
    for (std::size_t i = 0; i < numSamples; ++i)
    {
        if (readPos_ >= endPos)
        {
            finished = true;
            break;
        }

        const auto idx0 = static_cast<std::size_t>(readPos_);
        const std::size_t idx1 = (idx0 + 1U < slot.endFrame) ? (idx0 + 1U) : idx0;
        const float frac = static_cast<float>(readPos_ - static_cast<double>(idx0));

        float l = buf->left[idx0] + (buf->left[idx1] - buf->left[idx0]) * frac;
        float r = buf->right[idx0] + (buf->right[idx1] - buf->right[idx0]) * frac;

        double env = static_cast<double>(slot.gain);
        if (samplesPlayed_ < fadeSamples)
        {
            const double u = static_cast<double>(samplesPlayed_) / static_cast<double>(fadeSamples);
            env *= 0.5 * (1.0 - std::cos(kPi * u));
        }

        const double remFrames = endPos - readPos_;
        if (remFrames < tailFadeFrames && tailFadeFrames > 1e-6)
        {
            const double u = std::clamp(remFrames / tailFadeFrames, 0.0, 1.0);
            env *= 0.5 * (1.0 - std::cos(kPi * u));
        }

        if (stopping_)
        {
            if (fadeOutRemaining_ == 0U)
            {
                finished = true;
                break;
            }
            const double u = static_cast<double>(fadeOutRemaining_)
                / static_cast<double>(std::max<std::size_t>(1U, fadeOutTotal_));
            env *= 0.5 * (1.0 - std::cos(kPi * u));
            --fadeOutRemaining_;
        }

        l = static_cast<float>(l * env);
        r = static_cast<float>(r * env);
        blockPeakL = std::max(blockPeakL, std::abs(l));
        blockPeakR = std::max(blockPeakR, std::abs(r));

        if (leftChannel != nullptr && rightChannel != nullptr)
        {
            leftChannel[i] = std::clamp(leftChannel[i] + l, -kSafetyClamp, kSafetyClamp);
            rightChannel[i] = std::clamp(rightChannel[i] + r, -kSafetyClamp, kSafetyClamp);
        }
        else if (leftChannel != nullptr)
        {
            const float mono = 0.5f * (l + r);
            leftChannel[i] = std::clamp(leftChannel[i] + mono, -kSafetyClamp, kSafetyClamp);
        }

        readPos_ += step;
        ++samplesPlayed_;
    }

    if (finished)
    {
        std::uint64_t expected = currentToken_;
        publishedToken_.compare_exchange_strong(expected, 0U, std::memory_order_acq_rel);
        slot.inAudioUse.store(false, std::memory_order_release);
        currentSlot_ = -1;
        currentToken_ = 0U;
        stopping_ = false;
        playing_.store(false, std::memory_order_release);
        activeKind_.store(static_cast<int>(PreviewKind::None), std::memory_order_relaxed);
        normalizedPos_.store(-1.0, std::memory_order_relaxed);
        peakLeft_.store(0.0f, std::memory_order_relaxed);
        peakRight_.store(0.0f, std::memory_order_relaxed);
    }
    else if (totalFrames > 0U)
    {
        const double norm = std::clamp(readPos_ / static_cast<double>(totalFrames), 0.0, 1.0);
        normalizedPos_.store(norm, std::memory_order_relaxed);
        peakLeft_.store(std::min(1.0f, blockPeakL), std::memory_order_relaxed);
        peakRight_.store(std::min(1.0f, blockPeakR), std::memory_order_relaxed);
    }
}

} // namespace riseit::dsp
