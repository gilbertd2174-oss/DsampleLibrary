#pragma once
#include <JuceHeader.h>
#include "GrainEngine.h"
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
    double getSlotSampleRate(int slot) const;

    // Grain engine
    void setSelectedSlot(int slot) { selectedSlot.store(juce::jlimit(0, 19, slot)); }
    void setGrainParam(int id, float value);
    float getGrainParam(int id) const;
    void setGrainEnabled(bool on) { grainEnabled.store(on); }
    bool isGrainEnabled() const { return grainEnabled.load(); }
    void setGrainFreeze(bool on) { grainFreeze.store(on); }
    bool isGrainFrozen() const { return grainFreeze.load(); }
    void setGrainBlendAll(bool on) { grainBlendAll.store(on); }
    bool isGrainBlendAll() const { return grainBlendAll.load(); }
    float getGrainPlayhead() const { return grainPlayhead.load(); }
    int getNumLoadedSlots() const;
    // Renders the grain cloud (all slots when blend is on) to a single stereo mix, offline.
    juce::AudioBuffer<float> renderGrainMix(double seconds, double sampleRate);

private:
    struct SampleSlot
    {
        juce::AudioBuffer<float> audio;
        juce::String name { "Empty" };
        juce::String path;
        double sourceRate = 44100.0;
        float levelTrim = 1.0f;
        std::atomic<double> position { -1.0 };
    };
    std::array<std::unique_ptr<SampleSlot>, 20> slots;
    juce::AudioFormatManager formats;
    std::atomic<float> masterGain { 0.8f };
    std::atomic<float> pitchRatio { 1.0f };
    juce::String destination { "Wave" };
    double currentSampleRate = 44100.0;
    juce::CriticalSection slotLock;

    GrainParams snapshotGrainParams() const;
    GrainEngine::Sources makeGrainSources() const; // call with slotLock held
    GrainEngine grainEngine;
    std::array<std::atomic<float>, numGrainParams> grainValues;
    std::atomic<bool> grainEnabled { false }, grainFreeze { false }, grainBlendAll { true };
    std::atomic<int> selectedSlot { 0 };
    std::atomic<float> grainPlayhead { 0.3f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DsampleLibraryAudioProcessor)
};
