#pragma once

#include "common/RiseItConfig.h"
#include "common/SettingsManager.h"
#include "dsp/AudioBuffer.h"
#include "dsp/DspParams.h"
#include "dsp/PreviewPlayer.h"
#include "dsp/RenderEngine.h"
#include "dsp/SourceManager.h"

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace riseit
{

// 7-state UX model from 04-ux-spec.md (Dragging is a live overlay on Ready in the Editor).
enum class WorkflowState
{
    Empty,
    Loaded,
    Rendering,
    Ready,
    Stale,
    Error
};

// Immutable snapshot read by the UI message thread on revision change.
struct UiStateSnapshot
{
    WorkflowState state = WorkflowState::Empty;
    dsp::RenderParams params;
    bool presetModified = false;
    bool syncToHostBpm = true;
    double manualBpm = kDefaultBpm;

    bool hasSource = false;
    dsp::SourceMetadata sourceMeta;
    std::shared_ptr<const dsp::StereoAudioBuffer> sourceAudio;

    double lastRenderedBpm = kDefaultBpm;
    double lastRenderedSampleRate = kDefaultSampleRate;
    int lastRenderedBars = 4;
    double lastWallTimeMs = 0.0;
    std::vector<dsp::ExportedVariation> variations;
    int selectedVariationIndex = 0;

    std::string statusDetail;
    std::string errorMessage;
    std::string embeddedEncoding; // "flac" or "wav"
    std::size_t embeddedBytes = 0;
    GlobalSettings settings;
    std::filesystem::path resolvedExportDir;
};

class RiseItAudioProcessor final : public juce::AudioProcessor
{
public:
    RiseItAudioProcessor();
    ~RiseItAudioProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;

    void processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // Lock-free snapshots published by the audio thread (FR-11).
    double getHostBpm() const noexcept { return hostBpm_.load(std::memory_order_relaxed); }
    bool hasHostBpm() const noexcept { return hasHostBpm_.load(std::memory_order_relaxed); }
    int getHostTimeSigNumerator() const noexcept { return hostTimeSigNum_.load(std::memory_order_relaxed); }
    int getHostTimeSigDenominator() const noexcept { return hostTimeSigDen_.load(std::memory_order_relaxed); }
    double getActiveSampleRate() const noexcept { return activeSampleRate_.load(std::memory_order_relaxed); }

    // Monotonic revision bumped on every state transition or parameter/source edit.
    std::uint64_t getStateRevision() const noexcept { return stateRevision_.load(std::memory_order_acquire); }
    double getRenderProgress() const noexcept { return renderProgress_.load(std::memory_order_relaxed); }

    // Lock-free preview telemetry for Editor timer.
    bool isPreviewPlaying() const noexcept { return previewPlayer_.isPlaying(); }
    dsp::PreviewKind getPreviewKind() const noexcept { return previewPlayer_.activeKind(); }
    double getPreviewNormalizedPos() const noexcept { return previewPlayer_.normalizedPosition(); }
    float getPreviewPeakLeft() const noexcept { return previewPlayer_.currentPeakLeft(); }
    float getPreviewPeakRight() const noexcept { return previewPlayer_.currentPeakRight(); }
    void collectRetiredPreviewBuffers() { previewPlayer_.collectRetired(); }

    // Message-thread safe UI API.
    UiStateSnapshot getUiSnapshot() const;
    bool loadSourceFile(const juce::File& file);
    void clearSource();

    void mutateParams(const std::function<void(dsp::RenderParams&)>& fn,
                      const std::string& staleReason = "Parameters changed. Re-render required.",
                      bool markPresetModified = true);
    bool applyFactoryPreset(int index);
    bool saveUserPreset(const juce::File& file, std::string& errorOut);
    bool loadUserPreset(const juce::File& file, std::string& errorOut);
    static std::vector<juce::File> listUserPresetFiles();
    static std::filesystem::path getDefaultPresetsDirectory();
    void setRegion(double startSec, double endSec);
    void setSyncToHostBpm(bool sync);
    void setManualBpm(double bpm);
    void checkHostBpmDrift();

    void startRender();
    void cancelRender();
    void setSelectedVariation(int index);

    void togglePreview(bool forceRawSource = false);
    void stopPreview();

    bool updateGlobalSettings(const GlobalSettings& updated, std::string& errorOut);
    void resetExportDirectoryToDefault();

    // Returns effective BPM (host when synced & available, otherwise manual).
    double getEffectiveBpm() const noexcept;
    double getEffectiveExportSampleRate() const noexcept;

    static std::filesystem::path getDefaultSettingsPath();
    static std::filesystem::path getDefaultExportDirectory();
    static std::filesystem::path juceFileToStdPath(const juce::File& file);
    static juce::File stdPathToJuceFile(const std::filesystem::path& path);
    static std::filesystem::path utf8ToStdPath(const std::string& utf8);
    static std::string stdPathToUtf8(const std::filesystem::path& path);

private:
    void markStaleLocked(const std::string& reason);
    void encodeEmbeddedAudioCacheLocked();
    void handleRenderFinished(std::uint64_t submitSeq, dsp::RenderJobResult result);
    std::shared_ptr<const dsp::StereoAudioBuffer> getVariationPreviewBuffer(int index);

    // Real-time atomic snapshots (read/written by audio thread, never locked).
    std::atomic<double> hostBpm_ { kDefaultBpm };
    std::atomic<bool> hasHostBpm_ { false };
    std::atomic<int> hostTimeSigNum_ { kDefaultBeatsPerBar };
    std::atomic<int> hostTimeSigDen_ { 4 };
    std::atomic<double> activeSampleRate_ { kDefaultSampleRate };

    std::atomic<std::uint64_t> stateRevision_ { 1 };
    std::atomic<double> renderProgress_ { 0.0 };
    std::atomic<bool> syncToHostBpmAtomic_ { true };
    std::atomic<double> manualBpmAtomic_ { kDefaultBpm };
    std::atomic<int> exportSampleRateAtomic_ { 0 };

    // Lock-free audio-thread preview mixer.
    dsp::PreviewPlayer previewPlayer_;

    // Pure C++20 offline DSP + global settings.
    dsp::SourceManager sourceManager_;
    SettingsManager settingsManager_;

    // Mutex protecting UI/worker/state fields (NEVER acquired inside processBlock).
    mutable std::mutex stateMutex_;
    WorkflowState workflowState_ = WorkflowState::Empty;
    dsp::RenderParams params_;
    bool presetModified_ = false;
    bool syncToHostBpm_ = true;
    double manualBpm_ = kDefaultBpm;

    dsp::SourceMetadata sourceMeta_;
    std::shared_ptr<const dsp::StereoAudioBuffer> sourceAudio_;

    // Cached binary FLAC (or WAV fallback) bytes for fast repeated getStateInformation() calls.
    bool embedCacheDirty_ = false;
    std::string embedEncoding_ { "flac" };
    std::vector<std::uint8_t> embedAudioBytes_;

    std::uint64_t nextSubmitSeq_ = 1;
    std::uint64_t activeSubmitSeq_ = 0;
    double lastRenderedBpm_ = kDefaultBpm;
    double lastRenderedSampleRate_ = kDefaultSampleRate;
    int lastRenderedBars_ = 4;
    double lastWallTimeMs_ = 0.0;
    std::vector<dsp::ExportedVariation> variations_;
    std::vector<std::shared_ptr<const dsp::StereoAudioBuffer>> variationPreviews_;
    int selectedVariationIndex_ = 0;

    std::string statusDetail_ { "Drop a WAV/AIFF/FLAC/MP3 sample here, or click Browse." };
    std::string errorMessage_;
    GlobalSettings settings_;

    // Declared last so its destructor stops and joins the worker thread BEFORE any
    // mutex/state members are destroyed.
    dsp::RenderEngine renderEngine_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RiseItAudioProcessor)
};

} // namespace riseit
