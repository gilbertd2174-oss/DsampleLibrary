#pragma once
#include <JuceHeader.h>
#include <array>
#include <memory>

class DsampleLibraryAudioProcessor final : public juce::AudioProcessor
{
public:
    DsampleLibraryAudioProcessor();
    ~DsampleLibraryAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "DsampleLibrary"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    bool loadSample(int slot, const juce::File& file);
    void triggerSlot(int slot);
    juce::String getSlotName(int slot) const;
    juce::AudioBuffer<float> getWaveformCopy(int slot) const;
    void setSlotGain(float value) { masterGain.store(value); }
    void setSlotPitch(float value) { pitchRatio.store(value); }
    void setDestination(const juce::String& value) { destination = value; }
    juce::String getDestination() const { return destination; }
    juce::String getFileName(int slot) const;

private:
    struct SampleSlot
    {
        juce::AudioBuffer<float> audio;
        juce::String name { "Empty" };
        juce::String path;
        double sourceRate = 44100.0;
        std::atomic<double> position { -1.0 };
    };
    std::array<std::unique_ptr<SampleSlot>, 20> slots;
    juce::AudioFormatManager formats;
    std::atomic<float> masterGain { 0.8f };
    std::atomic<float> pitchRatio { 1.0f };
    juce::String destination { "Wave" };
    double currentSampleRate = 44100.0;
    juce::CriticalSection slotLock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DsampleLibraryAudioProcessor)
};
