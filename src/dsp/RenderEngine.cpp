#include "dsp/RenderEngine.h"

#include "common/ExportNaming.h"
#include "common/Timing.h"
#include "dsp/AmpLane.h"
#include "dsp/FilterLane.h"
#include "dsp/LoopExtender.h"
#include "dsp/NoiseLane.h"
#include "dsp/ReverseReverbBase.h"
#include "dsp/SourceManager.h"
#include "dsp/SpaceLane.h"
#include "dsp/StutterLane.h"
#include "dsp/WidthLane.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <numbers>
#include <system_error>

namespace riseit::dsp
{
namespace
{

bool isCanceled(const std::atomic<bool>* flag) noexcept
{
    return flag != nullptr && flag->load(std::memory_order_relaxed);
}

void reportProgress(const ProgressCallback& cb, double value)
{
    if (cb)
        cb(std::clamp(value, 0.0, 1.0));
}

} // namespace

RenderOutput renderOffline(const StereoAudioBuffer& source,
                           const RenderParams& rawParams,
                           const std::atomic<bool>* cancelFlag,
                           const ProgressCallback& onProgress)
{
    const auto tStart = std::chrono::steady_clock::now();
    RenderOutput out;

    if (source.empty())
    {
        out.error = "Source audio buffer is empty.";
        return out;
    }

    const RenderParams params = rawParams.sanitized();
    reportProgress(onProgress, 0.02);

    if (isCanceled(cancelFlag))
    {
        out.canceled = true;
        return out;
    }

    // 1. Trim selected region and resample to target export sample rate if needed.
    StereoAudioBuffer region = SourceManager::extractRegion(source, params.regionStartSec, params.regionEndSec);
    if (region.empty())
    {
        out.error = "Selected source region is empty.";
        return out;
    }

    if (std::abs(region.sampleRate - params.outputSampleRate) >= 1e-3)
        region = SourceManager::resampleTo(region, params.outputSampleRate);

    if (isCanceled(cancelFlag))
    {
        out.canceled = true;
        return out;
    }

    // 2. Skip full-region DC subtraction here; generateReverseReverbBase() removes DC locally
    //    on ONLY the captured slice (faster on 60s stems and invariant to un-sliced audio tail).
    reportProgress(onProgress, 0.10);

    // 3. Exact target frame counts.
    const auto buildFrames = static_cast<std::size_t>(
        buildSampleCount(params.bars, params.bpm, params.outputSampleRate, params.beatsPerBar));
    const auto totalFrames = static_cast<std::size_t>(
        totalSampleCount(params.bars,
                         params.bpm,
                         params.outputSampleRate,
                         params.endBehavior,
                         params.tailSec,
                         params.beatsPerBar));

    // 4. Universal Reverse-Reverb Riser Base (v1.1+):
    //    Auto-slice initial `sliceSec` (default 0.75 s, skipping leading silence) ->
    //    100%-wet modulated 8-line Hadamard FDN reverb (+ optional shimmer) ->
    //    true climax-aligned Reverse. Pitch sweep (Stretch / Tape) layers cleanly on top;
    //    when pitch is 0 st -> 0 st (in-key vocal/chord pull), Stretch/Tape is bypassed
    //    with zero phase-vocoder coloration!
    const double effPitchEnd = params.effectivePitchEndSemitones();
    const bool hasPitchSweep = (std::abs(params.pitchStartSemitones) > 1e-3)
                               || (std::abs(effPitchEnd) > 1e-3);

    StereoAudioBuffer work;
    bool ok = false;

    if (!hasPitchSweep)
    {
        auto revProgress = [&onProgress](double p)
        {
            reportProgress(onProgress, 0.10 + 0.48 * std::clamp(p, 0.0, 1.0));
        };
        ok = generateReverseReverbBase(region, params, buildFrames, work, cancelFlag, revProgress);
    }
    else if (params.mode == RiserMode::Tape)
    {
        const std::size_t cloudFrames = computeTapeCloudFrames(params, buildFrames);
        StereoAudioBuffer reversedCloud;
        auto revProgress = [&onProgress](double p)
        {
            reportProgress(onProgress, 0.10 + 0.34 * std::clamp(p, 0.0, 1.0));
        };
        ok = generateReverseReverbBase(region, params, cloudFrames, reversedCloud, cancelFlag, revProgress);
        if (ok && !isCanceled(cancelFlag))
        {
            auto tapeProgress = [&onProgress](double p)
            {
                reportProgress(onProgress, 0.44 + 0.14 * std::clamp(p, 0.0, 1.0));
            };
            ok = applyClimaxAlignedTapeSweep(reversedCloud, params, buildFrames, work, cancelFlag, tapeProgress);
        }
    }
    else
    {
        StereoAudioBuffer reversedCloud;
        auto revProgress = [&onProgress](double p)
        {
            reportProgress(onProgress, 0.10 + 0.24 * std::clamp(p, 0.0, 1.0));
        };
        ok = generateReverseReverbBase(region, params, buildFrames, reversedCloud, cancelFlag, revProgress);
        if (ok && !isCanceled(cancelFlag))
        {
            auto stretchProgress = [&onProgress](double p)
            {
                reportProgress(onProgress, 0.34 + 0.24 * std::clamp(p, 0.0, 1.0));
            };
            ok = renderStretchMode(reversedCloud, params, buildFrames, work, cancelFlag, stretchProgress);
        }
    }

    if (!ok || isCanceled(cancelFlag))
    {
        out.canceled = true;
        return out;
    }

    reportProgress(onProgress, 0.60);

    // 5. Stutter / retrigger (quantized grid-locked stepped acceleration, safe crossfade — FR-14).
    if (!applyStutterLane(work, params, cancelFlag) || isCanceled(cancelFlag))
    {
        out.canceled = true;
        return out;
    }

    reportProgress(onProgress, 0.66);

    // 6. Filter automation (Cytomic ZDF SVF HP + LP — FR-15).
    if (!applyFilterLane(work, params, cancelFlag) || isCanceled(cancelFlag))
    {
        out.canceled = true;
        return out;
    }

    reportProgress(onProgress, 0.72);

    // 7. Noise layer injection (post-source-filter with dedicated HP/LP sweep — FR-19).
    if (!applyNoiseLane(work, params, cancelFlag) || isCanceled(cancelFlag))
    {
        out.canceled = true;
        return out;
    }

    reportProgress(onProgress, 0.77);

    // 8. Dry amplitude fade-in + bar-line Dry Gate (Cut vs Ring tail padding — AD-10).
    applyAmpAndDryGate(work, params, buildFrames, totalFrames);

    if (isCanceled(cancelFlag))
    {
        out.canceled = true;
        return out;
    }

    reportProgress(onProgress, 0.81);

    // 9. Space: increasing stereo FDN Reverb + tempo-synced ping-pong Delay (FR-16, AD-10).
    if (!applySpaceLane(work, params, buildFrames, cancelFlag) || isCanceled(cancelFlag))
    {
        out.canceled = true;
        return out;
    }

    reportProgress(onProgress, 0.88);

    // 10. Width: M/S sweep + 24 dB/oct low-end Side HPF mono safety (FR-17).
    if (!applyWidthLane(work, params, buildFrames, cancelFlag) || isCanceled(cancelFlag))
    {
        out.canceled = true;
        return out;
    }

    // 11. Final End Behavior shaping (03-dsp-spec.md, AD-10):
    //  - Ring: apply smooth raised-cosine tail fade-out over the last min(240 ms, 22% of tail)
    //          when Space generated tail energy so long reverb decays exit smoothly.
    //  - Cut : exact buildFrames length; Safety micro-fade cuts both dry + wet right on bar line.
    if (params.endBehavior == EndBehavior::Ring && totalFrames > buildFrames)
    {
        const std::size_t tailFrames = totalFrames - buildFrames;
        const auto desiredTailFade = static_cast<std::size_t>(
            std::llround(0.240 * params.outputSampleRate));
        const std::size_t fadeLen = std::min(desiredTailFade,
                                             static_cast<std::size_t>(static_cast<double>(tailFrames) * 0.22));
        if (fadeLen > 1U)
        {
            const std::size_t startIdx = totalFrames - fadeLen;
            const double pi = std::numbers::pi_v<double>;
            for (std::size_t k = 0; k < fadeLen; ++k)
            {
                const double u = static_cast<double>(k) / static_cast<double>(fadeLen - 1U);
                const double w = 0.5 * (1.0 + std::cos(pi * u));
                work.left[startIdx + k] = static_cast<float>(work.left[startIdx + k] * w);
                work.right[startIdx + k] = static_cast<float>(work.right[startIdx + k] * w);
            }
            work.left[totalFrames - 1U] = 0.0f;
            work.right[totalFrames - 1U] = 0.0f;
        }
    }

    if (isCanceled(cancelFlag))
    {
        out.canceled = true;
        return out;
    }

    reportProgress(onProgress, 0.93);

    // 12. Downward-only safety (DC remove, edge micro-fades, lookahead + 4x true-peak ceiling).
    const SafetyStats safety = applySafety(work, params);

    if (isCanceled(cancelFlag))
    {
        out.canceled = true;
        return out;
    }

    const auto tEnd = std::chrono::steady_clock::now();
    out.renderTimeMs = std::chrono::duration<double, std::milli>(tEnd - tStart).count();
    out.buildFrames = buildFrames;
    out.totalFrames = totalFrames;
    out.buildDurationSec = static_cast<double>(buildFrames) / params.outputSampleRate;
    out.totalDurationSec = static_cast<double>(totalFrames) / params.outputSampleRate;
    out.safety = safety;
    out.buffer = std::move(work);
    out.ok = true;

    reportProgress(onProgress, 1.0);
    return out;
}

// ==============================================================================
// RenderEngine (worker thread)
// ==============================================================================
RenderEngine::RenderEngine()
    : worker_(&RenderEngine::workerLoop, this)
{
}

RenderEngine::~RenderEngine()
{
    {
        std::lock_guard<std::mutex> lock(mutex_);
        shutdown_ = true;
        if (runningCancelFlag_)
            runningCancelFlag_->store(true, std::memory_order_relaxed);
        pendingJob_.reset();
    }
    cv_.notify_all();
    if (worker_.joinable())
        worker_.join();
}

std::uint64_t RenderEngine::submit(std::shared_ptr<const StereoAudioBuffer> source,
                                   RenderParams params,
                                   std::filesystem::path exportDirectory,
                                   JobProgressCallback onProgress,
                                   JobCompleteCallback onComplete)
{
    std::optional<Job> droppedPending;
    std::uint64_t assignedId = 0;

    {
        std::lock_guard<std::mutex> lock(mutex_);
        assignedId = nextJobId_++;

        // Cancel any active running job and displace any queued unstarted job.
        if (runningCancelFlag_)
            runningCancelFlag_->store(true, std::memory_order_relaxed);
        if (pendingJob_)
        {
            pendingJob_->cancelFlag->store(true, std::memory_order_relaxed);
            droppedPending = std::move(pendingJob_);
            pendingJob_.reset();
        }

        Job job;
        job.id = assignedId;
        job.source = std::move(source);
        job.params = params.sanitized();
        job.exportDirectory = std::move(exportDirectory);
        job.onProgress = std::move(onProgress);
        job.onComplete = std::move(onComplete);
        job.cancelFlag = std::make_shared<std::atomic<bool>>(false);
        pendingJob_ = std::move(job);
    }

    // Notify displaced pending job outside lock so callers never deadlock.
    if (droppedPending && droppedPending->onComplete)
    {
        RenderJobResult canceledRes;
        canceledRes.jobId = droppedPending->id;
        canceledRes.canceled = true;
        droppedPending->onComplete(std::move(canceledRes));
    }

    cv_.notify_one();
    return assignedId;
}

void RenderEngine::cancel(std::uint64_t jobId)
{
    std::optional<Job> droppedPending;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (runningJobId_ == jobId && runningCancelFlag_)
            runningCancelFlag_->store(true, std::memory_order_relaxed);
        if (pendingJob_ && pendingJob_->id == jobId)
        {
            pendingJob_->cancelFlag->store(true, std::memory_order_relaxed);
            droppedPending = std::move(pendingJob_);
            pendingJob_.reset();
        }
    }

    if (droppedPending && droppedPending->onComplete)
    {
        RenderJobResult canceledRes;
        canceledRes.jobId = droppedPending->id;
        canceledRes.canceled = true;
        droppedPending->onComplete(std::move(canceledRes));
    }
}

void RenderEngine::cancelAll()
{
    std::optional<Job> droppedPending;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (runningCancelFlag_)
            runningCancelFlag_->store(true, std::memory_order_relaxed);
        if (pendingJob_)
        {
            pendingJob_->cancelFlag->store(true, std::memory_order_relaxed);
            droppedPending = std::move(pendingJob_);
            pendingJob_.reset();
        }
    }

    if (droppedPending && droppedPending->onComplete)
    {
        RenderJobResult canceledRes;
        canceledRes.jobId = droppedPending->id;
        canceledRes.canceled = true;
        droppedPending->onComplete(std::move(canceledRes));
    }
}

bool RenderEngine::isBusy() const
{
    std::lock_guard<std::mutex> lock(mutex_);
    return runningJobId_ != 0 || pendingJob_.has_value();
}

void RenderEngine::waitForIdle()
{
    std::unique_lock<std::mutex> lock(mutex_);
    idleCv_.wait(lock, [this]() { return runningJobId_ == 0 && !pendingJob_.has_value(); });
}

void RenderEngine::workerLoop()
{
    for (;;)
    {
        Job current;
        {
            std::unique_lock<std::mutex> lock(mutex_);
            cv_.wait(lock, [this]() { return shutdown_ || pendingJob_.has_value(); });
            if (shutdown_)
                return;

            current = std::move(*pendingJob_);
            pendingJob_.reset();
            runningJobId_ = current.id;
            runningCancelFlag_ = current.cancelFlag;
        }

        RenderJobResult result = executeJob(current);

        if (current.onComplete)
            current.onComplete(std::move(result));

        {
            std::lock_guard<std::mutex> lock(mutex_);
            runningJobId_ = 0;
            runningCancelFlag_.reset();
            if (!pendingJob_.has_value())
                idleCv_.notify_all();
        }
    }
}

RenderJobResult RenderEngine::executeJob(const Job& job)
{
    const auto wallStart = std::chrono::steady_clock::now();
    RenderJobResult result;
    result.jobId = job.id;

    if (!job.source || job.source->empty())
    {
        result.error = "No source audio loaded.";
        return result;
    }

    const int count = job.params.batchCount;
    const bool writeToDisk = !job.exportDirectory.empty();

    int batchVersion = 1;
    ExportNameSpec baseNameSpec;
    if (writeToDisk)
    {
        baseNameSpec.bars = job.params.bars;
        baseNameSpec.bpm = job.params.bpm;
        baseNameSpec.mode = riserModeLabel(job.params.mode);
        baseNameSpec.seed = job.params.seed;
        baseNameSpec.version = 1;
        batchVersion = allocateUniqueBatchVersion(job.exportDirectory, baseNameSpec, count);
    }

    std::vector<std::filesystem::path> writtenThisJob;
    result.variations.reserve(static_cast<std::size_t>(count));

    auto cleanupPartial = [&writtenThisJob]()
    {
        std::error_code ec;
        for (const auto& p : writtenThisJob)
            std::filesystem::remove(p, ec);
    };

    for (int i = 0; i < count; ++i)
    {
        if (job.cancelFlag->load(std::memory_order_relaxed))
        {
            cleanupPartial();
            result.variations.clear();
            result.primaryPreview.reset();
            result.canceled = true;
            return result;
        }

        const RenderParams varParams = makeBatchVariation(job.params, i);
        auto itemProgress = [&job, i, count](double p)
        {
            if (job.onProgress)
            {
                const double overall = (static_cast<double>(i) + p * 0.90) / static_cast<double>(count);
                job.onProgress(job.id, std::clamp(overall, 0.0, 1.0));
            }
        };

        RenderOutput rendered = renderOffline(*job.source, varParams, job.cancelFlag.get(), itemProgress);
        if (rendered.canceled || job.cancelFlag->load(std::memory_order_relaxed))
        {
            cleanupPartial();
            result.variations.clear();
            result.primaryPreview.reset();
            result.canceled = true;
            return result;
        }

        if (!rendered.ok)
        {
            cleanupPartial();
            result.variations.clear();
            result.primaryPreview.reset();
            result.error = rendered.error;
            return result;
        }

        ExportedVariation varInfo;
        varInfo.seed = varParams.seed;
        varInfo.safety = rendered.safety;
        varInfo.buildFrames = rendered.buildFrames;
        varInfo.totalFrames = rendered.totalFrames;
        varInfo.totalDurationSec = rendered.totalDurationSec;
        varInfo.renderTimeMs = rendered.renderTimeMs;

        if (writeToDisk)
        {
            const auto wavBytes = encodeStereoWav24Dithered(
                rendered.buffer, varParams.enableDither, varParams.seed);

            if (job.cancelFlag->load(std::memory_order_relaxed))
            {
                cleanupPartial();
                result.variations.clear();
                result.primaryPreview.reset();
                result.canceled = true;
                return result;
            }

            ExportNameSpec itemName = baseNameSpec;
            itemName.version = batchVersion;
            itemName.seed = varParams.seed;
            const auto targetPath = job.exportDirectory / formatExportFilename(itemName);

            const auto writeRes = writeFileAtomic(targetPath, wavBytes, /*allowOverwrite=*/false);
            if (!writeRes.ok)
            {
                cleanupPartial();
                result.variations.clear();
                result.primaryPreview.reset();
                result.error = writeRes.error;
                return result;
            }
            writtenThisJob.push_back(targetPath);
            varInfo.filePath = targetPath;
        }

        if (i == 0)
            result.primaryPreview = std::make_shared<const StereoAudioBuffer>(std::move(rendered.buffer));

        result.variations.push_back(std::move(varInfo));

        if (job.onProgress)
        {
            const double overall = static_cast<double>(i + 1) / static_cast<double>(count);
            job.onProgress(job.id, std::clamp(overall, 0.0, 1.0));
        }
    }

    const auto wallEnd = std::chrono::steady_clock::now();
    result.totalWallTimeMs = std::chrono::duration<double, std::milli>(wallEnd - wallStart).count();
    result.ok = true;
    return result;
}

} // namespace riseit::dsp
