#pragma once

#include <JuceHeader.h>
#include "PresetManager.h"
#include <atomic>
#include <cmath>
#include <memory>

class AureliaVocalAudioProcessor : public juce::AudioProcessor
{
public:
    AureliaVocalAudioProcessor();
    ~AureliaVocalAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    PresetManager& getPresetManager() noexcept { return presetManager; }

    float getInputPeakLinear() const noexcept  { return inputPeakLinear.load (std::memory_order_relaxed); }
    float getOutputPeakLinear() const noexcept { return outputPeakLinear.load (std::memory_order_relaxed); }
    float getGainReductionDb() const noexcept  { return gainReductionDb.load (std::memory_order_relaxed); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    struct TubeTransferFunction
    {
        float driveK   = 1.0f;
        float invTanhK = 1.0f / std::tanh (1.0f);
        float mix      = 0.0f;
        float makeup   = 1.0f;

        void setWarmth (float warmthNorm) noexcept
        {
            mix      = juce::jlimit (0.0f, 1.0f, warmthNorm);
            driveK   = 1.0f + mix * 3.5f;
            invTanhK = 1.0f / std::tanh (driveK);

            const float smallSignalGain = driveK * invTanhK;
            makeup = 1.0f / std::pow (smallSignalGain, 0.72f);
        }

        float operator() (float x) const noexcept
        {
            if (mix <= 0.0001f)
                return x;

            // Asymmetric tube/transformer soft-clipping combining 2nd & 3rd harmonics
            const float cx = juce::jlimit (-2.5f, 2.5f, x);
            const float saturated = std::tanh (driveK * cx + 0.15f * cx * cx) * invTanhK;
            return x + mix * (saturated * makeup - x);
        }
    };

    using StereoFilter = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
                                                        juce::dsp::IIR::Coefficients<float>>;

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presetManager;

    // Raw atomic parameter pointers (lock-free access in processBlock)
    std::atomic<float>* inputGainParam   = nullptr;
    std::atomic<float>* hpfFreqParam     = nullptr;
    std::atomic<float>* thicknessParam   = nullptr;
    std::atomic<float>* warmthParam      = nullptr;
    std::atomic<float>* airParam         = nullptr;
    std::atomic<float>* compParam        = nullptr;
    std::atomic<float>* outputLevelParam = nullptr;
    std::atomic<float>* bypassParam      = nullptr;

    // Click-free parameter smoothers
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smoothedInputGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>         smoothedHpfFreq;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>         smoothedThickness;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>         smoothedWarmth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>         smoothedAir;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>         smoothedComp;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> smoothedOutputGain;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear>         smoothedBypassWet;

    // Serial DSP chain
    StereoFilter hpfFilter;
    StereoFilter mudCutFilter;
    StereoFilter proximityFilter;
    StereoFilter dcBlockFilter;
    StereoFilter airShelfFilter;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    juce::dsp::WaveShaper<float, TubeTransferFunction> tubeShaper;

    juce::dsp::Compressor<float> compressor;
    juce::dsp::Limiter<float>    limiter;

    juce::AudioBuffer<float> dryBuffer;
    double currentSampleRate = 48000.0;

    // Lock-free telemetry for UI meters
    std::atomic<float> inputPeakLinear  { 0.0f };
    std::atomic<float> outputPeakLinear { 0.0f };
    std::atomic<float> gainReductionDb  { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AureliaVocalAudioProcessor)
};
