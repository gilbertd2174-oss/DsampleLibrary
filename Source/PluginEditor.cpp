#include "PluginEditor.h"

namespace
{
    const juce::Colour bg(0xff17191c), panel(0xff292c30), panel2(0xff202327);
    const juce::Colour orange(0xffff9900), blue(0xff168ee8), text(0xffeeeeee);
    void styleSlider(juce::Slider& s)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 54, 16);
        s.setColour(juce::Slider::rotarySliderFillColourId, orange);
        s.setColour(juce::Slider::thumbColourId, juce::Colours::white);
        s.setColour(juce::Slider::textBoxTextColourId, text);
        s.setRange(0.0, 1.0, 0.001);
    }
}

DsampleLibraryAudioProcessorEditor::DsampleLibraryAudioProcessorEditor(DsampleLibraryAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    setSize(1180, 760);
    titleLabel.setText("DsampleLibrary", juce::dontSendNotification);
    titleLabel.setFont(juce::Font(juce::FontOptions(30.0f, juce::Font::bold)));
    titleLabel.setColour(juce::Label::textColourId, text);
    addAndMakeVisible(titleLabel);

    for (int i = 0; i < 20; ++i)
    {
        slotButtons[static_cast<size_t>(i)] = std::make_unique<juce::TextButton>("GRID " + juce::String(i + 1));
        auto* b = slotButtons[static_cast<size_t>(i)].get();
        b->setClickingTogglesState(true);
        b->setColour(juce::TextButton::buttonColourId, panel);
        b->setColour(juce::TextButton::textColourOffId, text);
        b->onClick = [this, i] { selectedSlot = i; processor.triggerSlot(i); waveform = processor.getWaveformCopy(i); repaint(); };
        addAndMakeVisible(*b);

        loadButtons[static_cast<size_t>(i)] = std::make_unique<juce::TextButton>("+");
        loadButtons[static_cast<size_t>(i)]->onClick = [this, i] { loadSlot(i); };
        addAndMakeVisible(*loadButtons[static_cast<size_t>(i)]);
    }

    for (auto* slider : { &volume, &pitch, &cutoff, &resonance, &drive, &attack, &hold, &decay })
    {
        styleSlider(*slider);
        addAndMakeVisible(*slider);
    }
    volume.setValue(0.8);
    volume.onValueChange = [this] { processor.setSlotGain(static_cast<float>(volume.getValue())); };
    pitch.setValue(0.5);
    pitch.onValueChange = [this] { processor.setSlotPitch(static_cast<float>(0.5 + pitch.getValue())); };

    destinationBox.addItemList(juce::StringArray { "Wave", "Studio", "DJ", "Grain", "Drums", "Pads" }, 1);
    destinationBox.setSelectedId(1);
    destinationBox.onChange = [this] { processor.setDestination(destinationBox.getText()); };
    addAndMakeVisible(destinationBox);

    editButton.onClick = [this] { loadSlot(selectedSlot); };
    addAndMakeVisible(editButton);
    sendButton.setColour(juce::TextButton::buttonColourId, orange);
    sendButton.setColour(juce::TextButton::textColourOffId, juce::Colours::black);
    sendButton.onClick = [this]
    {
        if (processor.getDestination() == "Wave")
        {
            auto chooser = std::make_shared<juce::FileChooser>("Export selected sample", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.wav");
            chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                [this, chooser](const juce::FileChooser& fc)
                {
                    auto file = fc.getResult();
                    if (file == juce::File()) return;
                    auto data = processor.getWaveformCopy(selectedSlot);
                    if (data.getNumSamples() == 0) return;
                    juce::WavAudioFormat wav;
                    std::unique_ptr<juce::FileOutputStream> stream(file.createOutputStream());
                    if (stream)
                    {
                        std::unique_ptr<juce::AudioFormatWriter> writer(wav.createWriterFor(
                            std::move(stream), 44100.0,
                            static_cast<unsigned int>(data.getNumChannels()), 24, {}, 0));
                        if (writer) writer->writeFromAudioSampleBuffer(data, 0, data.getNumSamples());
                    }
                });
        }
        else
            juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon, "Send Sound",
                "Destination selected: " + processor.getDestination() +
                ". Host routing integration is a future Infinity Hybrid connection point.");
    };
    addAndMakeVisible(sendButton);
    fileLabel.setText("No sample loaded", juce::dontSendNotification);
    fileLabel.setColour(juce::Label::textColourId, orange);
    addAndMakeVisible(fileLabel);
    startTimerHz(4);
}

void DsampleLibraryAudioProcessorEditor::loadSlot(int slot)
{
    auto chooser = std::make_shared<juce::FileChooser>("Load audio sample", juce::File(),
        "*.wav;*.aiff;*.aif;*.flac;*.ogg;*.mp3");
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
        [this, chooser, slot](const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file != juce::File() && processor.loadSample(slot, file))
            {
                selectedSlot = slot;
                waveform = processor.getWaveformCopy(slot);
                fileLabel.setText(processor.getFileName(slot), juce::dontSendNotification);
                slotButtons[static_cast<size_t>(slot)]->setButtonText(processor.getSlotName(slot));
                repaint();
            }
        });
}

void DsampleLibraryAudioProcessorEditor::drawWaveform(juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour(juce::Colour(0xff101214));
    g.fillRoundedRectangle(area.toFloat(), 5.0f);
    g.setColour(juce::Colour(0xff42464b));
    g.drawRect(area);
    if (waveform.getNumSamples() == 0) return;
    g.setColour(orange);
    const int samples = waveform.getNumSamples();
    const int width = area.getWidth() - 8;
    const int channels = waveform.getNumChannels();
    for (int x = 0; x < width; ++x)
    {
        const int start = x * samples / width;
        const int end = juce::jmax(start + 1, (x + 1) * samples / width);
        float peak = 0.0f;
        for (int i = start; i < juce::jmin(end, samples); ++i)
            for (int c = 0; c < channels; ++c)
                peak = juce::jmax(peak, std::abs(waveform.getSample(c, i)));
        const int h = static_cast<int>(peak * (area.getHeight() * 0.44f));
        const int cx = area.getX() + 4 + x;
        const int cy = area.getCentreY();
        g.drawVerticalLine(cx, static_cast<float>(cy - h), static_cast<float>(cy + h));
    }
}

void DsampleLibraryAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(bg);
    g.setColour(panel2); g.fillRoundedRectangle(8, 8, 1164, 54, 8);
    g.setColour(orange); g.fillRect(8, 8, 5, 54);
    g.setColour(text); g.setFont(14.0f);
    g.drawText("20 SLOT SAMPLE LIBRARY", 450, 24, 300, 22, juce::Justification::centred);
    g.setColour(panel); g.fillRoundedRectangle(8, 70, 825, 438, 8);
    g.setColour(panel); g.fillRoundedRectangle(840, 70, 332, 438, 8);
    g.setColour(panel); g.fillRoundedRectangle(8, 516, 1164, 132, 8);
    g.setColour(panel2); g.fillRoundedRectangle(8, 656, 1164, 94, 8);
    g.setColour(text); g.setFont(16.0f);
    g.drawText("SAMPLE GRID", 24, 76, 180, 22, juce::Justification::left);
    g.drawText("FILTER / SOUND SHAPING", 856, 76, 280, 22, juce::Justification::left);
    g.drawText("ENVELOPE", 856, 272, 200, 22, juce::Justification::left);
    g.drawText("WAVEFORM EDITOR", 24, 660, 220, 22, juce::Justification::left);
    drawWaveform(g, { 360, 680, 790, 58 });
}

void DsampleLibraryAudioProcessorEditor::resized()
{
    titleLabel.setBounds(24, 15, 360, 40);
    const int x0 = 22, y0 = 105, w = 154, h = 78, gap = 8;
    for (int i = 0; i < 20; ++i)
    {
        const int col = i % 5, row = i / 5;
        const int x = x0 + col * (w + gap), y = y0 + row * (h + 9);
        slotButtons[static_cast<size_t>(i)]->setBounds(x, y, w, h);
        loadButtons[static_cast<size_t>(i)]->setBounds(x + w - 27, y + 4, 22, 22);
    }
    volume.setBounds(26, 548, 90, 88);
    pitch.setBounds(120, 548, 90, 88);
    cutoff.setBounds(860, 110, 86, 100);
    resonance.setBounds(950, 110, 86, 100);
    drive.setBounds(1040, 110, 86, 100);
    attack.setBounds(860, 305, 86, 100);
    hold.setBounds(950, 305, 86, 100);
    decay.setBounds(1040, 305, 86, 100);
    destinationBox.setBounds(390, 690, 130, 30);
    sendButton.setBounds(1000, 680, 150, 54);
    editButton.setBounds(230, 568, 140, 36);
    fileLabel.setBounds(530, 690, 300, 30);
}

void DsampleLibraryAudioProcessorEditor::timerCallback()
{
    if (selectedSlot >= 0) repaint(350, 675, 810, 70);
}
