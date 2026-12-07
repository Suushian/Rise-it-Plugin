#pragma once

#include "dsp/AudioBuffer.h"
#include "dsp/DspParams.h"
#include "dsp/Safety.h"
#include "dsp/StretchPitch.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace riseit::dsp
{

struct RenderOutput
{
    bool ok = false;
    bool canceled = false;
    StereoAudioBuffer buffer;
    SafetyStats safety;
    std::size_t buildFrames = 0;
    std::size_t totalFrames = 0;
    double buildDurationSec = 0.0;
    double totalDurationSec = 0.0;
    double renderTimeMs = 0.0;
    std::string error;
};

struct ExportedVariation
{
    std::uint32_t seed = 1;
    std::filesystem::path filePath;
    SafetyStats safety;
    std::size_t buildFrames = 0;
    std::size_t totalFrames = 0;
    double totalDurationSec = 0.0;
    double renderTimeMs = 0.0;
};

struct RenderJobResult
{
    std::uint64_t jobId = 0;
    bool ok = false;
    bool canceled = false;
    std::vector<ExportedVariation> variations;
    // Preview buffer holds the first variation (ready for lock-free audio thread playback in Phase 2).
    std::shared_ptr<const StereoAudioBuffer> primaryPreview;
    double totalWallTimeMs = 0.0;
    std::string error;
};

// Pure synchronous offline render function (ideal for unit tests and CLI benchmarks).
RenderOutput renderOffline(const StereoAudioBuffer& source,
                           const RenderParams& rawParams,
                           const std::atomic<bool>* cancelFlag = nullptr,
                           const ProgressCallback& onProgress = {});

// Dedicated offline render worker thread with immutable job snapshots, monotonic job IDs,
// cancellation of superseded jobs, progress reporting, and atomic WAV export (02-architecture.md).
class RenderEngine final
{
public:
    using JobProgressCallback = std::function<void(std::uint64_t jobId, double progress)>;
    using JobCompleteCallback = std::function<void(RenderJobResult result)>;

    RenderEngine();
    ~RenderEngine();

    RenderEngine(const RenderEngine&) = delete;
    RenderEngine& operator=(const RenderEngine&) = delete;

    // Submits a new immutable job, automatically canceling any currently active/pending job.
    // If exportDirectory is empty, renders into memory (primaryPreview) without writing WAV files.
    std::uint64_t submit(std::shared_ptr<const StereoAudioBuffer> source,
                         RenderParams params,
                         std::filesystem::path exportDirectory,
                         JobProgressCallback onProgress = {},
                         JobCompleteCallback onComplete = {});

    void cancel(std::uint64_t jobId);
    void cancelAll();
    bool isBusy() const;
    void waitForIdle();

private:
    struct Job
    {
        std::uint64_t id = 0;
        std::shared_ptr<const StereoAudioBuffer> source;
        RenderParams params;
        std::filesystem::path exportDirectory;
        JobProgressCallback onProgress;
        JobCompleteCallback onComplete;
        std::shared_ptr<std::atomic<bool>> cancelFlag;
    };

    void workerLoop();
    static RenderJobResult executeJob(const Job& job);

    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::condition_variable idleCv_;
    std::optional<Job> pendingJob_;
    std::uint64_t nextJobId_ = 1;
    std::uint64_t runningJobId_ = 0;
    std::shared_ptr<std::atomic<bool>> runningCancelFlag_;
    bool shutdown_ = false;
    std::thread worker_;
};

} // namespace riseit::dsp
