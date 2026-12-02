#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "LuxuryLookAndFeel.h"

class LuxuryMeterPanel : public juce::Component
{
public:
    LuxuryMeterPanel() = default;

    void updateLevels (float inLinear, float outLinear, float grDb) noexcept;
    void paint (juce::Graphics& g) override;

private:
    static float linearToNormDb (float linear) noexcept;
    static void drawLedStrip (juce::Graphics& g,
                              juce::Rectangle<float> barBounds,
                              float normValue,
                              float peakHoldNorm,
                              bool isGainReduction);

    float inSmoothNorm  = 0.0f;
    float inPeakNorm    = 0.0f;
    int   inHoldFrames  = 0;

    float outSmoothNorm = 0.0f;
    float outPeakNorm   = 0.0f;
    int   outHoldFrames = 0;

    float grSmoothDb    = 0.0f;
    float grPeakDb      = 0.0f;
    int   grHoldFrames  = 0;

    float currentInDb   = -60.0f;
    float currentOutDb  = -60.0f;
};

class AureliaVocalAudioProcessorEditor : public juce::AudioProcessorEditor,
                                         private juce::Timer
{
public:
    explicit AureliaVocalAudioProcessorEditor (AureliaVocalAudioProcessor&);
    ~AureliaVocalAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void openMicSetup();
    void configureKnob (juce::Slider& slider, const juce::String& suffix, int decimals);

    AureliaVocalAudioProcessor& audioProcessor;
    LuxuryGoldLookAndFeel lookAndFeel;

    // Header Controls
    juce::ComboBox   presetBox;
    juce::TextButton bypassButton { "A/B BYPASS" };
    juce::TextButton micSetupButton { "MIC SETUP" };

    // 4 Hero Knobs
    juce::Slider thicknessSlider;
    juce::Slider warmthSlider;
    juce::Slider airSlider;
    juce::Slider compSlider;

    // 3 Utility Trim Knobs
    juce::Slider inputGainSlider;
    juce::Slider hpfFreqSlider;
    juce::Slider outputLevelSlider;

    // Real-time Gold LED Meter Panel
    LuxuryMeterPanel meterPanel;

    // APVTS Attachments
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    std::unique_ptr<SliderAttachment> thicknessAttachment;
    std::unique_ptr<SliderAttachment> warmthAttachment;
    std::unique_ptr<SliderAttachment> airAttachment;
    std::unique_ptr<SliderAttachment> compAttachment;
    std::unique_ptr<SliderAttachment> inputGainAttachment;
    std::unique_ptr<SliderAttachment> hpfFreqAttachment;
    std::unique_ptr<SliderAttachment> outputLevelAttachment;
    std::unique_ptr<ButtonAttachment> bypassAttachment;

    // Cached layout rectangles for painting hardware bezels & labels
    juce::Rectangle<int> headerBounds;
    std::array<juce::Rectangle<int>, 4> heroCardBounds;
    juce::Rectangle<int> utilityPanelBounds;
    std::array<juce::Rectangle<int>, 3> utilitySlotBounds;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AureliaVocalAudioProcessorEditor)
};
