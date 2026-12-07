#pragma once

#include "common/RiseItConfig.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>

namespace riseit
{

class RiseItAudioProcessor final : public juce::AudioProcessor
{
public:
    RiseItAudioProcessor();
    ~RiseItAudioProcessor() override = default;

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

    // Minimal Phase 0 state value to verify FL Studio 26 save/load round-trip.
    int getSpikeBars() const noexcept { return spikeBars_.load(std::memory_order_relaxed); }
    void setSpikeBars(int bars) noexcept;

    static juce::File getPhase0ExportDirectory();

private:
    std::atomic<double> hostBpm_ { kDefaultBpm };
    std::atomic<bool> hasHostBpm_ { false };
    std::atomic<int> hostTimeSigNum_ { kDefaultBeatsPerBar };
    std::atomic<int> hostTimeSigDen_ { 4 };
    std::atomic<double> activeSampleRate_ { kDefaultSampleRate };
    std::atomic<int> spikeBars_ { 4 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RiseItAudioProcessor)
};

} // namespace riseit
