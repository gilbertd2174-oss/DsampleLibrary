#include "PluginProcessor.h"
#include "PluginEditor.h"

DsampleLibraryAudioProcessor::DsampleLibraryAudioProcessor()
    : AudioProcessor(BusesProperties().withOutput("Output", juce::AudioChannelSet::stereo(), true))
{
    formats.registerBasicFormats();
    for (auto& slot : slots) slot = std::make_unique<SampleSlot>();
}

void DsampleLibraryAudioProcessor::prepareToPlay(double sampleRate, int)
{
    currentSampleRate = sampleRate;
}

bool DsampleLibraryAudioProcessor::loadSample(int index, const juce::File& file)
{
    if (index < 0 || index >= 20 || !file.existsAsFile()) return false;
    std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
    if (!reader) return false;

    const auto length = static_cast<int>(juce::jmin<juce::int64>(reader->lengthInSamples, 30000000));
    if (length <= 0) return false;

    juce::AudioBuffer<float> loaded(static_cast<int>(reader->numChannels), length);
    reader->read(&loaded, 0, length, 0, true, true);

    const juce::ScopedLock lock(slotLock);
    slots[static_cast<size_t>(index)]->audio = std::move(loaded);
    slots[static_cast<size_t>(index)]->name = file.getFileNameWithoutExtension();
    slots[static_cast<size_t>(index)]->path = file.getFullPathName();
    slots[static_cast<size_t>(index)]->sourceRate = reader->sampleRate;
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
}

void DsampleLibraryAudioProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    juce::XmlElement xml("DSAMPLELIBRARY_STATE");
    xml.setAttribute("destination", destination);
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
    forEachXmlChildElementWithTagName(*xml, item, "SLOT")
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
