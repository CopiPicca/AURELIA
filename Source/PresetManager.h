#pragma once

#include <JuceHeader.h>
#include <array>

namespace AureliaParams
{
    inline constexpr const char* inputGain   = "inputGain";
    inline constexpr const char* hpfFreq     = "hpfFreq";
    inline constexpr const char* thickness   = "thickness";
    inline constexpr const char* warmth      = "warmth";
    inline constexpr const char* air         = "air";
    inline constexpr const char* comp        = "comp";
    inline constexpr const char* outputLevel = "outputLevel";
    inline constexpr const char* bypass      = "bypass";
}

class PresetManager
{
public:
    struct FactoryPreset
    {
        const char* name;
        float inputGain;
        float hpfFreq;
        float thickness;
        float warmth;
        float air;
        float comp;
        float outputLevel;
        bool  bypass;
    };

    explicit PresetManager (juce::AudioProcessorValueTreeState& state)
        : apvts (state)
    {
        apvts.state.setProperty ("currentPreset", currentPresetIndex, nullptr);
    }

    static constexpr int getNumPresets() noexcept { return static_cast<int> (presets.size()); }

    const std::array<FactoryPreset, 6>& getPresets() const noexcept { return presets; }

    juce::StringArray getPresetNames() const
    {
        juce::StringArray names;
        for (const auto& preset : presets)
            names.add (preset.name);
        return names;
    }

    int getCurrentPresetIndex() const noexcept { return currentPresetIndex; }

    void setCurrentPresetIndex (int index) noexcept
    {
        currentPresetIndex = juce::jlimit (0, getNumPresets() - 1, index);
        apvts.state.setProperty ("currentPreset", currentPresetIndex, nullptr);
    }

    void loadPreset (int index)
    {
        const int clamped = juce::jlimit (0, getNumPresets() - 1, index);
        const auto& preset = presets[static_cast<size_t> (clamped)];

        setParameterValue (AureliaParams::inputGain,   preset.inputGain);
        setParameterValue (AureliaParams::hpfFreq,     preset.hpfFreq);
        setParameterValue (AureliaParams::thickness,   preset.thickness);
        setParameterValue (AureliaParams::warmth,      preset.warmth);
        setParameterValue (AureliaParams::air,         preset.air);
        setParameterValue (AureliaParams::comp,        preset.comp);
        setParameterValue (AureliaParams::outputLevel, preset.outputLevel);
        setParameterValue (AureliaParams::bypass,      preset.bypass ? 1.0f : 0.0f);

        setCurrentPresetIndex (clamped);
    }

    std::unique_ptr<juce::XmlElement> createStateXml() const
    {
        auto state = apvts.copyState();
        state.setProperty ("currentPreset", currentPresetIndex, nullptr);
        return state.createXml();
    }

    void restoreStateFromXml (const juce::XmlElement* xmlState)
    {
        if (xmlState != nullptr && xmlState->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xmlState);
            apvts.replaceState (tree);

            const int savedIndex = static_cast<int> (tree.getProperty ("currentPreset", 0));
            currentPresetIndex = juce::jlimit (0, getNumPresets() - 1, savedIndex);
        }
    }

private:
    void setParameterValue (const char* paramID, float plainValue)
    {
        if (auto* param = apvts.getParameter (paramID))
        {
            const float normalized = juce::jlimit (0.0f, 1.0f, param->convertTo0to1 (plainValue));
            param->beginChangeGesture();
            param->setValueNotifyingHost (normalized);
            param->endChangeGesture();
        }
    }

    juce::AudioProcessorValueTreeState& apvts;
    int currentPresetIndex = 0;

    static constexpr std::array<FactoryPreset, 6> presets
    {{
        {
            "01. Broadcast Velvet (Podcast & Voiceover)",
            3.0f,   // inputGain (dB)
            80.0f,  // hpfFreq (Hz)
            62.0f,  // thickness (%)
            55.0f,  // warmth (%)
            45.0f,  // air (%)
            58.0f,  // comp (%)
            0.0f,   // outputLevel (dB)
            false   // bypass
        },
        {
            "02. Cheap Mic Rescue (BM-800 / Headset Fix)",
            8.0f,
            95.0f,
            72.0f,
            78.0f,
            25.0f,
            65.0f,
            -0.5f,
            false
        },
        {
            "03. Studio Condenser U87 Style",
            2.0f,
            75.0f,
            45.0f,
            42.0f,
            75.0f,
            45.0f,
            0.0f,
            false
        },
        {
            "04. Deep Cinematic Trailer",
            4.0f,
            62.0f,
            92.0f,
            70.0f,
            30.0f,
            80.0f,
            -0.5f,
            false
        },
        {
            "05. Acoustic & Streaming Crisp",
            4.0f,
            100.0f,
            35.0f,
            30.0f,
            68.0f,
            60.0f,
            0.5f,
            false
        },
        {
            "06. Bypass / Flat Reference",
            0.0f,
            60.0f,
            0.0f,
            0.0f,
            0.0f,
            0.0f,
            0.0f,
            true
        }
    }};
};
