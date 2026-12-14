#pragma once
#include <JuceHeader.h>
#include "PluginProcessor.h"

class DsampleLibraryAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                                  private juce::Timer
{
public:
    explicit DsampleLibraryAudioProcessorEditor(DsampleLibraryAudioProcessor&);
    ~DsampleLibraryAudioProcessorEditor() override = default;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void loadSlot(int slot);
    void drawWaveform(juce::Graphics&, juce::Rectangle<int>);
    DsampleLibraryAudioProcessor& processor;
    std::array<std::unique_ptr<juce::TextButton>, 20> slotButtons;
    std::array<std::unique_ptr<juce::TextButton>, 20> loadButtons;
    juce::ComboBox destinationBox;
    juce::TextButton sendButton { "SEND SOUND" };
    juce::TextButton editButton { "EDIT / LOAD AUDIO" };
    juce::Slider volume, pitch, cutoff, resonance, drive, attack, hold, decay;
    juce::Label titleLabel, fileLabel, destinationLabel;
    int selectedSlot = 0;
    juce::AudioBuffer<float> waveform;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DsampleLibraryAudioProcessorEditor)
};
