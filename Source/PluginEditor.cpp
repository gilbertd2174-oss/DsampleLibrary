#include "PluginEditor.h"

namespace
{
    const juce::Colour bg(0xff17191c), panel(0xff292c30), panel2(0xff202327);
    const juce::Colour orange(0xffff9900), blue(0xff168ee8), text(0xffeeeeee);

    constexpr int waveX = 250, waveY = 836, waveW = 560, waveH = 52;
    constexpr int grainPanelY = 656, grainKnobY = 716, grainKnobStep = 95;

    void styleSlider(juce::Slider& s, juce::Colour fill = orange)
    {
        s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 60, 16);
        s.setColour(juce::Slider::rotarySliderFillColourId, fill);
        s.setColour(juce::Slider::thumbColourId, juce::Colours::white);
        s.setColour(juce::Slider::textBoxTextColourId, text);
        s.setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        s.setRange(0.0, 1.0, 0.001);
    }

    void styleToggle(juce::TextButton& b)
    {
        b.setClickingTogglesState(true);
        b.setColour(juce::TextButton::buttonColourId, panel2);
        b.setColour(juce::TextButton::buttonOnColourId, blue);
        b.setColour(juce::TextButton::textColourOffId, text);
        b.setColour(juce::TextButton::textColourOnId, juce::Colours::white);
    }
}

DsampleLibraryAudioProcessorEditor::DsampleLibraryAudioProcessorEditor(DsampleLibraryAudioProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    setSize(1180, 900);
    titleLabel.setText("DsampleLibrary", juce::dontSendNotification);
    titleLabel.setFont(juce::Font(juce::FontOptions(30.0f, juce::Font::bold)));
    titleLabel.setColour(juce::Label::textColourId, text);
    addAndMakeVisible(titleLabel);

    for (int i = 0; i < 20; ++i)
    {
        const auto name = processor.getSlotName(i);
        slotButtons[static_cast<size_t>(i)] = std::make_unique<juce::TextButton>(name == "Empty" ? "GRID " + juce::String(i + 1) : name);
        auto* b = slotButtons[static_cast<size_t>(i)].get();
        b->setColour(juce::TextButton::buttonColourId, panel);
        b->setColour(juce::TextButton::textColourOffId, text);
        b->onClick = [this, i] { selectSlot(i); processor.triggerSlot(i); };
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

    // ---- Grain controls ----
    for (int i = 0; i < numGrainParams; ++i)
    {
        const auto& spec = grainParamSpecs()[(size_t) i];
        auto& knob = grainKnobs[(size_t) i];
        styleSlider(knob, i == gVolume ? orange : blue);
        knob.setRange(spec.minValue, spec.maxValue, 0.001);
        if (spec.skewCentre > spec.minValue && spec.skewCentre < spec.maxValue)
            knob.setSkewFactorFromMidPoint(spec.skewCentre);
        knob.setDoubleClickReturnValue(true, spec.defaultValue);
        if (i == gVolume)
        {
            knob.textFromValueFunction = [](double v)
            {
                return v <= 0.0001 ? juce::String("-inf dB") : juce::String(juce::Decibels::gainToDecibels(v), 1) + " dB";
            };
            knob.valueFromTextFunction = [](const juce::String& t)
            {
                return (double) juce::Decibels::decibelsToGain(t.retainCharacters("-0123456789.").getFloatValue());
            };
        }
        knob.setValue(processor.getGrainParam(i), juce::dontSendNotification);
        knob.onValueChange = [this, i] { processor.setGrainParam(i, (float) grainKnobs[(size_t) i].getValue()); };
        addAndMakeVisible(knob);
    }

    styleToggle(grainOnButton);
    grainOnButton.setToggleState(processor.isGrainEnabled(), juce::dontSendNotification);
    grainOnButton.onClick = [this] { processor.setGrainEnabled(grainOnButton.getToggleState()); refreshGrainButtons(); };
    addAndMakeVisible(grainOnButton);

    styleToggle(freezeButton);
    freezeButton.setToggleState(processor.isGrainFrozen(), juce::dontSendNotification);
    freezeButton.onClick = [this] { processor.setGrainFreeze(freezeButton.getToggleState()); };
    addAndMakeVisible(freezeButton);

    grainSourceBox.addItem("Source: selected slot", 1);
    grainSourceBox.addItem("Source: blend all slots", 2);
    grainSourceBox.setSelectedId(processor.isGrainBlendAll() ? 2 : 1, juce::dontSendNotification);
    grainSourceBox.onChange = [this] { processor.setGrainBlendAll(grainSourceBox.getSelectedId() == 2); refreshGrainButtons(); };
    addAndMakeVisible(grainSourceBox);

    for (int secs : { 15, 30, 60, 120, 300 })
        renderLengthBox.addItem(secs < 60 ? juce::String(secs) + " sec" : juce::String(secs / 60) + " min", secs);
    renderLengthBox.setSelectedId(60, juce::dontSendNotification);
    addAndMakeVisible(renderLengthBox);

    renderButton.setColour(juce::TextButton::buttonColourId, orange);
    renderButton.setColour(juce::TextButton::textColourOffId, juce::Colours::black);
    renderButton.onClick = [this] { renderGrainMix(); };
    addAndMakeVisible(renderButton);

    grainInfoLabel.setColour(juce::Label::textColourId, juce::Colours::grey);
    grainInfoLabel.setJustificationType(juce::Justification::centredRight);
    addAndMakeVisible(grainInfoLabel);
    refreshGrainButtons();

    // ---- Destination / send ----
    destinationBox.addItemList(juce::StringArray { "Wave", "Studio", "DJ", "Grain", "Drums", "Pads" }, 1);
    destinationBox.setText(processor.getDestination(), juce::dontSendNotification);
    destinationBox.onChange = [this]
    {
        processor.setDestination(destinationBox.getText());
        if (destinationBox.getText() == "Grain" && ! grainOnButton.getToggleState())
        {
            grainOnButton.setToggleState(true, juce::dontSendNotification);
            processor.setGrainEnabled(true);
            refreshGrainButtons();
        }
    };
    addAndMakeVisible(destinationBox);

    editButton.onClick = [this] { loadSlot(selectedSlot); };
    addAndMakeVisible(editButton);
    sendButton.setColour(juce::TextButton::buttonColourId, orange);
    sendButton.setColour(juce::TextButton::textColourOffId, juce::Colours::black);
    sendButton.onClick = [this]
    {
        const auto dest = processor.getDestination();
        if (dest == "Wave")       exportSelectedSample();
        else if (dest == "Grain") renderGrainMix();
        else
            juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::InfoIcon, "Send Sound",
                "Destination selected: " + dest +
                ". Host routing integration is a future Infinity Hybrid connection point.");
    };
    addAndMakeVisible(sendButton);
    fileLabel.setText("No sample loaded", juce::dontSendNotification);
    fileLabel.setColour(juce::Label::textColourId, orange);
    addAndMakeVisible(fileLabel);

    selectSlot(0);
    startTimerHz(20);
}

void DsampleLibraryAudioProcessorEditor::refreshGrainButtons()
{
    grainOnButton.setButtonText(grainOnButton.getToggleState() ? "GRAIN ON" : "GRAIN OFF");
    const bool blend = grainSourceBox.getSelectedId() == 2;
    grainKnobs[(size_t) gFocus].setEnabled(blend);
    const int loaded = processor.getNumLoadedSlots();
    grainInfoLabel.setText(blend ? "Blending " + juce::String(loaded) + " loaded slot" + (loaded == 1 ? "" : "s")
                                 : "Using slot " + juce::String(selectedSlot + 1),
                           juce::dontSendNotification);
}

void DsampleLibraryAudioProcessorEditor::selectSlot(int slot)
{
    selectedSlot = slot;
    processor.setSelectedSlot(slot);
    for (int i = 0; i < 20; ++i)
        slotButtons[(size_t) i]->setColour(juce::TextButton::buttonColourId, i == slot ? juce::Colour(0xff3a3f45) : panel);
    const auto name = processor.getFileName(slot);
    fileLabel.setText(name.isEmpty() ? "No sample loaded" : name, juce::dontSendNotification);
    updateWaveform();
    refreshGrainButtons();
    repaint();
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
                slotButtons[static_cast<size_t>(slot)]->setButtonText(processor.getSlotName(slot));
                selectSlot(slot);
            }
        });
}

void DsampleLibraryAudioProcessorEditor::exportSelectedSample()
{
    auto chooser = std::make_shared<juce::FileChooser>("Export selected sample",
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory), "*.wav");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this, chooser](const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file == juce::File()) return;
            auto data = processor.getWaveformCopy(selectedSlot);
            if (data.getNumSamples() == 0) return;
            file = file.withFileExtension("wav");
            file.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> stream(file.createOutputStream());
            if (stream)
            {
                // The writer takes ownership of the stream only when it is created successfully.
                std::unique_ptr<juce::AudioFormatWriter> writer(wav.createWriterFor(
                    stream.get(), processor.getSlotSampleRate(selectedSlot),
                    static_cast<unsigned int>(data.getNumChannels()), 24, {}, 0));
                if (writer)
                {
                    stream.release();
                    writer->writeFromAudioSampleBuffer(data, 0, data.getNumSamples());
                }
            }
        });
}

void DsampleLibraryAudioProcessorEditor::renderGrainMix()
{
    if (processor.getNumLoadedSlots() == 0)
    {
        juce::AlertWindow::showMessageBoxAsync(juce::AlertWindow::WarningIcon, "Render Mix",
            "Load at least one sample before rendering a grain mix.");
        return;
    }
    const double seconds = (double) juce::jmax(15, renderLengthBox.getSelectedId());
    auto chooser = std::make_shared<juce::FileChooser>("Save grain mix",
        juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Grain Mix.wav"), "*.wav");
    chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
        [this, chooser, seconds](const juce::FileChooser& fc)
        {
            auto file = fc.getResult();
            if (file == juce::File()) return;
            file = file.withFileExtension("wav");
            constexpr double rate = 48000.0;
            const auto mix = processor.renderGrainMix(seconds, rate);
            file.deleteFile();
            juce::WavAudioFormat wav;
            std::unique_ptr<juce::OutputStream> stream(file.createOutputStream());
            bool ok = false;
            if (stream)
            {
                std::unique_ptr<juce::AudioFormatWriter> writer(wav.createWriterFor(stream.get(), rate, 2, 24, {}, 0));
                if (writer != nullptr)
                {
                    stream.release();
                    ok = writer->writeFromAudioSampleBuffer(mix, 0, mix.getNumSamples());
                }
            }
            juce::AlertWindow::showMessageBoxAsync(ok ? juce::AlertWindow::InfoIcon : juce::AlertWindow::WarningIcon,
                "Render Mix", ok ? "Saved " + file.getFileName() : "Could not write " + file.getFullPathName());
        });
}

void DsampleLibraryAudioProcessorEditor::updateWaveform()
{
    const auto audio = processor.getWaveformCopy(selectedSlot);
    const int width = waveW - 8;
    peaks.assign((size_t) width, 0.0f);
    const int samples = audio.getNumSamples();
    if (samples == 0) return;
    for (int x = 0; x < width; ++x)
    {
        const int start = (int) ((juce::int64) x * samples / width);
        const int end = juce::jmin(samples, juce::jmax(start + 1, (int) ((juce::int64) (x + 1) * samples / width)));
        float peak = 0.0f;
        for (int c = 0; c < audio.getNumChannels(); ++c)
            peak = juce::jmax(peak, audio.getMagnitude(c, start, end - start));
        peaks[(size_t) x] = peak;
    }
}

void DsampleLibraryAudioProcessorEditor::drawWaveform(juce::Graphics& g, juce::Rectangle<int> area)
{
    g.setColour(juce::Colour(0xff101214));
    g.fillRoundedRectangle(area.toFloat(), 5.0f);
    g.setColour(juce::Colour(0xff42464b));
    g.drawRect(area);
    if (peaks.empty() || processor.getFileName(selectedSlot).isEmpty()) return;

    g.setColour(orange);
    const int cy = area.getCentreY();
    for (size_t x = 0; x < peaks.size(); ++x)
    {
        const float h = peaks[x] * (area.getHeight() * 0.44f);
        g.drawVerticalLine(area.getX() + 4 + (int) x, (float) cy - h, (float) cy + h);
    }

    if (processor.isGrainEnabled())
    {
        // Grain playhead and spray zone.
        const float ph = processor.getGrainPlayhead();
        const float spray = processor.getGrainParam(gSpray) * 0.5f;
        const float w = (float) (area.getWidth() - 8);
        const float x0 = (float) area.getX() + 4.0f;
        g.setColour(blue.withAlpha(0.22f));
        g.fillRect(juce::Rectangle<float>(x0 + juce::jmax(0.0f, ph - spray) * w, (float) area.getY() + 1.0f,
                                          (juce::jmin(1.0f, ph + spray) - juce::jmax(0.0f, ph - spray)) * w,
                                          (float) area.getHeight() - 2.0f));
        g.setColour(blue);
        g.drawVerticalLine((int) (x0 + ph * w), (float) area.getY() + 1.0f, (float) area.getBottom() - 1.0f);
    }
}

void DsampleLibraryAudioProcessorEditor::paint(juce::Graphics& g)
{
    g.fillAll(bg);
    g.setColour(panel2); g.fillRoundedRectangle(8, 8, 1164, 54, 8);
    g.setColour(orange); g.fillRect(8, 8, 5, 54);
    g.setColour(text); g.setFont(juce::FontOptions(14.0f));
    g.drawText("20 SLOT SAMPLE LIBRARY", 450, 24, 300, 22, juce::Justification::centred);
    g.setColour(panel); g.fillRoundedRectangle(8, 70, 825, 438, 8);
    g.setColour(panel); g.fillRoundedRectangle(840, 70, 332, 438, 8);
    g.setColour(panel); g.fillRoundedRectangle(8, 516, 1164, 132, 8);
    g.setColour(panel); g.fillRoundedRectangle(8, (float) grainPanelY, 1164, 150, 8);
    g.setColour(blue); g.fillRect(8, grainPanelY, 5, 150);
    g.setColour(panel2); g.fillRoundedRectangle(8, 814, 1164, 80, 8);

    g.setColour(text); g.setFont(juce::FontOptions(16.0f));
    g.drawText("SAMPLE GRID", 24, 76, 180, 22, juce::Justification::left);
    g.drawText("FILTER / SOUND SHAPING", 856, 76, 280, 22, juce::Justification::left);
    g.drawText("ENVELOPE", 856, 272, 200, 22, juce::Justification::left);
    g.drawText("GRAIN  -  GENERATIVE AMBIENT", 24, grainPanelY + 8, 300, 22, juce::Justification::left);
    g.drawText("WAVEFORM", 24, 820, 220, 22, juce::Justification::left);

    g.setFont(juce::FontOptions(11.0f));
    g.setColour(juce::Colours::lightgrey);
    for (int i = 0; i < numGrainParams; ++i)
        g.drawText(grainParamSpecs()[(size_t) i].label, 22 + i * grainKnobStep, grainKnobY - 16, 90, 14, juce::Justification::centred);

    drawWaveform(g, { waveX, waveY, waveW, waveH });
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
    editButton.setBounds(230, 568, 140, 36);

    // Grain panel
    const int by = grainPanelY + 6;
    grainOnButton.setBounds(330, by, 110, 26);
    freezeButton.setBounds(448, by, 90, 26);
    grainSourceBox.setBounds(546, by, 190, 26);
    grainInfoLabel.setBounds(740, by, 160, 26);
    renderLengthBox.setBounds(908, by, 90, 26);
    renderButton.setBounds(1006, by, 150, 26);
    for (int i = 0; i < numGrainParams; ++i)
        grainKnobs[(size_t) i].setBounds(22 + i * grainKnobStep, grainKnobY, 90, 84);

    // Bottom strip
    fileLabel.setBounds(24, 852, 220, 26);
    destinationBox.setBounds(830, 840, 140, 30);
    sendButton.setBounds(1000, 828, 150, 54);
}

void DsampleLibraryAudioProcessorEditor::timerCallback()
{
    const float ph = processor.isGrainEnabled() ? processor.getGrainPlayhead() : -1.0f;
    if (std::abs(ph - lastPlayhead) > 0.0005f)
    {
        lastPlayhead = ph;
        repaint(waveX - 2, waveY - 2, waveW + 4, waveH + 4);
    }
}
