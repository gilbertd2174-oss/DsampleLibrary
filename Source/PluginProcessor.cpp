#include "PluginProcessor.h"
#include "PluginEditor.h"

DsampleLibraryAudioProcessor::DsampleLibraryAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
    formats.registerBasicFormats();
    for (auto& slot : slots) slot = std::make_unique<SampleSlot>();
    for (int i = 0; i < numGrainParams; ++i)
        grainValues[(size_t) i].store(grainParamSpecs()[(size_t) i].defaultValue);
}

void DsampleLibraryAudioProcessor::prepareToPlay(double sampleRate, int)
{
    currentSampleRate = sampleRate;
    grainEngine.prepare(sampleRate);
}

void DsampleLibraryAudioProcessor::setGrainParam(int id, float value)
{
    if (id < 0 || id >= numGrainParams) return;
    const auto& spec = grainParamSpecs()[(size_t) id];
    grainValues[(size_t) id].store(juce::jlimit(spec.minValue, spec.maxValue, value));
}

float DsampleLibraryAudioProcessor::getGrainParam(int id) const
{
    if (id < 0 || id >= numGrainParams) return 0.0f;
    return grainValues[(size_t) id].load();
}

GrainParams DsampleLibraryAudioProcessor::snapshotGrainParams() const
{
    GrainParams p;
    for (int i = 0; i < numGrainParams; ++i) p.v[(size_t) i] = grainValues[(size_t) i].load();
    p.basePitch = pitchRatio.load();
    p.freeze = grainFreeze.load();
    p.blendAll = grainBlendAll.load();
    p.selectedSlot = selectedSlot.load();
    return p;
}

GrainEngine::Sources DsampleLibraryAudioProcessor::makeGrainSources() const
{
    GrainEngine::Sources sources;
    for (size_t i = 0; i < slots.size(); ++i)
    {
        const auto& s = *slots[i];
        if (s.audio.getNumSamples() > 0) sources[i].audio = &s.audio;
        sources[i].sourceRate = s.sourceRate;
        sources[i].levelTrim = s.levelTrim;
    }
    return sources;
}

int DsampleLibraryAudioProcessor::getNumLoadedSlots() const
{
    const juce::ScopedLock lock(slotLock);
    int count = 0;
    for (const auto& s : slots) if (s->audio.getNumSamples() > 0) ++count;
    return count;
}

juce::AudioBuffer<float> DsampleLibraryAudioProcessor::renderGrainMix(double seconds, double sampleRate)
{
    const int total = (int) (seconds * sampleRate);
    juce::AudioBuffer<float> mix(2, juce::jmax(1, total));
    mix.clear();

    // Holding the lock keeps the samples stable while rendering; live audio pauses for
    // the moment the render takes (usually well under a second).
    const juce::ScopedLock lock(slotLock);
    const auto sources = makeGrainSources();
    GrainEngine engine;
    engine.prepare(sampleRate);
    auto params = snapshotGrainParams();
    params.freeze = grainFreeze.load();

    constexpr int block = 512;
    for (int pos = 0; pos < total; pos += block)
        engine.process(mix, pos, juce::jmin(block, total - pos), sources, params);

    // Fade in/out and bring the peak to -1 dBFS so the mix is ready to use.
    const int fade = juce::jmin(total / 4, (int) (1.5 * sampleRate));
    if (fade > 0)
    {
        mix.applyGainRamp(0, fade, 0.0f, 1.0f);
        mix.applyGainRamp(total - fade, fade, 1.0f, 0.0f);
    }
    const float peak = mix.getMagnitude(0, total);
    if (peak > 0.0001f) mix.applyGain(0.891f / peak);
    return mix;
}

bool DsampleLibraryAudioProcessor::loadSample(int index, const juce::File& file)
{
    if (index < 0 || index >= 20 || !file.existsAsFile()) return false;
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (!reader) return false;

    const auto length = static_cast<int>(juce::jmin(reader->lengthInSamples, (juce::int64) 30000000));
    if (length <= 0) return false;

    juce::AudioBuffer<float> loaded(static_cast<int>(reader->numChannels), length);
    reader->read(&loaded, 0, length, 0, true, true);

    // Loudness trim for the grain blend (RMS on every 16th sample is plenty).
    double sumSq = 0.0; int count = 0;
    for (int ch = 0; ch < loaded.getNumChannels(); ++ch)
        for (int i = 0; i < length; i += 16) { const double x = loaded.getSample(ch, i); sumSq += x * x; ++count; }
    const float rms = count > 0 ? (float) std::sqrt(sumSq / count) : 0.0f;
    const float trim = rms > 1.0e-5f ? juce::jlimit(0.25f, 4.0f, 0.2f / rms) : 1.0f;

    const juce::ScopedLock lock(slotLock);
    slots[static_cast<size_t>(index)]->audio = std::move(loaded);
    slots[static_cast<size_t>(index)]->name = file.getFileNameWithoutExtension();
    slots[static_cast<size_t>(index)]->path = file.getFullPathName();
    slots[static_cast<size_t>(index)]->sourceRate = reader->sampleRate;
    slots[static_cast<size_t>(index)]->levelTrim = trim;
    slots[static_cast<size_t>(index)]->position.store(-1.0);
    return true;
}

void DsampleLibraryAudioProcessor::triggerSlot(int index)
{
    if (index < 0 || index >= 20) return;
    slots[static_cast<size_t>(index)]->position.store(0.0);
}

juce::String DsampleLibraryAudioProcessor::getSlotName(int index) const
{
    if (index < 0 || index >= 20) return {};
    const juce::ScopedLock lock(slotLock);
    return slots[static_cast<size_t>(index)]->name;
}

juce::String DsampleLibraryAudioProcessor::getFileName(int index) const
{
    if (index < 0 || index >= 20) return {};
    const juce::ScopedLock lock(slotLock);
    return juce::File(slots[static_cast<size_t>(index)]->path).getFileName();
}

double DsampleLibraryAudioProcessor::getSlotSampleRate(int index) const
{
    if (index < 0 || index >= 20) return 44100.0;
    const juce::ScopedLock lock(slotLock);
    return slots[static_cast<size_t>(index)]->sourceRate;
}

juce::AudioBuffer<float> DsampleLibraryAudioProcessor::getWaveformCopy(int index) const
{
    if (index < 0 || index >= 20) return {};
    const juce::ScopedLock lock(slotLock);
    return slots[static_cast<size_t>(index)]->audio;
}

void DsampleLibraryAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    for (const auto metadata : midi)
    {
        const auto message = metadata.getMessage();
        if (message.isNoteOn())
        {
            const int slot = juce::jlimit(0, 19, message.getNoteNumber() - 36);
            triggerSlot(slot);
        }
    }

    const juce::ScopedTryLock lock(slotLock);
    if (!lock.isLocked()) return;

    const float gain = masterGain.load();
    const double ratio = pitchRatio.load();
    for (auto& ptr : slots)
    {
        auto& s = *ptr;
        double pos = s.position.load();
        if (pos < 0.0 || s.audio.getNumSamples() == 0) continue;

        const int channels = juce::jmin(buffer.getNumChannels(), s.audio.getNumChannels());
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            const int sourceIndex = static_cast<int>(pos);
            if (sourceIndex >= s.audio.getNumSamples()) { pos = -1.0; break; }
            const float fraction = static_cast<float>(pos - sourceIndex);
            const int next = juce::jmin(sourceIndex + 1, s.audio.getNumSamples() - 1);
            for (int ch = 0; ch < channels; ++ch)
            {
                const float a = s.audio.getSample(ch, sourceIndex);
                const float b = s.audio.getSample(ch, next);
                buffer.addSample(ch, i, (a + (b - a) * fraction) * gain);
            }
            pos += (s.sourceRate / currentSampleRate) * ratio;
        }
        s.position.store(pos);
    }

    if (grainEnabled.load())
    {
        grainEngine.process(buffer, 0, buffer.getNumSamples(), makeGrainSources(), snapshotGrainParams());
        grainPlayhead.store(grainEngine.getPlayhead());
    }
}

void DsampleLibraryAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    juce::XmlElement xml("DSAMPLELIBRARY_STATE");
    xml.setAttribute("destination", destination);
    auto* grain = xml.createNewChildElement("GRAIN");
    grain->setAttribute("enabled", grainEnabled.load());
    grain->setAttribute("freeze", grainFreeze.load());
    grain->setAttribute("blendAll", grainBlendAll.load());
    for (int i = 0; i < numGrainParams; ++i)
        grain->setAttribute(grainParamSpecs()[(size_t) i].xmlName, (double) grainValues[(size_t) i].load());
    for (int i = 0; i < 20; ++i)
    {
        juce::XmlElement* item = xml.createNewChildElement("SLOT");
        item->setAttribute("index", i);
        item->setAttribute("path", slots[static_cast<size_t>(i)]->path);
    }
    copyXmlToBinary(xml, destData);
}

void DsampleLibraryAudioProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml == nullptr || !xml->hasTagName("DSAMPLELIBRARY_STATE")) return;
    destination = xml->getStringAttribute("destination", "Wave");
    if (auto* grain = xml->getChildByName("GRAIN"))
    {
        grainEnabled.store(grain->getBoolAttribute("enabled", false));
        grainFreeze.store(grain->getBoolAttribute("freeze", false));
        grainBlendAll.store(grain->getBoolAttribute("blendAll", true));
        for (int i = 0; i < numGrainParams; ++i)
        {
            const auto& spec = grainParamSpecs()[(size_t) i];
            setGrainParam(i, (float) grain->getDoubleAttribute(spec.xmlName, spec.defaultValue));
        }
    }
    for (auto* item : xml->getChildWithTagNameIterator("SLOT"))
    {
        const int index = item->getIntAttribute("index", -1);
        const juce::File file(item->getStringAttribute("path"));
        if (index >= 0 && index < 20 && file.existsAsFile()) loadSample(index, file);
    }
}

juce::AudioProcessorEditor* DsampleLibraryAudioProcessor::createEditor()
{
    return new DsampleLibraryAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new DsampleLibraryAudioProcessor();
}
