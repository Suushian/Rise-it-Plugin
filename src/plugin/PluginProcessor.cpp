#include "plugin/PluginProcessor.h"

#include "common/Timing.h"
#include "plugin/PluginEditor.h"

#include <cstring>

namespace riseit
{
namespace
{

void writeU32LE(juce::MemoryOutputStream& stream, std::uint32_t value)
{
    stream.writeInt(static_cast<int>(value));
}

bool readU32LE(const std::uint8_t* ptr, std::size_t available, std::size_t& offset, std::uint32_t& out)
{
    if (offset + 4U > available)
        return false;

    out = static_cast<std::uint32_t>(ptr[offset])
        | (static_cast<std::uint32_t>(ptr[offset + 1U]) << 8U)
        | (static_cast<std::uint32_t>(ptr[offset + 2U]) << 16U)
        | (static_cast<std::uint32_t>(ptr[offset + 3U]) << 24U);
    offset += 4U;
    return true;
}

} // namespace

RiseItAudioProcessor::RiseItAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
}

void RiseItAudioProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    if (sampleRate > 0.0)
        activeSampleRate_.store(sampleRate, std::memory_order_relaxed);
}

void RiseItAudioProcessor::releaseResources()
{
}

bool RiseItAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto mainOut = layouts.getMainOutputChannelSet();
    const auto mainIn = layouts.getMainInputChannelSet();

    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    return mainIn == mainOut;
}

void RiseItAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    midiMessages.clear();

    // Clean pass-through on active input channels; silence any extra outputs (AD-14).
    const int totalIn = getTotalNumInputChannels();
    const int totalOut = getTotalNumOutputChannels();
    for (int ch = totalIn; ch < totalOut; ++ch)
        buffer.clear(ch, 0, buffer.getNumSamples());

    // Read AudioPlayHead strictly on the audio thread and publish atomically (FR-11).
    if (auto* playHead = getPlayHead())
    {
        if (const auto pos = playHead->getPosition())
        {
            if (const auto bpm = pos->getBpm())
            {
                hostBpm_.store(clampBpm(*bpm), std::memory_order_relaxed);
                hasHostBpm_.store(true, std::memory_order_relaxed);
            }
            if (const auto sig = pos->getTimeSignature())
            {
                if (sig->numerator > 0 && sig->denominator > 0)
                {
                    hostTimeSigNum_.store(sig->numerator, std::memory_order_relaxed);
                    hostTimeSigDen_.store(sig->denominator, std::memory_order_relaxed);
                }
            }
        }
    }
}

juce::AudioProcessorEditor* RiseItAudioProcessor::createEditor()
{
    return new RiseItAudioProcessorEditor(*this);
}

bool RiseItAudioProcessor::hasEditor() const
{
    return true;
}

const juce::String RiseItAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool RiseItAudioProcessor::acceptsMidi() const
{
    return false;
}

bool RiseItAudioProcessor::producesMidi() const
{
    return false;
}

bool RiseItAudioProcessor::isMidiEffect() const
{
    return false;
}

double RiseItAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

int RiseItAudioProcessor::getNumPrograms()
{
    return 1;
}

int RiseItAudioProcessor::getCurrentProgram()
{
    return 0;
}

void RiseItAudioProcessor::setCurrentProgram(int /*index*/)
{
}

const juce::String RiseItAudioProcessor::getProgramName(int /*index*/)
{
    return "Default";
}

void RiseItAudioProcessor::changeProgramName(int /*index*/, const juce::String& /*newName*/)
{
}

void RiseItAudioProcessor::setSpikeBars(int bars) noexcept
{
    if (bars == 1 || bars == 2 || bars == 4 || bars == 8 || bars == 16)
        spikeBars_.store(bars, std::memory_order_relaxed);
}

void RiseItAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    // Minimal RSIT binary container v1 stub for Phase 0 save/load verification (AD-05, AD-16).
    auto metadataObj = std::make_unique<juce::DynamicObject>();
    metadataObj->setProperty("schemaVersion", static_cast<int>(kStateSchemaVersion));
    metadataObj->setProperty("pluginVersion", juce::String(std::string(kPluginVersion)));
    metadataObj->setProperty("bars", getSpikeBars());
    metadataObj->setProperty("bpm", getHostBpm());

    const juce::var root(metadataObj.release());
    const juce::String jsonText = juce::JSON::toString(root, /*allOnOneLine=*/true);
    const std::size_t jsonByteLen = jsonText.getNumBytesAsUTF8();

    destData.reset();
    juce::MemoryOutputStream out(destData, false);
    out.write(kStateMagic.data(), kStateMagic.size());
    writeU32LE(out, kStateContainerVersion);
    writeU32LE(out, static_cast<std::uint32_t>(jsonByteLen));
    out.write(jsonText.toRawUTF8(), jsonByteLen);
    writeU32LE(out, 0U); // embeddedAudioLength (populated in Phase 2)
}

void RiseItAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes < 16)
        return;

    const auto* bytes = static_cast<const std::uint8_t*>(data);
    const auto totalBytes = static_cast<std::size_t>(sizeInBytes);

    if (std::memcmp(bytes, kStateMagic.data(), kStateMagic.size()) != 0)
        return;

    std::size_t offset = kStateMagic.size();
    std::uint32_t containerVersion = 0;
    std::uint32_t jsonLen = 0;
    if (!readU32LE(bytes, totalBytes, offset, containerVersion))
        return;
    if (containerVersion != kStateContainerVersion)
        return;
    if (!readU32LE(bytes, totalBytes, offset, jsonLen))
        return;
    constexpr std::uint32_t kMaxMetadataBytes = 16U * 1024U * 1024U;
    if (jsonLen == 0U || jsonLen > kMaxMetadataBytes || jsonLen > (totalBytes - offset))
        return;

    const juce::String jsonText = juce::String::fromUTF8(
        reinterpret_cast<const char*>(bytes + offset), static_cast<int>(jsonLen));
    const juce::var parsed = juce::JSON::parse(jsonText);
    if (auto* obj = parsed.getDynamicObject())
    {
        if (obj->hasProperty("bars"))
        {
            const auto barsVar = obj->getProperty("bars");
            if (barsVar.isInt() || barsVar.isInt64() || barsVar.isDouble())
                setSpikeBars(static_cast<int>(barsVar));
        }
    }
}

juce::File RiseItAudioProcessor::getPhase0ExportDirectory()
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile(juce::String(std::string(kPluginName)))
        .getChildFile(juce::String(std::string(kExportFolderName)))
        .getChildFile(juce::String(std::string(kPhase0SpikeSubfolder)));
}

} // namespace riseit

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new riseit::RiseItAudioProcessor();
}
