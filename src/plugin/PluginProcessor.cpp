#include "plugin/PluginProcessor.h"

#include "common/StateContainer.h"
#include "common/Timing.h"
#include "dsp/PresetLibrary.h"
#include "dsp/Safety.h"
#include "plugin/PluginEditor.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace riseit
{
namespace
{

const char* curveTypeToString(dsp::CurveType c) noexcept
{
    switch (c)
    {
        case dsp::CurveType::Linear:      return "linear";
        case dsp::CurveType::SCurve:      return "scurve";
        case dsp::CurveType::Exponential:
        default:                          return "exponential";
    }
}

dsp::CurveType curveTypeFromString(const juce::String& s) noexcept
{
    const auto lower = s.toLowerCase();
    if (lower == "linear") return dsp::CurveType::Linear;
    if (lower == "scurve" || lower == "s-curve") return dsp::CurveType::SCurve;
    return dsp::CurveType::Exponential;
}

const char* delayDivToString(dsp::DelayDivision d) noexcept
{
    switch (d)
    {
        case dsp::DelayDivision::Quarter:      return "quarter";
        case dsp::DelayDivision::Eighth:       return "eighth";
        case dsp::DelayDivision::DottedEighth:
        default:                               return "dotted_eighth";
    }
}

dsp::DelayDivision delayDivFromString(const juce::String& s) noexcept
{
    const auto lower = s.toLowerCase();
    if (lower == "quarter" || lower == "1/4") return dsp::DelayDivision::Quarter;
    if (lower == "eighth" || lower == "1/8")  return dsp::DelayDivision::Eighth;
    return dsp::DelayDivision::DottedEighth;
}

bool readNumericProp(const juce::DynamicObject* obj, const juce::Identifier& key, double& out)
{
    if (obj == nullptr || !obj->hasProperty(key))
        return false;
    const auto v = obj->getProperty(key);
    if (v.isDouble() || v.isInt() || v.isInt64())
    {
        const double d = static_cast<double>(v);
        if (std::isfinite(d))
        {
            out = d;
            return true;
        }
    }
    return false;
}

bool readBoolProp(const juce::DynamicObject* obj, const juce::Identifier& key, bool& out)
{
    if (obj == nullptr || !obj->hasProperty(key))
        return false;
    const auto v = obj->getProperty(key);
    if (v.isBool())
    {
        out = static_cast<bool>(v);
        return true;
    }
    return false;
}

bool readStringProp(const juce::DynamicObject* obj, const juce::Identifier& key, juce::String& out)
{
    if (obj == nullptr || !obj->hasProperty(key))
        return false;
    const auto v = obj->getProperty(key);
    if (v.isString())
    {
        out = v.toString();
        return true;
    }
    return false;
}

int snapAllowedBars(int raw) noexcept
{
    int best = 4;
    int bestDiff = 9999;
    for (int candidate : kAllowedBars)
    {
        const int diff = std::abs(raw - candidate);
        if (diff < bestDiff)
        {
            bestDiff = diff;
            best = candidate;
        }
    }
    return best;
}

// Encodes stereo float32 buffer to 24-bit FLAC (scaled by 1/gainScale for >0 dBFS preservation).
bool encodeStereoFlac24(const dsp::StereoAudioBuffer& source,
                         float gainScale,
                         std::vector<std::uint8_t>& outBytes)
{
    const std::size_t numFrames = source.numFrames();
    if (numFrames == 0U || source.sampleRate <= 0.0)
        return false;

    const float invScale = (gainScale > 1.0f && std::isfinite(gainScale)) ? (1.0f / gainScale) : 1.0f;

    juce::AudioBuffer<float> tmp(2, static_cast<int>(numFrames));
    float* dstL = tmp.getWritePointer(0);
    float* dstR = tmp.getWritePointer(1);
    for (std::size_t i = 0; i < numFrames; ++i)
    {
        dstL[i] = std::clamp(source.left[i] * invScale, -1.0f, 1.0f);
        dstR[i] = std::clamp(source.right[i] * invScale, -1.0f, 1.0f);
    }

    juce::FlacAudioFormat flac;
    juce::MemoryBlock flacBlock;
    std::unique_ptr<juce::OutputStream> stream = std::make_unique<juce::MemoryOutputStream>(flacBlock, false);

    const auto options = juce::AudioFormatWriterOptions {}
                             .withSampleRate(source.sampleRate)
                             .withNumChannels(2)
                             .withBitsPerSample(24)
                             .withQualityOptionIndex(5);

    auto writer = flac.createWriterFor(stream, options);
    if (writer == nullptr)
        return false;

    const bool writeOk = writer->writeFromAudioSampleBuffer(tmp, 0, static_cast<int>(numFrames));
    writer.reset(); // Flush STREAMINFO header before reading flacBlock.
    if (!writeOk || flacBlock.getSize() == 0U)
        return false;

    const auto* raw = static_cast<const std::uint8_t*>(flacBlock.getData());
    outBytes.assign(raw, raw + flacBlock.getSize());
    return true;
}

// Decodes FLAC bytes from RSIT state container and restores float32 headroom via gainScale.
bool decodeStereoFlac(std::span<const std::uint8_t> bytes,
                      float gainScale,
                      dsp::StereoAudioBuffer& outBuffer)
{
    if (bytes.empty())
        return false;

    juce::FlacAudioFormat flac;
    auto* memStream = new juce::MemoryInputStream(bytes.data(), bytes.size(), /*keepInternalCopy=*/false);
    std::unique_ptr<juce::AudioFormatReader> reader(flac.createReaderFor(memStream, true));
    if (reader == nullptr || reader->sampleRate <= 0.0 || reader->lengthInSamples <= 0)
        return false;

    const double durSec = static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
    if (durSec > kMaxSourceDurationSec + 0.5)
        return false;

    const auto numFrames = static_cast<std::size_t>(reader->lengthInSamples);
    const int srcCh = static_cast<int>(reader->numChannels);
    if (srcCh <= 0)
        return false;

    juce::AudioBuffer<float> tmp(std::min(srcCh, 2), static_cast<int>(numFrames));
    if (!reader->read(&tmp, 0, static_cast<int>(numFrames), 0, true, srcCh >= 2))
        return false;

    const float scale = (std::isfinite(gainScale) && gainScale > 0.0f) ? gainScale : 1.0f;
    outBuffer = dsp::StereoAudioBuffer(numFrames, reader->sampleRate);
    const float* srcL = tmp.getReadPointer(0);
    const float* srcR = (tmp.getNumChannels() >= 2) ? tmp.getReadPointer(1) : srcL;

    for (std::size_t i = 0; i < numFrames; ++i)
    {
        outBuffer.left[i] = srcL[i] * scale;
        outBuffer.right[i] = srcR[i] * scale;
    }
    return true;
}

} // namespace

// ==============================================================================
// Path conversion helpers
// ==============================================================================
std::filesystem::path RiseItAudioProcessor::juceFileToStdPath(const juce::File& file)
{
#if JUCE_WINDOWS
    return std::filesystem::path(file.getFullPathName().toWideCharPointer());
#else
    return std::filesystem::path(file.getFullPathName().toRawUTF8());
#endif
}

juce::File RiseItAudioProcessor::stdPathToJuceFile(const std::filesystem::path& path)
{
#if JUCE_WINDOWS
    return juce::File(juce::String(path.c_str()));
#else
    return juce::File(juce::String::fromUTF8(path.string().c_str()));
#endif
}

std::filesystem::path RiseItAudioProcessor::utf8ToStdPath(const std::string& utf8)
{
    if (utf8.empty())
        return {};
    const juce::String jstr = juce::String::fromUTF8(utf8.c_str(), static_cast<int>(utf8.size()));
#if JUCE_WINDOWS
    return std::filesystem::path(jstr.toWideCharPointer());
#else
    return std::filesystem::path(jstr.toRawUTF8());
#endif
}

std::string RiseItAudioProcessor::stdPathToUtf8(const std::filesystem::path& path)
{
    if (path.empty())
        return {};
    const juce::File f = stdPathToJuceFile(path);
    return f.getFullPathName().toStdString();
}

std::filesystem::path RiseItAudioProcessor::getDefaultSettingsPath()
{
    const juce::File f = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                             .getChildFile(juce::String(std::string(kPluginName)))
                             .getChildFile(juce::String(std::string(kSettingsFilename)));
    return juceFileToStdPath(f);
}

std::filesystem::path RiseItAudioProcessor::getDefaultExportDirectory()
{
    const juce::File f = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                             .getChildFile(juce::String(std::string(kPluginName)))
                             .getChildFile(juce::String(std::string(kExportFolderName)));
    return juceFileToStdPath(f);
}

std::filesystem::path RiseItAudioProcessor::getDefaultPresetsDirectory()
{
    const juce::File f = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                             .getChildFile(juce::String(std::string(kPluginName)))
                             .getChildFile(juce::String(std::string(kPresetsFolderName)));
    return juceFileToStdPath(f);
}

std::vector<juce::File> RiseItAudioProcessor::listUserPresetFiles()
{
    std::vector<juce::File> out;
    const juce::File dir = stdPathToJuceFile(getDefaultPresetsDirectory());
    if (!dir.isDirectory())
        return out;

    juce::Array<juce::File> found = dir.findChildFiles(juce::File::findFiles, false, "*.json");
    found.sort();
    out.reserve(static_cast<std::size_t>(found.size()));
    for (const auto& f : found)
        out.push_back(f);
    return out;
}

// ==============================================================================
// Lifecycle
// ==============================================================================
RiseItAudioProcessor::RiseItAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      settingsManager_(getDefaultSettingsPath(), getDefaultExportDirectory())
{
    settings_ = settingsManager_.load();
    exportSampleRateAtomic_.store(settings_.exportSampleRate, std::memory_order_relaxed);
    params_.bars = 4;
    params_.bpm = kDefaultBpm;
    params_.batchCount = 1;
    params_.seed = 1;
    const auto& presets = dsp::getFactoryPresets();
    if (!presets.empty())
        dsp::applyPresetToParams(presets[0], params_);
    presetModified_ = false;
}

RiseItAudioProcessor::~RiseItAudioProcessor()
{
    previewPlayer_.stop();
    renderEngine_.cancelAll();
    renderEngine_.waitForIdle();
}

void RiseItAudioProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    if (sampleRate > 0.0)
        activeSampleRate_.store(sampleRate, std::memory_order_relaxed);
}

void RiseItAudioProcessor::releaseResources()
{
    previewPlayer_.stop();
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

    // Clean pass-through on active input channels; clear any extra outputs (AD-14).
    const int totalIn = getTotalNumInputChannels();
    const int totalOut = getTotalNumOutputChannels();
    const int numSamples = buffer.getNumSamples();
    for (int ch = totalIn; ch < totalOut; ++ch)
        buffer.clear(ch, 0, numSamples);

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

    // Lock-free preview mix on top of pass-through bus (zero allocations / zero locks).
    if (numSamples > 0 && totalOut >= 1)
    {
        float* left = buffer.getWritePointer(0);
        float* right = (totalOut >= 2) ? buffer.getWritePointer(1) : nullptr;
        previewPlayer_.processAndMix(left,
                                     right,
                                     static_cast<std::size_t>(numSamples),
                                     activeSampleRate_.load(std::memory_order_relaxed));
    }
}

juce::AudioProcessorEditor* RiseItAudioProcessor::createEditor()
{
    return new RiseItAudioProcessorEditor(*this);
}

bool RiseItAudioProcessor::hasEditor() const { return true; }
const juce::String RiseItAudioProcessor::getName() const { return JucePlugin_Name; }
bool RiseItAudioProcessor::acceptsMidi() const { return false; }
bool RiseItAudioProcessor::producesMidi() const { return false; }
bool RiseItAudioProcessor::isMidiEffect() const { return false; }
double RiseItAudioProcessor::getTailLengthSeconds() const { return 0.0; }
int RiseItAudioProcessor::getNumPrograms() { return 1; }
int RiseItAudioProcessor::getCurrentProgram() { return 0; }
void RiseItAudioProcessor::setCurrentProgram(int /*index*/) {}
const juce::String RiseItAudioProcessor::getProgramName(int /*index*/) { return "Default"; }
void RiseItAudioProcessor::changeProgramName(int /*index*/, const juce::String& /*newName*/) {}

// ==============================================================================
// Public Message-Thread State & Workflow API
// ==============================================================================
double RiseItAudioProcessor::getEffectiveBpm() const noexcept
{
    if (syncToHostBpmAtomic_.load(std::memory_order_relaxed)
        && hasHostBpm_.load(std::memory_order_relaxed))
    {
        return clampBpm(hostBpm_.load(std::memory_order_relaxed));
    }
    return clampBpm(manualBpmAtomic_.load(std::memory_order_relaxed));
}

double RiseItAudioProcessor::getEffectiveExportSampleRate() const noexcept
{
    const int overrideSr = exportSampleRateAtomic_.load(std::memory_order_relaxed);
    if (overrideSr == 44100 || overrideSr == 48000)
        return static_cast<double>(overrideSr);

    const double hostSr = activeSampleRate_.load(std::memory_order_relaxed);
    return (hostSr >= 8000.0 && hostSr <= 192000.0) ? hostSr : kDefaultSampleRate;
}

UiStateSnapshot RiseItAudioProcessor::getUiSnapshot() const
{
    std::lock_guard<std::mutex> lock(stateMutex_);
    UiStateSnapshot snap;
    snap.state = workflowState_;
    snap.params = params_;
    snap.presetModified = presetModified_;
    snap.syncToHostBpm = syncToHostBpm_;
    snap.manualBpm = manualBpm_;
    snap.hasSource = (sourceAudio_ != nullptr && !sourceAudio_->empty());
    snap.sourceMeta = sourceMeta_;
    snap.sourceAudio = sourceAudio_;
    snap.lastRenderedBpm = lastRenderedBpm_;
    snap.lastRenderedSampleRate = lastRenderedSampleRate_;
    snap.lastRenderedBars = lastRenderedBars_;
    snap.lastWallTimeMs = lastWallTimeMs_;
    snap.variations = variations_;
    snap.selectedVariationIndex = selectedVariationIndex_;
    snap.statusDetail = statusDetail_;
    snap.errorMessage = errorMessage_;
    snap.embeddedEncoding = embedEncoding_;
    snap.embeddedBytes = embedAudioBytes_.size();
    snap.settings = settings_;
    if (!settings_.exportDirectory.empty())
        snap.resolvedExportDir = utf8ToStdPath(settings_.exportDirectory);
    else
        snap.resolvedExportDir = settingsManager_.defaultExportDirectory();
    return snap;
}

bool RiseItAudioProcessor::loadSourceFile(const juce::File& file)
{
    previewPlayer_.stop();
    renderEngine_.cancelAll();

    if (!file.existsAsFile())
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        workflowState_ = WorkflowState::Error;
        errorMessage_ = "Selected file does not exist: " + file.getFileName().toStdString();
        statusDetail_ = errorMessage_;
        stateRevision_.fetch_add(1U, std::memory_order_release);
        return false;
    }

    const auto fileSize = static_cast<std::uint64_t>(std::max<juce::int64>(0, file.getSize()));
    if (fileSize > kMaxSourceFileBytes)
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        workflowState_ = WorkflowState::Error;
        errorMessage_ = "File exceeds the 50 MB size limit.";
        statusDetail_ = errorMessage_;
        stateRevision_.fetch_add(1U, std::memory_order_release);
        return false;
    }

    const juce::String ext = file.getFileExtension().toLowerCase();
    dsp::SourceLoadResult loadRes;

    // Prefer pure-C++20 SourceManager for WAV/AIFF (preserves unclipped >0 dBFS float32).
    if (ext == ".wav" || ext == ".aif" || ext == ".aiff")
        loadRes = sourceManager_.loadFile(juceFileToStdPath(file));

    // Fallback to JUCE AudioFormatManager for FLAC, MP3, or uncommon WAV variants.
    if (!loadRes.ok && (ext == ".flac" || ext == ".mp3" || ext == ".wav" || ext == ".aif" || ext == ".aiff"))
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader(fm.createReaderFor(file));
        if (reader != nullptr && reader->sampleRate > 0.0 && reader->lengthInSamples > 0)
        {
            const double durSec = static_cast<double>(reader->lengthInSamples) / reader->sampleRate;
            if (durSec > kMaxSourceDurationSec)
            {
                loadRes.ok = false;
                loadRes.error = "Audio duration exceeds the 60-second limit.";
            }
            else
            {
                const auto numFrames = static_cast<std::size_t>(reader->lengthInSamples);
                const int srcCh = static_cast<int>(reader->numChannels);
                juce::AudioBuffer<float> tmp(std::min(std::max(srcCh, 1), 2), static_cast<int>(numFrames));
                if (reader->read(&tmp, 0, static_cast<int>(numFrames), 0, true, srcCh >= 2))
                {
                    dsp::StereoAudioBuffer planar(numFrames, reader->sampleRate);
                    const float* sL = tmp.getReadPointer(0);
                    const float* sR = (tmp.getNumChannels() >= 2) ? tmp.getReadPointer(1) : sL;
                    std::copy_n(sL, numFrames, planar.left.begin());
                    std::copy_n(sR, numFrames, planar.right.begin());

                    loadRes = sourceManager_.loadFromBuffer(
                        std::move(planar),
                        file.getFileName().toStdString(),
                        srcCh,
                        static_cast<int>(reader->bitsPerSample),
                        reader->usesFloatingPointData,
                        fileSize);
                    if (loadRes.ok)
                        loadRes.metadata.format = ext.substring(1).toUpperCase().toStdString();
                }
                else
                {
                    loadRes.error = "Could not decode audio samples from file.";
                }
            }
        }
        else if (loadRes.error.empty())
        {
            loadRes.error = "Unsupported or corrupted audio file: " + file.getFileName().toStdString();
        }
    }

    if (!loadRes.ok || !loadRes.audio)
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        workflowState_ = WorkflowState::Error;
        errorMessage_ = loadRes.error.empty()
                            ? "Could not load sample file."
                            : loadRes.error;
        statusDetail_ = errorMessage_;
        stateRevision_.fetch_add(1U, std::memory_order_release);
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        activeSubmitSeq_ = 0;
        sourceAudio_ = std::move(loadRes.audio);
        sourceMeta_ = std::move(loadRes.metadata);
        sourceMeta_.filename = file.getFileName().toStdString();
        sourceMeta_.gainScale = computeEmbedGainScale(sourceMeta_.peakLinear);

        params_.regionStartSec = 0.0;
        params_.regionEndSec = sourceMeta_.durationSec;

        variations_.clear();
        variationPreviews_.clear();
        selectedVariationIndex_ = 0;

        embedAudioBytes_.clear();
        embedCacheDirty_ = true;

        workflowState_ = WorkflowState::Loaded;
        errorMessage_.clear();
        statusDetail_ = "Sample loaded. Adjust controls and click Render.";
        renderProgress_.store(0.0, std::memory_order_relaxed);
    }

    stateRevision_.fetch_add(1U, std::memory_order_release);
    updateHostDisplay();
    return true;
}

void RiseItAudioProcessor::clearSource()
{
    previewPlayer_.stop();
    renderEngine_.cancelAll();

    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        activeSubmitSeq_ = 0;
        sourceAudio_.reset();
        sourceMeta_ = {};
        variations_.clear();
        variationPreviews_.clear();
        selectedVariationIndex_ = 0;
        embedAudioBytes_.clear();
        embedCacheDirty_ = false;
        params_.regionStartSec = 0.0;
        params_.regionEndSec = -1.0;
        workflowState_ = WorkflowState::Empty;
        errorMessage_.clear();
        statusDetail_ = "Drop a WAV/AIFF/FLAC/MP3 sample here, or click Browse.";
        renderProgress_.store(0.0, std::memory_order_relaxed);
    }

    stateRevision_.fetch_add(1U, std::memory_order_release);
    updateHostDisplay();
}

void RiseItAudioProcessor::markStaleLocked(const std::string& reason)
{
    if (workflowState_ == WorkflowState::Rendering)
    {
        activeSubmitSeq_ = 0;
        renderEngine_.cancelAll();
        renderProgress_.store(0.0, std::memory_order_relaxed);
        workflowState_ = variations_.empty() ? WorkflowState::Loaded : WorkflowState::Stale;
        statusDetail_ = (workflowState_ == WorkflowState::Stale)
                            ? reason
                            : "Render canceled after parameter change. Click Render.";
    }
    else if (workflowState_ == WorkflowState::Ready)
    {
        // Per AD-12: output becomes Stale immediately and Drag MUST be disabled.
        workflowState_ = WorkflowState::Stale;
        statusDetail_ = reason;
    }
    else if (workflowState_ == WorkflowState::Stale)
    {
        statusDetail_ = reason;
    }
    else if (workflowState_ == WorkflowState::Error && sourceAudio_ != nullptr)
    {
        workflowState_ = WorkflowState::Loaded;
        errorMessage_.clear();
        statusDetail_ = "Sample loaded. Click Render.";
    }
}

void RiseItAudioProcessor::mutateParams(const std::function<void(dsp::RenderParams&)>& fn,
                                        const std::string& staleReason,
                                        bool markPresetModified)
{
    if (!fn)
        return;

    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        fn(params_);
        params_ = params_.sanitized();
        if (markPresetModified)
            presetModified_ = true;
        if (sourceAudio_ != nullptr)
        {
            const double dur = sourceAudio_->durationSec();
            params_.regionStartSec = std::clamp(params_.regionStartSec, 0.0, std::max(0.0, dur - 0.02));
            if (params_.regionEndSec < 0.0 || params_.regionEndSec > dur)
                params_.regionEndSec = dur;
            if (params_.regionEndSec <= params_.regionStartSec + 0.01)
                params_.regionEndSec = std::min(dur, params_.regionStartSec + 0.05);
        }
        markStaleLocked(staleReason);
    }

    stateRevision_.fetch_add(1U, std::memory_order_release);
}

bool RiseItAudioProcessor::applyFactoryPreset(int index)
{
    const auto& presets = dsp::getFactoryPresets();
    if (index < 0 || static_cast<std::size_t>(index) >= presets.size())
        return false;

    const auto& chosen = presets[static_cast<std::size_t>(index)];
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        dsp::applyPresetToParams(chosen, params_);
        presetModified_ = false;
        markStaleLocked("Preset '" + chosen.name + "' loaded. Re-render required.");
    }

    stateRevision_.fetch_add(1U, std::memory_order_release);
    updateHostDisplay();
    return true;
}

bool RiseItAudioProcessor::saveUserPreset(const juce::File& file, std::string& errorOut)
{
    const juce::File target = file.hasFileExtension(".json") ? file : file.withFileExtension(".json");
    const std::string presetName = target.getFileNameWithoutExtension().toStdString();

    dsp::RenderParams snapshot;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        snapshot = params_.sanitized();
    }

    const auto res = dsp::saveUserPresetFile(juceFileToStdPath(target), snapshot, presetName);
    if (!res.ok)
    {
        errorOut = res.error;
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (!presetName.empty())
            params_.presetName = presetName;
        presetModified_ = false;
        statusDetail_ = "Saved preset '" + params_.presetName + "'.";
    }

    stateRevision_.fetch_add(1U, std::memory_order_release);
    return true;
}

bool RiseItAudioProcessor::loadUserPreset(const juce::File& file, std::string& errorOut)
{
    dsp::RenderParams working;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        working = params_;
    }

    std::string loadedName;
    const auto res = dsp::loadUserPresetFile(juceFileToStdPath(file), working, &loadedName);
    if (!res.ok)
    {
        errorOut = res.error;
        std::lock_guard<std::mutex> lock(stateMutex_);
        statusDetail_ = errorOut;
        stateRevision_.fetch_add(1U, std::memory_order_release);
        return false;
    }

    if (loadedName.empty())
        loadedName = file.getFileNameWithoutExtension().toStdString();
    working.presetName = loadedName.empty() ? "User Preset" : loadedName;

    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        params_ = working.sanitized();
        presetModified_ = false;
        markStaleLocked("Preset '" + params_.presetName + "' loaded. Re-render required.");
    }

    stateRevision_.fetch_add(1U, std::memory_order_release);
    updateHostDisplay();
    return true;
}

void RiseItAudioProcessor::setRegion(double startSec, double endSec)
{
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (sourceAudio_ == nullptr || sourceAudio_->empty())
            return;

        const double dur = sourceAudio_->durationSec();
        constexpr double kMinSpan = 0.05;
        double s = std::clamp(std::isfinite(startSec) ? startSec : 0.0, 0.0, dur);
        double e = std::clamp(std::isfinite(endSec) ? endSec : dur, 0.0, dur);
        if (e < s)
            std::swap(s, e);
        if (dur > kMinSpan && (e - s) < kMinSpan)
        {
            if (s + kMinSpan <= dur)
                e = s + kMinSpan;
            else
                s = std::max(0.0, e - kMinSpan);
        }

        if (std::abs(s - params_.regionStartSec) < 1e-4 && std::abs(e - params_.regionEndSec) < 1e-4)
            return;

        params_.regionStartSec = s;
        params_.regionEndSec = e;
        markStaleLocked("Source region changed. Re-render required.");
    }

    stateRevision_.fetch_add(1U, std::memory_order_release);
}

void RiseItAudioProcessor::setSyncToHostBpm(bool sync)
{
    syncToHostBpmAtomic_.store(sync, std::memory_order_relaxed);
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (syncToHostBpm_ != sync)
        {
            syncToHostBpm_ = sync;
            changed = true;
            const double effBpm = getEffectiveBpm();
            if (workflowState_ == WorkflowState::Ready && std::abs(effBpm - lastRenderedBpm_) >= 0.05)
                markStaleLocked("BPM changed. Click Render to update output.");
        }
    }
    if (changed)
        stateRevision_.fetch_add(1U, std::memory_order_release);
}

void RiseItAudioProcessor::setManualBpm(double bpm)
{
    const double safe = clampBpm(bpm);
    manualBpmAtomic_.store(safe, std::memory_order_relaxed);
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (std::abs(manualBpm_ - safe) >= 0.01)
        {
            manualBpm_ = safe;
            changed = true;
            if (!syncToHostBpm_ || !hasHostBpm_.load(std::memory_order_relaxed))
                markStaleLocked("BPM changed. Click Render to update output.");
        }
    }
    if (changed)
        stateRevision_.fetch_add(1U, std::memory_order_release);
}

void RiseItAudioProcessor::checkHostBpmDrift()
{
    if (!syncToHostBpmAtomic_.load(std::memory_order_relaxed))
        return;

    const double effBpm = getEffectiveBpm();
    const double effSr = getEffectiveExportSampleRate();
    bool transitioned = false;

    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (workflowState_ == WorkflowState::Ready)
        {
            if (std::abs(effBpm - lastRenderedBpm_) >= 0.05)
            {
                markStaleLocked("BPM changed. Click Render to update output.");
                transitioned = true;
            }
            else if (std::abs(effSr - lastRenderedSampleRate_) >= 1.0)
            {
                markStaleLocked("Sample rate changed. Click Render to update output.");
                transitioned = true;
            }
        }
    }

    if (transitioned)
        stateRevision_.fetch_add(1U, std::memory_order_release);
}

void RiseItAudioProcessor::startRender()
{
    previewPlayer_.stop();

    std::shared_ptr<const dsp::StereoAudioBuffer> srcCopy;
    dsp::RenderParams snapshot;
    std::filesystem::path exportDir;

    std::uint64_t submitSeq = 0;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (sourceAudio_ == nullptr || sourceAudio_->empty())
            return;

        srcCopy = sourceAudio_;
        snapshot = params_.sanitized();
        snapshot.bpm = getEffectiveBpm();
        snapshot.beatsPerBar = std::clamp(hostTimeSigNum_.load(std::memory_order_relaxed), 1, 16);
        snapshot.outputSampleRate = getEffectiveExportSampleRate();
        params_.bpm = snapshot.bpm;
        params_.beatsPerBar = snapshot.beatsPerBar;
        params_.outputSampleRate = snapshot.outputSampleRate;

        exportDir = settings_.exportDirectory.empty()
                        ? settingsManager_.defaultExportDirectory()
                        : utf8ToStdPath(settings_.exportDirectory);

        submitSeq = nextSubmitSeq_++;
        activeSubmitSeq_ = submitSeq;
        workflowState_ = WorkflowState::Rendering;
        errorMessage_.clear();
        statusDetail_ = "Rendering offline...";
        renderProgress_.store(0.01, std::memory_order_relaxed);
    }

    renderEngine_.submit(
        std::move(srcCopy),
        snapshot,
        std::move(exportDir),
        [this, submitSeq](std::uint64_t /*jobId*/, double progress)
        {
            std::lock_guard<std::mutex> lock(stateMutex_);
            if (submitSeq == activeSubmitSeq_ && workflowState_ == WorkflowState::Rendering)
                renderProgress_.store(progress, std::memory_order_relaxed);
        },
        [this, submitSeq](dsp::RenderJobResult result)
        {
            handleRenderFinished(submitSeq, std::move(result));
        });

    stateRevision_.fetch_add(1U, std::memory_order_release);
}

void RiseItAudioProcessor::cancelRender()
{
    renderEngine_.cancelAll();
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (workflowState_ != WorkflowState::Rendering)
            return;
        activeSubmitSeq_ = 0;
        renderProgress_.store(0.0, std::memory_order_relaxed);
        if (!variations_.empty())
        {
            workflowState_ = WorkflowState::Stale;
            statusDetail_ = "Render canceled. Previous output is stale.";
        }
        else if (sourceAudio_ != nullptr)
        {
            workflowState_ = WorkflowState::Loaded;
            statusDetail_ = "Render canceled. Click Render to generate WAV.";
        }
        else
        {
            workflowState_ = WorkflowState::Empty;
            statusDetail_ = "Drop a WAV/AIFF/FLAC/MP3 sample here, or click Browse.";
        }
    }
    stateRevision_.fetch_add(1U, std::memory_order_release);
}

void RiseItAudioProcessor::handleRenderFinished(std::uint64_t submitSeq, dsp::RenderJobResult result)
{
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        // Ignore superseded or already-canceled jobs (02-architecture.md).
        if (result.canceled || submitSeq != activeSubmitSeq_)
            return;
        if (workflowState_ != WorkflowState::Rendering)
            return;

        activeSubmitSeq_ = 0;
        if (result.ok && !result.variations.empty())
        {
            variations_ = std::move(result.variations);
            variationPreviews_.assign(variations_.size(), nullptr);
            if (result.primaryPreview != nullptr)
                variationPreviews_[0] = std::move(result.primaryPreview);
            selectedVariationIndex_ = 0;
            lastRenderedBpm_ = params_.bpm;
            lastRenderedSampleRate_ = params_.outputSampleRate;
            lastRenderedBars_ = params_.bars;
            lastWallTimeMs_ = result.totalWallTimeMs;
            workflowState_ = WorkflowState::Ready;
            errorMessage_.clear();
            statusDetail_ = "WAV ready. Drag it to the Playlist.";
            renderProgress_.store(1.0, std::memory_order_relaxed);
        }
        else
        {
            workflowState_ = WorkflowState::Error;
            errorMessage_ = result.error.empty()
                                ? "Could not write output file. Check your Export folder path."
                                : result.error;
            statusDetail_ = errorMessage_;
            renderProgress_.store(0.0, std::memory_order_relaxed);
        }
    }

    stateRevision_.fetch_add(1U, std::memory_order_release);
}

void RiseItAudioProcessor::setSelectedVariation(int index)
{
    bool changed = false;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (!variations_.empty())
        {
            const int clamped = std::clamp(index, 0, static_cast<int>(variations_.size()) - 1);
            if (selectedVariationIndex_ != clamped)
            {
                selectedVariationIndex_ = clamped;
                changed = true;
            }
        }
    }
    if (changed)
    {
        previewPlayer_.stop();
        stateRevision_.fetch_add(1U, std::memory_order_release);
    }
}

std::shared_ptr<const dsp::StereoAudioBuffer> RiseItAudioProcessor::getVariationPreviewBuffer(int index)
{
    std::filesystem::path wavPath;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        if (index < 0 || static_cast<std::size_t>(index) >= variations_.size())
            return nullptr;
        if (static_cast<std::size_t>(index) < variationPreviews_.size()
            && variationPreviews_[static_cast<std::size_t>(index)] != nullptr)
        {
            return variationPreviews_[static_cast<std::size_t>(index)];
        }
        wavPath = variations_[static_cast<std::size_t>(index)].filePath;
    }

    if (wavPath.empty())
        return nullptr;

    // Decode on demand outside lock (limit generous for 16-bar @ 70 BPM + 4s tail).
    dsp::SourceLimits previewLimits;
    previewLimits.maxDurationSec = 120.0;
    previewLimits.maxFileBytes = 200ULL * 1024ULL * 1024ULL;
    const auto decoded = sourceManager_.loadFile(wavPath, previewLimits);
    if (!decoded.ok || !decoded.audio)
        return nullptr;

    std::lock_guard<std::mutex> lock(stateMutex_);
    if (static_cast<std::size_t>(index) < variationPreviews_.size())
        variationPreviews_[static_cast<std::size_t>(index)] = decoded.audio;
    return decoded.audio;
}

void RiseItAudioProcessor::togglePreview(bool forceRawSource)
{
    if (previewPlayer_.isPlaying())
    {
        previewPlayer_.stop();
        return;
    }

    WorkflowState st = WorkflowState::Empty;
    std::shared_ptr<const dsp::StereoAudioBuffer> src;
    double regionStart = 0.0;
    double regionEnd = -1.0;
    int varIdx = 0;

    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        st = workflowState_;
        src = sourceAudio_;
        regionStart = params_.regionStartSec;
        regionEnd = params_.regionEndSec;
        varIdx = selectedVariationIndex_;
    }

    if (st == WorkflowState::Empty || st == WorkflowState::Rendering)
        return;

    // Per FR-23 / 04-ux-spec.md:
    // - Ready (unless forceRawSource): play rendered output variation.
    // - Loaded / Stale / Error (with source): play selected region of raw source.
    if (st == WorkflowState::Ready && !forceRawSource)
    {
        if (auto rendered = getVariationPreviewBuffer(varIdx))
        {
            previewPlayer_.start(std::move(rendered), dsp::PreviewKind::RenderedOutput, 0.0, -1.0, 1.0f);
            return;
        }
    }

    if (src != nullptr && !src->empty())
    {
        // Attenuate >0 dBFS float32 raw source gently during preview so ears/bus stay safe.
        const float peak = src->maxAbsPeak();
        const float safeGain = (peak > 0.891f) ? (0.891f / peak) : 1.0f;
        previewPlayer_.start(std::move(src), dsp::PreviewKind::RawSource, regionStart, regionEnd, safeGain);
    }
}

void RiseItAudioProcessor::stopPreview()
{
    previewPlayer_.stop();
}

bool RiseItAudioProcessor::updateGlobalSettings(const GlobalSettings& updated, std::string& errorOut)
{
    const GlobalSettings clean = SettingsManager::sanitize(updated);
    const auto saveRes = settingsManager_.save(clean);
    if (!saveRes.ok)
    {
        errorOut = saveRes.error;
        return false;
    }

    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        const int prevSr = settings_.exportSampleRate;
        settings_ = clean;
        exportSampleRateAtomic_.store(clean.exportSampleRate, std::memory_order_relaxed);
        if (prevSr != clean.exportSampleRate && workflowState_ == WorkflowState::Ready)
            markStaleLocked("Export sample rate changed. Click Render to update output.");
    }

    stateRevision_.fetch_add(1U, std::memory_order_release);
    return true;
}

void RiseItAudioProcessor::resetExportDirectoryToDefault()
{
    GlobalSettings copy;
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        copy = settings_;
    }
    copy.exportDirectory.clear();
    std::string ignored;
    updateGlobalSettings(copy, ignored);
}

// ==============================================================================
// RSIT v1 Binary State Serialization (AD-05, 02-architecture.md)
// ==============================================================================
void RiseItAudioProcessor::encodeEmbeddedAudioCacheLocked()
{
    if (!embedCacheDirty_)
        return;

    embedAudioBytes_.clear();
    embedEncoding_ = "flac";

    if (sourceAudio_ == nullptr || sourceAudio_->empty())
    {
        embedCacheDirty_ = false;
        return;
    }

    const float scale = computeEmbedGainScale(sourceAudio_->maxAbsPeak());
    sourceMeta_.gainScale = scale;

    if (encodeStereoFlac24(*sourceAudio_, scale, embedAudioBytes_))
    {
        embedEncoding_ = "flac";
        embedCacheDirty_ = false;
        return;
    }

    // Fallback: uncompressed 24-bit WAV scaled by 1/gainScale (02-architecture.md).
    dsp::StereoAudioBuffer scaled = *sourceAudio_;
    if (scale > 1.0f)
    {
        const float inv = 1.0f / scale;
        for (std::size_t i = 0; i < scaled.numFrames(); ++i)
        {
            scaled.left[i] = std::clamp(scaled.left[i] * inv, -1.0f, 1.0f);
            scaled.right[i] = std::clamp(scaled.right[i] * inv, -1.0f, 1.0f);
        }
    }
    embedAudioBytes_ = dsp::encodeStereoWav24Dithered(scaled, /*enableDither=*/false, 0U);
    embedEncoding_ = "wav";
    embedCacheDirty_ = false;
}

void RiseItAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    std::lock_guard<std::mutex> lock(stateMutex_);
    encodeEmbeddedAudioCacheLocked();

    auto root = std::make_unique<juce::DynamicObject>();
    root->setProperty("schemaVersion", static_cast<int>(kStateSchemaVersion));
    root->setProperty("pluginVersion", juce::String(std::string(kPluginVersion)));
    root->setProperty("presetName", juce::String::fromUTF8(params_.presetName.c_str()));
    root->setProperty("bpm", manualBpm_);
    root->setProperty("syncToHostBpm", syncToHostBpm_);

    auto tsObj = std::make_unique<juce::DynamicObject>();
    tsObj->setProperty("numerator", hostTimeSigNum_.load(std::memory_order_relaxed));
    tsObj->setProperty("denominator", hostTimeSigDen_.load(std::memory_order_relaxed));
    root->setProperty("timeSignature", juce::var(tsObj.release()));

    root->setProperty("bars", params_.bars);
    root->setProperty("mode", params_.mode == dsp::RiserMode::Tape ? "tape" : "stretch");
    root->setProperty("endBehavior", params_.endBehavior == EndBehavior::Ring ? "ring" : "cut");
    root->setProperty("tailSec", params_.tailSec);
    root->setProperty("seed", static_cast<juce::int64>(params_.seed));
    root->setProperty("batchCount", params_.batchCount);

    auto advObj = std::make_unique<juce::DynamicObject>();
    advObj->setProperty("sliceSec", params_.sliceSec);
    advObj->setProperty("skipLeadingSilence", params_.skipLeadingSilence);
    advObj->setProperty("revTone", params_.revTone);
    advObj->setProperty("revShimmer", params_.revShimmer);
    advObj->setProperty("revDensity", params_.revDensity);
    advObj->setProperty("curve", curveTypeToString(params_.curve));
    advObj->setProperty("curveBend", params_.curveBend);
    advObj->setProperty("stutterMaxRate", static_cast<int>(params_.stutterMaxRate));
    advObj->setProperty("stutterSource", params_.stutterSource == dsp::StutterSource::Frozen ? "frozen" : "moving");
    advObj->setProperty("stutterFrozenPos", params_.stutterFrozenPos);
    advObj->setProperty("stutterCrossfadeMs", params_.stutterCrossfadeMs);
    advObj->setProperty("hpEnabled", params_.hpEnabled);
    advObj->setProperty("hpStartHz", params_.hpStartHz);
    advObj->setProperty("hpEndHz", params_.hpEndHz);
    advObj->setProperty("lpEnabled", params_.lpEnabled);
    advObj->setProperty("lpStartHz", params_.lpStartHz);
    advObj->setProperty("lpEndHz", params_.lpEndHz);
    advObj->setProperty("resonance", params_.resonance);
    advObj->setProperty("noiseType", params_.noiseType == dsp::NoiseType::Pink ? "pink" : "white");
    advObj->setProperty("noiseAmount", params_.noiseAmount);
    advObj->setProperty("spaceMixBalance", params_.spaceMixBalance);
    advObj->setProperty("reverbDecay", params_.reverbDecay);
    advObj->setProperty("delayDivision", delayDivToString(params_.delayDivision));
    advObj->setProperty("delayFeedback", params_.delayFeedback);
    advObj->setProperty("widthStart", params_.widthStart);
    advObj->setProperty("widthEnd", params_.widthEnd);
    advObj->setProperty("lowEndMonoSafety", params_.lowEndMonoSafety);
    advObj->setProperty("lowEndMonoHz", params_.lowEndMonoHz);
    advObj->setProperty("ampStartGain", params_.ampStartGain);
    advObj->setProperty("ampEndGain", params_.ampEndGain);
    advObj->setProperty("loopCrossfadeMs", params_.loopCrossfadeMs);
    advObj->setProperty("edgeFadeMs", params_.edgeFadeMs);
    advObj->setProperty("enableDcRemoval", params_.enableDcRemoval);
    advObj->setProperty("enableDither", params_.enableDither);

    auto paramsObj = std::make_unique<juce::DynamicObject>();
    paramsObj->setProperty("intensity", params_.intensity);
    paramsObj->setProperty("pitchStart", params_.pitchStartSemitones);
    paramsObj->setProperty("pitch", params_.pitchEndSemitones);
    paramsObj->setProperty("stutter", params_.stutterAmount);
    paramsObj->setProperty("filter", params_.filterAmount);
    paramsObj->setProperty("space", params_.spaceAmount);
    paramsObj->setProperty("width", params_.widthAmount);
    paramsObj->setProperty("noiseEnabled", params_.noiseEnabled);
    paramsObj->setProperty("level", params_.level);
    paramsObj->setProperty("presetModified", presetModified_);
    paramsObj->setProperty("advanced", juce::var(advObj.release()));
    root->setProperty("params", juce::var(paramsObj.release()));

    auto regionObj = std::make_unique<juce::DynamicObject>();
    regionObj->setProperty("startSec", params_.regionStartSec);
    regionObj->setProperty("endSec", params_.regionEndSec);
    root->setProperty("region", juce::var(regionObj.release()));

    if (sourceAudio_ != nullptr && !sourceAudio_->empty() && !embedAudioBytes_.empty())
    {
        auto srcObj = std::make_unique<juce::DynamicObject>();
        srcObj->setProperty("filename", juce::String::fromUTF8(sourceMeta_.filename.c_str()));
        srcObj->setProperty("format", juce::String::fromUTF8(sourceMeta_.format.c_str()));
        srcObj->setProperty("encoding", juce::String(embedEncoding_));
        srcObj->setProperty("sampleRate", sourceAudio_->sampleRate);
        srcObj->setProperty("channels", sourceMeta_.originalChannels > 0 ? sourceMeta_.originalChannels : 2);
        srcObj->setProperty("originalBitDepth", sourceMeta_.originalBitDepth > 0 ? sourceMeta_.originalBitDepth : 24);
        srcObj->setProperty("isFloatingPoint", sourceMeta_.isFloatingPoint);
        srcObj->setProperty("numSamples", static_cast<juce::int64>(sourceAudio_->numFrames()));
        srcObj->setProperty("gainScale", static_cast<double>(sourceMeta_.gainScale));
        root->setProperty("source", juce::var(srcObj.release()));
    }

    auto expObj = std::make_unique<juce::DynamicObject>();
    expObj->setProperty("sampleRate", static_cast<int>(std::llround(getEffectiveExportSampleRate())));
    expObj->setProperty("bitDepth", kExportBitDepth);
    root->setProperty("export", juce::var(expObj.release()));

    const juce::var rootVar(root.release());
    const juce::String jsonText = juce::JSON::toString(rootVar, /*allOnOneLine=*/true);
    const std::string_view jsonView(jsonText.toRawUTF8(), jsonText.getNumBytesAsUTF8());

    const auto packed = packStateContainer(jsonView, embedAudioBytes_);
    destData.reset();
    if (!packed.empty())
        destData.append(packed.data(), packed.size());
}

void RiseItAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    if (data == nullptr || sizeInBytes <= 0)
        return;

    const std::span<const std::uint8_t> rawBytes(
        static_cast<const std::uint8_t*>(data),
        static_cast<std::size_t>(sizeInBytes));

    const auto unpacked = unpackStateContainer(rawBytes);
    if (!unpacked.ok)
        return;

    const juce::String jsonText = juce::String::fromUTF8(
        unpacked.data.metadataJson.data(),
        static_cast<int>(unpacked.data.metadataJson.size()));
    const juce::var parsed = juce::JSON::parse(jsonText);
    auto* root = parsed.getDynamicObject();
    if (root == nullptr)
        return;

    previewPlayer_.stop();
    renderEngine_.cancelAll();

    dsp::RenderParams restored;
    bool restoredSync = true;
    double restoredBpm = kDefaultBpm;

    double num = 0.0;
    bool flag = false;
    juce::String str;

    if (readStringProp(root, "presetName", str))
        restored.presetName = str.toStdString();
    if (readNumericProp(root, "bpm", num))
        restoredBpm = clampBpm(num);
    if (readBoolProp(root, "syncToHostBpm", flag))
        restoredSync = flag;
    if (readNumericProp(root, "bars", num))
        restored.bars = snapAllowedBars(static_cast<int>(std::llround(num)));
    if (readStringProp(root, "mode", str))
        restored.mode = (str.toLowerCase() == "tape") ? dsp::RiserMode::Tape : dsp::RiserMode::Stretch;
    if (readStringProp(root, "endBehavior", str))
        restored.endBehavior = (str.toLowerCase() == "ring") ? EndBehavior::Ring : EndBehavior::Cut;
    if (readNumericProp(root, "tailSec", num))
        restored.tailSec = num;
    if (readNumericProp(root, "seed", num) && num >= 0.0)
        restored.seed = static_cast<std::uint32_t>(std::llround(num));
    if (readNumericProp(root, "batchCount", num))
        restored.batchCount = static_cast<int>(std::llround(num));

    bool restoredPresetModified = false;
    if (auto* pObj = root->getProperty("params").getDynamicObject())
    {
        if (readNumericProp(pObj, "intensity", num))        restored.intensity = num;
        if (readNumericProp(pObj, "pitchStart", num))       restored.pitchStartSemitones = num;
        if (readNumericProp(pObj, "pitch", num))            restored.pitchEndSemitones = num;
        if (readNumericProp(pObj, "stutter", num))          restored.stutterAmount = num;
        if (readNumericProp(pObj, "filter", num))           restored.filterAmount = num;
        if (readNumericProp(pObj, "space", num))            restored.spaceAmount = num;
        if (readNumericProp(pObj, "width", num))            restored.widthAmount = num;
        if (readBoolProp(pObj, "noiseEnabled", flag))       restored.noiseEnabled = flag;
        if (readNumericProp(pObj, "level", num))            restored.level = num;
        if (readBoolProp(pObj, "presetModified", flag))     restoredPresetModified = flag;

        if (auto* aObj = pObj->getProperty("advanced").getDynamicObject())
        {
            if (readNumericProp(aObj, "sliceSec", num))         restored.sliceSec = num;
            if (readBoolProp(aObj, "skipLeadingSilence", flag)) restored.skipLeadingSilence = flag;
            if (readNumericProp(aObj, "revTone", num))          restored.revTone = num;
            if (readNumericProp(aObj, "revShimmer", num))       restored.revShimmer = num;
            if (readNumericProp(aObj, "revDensity", num))       restored.revDensity = num;
            if (readStringProp(aObj, "curve", str))             restored.curve = curveTypeFromString(str);
            if (readNumericProp(aObj, "curveBend", num))        restored.curveBend = num;
            if (readNumericProp(aObj, "stutterMaxRate", num))   restored.stutterMaxRate = dsp::sanitizeStutterRate(static_cast<int>(std::llround(num)));
            if (readStringProp(aObj, "stutterSource", str))     restored.stutterSource = (str.toLowerCase() == "frozen") ? dsp::StutterSource::Frozen : dsp::StutterSource::Moving;
            if (readNumericProp(aObj, "stutterFrozenPos", num)) restored.stutterFrozenPos = num;
            if (readNumericProp(aObj, "stutterCrossfadeMs", num)) restored.stutterCrossfadeMs = num;
            if (readBoolProp(aObj, "hpEnabled", flag))          restored.hpEnabled = flag;
            if (readNumericProp(aObj, "hpStartHz", num))        restored.hpStartHz = num;
            if (readNumericProp(aObj, "hpEndHz", num))          restored.hpEndHz = num;
            if (readBoolProp(aObj, "lpEnabled", flag))          restored.lpEnabled = flag;
            if (readNumericProp(aObj, "lpStartHz", num))        restored.lpStartHz = num;
            if (readNumericProp(aObj, "lpEndHz", num))          restored.lpEndHz = num;
            if (readNumericProp(aObj, "resonance", num))        restored.resonance = num;
            if (readStringProp(aObj, "noiseType", str))         restored.noiseType = (str.toLowerCase() == "pink") ? dsp::NoiseType::Pink : dsp::NoiseType::White;
            if (readNumericProp(aObj, "noiseAmount", num))      restored.noiseAmount = num;
            if (readNumericProp(aObj, "spaceMixBalance", num))  restored.spaceMixBalance = num;
            if (readNumericProp(aObj, "reverbDecay", num))      restored.reverbDecay = num;
            if (readStringProp(aObj, "delayDivision", str))     restored.delayDivision = delayDivFromString(str);
            if (readNumericProp(aObj, "delayFeedback", num))    restored.delayFeedback = num;
            if (readNumericProp(aObj, "widthStart", num))       restored.widthStart = num;
            if (readNumericProp(aObj, "widthEnd", num))         restored.widthEnd = num;
            if (readBoolProp(aObj, "lowEndMonoSafety", flag))   restored.lowEndMonoSafety = flag;
            if (readNumericProp(aObj, "lowEndMonoHz", num))     restored.lowEndMonoHz = num;
            if (readNumericProp(aObj, "ampStartGain", num))     restored.ampStartGain = num;
            if (readNumericProp(aObj, "ampEndGain", num))       restored.ampEndGain = num;
            if (readNumericProp(aObj, "loopCrossfadeMs", num))  restored.loopCrossfadeMs = num;
            if (readNumericProp(aObj, "edgeFadeMs", num))       restored.edgeFadeMs = num;
            if (readBoolProp(aObj, "enableDcRemoval", flag))    restored.enableDcRemoval = flag;
            if (readBoolProp(aObj, "enableDither", flag))       restored.enableDither = flag;
        }
    }

    if (auto* rObj = root->getProperty("region").getDynamicObject())
    {
        if (readNumericProp(rObj, "startSec", num)) restored.regionStartSec = num;
        if (readNumericProp(rObj, "endSec", num))   restored.regionEndSec = num;
    }

    restored = restored.sanitized();

    // Decode embedded FLAC (or WAV fallback) with gainScale headroom recovery (AD-05).
    std::shared_ptr<const dsp::StereoAudioBuffer> restoredAudio;
    dsp::SourceMetadata restoredMeta;
    std::string restoredEnc = "flac";
    std::vector<std::uint8_t> restoredEmbedBytes;
    bool embedDecodeFailed = false;

    if (!unpacked.data.embeddedAudio.empty())
    {
        auto* sObj = root->getProperty("source").getDynamicObject();
        float gainScale = 1.0f;
        if (readNumericProp(sObj, "gainScale", num) && num >= 1.0 && num <= 1024.0)
            gainScale = static_cast<float>(num);

        if (readStringProp(sObj, "encoding", str))
            restoredEnc = str.toLowerCase().toStdString();

        dsp::StereoAudioBuffer decoded;
        bool ok = false;
        if (restoredEnc == "wav")
        {
            auto wavRes = sourceManager_.loadBytes(unpacked.data.embeddedAudio, "embedded.wav");
            if (wavRes.ok && wavRes.audio)
            {
                decoded = *wavRes.audio;
                if (gainScale > 1.0f)
                {
                    for (std::size_t i = 0; i < decoded.numFrames(); ++i)
                    {
                        decoded.left[i] *= gainScale;
                        decoded.right[i] *= gainScale;
                    }
                }
                ok = true;
            }
        }
        else
        {
            ok = decodeStereoFlac(unpacked.data.embeddedAudio, gainScale, decoded);
        }

        if (ok && !decoded.empty())
        {
            restoredMeta.filename = "embedded_sample.wav";
            if (readStringProp(sObj, "filename", str))
                restoredMeta.filename = str.toStdString();
            restoredMeta.format = "Embedded";
            if (readStringProp(sObj, "format", str))
                restoredMeta.format = str.toStdString();
            restoredMeta.sampleRate = decoded.sampleRate;
            restoredMeta.originalChannels = 2;
            if (readNumericProp(sObj, "channels", num))
                restoredMeta.originalChannels = std::clamp(static_cast<int>(std::llround(num)), 1, 8);
            restoredMeta.originalBitDepth = 24;
            if (readNumericProp(sObj, "originalBitDepth", num))
                restoredMeta.originalBitDepth = std::clamp(static_cast<int>(std::llround(num)), 8, 64);
            if (readBoolProp(sObj, "isFloatingPoint", flag))
                restoredMeta.isFloatingPoint = flag;
            restoredMeta.numFrames = decoded.numFrames();
            restoredMeta.durationSec = decoded.durationSec();
            restoredMeta.fileSizeBytes = unpacked.data.embeddedAudio.size();
            restoredMeta.peakLinear = decoded.maxAbsPeak();
            restoredMeta.peakDbfs = decoded.peakDbfs();
            restoredMeta.gainScale = gainScale;

            const double dur = decoded.durationSec();
            restored.regionStartSec = std::clamp(restored.regionStartSec, 0.0, std::max(0.0, dur - 0.02));
            if (restored.regionEndSec < 0.0 || restored.regionEndSec > dur)
                restored.regionEndSec = dur;
            if (restored.regionEndSec <= restored.regionStartSec + 0.01)
                restored.regionEndSec = dur;

            restoredAudio = std::make_shared<const dsp::StereoAudioBuffer>(std::move(decoded));
            restoredEmbedBytes = unpacked.data.embeddedAudio;
        }
        else
        {
            embedDecodeFailed = true;
        }
    }

    syncToHostBpmAtomic_.store(restoredSync, std::memory_order_relaxed);
    manualBpmAtomic_.store(restoredBpm, std::memory_order_relaxed);

    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        activeSubmitSeq_ = 0;
        params_ = restored;
        presetModified_ = restoredPresetModified;
        syncToHostBpm_ = restoredSync;
        manualBpm_ = restoredBpm;
        sourceAudio_ = std::move(restoredAudio);
        sourceMeta_ = std::move(restoredMeta);
        embedEncoding_ = std::move(restoredEnc);
        embedAudioBytes_ = std::move(restoredEmbedBytes);
        embedCacheDirty_ = false;
        variations_.clear();
        variationPreviews_.clear();
        selectedVariationIndex_ = 0;
        renderProgress_.store(0.0, std::memory_order_relaxed);

        if (sourceAudio_ != nullptr)
        {
            workflowState_ = WorkflowState::Loaded;
            errorMessage_.clear();
            statusDetail_ = "Project sample restored (" + embedEncoding_
                            + "). Click Render to export WAV.";
        }
        else if (embedDecodeFailed)
        {
            workflowState_ = WorkflowState::Error;
            errorMessage_ = "Could not decode embedded sample from project state.";
            statusDetail_ = errorMessage_;
        }
        else
        {
            workflowState_ = WorkflowState::Empty;
            errorMessage_.clear();
            statusDetail_ = "Drop a WAV/AIFF/FLAC/MP3 sample here, or click Browse.";
        }
    }

    stateRevision_.fetch_add(1U, std::memory_order_release);
}

} // namespace riseit

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new riseit::RiseItAudioProcessor();
}
