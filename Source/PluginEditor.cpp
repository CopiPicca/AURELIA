#include "PluginEditor.h"

#if JucePlugin_Build_Standalone
 #include <juce_audio_devices/juce_audio_devices.h>
 #include <juce_audio_utils/juce_audio_utils.h>
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

// =============================================================================
// LuxuryMeterPanel Implementation
// =============================================================================
float LuxuryMeterPanel::linearToNormDb (float linear) noexcept
{
    const float db = juce::Decibels::gainToDecibels (juce::jmax (linear, 1.0e-5f), -48.0f);
    return juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
}

void LuxuryMeterPanel::updateLevels (float inLinear, float outLinear, float grDb) noexcept
{
    constexpr float attackCoeff  = 0.65f;
    constexpr float releaseCoeff = 0.14f;
    constexpr int   holdDuration = 24; // ~0.8s at 30 Hz

    const float inNorm  = linearToNormDb (inLinear);
    const float outNorm = linearToNormDb (outLinear);
    const float clampedGr = juce::jlimit (0.0f, 18.0f, grDb);

    currentInDb  = juce::Decibels::gainToDecibels (juce::jmax (inLinear, 1.0e-5f), -60.0f);
    currentOutDb = juce::Decibels::gainToDecibels (juce::jmax (outLinear, 1.0e-5f), -60.0f);

    inSmoothNorm  += (inNorm - inSmoothNorm)   * (inNorm > inSmoothNorm ? attackCoeff : releaseCoeff);
    outSmoothNorm += (outNorm - outSmoothNorm) * (outNorm > outSmoothNorm ? attackCoeff : releaseCoeff);
    grSmoothDb    += (clampedGr - grSmoothDb)  * (clampedGr > grSmoothDb ? 0.70f : 0.16f);

    if (inSmoothNorm >= inPeakNorm)
    {
        inPeakNorm   = inSmoothNorm;
        inHoldFrames = holdDuration;
    }
    else if (inHoldFrames > 0)
    {
        --inHoldFrames;
    }
    else
    {
        inPeakNorm = juce::jmax (inSmoothNorm, inPeakNorm - 0.025f);
    }

    if (outSmoothNorm >= outPeakNorm)
    {
        outPeakNorm   = outSmoothNorm;
        outHoldFrames = holdDuration;
    }
    else if (outHoldFrames > 0)
    {
        --outHoldFrames;
    }
    else
    {
        outPeakNorm = juce::jmax (outSmoothNorm, outPeakNorm - 0.025f);
    }

    if (grSmoothDb >= grPeakDb)
    {
        grPeakDb     = grSmoothDb;
        grHoldFrames = holdDuration;
    }
    else if (grHoldFrames > 0)
    {
        --grHoldFrames;
    }
    else
    {
        grPeakDb = juce::jmax (grSmoothDb, grPeakDb - 0.35f);
    }

    repaint();
}

void LuxuryMeterPanel::drawLedStrip (juce::Graphics& g,
                                     juce::Rectangle<float> barBounds,
                                     float normValue,
                                     float peakHoldNorm,
                                     bool isGainReduction)
{
    constexpr int numSegments = 22;
    constexpr float gap       = 2.2f;
    const float segWidth      = (barBounds.getWidth() - gap * static_cast<float> (numSegments - 1))
                              / static_cast<float> (numSegments);

    const int peakSegment = juce::jlimit (-1, numSegments - 1,
                                          static_cast<int> (std::floor (peakHoldNorm * numSegments)) - 1);

    for (int i = 0; i < numSegments; ++i)
    {
        const float segNorm = static_cast<float> (i + 1) / static_cast<float> (numSegments);
        const float x = barBounds.getX() + static_cast<float> (i) * (segWidth + gap);
        const juce::Rectangle<float> segRect (x, barBounds.getY(), segWidth, barBounds.getHeight());

        juce::Colour ledColour;
        if (isGainReduction)
        {
            ledColour = (segNorm > 0.72f) ? AureliaColors::meterAmber : AureliaColors::goldPrimary;
        }
        else
        {
            if (segNorm >= 0.94f)
                ledColour = AureliaColors::meterRed;
            else if (segNorm >= 0.80f)
                ledColour = AureliaColors::meterAmber;
            else
                ledColour = AureliaColors::goldBright;
        }

        const bool isLit  = (normValue >= segNorm - (0.5f / static_cast<float> (numSegments)));
        const bool isPeak = (peakHoldNorm > 0.02f && i == peakSegment);

        if (isLit || isPeak)
        {
            g.setColour (ledColour.withAlpha (0.22f));
            g.fillRoundedRectangle (segRect.expanded (1.0f), 1.5f);

            g.setColour (ledColour);
            g.fillRoundedRectangle (segRect, 1.2f);
        }
        else
        {
            g.setColour (juce::Colour (0xff1a1d24));
            g.fillRoundedRectangle (segRect, 1.2f);
        }
    }
}

void LuxuryMeterPanel::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    // Recessed matte meter chassis
    g.setColour (AureliaColors::panelInset);
    g.fillRoundedRectangle (bounds, 6.0f);

    g.setColour (AureliaColors::goldHairline.withAlpha (0.30f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

    // Header row
    auto inner = bounds.reduced (12.0f, 8.0f);
    auto titleRow = inner.removeFromTop (16.0f);

    g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
    g.setColour (AureliaColors::goldPrimary.withAlpha (0.90f));
    g.drawText ("SIGNAL & DYNAMICS METERING", titleRow.withTrimmedRight (75.0f),
                juce::Justification::centredLeft);

    g.setFont (juce::Font (juce::FontOptions (9.5f, juce::Font::plain)));
    g.setColour (AureliaColors::mutedText);
    g.drawText ("CEILING -0.5 dBFS", titleRow, juce::Justification::centredRight);

    inner.removeFromTop (4.0f);

    const float rowH = inner.getHeight() / 3.0f;

    auto drawRow = [&] (int rowIdx, const juce::String& label, float normVal,
                        float peakNorm, const juce::String& readoutText, bool isGr)
    {
        auto row = inner.withY (inner.getY() + static_cast<float> (rowIdx) * rowH).withHeight (rowH);
        row = row.reduced (0.0f, 3.0f);

        auto labelArea   = row.removeFromLeft (32.0f);
        auto readoutArea = row.removeFromRight (52.0f);
        auto barArea     = row.reduced (4.0f, 3.0f);

        g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::bold)));
        g.setColour (isGr ? AureliaColors::meterAmber : AureliaColors::ivoryText);
        g.drawText (label, labelArea, juce::Justification::centredLeft);

        drawLedStrip (g, barArea, normVal, peakNorm, isGr);

        g.setFont (juce::Font (juce::FontOptions (10.5f, juce::Font::plain)));
        g.setColour (AureliaColors::goldBright.withAlpha (0.92f));
        g.drawText (readoutText, readoutArea, juce::Justification::centredRight);
    };

    const auto formatPeak = [] (float db) -> juce::String
    {
        if (db <= -59.0f)
            return "-inf dB";
        return juce::String (db, 1) + " dB";
    };

    const juce::String grText = (grSmoothDb < 0.1f)
        ? "0.0 dB"
        : ("-" + juce::String (grSmoothDb, 1) + " dB");

    drawRow (0, "IN",  inSmoothNorm,  inPeakNorm,  formatPeak (currentInDb),  false);
    drawRow (1, "GR",  juce::jlimit (0.0f, 1.0f, grSmoothDb / 18.0f),
                       juce::jlimit (0.0f, 1.0f, grPeakDb   / 18.0f), grText, true);
    drawRow (2, "OUT", outSmoothNorm, outPeakNorm, formatPeak (currentOutDb), false);
}

// =============================================================================
// AureliaVocalAudioProcessorEditor Implementation
// =============================================================================
AureliaVocalAudioProcessorEditor::AureliaVocalAudioProcessorEditor (AureliaVocalAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&lookAndFeel);
    setSize (780, 460);

    // Preset Selector ComboBox
    presetBox.addItemList (audioProcessor.getPresetManager().getPresetNames(), 1);
    presetBox.setSelectedId (audioProcessor.getPresetManager().getCurrentPresetIndex() + 1,
                             juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0)
            audioProcessor.getPresetManager().loadPreset (idx);
    };
    addAndMakeVisible (presetBox);

    // A/B Bypass Toggle
    bypassButton.setClickingTogglesState (true);
    bypassButton.onStateChange = [this]
    {
        bypassButton.setButtonText (bypassButton.getToggleState() ? "BYPASSED" : "A/B BYPASS");
    };
    addAndMakeVisible (bypassButton);

    // Native Mic Setup / Host Info Button
    micSetupButton.setTooltip (juce::JUCEApplicationBase::isStandaloneApp()
                                   ? "Select Windows Microphone & Audio Output Device"
                                   : "Host Audio & Microphone Routing Status");
    micSetupButton.onClick = [this] { openMicSetup(); };
    addAndMakeVisible (micSetupButton);

    // Configure 4 Hero Knobs
    configureKnob (thicknessSlider, " %", 1);
    configureKnob (warmthSlider,    " %", 1);
    configureKnob (airSlider,       " %", 1);
    configureKnob (compSlider,      " %", 1);

    // Configure 3 Utility Trim Knobs
    configureKnob (inputGainSlider,   " dB", 1);
    configureKnob (hpfFreqSlider,     " Hz", 0);
    configureKnob (outputLevelSlider, " dB", 1);

    // Meter Panel
    addAndMakeVisible (meterPanel);

    // Attach APVTS
    auto& apvts = audioProcessor.getAPVTS();
    thicknessAttachment   = std::make_unique<SliderAttachment> (apvts, AureliaParams::thickness,   thicknessSlider);
    warmthAttachment      = std::make_unique<SliderAttachment> (apvts, AureliaParams::warmth,      warmthSlider);
    airAttachment         = std::make_unique<SliderAttachment> (apvts, AureliaParams::air,         airSlider);
    compAttachment        = std::make_unique<SliderAttachment> (apvts, AureliaParams::comp,        compSlider);
    inputGainAttachment   = std::make_unique<SliderAttachment> (apvts, AureliaParams::inputGain,   inputGainSlider);
    hpfFreqAttachment     = std::make_unique<SliderAttachment> (apvts, AureliaParams::hpfFreq,     hpfFreqSlider);
    outputLevelAttachment = std::make_unique<SliderAttachment> (apvts, AureliaParams::outputLevel, outputLevelSlider);
    bypassAttachment      = std::make_unique<ButtonAttachment> (apvts, AureliaParams::bypass,      bypassButton);

    bypassButton.setButtonText (bypassButton.getToggleState() ? "BYPASSED" : "A/B BYPASS");

    startTimerHz (30);
}

AureliaVocalAudioProcessorEditor::~AureliaVocalAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void AureliaVocalAudioProcessorEditor::configureKnob (juce::Slider& slider,
                                                      const juce::String& suffix,
                                                      int decimals)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 72, 20);
    slider.setTextValueSuffix (suffix);
    slider.setNumDecimalPlacesToDisplay (decimals);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                juce::MathConstants<float>::pi * 2.75f,
                                true);
    addAndMakeVisible (slider);
}

void AureliaVocalAudioProcessorEditor::openMicSetup()
{
    if (juce::JUCEApplicationBase::isStandaloneApp())
    {
       #if JucePlugin_Build_Standalone
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
        {
            holder->showAudioSettingsDialog();
            return;
        }
       #endif
    }

    const int inCh  = audioProcessor.getTotalNumInputChannels();
    const int outCh = audioProcessor.getTotalNumOutputChannels();
    const double sr = audioProcessor.getSampleRate();

    const juce::String statusMsg =
        "AureliaVocal is running inside a VST3 host DAW.\n\n"
        "Microphone selection and WASAPI / DirectSound device routing are managed "
        "directly by your host (e.g. Audacity -> Audio Setup -> Recording Device).\n\n"
        "Active Stream: " + juce::String (inCh) + " In / " + juce::String (outCh)
        + " Out @ " + juce::String (sr > 0.0 ? sr : 48000.0, 0) + " Hz";

    juce::AlertWindow::showMessageBoxAsync (
        juce::MessageBoxIconType::InfoIcon,
        "AureliaVocal — Host Audio Routing",
        statusMsg,
        "OK",
        this);
}

void AureliaVocalAudioProcessorEditor::timerCallback()
{
    meterPanel.updateLevels (audioProcessor.getInputPeakLinear(),
                             audioProcessor.getOutputPeakLinear(),
                             audioProcessor.getGainReductionDb());

    const int expectedId = audioProcessor.getPresetManager().getCurrentPresetIndex() + 1;
    if (presetBox.getSelectedId() != expectedId)
        presetBox.setSelectedId (expectedId, juce::dontSendNotification);
}

void AureliaVocalAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    // 1. Top Header Bar
    headerBounds = area.removeFromTop (60);
    auto headerInner = headerBounds.reduced (18, 14);

    micSetupButton.setBounds (headerInner.removeFromRight (96));
    headerInner.removeFromRight (8);
    bypassButton.setBounds (headerInner.removeFromRight (94));
    headerInner.removeFromRight (10);
    presetBox.setBounds (headerInner.removeFromRight (255));

    // 2. Center Main Stage (4 Hero Knob Cards)
    auto content = area.reduced (18, 10);
    auto heroRow = content.removeFromTop (240);

    const int cardGap   = 12;
    const int cardWidth = (heroRow.getWidth() - cardGap * 3) / 4;

    juce::Slider* heroSliders[4] = { &thicknessSlider, &warmthSlider, &airSlider, &compSlider };
    for (int i = 0; i < 4; ++i)
    {
        auto card = heroRow.removeFromLeft (cardWidth);
        heroCardBounds[static_cast<size_t> (i)] = card;

        auto sliderArea = card.reduced (14, 10);
        sliderArea.removeFromTop (42); // space for title + subtitle
        heroSliders[i]->setBounds (sliderArea);

        if (i < 3)
            heroRow.removeFromLeft (cardGap);
    }

    content.removeFromTop (10);

    // 3. Bottom Utility Strip (3 Trim Knobs on Left + Gold LED Meter Panel on Right)
    auto bottomRow = content;
    utilityPanelBounds = bottomRow.removeFromLeft (386);
    bottomRow.removeFromLeft (12);
    meterPanel.setBounds (bottomRow);

    auto utilInner = utilityPanelBounds.reduced (10, 6);
    utilInner.removeFromTop (15); // strip label space
    const int utilSlotW = utilInner.getWidth() / 3;

    juce::Slider* utilSliders[3] = { &inputGainSlider, &hpfFreqSlider, &outputLevelSlider };
    for (int i = 0; i < 3; ++i)
    {
        auto slot = utilInner.removeFromLeft (utilSlotW);
        utilitySlotBounds[static_cast<size_t> (i)] = slot;
        utilSliders[i]->setBounds (slot.reduced (4, 0).withTrimmedTop (14));
    }
}

void AureliaVocalAudioProcessorEditor::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    // Deep matte obsidian background with subtle brushed-metal vignette gradient
    juce::ColourGradient bgVignette (juce::Colour (0xff15171e), bounds.getCentreX(), bounds.getCentreY(),
                                     AureliaColors::bgObsidian, 0.0f, 0.0f, true);
    g.setGradientFill (bgVignette);
    g.fillRect (bounds);

    // Subtle horizontal brushed-metal texture lines
    g.setColour (juce::Colours::white.withAlpha (0.012f));
    for (int y = 0; y < getHeight(); y += 3)
        g.fillRect (0, y, getWidth(), 1);

    // Outer luxury hairline frame
    g.setColour (AureliaColors::goldHairline.withAlpha (0.35f));
    g.drawRoundedRectangle (bounds.reduced (4.0f), 6.0f, 1.0f);

    // -------------------------------------------------------------------------
    // Header Bar Painting
    // -------------------------------------------------------------------------
    {
        const auto hb = headerBounds.toFloat();
        juce::ColourGradient headerGrad (juce::Colour (0xff171a22), 0.0f, hb.getY(),
                                         juce::Colour (0xff0e1015), 0.0f, hb.getBottom(), false);
        g.setGradientFill (headerGrad);
        g.fillRect (hb.reduced (5.0f, 4.0f));

        // Gold hairline divider under header
        g.setColour (AureliaColors::goldHairline.withAlpha (0.35f));
        g.fillRect (14.0f, hb.getBottom() - 1.0f, bounds.getWidth() - 28.0f, 1.0f);

        // Engraved Gold Crest Emblem
        const float crestX = 22.0f;
        const float crestY = hb.getCentreY();
        g.setColour (AureliaColors::goldPrimary);
        g.drawEllipse (crestX, crestY - 11.0f, 22.0f, 22.0f, 1.4f);

        juce::Path diamond;
        diamond.startNewSubPath (crestX + 11.0f, crestY - 6.5f);
        diamond.lineTo (crestX + 16.5f, crestY);
        diamond.lineTo (crestX + 11.0f, crestY + 6.5f);
        diamond.lineTo (crestX + 5.5f, crestY);
        diamond.closeSubPath();
        g.setColour (AureliaColors::goldBright);
        g.fillPath (diamond);

        // Brand Typography
        g.setFont (juce::Font (juce::FontOptions (17.5f, juce::Font::bold)));
        g.setColour (AureliaColors::ivoryText);
        g.drawText ("A U R E L I A   V O C A L",
                    54, static_cast<int> (hb.getY()) + 10, 230, 22,
                    juce::Justification::centredLeft);

        g.setFont (juce::Font (juce::FontOptions (9.2f, juce::Font::bold)));
        g.setColour (AureliaColors::goldPrimary.withAlpha (0.85f));
        g.drawText ("LUXURY BROADCAST HARMONIC CONSOLE",
                    55, static_cast<int> (hb.getY()) + 32, 230, 14,
                    juce::Justification::centredLeft);
    }

    // -------------------------------------------------------------------------
    // Center Main Stage Hero Cards
    // -------------------------------------------------------------------------
    static constexpr const char* heroTitles[4] =
    {
        "T H I C K N E S S",
        "W A R M T H",
        "A I R",
        "C O M P R E S S I O N"
    };
    static constexpr const char* heroSubtitles[4] =
    {
        "145 HZ PROXIMITY + DE-BOX",
        "4X TUBE HARMONIC DRIVE",
        "11.5 KHZ SILK SHELF",
        "BROADCAST VOCAL GLUE"
    };

    auto drawGoldScrew = [&] (float cx, float cy)
    {
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.fillEllipse (cx - 3.0f, cy - 3.0f, 6.0f, 6.0f);
        g.setColour (AureliaColors::goldAntique.withAlpha (0.75f));
        g.fillEllipse (cx - 2.3f, cy - 2.3f, 4.6f, 4.6f);
        g.setColour (AureliaColors::goldBright.withAlpha (0.45f));
        g.drawLine (cx - 1.4f, cy - 1.4f, cx + 1.4f, cy + 1.4f, 0.8f);
    };

    for (size_t i = 0; i < 4; ++i)
    {
        const auto card = heroCardBounds[i].toFloat();

        juce::ColourGradient cardGrad (juce::Colour (0xff171a22), card.getX(), card.getY(),
                                       juce::Colour (0xff101217), card.getX(), card.getBottom(), false);
        g.setGradientFill (cardGrad);
        g.fillRoundedRectangle (card, 6.0f);

        g.setColour (AureliaColors::goldHairline.withAlpha (0.30f));
        g.drawRoundedRectangle (card.reduced (0.5f), 6.0f, 1.0f);

        // Corner hardware screws
        drawGoldScrew (card.getX() + 9.0f,     card.getY() + 9.0f);
        drawGoldScrew (card.getRight() - 9.0f, card.getY() + 9.0f);
        drawGoldScrew (card.getX() + 9.0f,     card.getBottom() - 9.0f);
        drawGoldScrew (card.getRight() - 9.0f, card.getBottom() - 9.0f);

        // Title & Subtitle
        g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
        g.setColour (AureliaColors::ivoryText);
        g.drawText (heroTitles[i],
                    static_cast<int> (card.getX()) + 8,
                    static_cast<int> (card.getY()) + 12,
                    static_cast<int> (card.getWidth()) - 16, 18,
                    juce::Justification::centred);

        g.setFont (juce::Font (juce::FontOptions (8.8f, juce::Font::bold)));
        g.setColour (AureliaColors::goldPrimary.withAlpha (0.85f));
        g.drawText (heroSubtitles[i],
                    static_cast<int> (card.getX()) + 8,
                    static_cast<int> (card.getY()) + 30,
                    static_cast<int> (card.getWidth()) - 16, 13,
                    juce::Justification::centred);
    }

    // -------------------------------------------------------------------------
    // Bottom Utility Strip Panel
    // -------------------------------------------------------------------------
    {
        const auto up = utilityPanelBounds.toFloat();
        g.setColour (AureliaColors::panelSurface);
        g.fillRoundedRectangle (up, 6.0f);

        g.setColour (AureliaColors::goldHairline.withAlpha (0.30f));
        g.drawRoundedRectangle (up.reduced (0.5f), 6.0f, 1.0f);

        g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
        g.setColour (AureliaColors::goldPrimary.withAlpha (0.90f));
        g.drawText ("PREAMP & FILTER UTILITY",
                    static_cast<int> (up.getX()) + 14,
                    static_cast<int> (up.getY()) + 7,
                    220, 14,
                    juce::Justification::centredLeft);

        static constexpr const char* utilLabels[3] =
        {
            "INPUT GAIN",
            "HPF FREQ",
            "OUTPUT LEVEL"
        };

        for (size_t i = 0; i < 3; ++i)
        {
            const auto slot = utilitySlotBounds[i];
            g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::bold)));
            g.setColour (AureliaColors::mutedText.brighter (0.25f));
            g.drawText (utilLabels[i], slot.getX(), slot.getY(), slot.getWidth(), 14,
                        juce::Justification::centred);
        }
    }
}
