#pragma once

#include "dsp/AudioBuffer.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>

namespace riseit::dsp
{

enum class PreviewKind
{
    None = 0,
    RawSource = 1,
    RenderedOutput = 2
};

// Strictly lock-free, allocation-free stereo preview player for the audio thread (02-architecture.md).
// Supports sample-rate conversion (linear interpolation), region playback, 3 ms anti-click fades,
// stereo & mono bus mixing on top of pass-through audio, and safe off-thread buffer reclamation.
class PreviewPlayer final
{
public:
    PreviewPlayer() = default;
    ~PreviewPlayer();

    PreviewPlayer(const PreviewPlayer&) = delete;
    PreviewPlayer& operator=(const PreviewPlayer&) = delete;

    // Called from message thread: publishes a clip and starts playback immediately.
    // Returns false if clip is null or selected region is empty.
    bool start(std::shared_ptr<const StereoAudioBuffer> clip,
               PreviewKind kind,
               double startSec = 0.0,
               double endSec = -1.0,
               float gain = 1.0f);

    // Called from message thread: triggers a smooth 3 ms fade-out and stops.
    void stop() noexcept;

    // Called periodically from message thread (e.g. timer) to release finished/superseded buffers.
    void collectRetired();

    // Called strictly on the audio thread: zero locks, zero allocations, zero I/O.
    // Mixes preview onto existing channel contents (preserves pass-through — AD-14).
    void processAndMix(float* leftChannel,
                       float* rightChannel,
                       std::size_t numSamples,
                       double hostSampleRate) noexcept;

    bool isPlaying() const noexcept { return playing_.load(std::memory_order_acquire); }
    PreviewKind activeKind() const noexcept
    {
        return static_cast<PreviewKind>(activeKind_.load(std::memory_order_relaxed));
    }
    // Normalized [0..1] playback position across the active clip's full duration (or -1 if stopped).
    double normalizedPosition() const noexcept
    {
        return normalizedPos_.load(std::memory_order_relaxed);
    }
    // Live lock-free stereo linear peak [0..1] of the last processed preview block (for UI VU meter).
    float currentPeakLeft() const noexcept
    {
        return peakLeft_.load(std::memory_order_relaxed);
    }
    float currentPeakRight() const noexcept
    {
        return peakRight_.load(std::memory_order_relaxed);
    }

private:
    static constexpr std::size_t kSlotCount = 16U;

    struct Slot
    {
        std::shared_ptr<const StereoAudioBuffer> buffer;
        std::size_t startFrame = 0;
        std::size_t endFrame = 0;
        double sampleRate = 48000.0;
        float gain = 1.0f;
        PreviewKind kind = PreviewKind::None;
        std::uint64_t generation = 0;
        std::atomic<bool> inAudioUse { false };
        bool occupied = false;
    };

    // Message-thread mutex protecting only slot allocation & retirement (NEVER touched in audio thread).
    std::mutex slotMutex_;
    std::array<Slot, kSlotCount> slots_ {};
    std::size_t nextSlotCursor_ = 0;
    std::uint64_t nextGeneration_ = 1;

    // Single packed lock-free atomic word: 0 = none, else (generation << 8) | slotIndex.
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free,
                  "PreviewPlayer requires lock-free 64-bit atomics.");
    std::atomic<std::uint64_t> publishedToken_ { 0 };
    std::atomic<bool> stopRequested_ { false };

    // Audio-thread playback cursor state.
    int currentSlot_ = -1;
    std::uint64_t currentToken_ = 0;
    double readPos_ = 0.0;
    std::size_t fadeOutRemaining_ = 0;
    std::size_t fadeOutTotal_ = 0;
    bool stopping_ = false;
    std::size_t samplesPlayed_ = 0;

    // Status snapshots read by UI message thread.
    std::atomic<bool> playing_ { false };
    std::atomic<int> activeKind_ { static_cast<int>(PreviewKind::None) };
    std::atomic<double> normalizedPos_ { -1.0 };
    std::atomic<float> peakLeft_ { 0.0f };
    std::atomic<float> peakRight_ { 0.0f };
};

} // namespace riseit::dsp
