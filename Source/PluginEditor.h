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
    void selectSlot(int slot);
    void updateWaveform();
    void drawWaveform(juce::Graphics&, juce::Rectangle<int>);
    void refreshGrainButtons();
    void renderGrainMix();
    void exportSelectedSample();

    DsampleLibraryAudioProcessor& processor;
    std::array<std::unique_ptr<juce::TextButton>, 20> slotButtons;
    std::array<std::unique_ptr<juce::TextButton>, 20> loadButtons;
    juce::ComboBox destinationBox;
    juce::TextButton sendButton { "SEND SOUND" };
    juce::TextButton editButton { "EDIT / LOAD AUDIO" };
    juce::Slider volume, pitch, cutoff, resonance, drive, attack, hold, decay;
    juce::Label titleLabel, fileLabel, destinationLabel;

    // Grain section
    std::array<juce::Slider, numGrainParams> grainKnobs;
    juce::TextButton grainOnButton { "GRAIN OFF" }, freezeButton { "FREEZE" }, renderButton { "RENDER MIX" };
    juce::ComboBox grainSourceBox, renderLengthBox;
    juce::Label grainInfoLabel;

    int selectedSlot = 0;
    std::vector<float> peaks;      // cached waveform peaks, one per pixel column
    float lastPlayhead = -1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DsampleLibraryAudioProcessorEditor)
};
