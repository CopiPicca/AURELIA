#include "PluginProcessor.h"
#include "PluginEditor.h"

AureliaVocalAudioProcessor::AureliaVocalAudioProcessor()
    : AudioProcessor (BusesProperties()
                      .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "AURELIA_VOCAL_STATE", createParameterLayout()),
      presetManager (apvts)
{
    inputGainParam   = apvts.getRawParameterValue (AureliaParams::inputGain);
    hpfFreqParam     = apvts.getRawParameterValue (AureliaParams::hpfFreq);
    thicknessParam   = apvts.getRawParameterValue (AureliaParams::thickness);
    warmthParam      = apvts.getRawParameterValue (AureliaParams::warmth);
    airParam         = apvts.getRawParameterValue (AureliaParams::air);
    compParam        = apvts.getRawParameterValue (AureliaParams::comp);
    outputLevelParam = apvts.getRawParameterValue (AureliaParams::outputLevel);
    bypassParam      = apvts.getRawParameterValue (AureliaParams::bypass);

    // APVTS parameter defaults already match Preset 0 (01. Broadcast Velvet)
    presetManager.setCurrentPresetIndex (0);
}

juce::AudioProcessorValueTreeState::ParameterLayout AureliaVocalAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { AureliaParams::inputGain, 1 },
        "Input Gain",
        juce::NormalisableRange<float> (-12.0f, 24.0f, 0.1f),
        3.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { AureliaParams::hpfFreq, 1 },
        "HPF Freq",
        juce::NormalisableRange<float> (60.0f, 120.0f, 1.0f),
        80.0f,
        juce::AudioParameterFloatAttributes().withLabel ("Hz")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { AureliaParams::thickness, 1 },
        "Thickness",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        62.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { AureliaParams::warmth, 1 },
        "Warmth",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        55.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { AureliaParams::air, 1 },
        "Air",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        45.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { AureliaParams::comp, 1 },
        "Compression",
        juce::NormalisableRange<float> (0.0f, 100.0f, 0.1f),
        58.0f,
        juce::AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { AureliaParams::outputLevel, 1 },
        "Output Level",
        juce::NormalisableRange<float> (-18.0f, 12.0f, 0.1f),
        0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { AureliaParams::bypass, 1 },
        "Bypass",
        false));

    return { params.begin(), params.end() };
}

const juce::String AureliaVocalAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool AureliaVocalAudioProcessor::acceptsMidi() const  { return false; }
bool AureliaVocalAudioProcessor::producesMidi() const { return false; }
bool AureliaVocalAudioProcessor::isMidiEffect() const { return false; }
double AureliaVocalAudioProcessor::getTailLengthSeconds() const { return 0.0; }

int AureliaVocalAudioProcessor::getNumPrograms()
{
    return PresetManager::getNumPresets();
}

int AureliaVocalAudioProcessor::getCurrentProgram()
{
    return presetManager.getCurrentPresetIndex();
}

void AureliaVocalAudioProcessor::setCurrentProgram (int index)
{
    presetManager.loadPreset (index);
}

const juce::String AureliaVocalAudioProcessor::getProgramName (int index)
{
    const int clamped = juce::jlimit (0, PresetManager::getNumPresets() - 1, index);
    return presetManager.getPresets()[static_cast<size_t> (clamped)].name;
}

void AureliaVocalAudioProcessor::changeProgramName (int, const juce::String&) {}

void AureliaVocalAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 48000.0;

    const auto numChannels = static_cast<juce::uint32> (
        juce::jmax (1, juce::jmax (getTotalNumInputChannels(), getTotalNumOutputChannels())));
    const auto safeBlockSize = static_cast<juce::uint32> (juce::jmax (1, samplesPerBlock));

    juce::dsp::ProcessSpec spec;
    spec.sampleRate       = currentSampleRate;
    spec.maximumBlockSize = safeBlockSize;
    spec.numChannels      = numChannels;

    // Prepare filters
    hpfFilter.prepare (spec);
    mudCutFilter.prepare (spec);
    proximityFilter.prepare (spec);
    dcBlockFilter.prepare (spec);
    airShelfFilter.prepare (spec);

    hpfFilter.reset();
    mudCutFilter.reset();
    proximityFilter.reset();
    dcBlockFilter.reset();
    airShelfFilter.reset();

    // 4x Oversampling (factor = 2 => 2^2 = 4x) for alias-free harmonic saturation
    oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
        numChannels, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
    oversampling->initProcessing (static_cast<size_t> (safeBlockSize));
    oversampling->reset();

    setLatencySamples (static_cast<int> (std::round (oversampling->getLatencyInSamples())));

    juce::dsp::ProcessSpec oversampledSpec;
    oversampledSpec.sampleRate       = currentSampleRate * 4.0;
    oversampledSpec.maximumBlockSize = safeBlockSize * 4;
    oversampledSpec.numChannels      = numChannels;
    tubeShaper.prepare (oversampledSpec);
    tubeShaper.reset();

    // Compressor (Attack 12 ms, Release 85 ms, Ratio 3.5:1)
    compressor.prepare (spec);
    compressor.reset();
    compressor.setAttack  (12.0f);
    compressor.setRelease (85.0f);
    compressor.setRatio   (3.5f);

    // Brickwall Safety Limiter (Fixed -0.5 dBFS ceiling)
    limiter.prepare (spec);
    limiter.reset();
    limiter.setThreshold (-0.5f);
    limiter.setRelease   (40.0f);

    // Pre-allocate dry buffer off the audio thread
    dryBuffer.setSize (static_cast<int> (numChannels), juce::jmax (samplesPerBlock, 4096), false, true, false);

    // Initialize parameter smoothers
    smoothedInputGain.reset  (currentSampleRate, 0.020);
    smoothedHpfFreq.reset    (currentSampleRate, 0.025);
    smoothedThickness.reset  (currentSampleRate, 0.025);
    smoothedWarmth.reset     (currentSampleRate, 0.025);
    smoothedAir.reset        (currentSampleRate, 0.025);
    smoothedComp.reset       (currentSampleRate, 0.025);
    smoothedOutputGain.reset (currentSampleRate, 0.020);
    smoothedBypassWet.reset  (currentSampleRate, 0.015);

    smoothedInputGain.setCurrentAndTargetValue  (juce::Decibels::decibelsToGain (inputGainParam->load()));
    smoothedHpfFreq.setCurrentAndTargetValue    (hpfFreqParam->load());
    smoothedThickness.setCurrentAndTargetValue  (thicknessParam->load() * 0.01f);
    smoothedWarmth.setCurrentAndTargetValue     (warmthParam->load() * 0.01f);
    smoothedAir.setCurrentAndTargetValue        (airParam->load() * 0.01f);
    smoothedComp.setCurrentAndTargetValue       (compParam->load() * 0.01f);
    smoothedOutputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (outputLevelParam->load()));
    smoothedBypassWet.setCurrentAndTargetValue  (bypassParam->load() >= 0.5f ? 0.0f : 1.0f);
}

void AureliaVocalAudioProcessor::releaseResources()
{
    hpfFilter.reset();
    mudCutFilter.reset();
    proximityFilter.reset();
    dcBlockFilter.reset();
    airShelfFilter.reset();
    if (oversampling != nullptr)
        oversampling->reset();
    tubeShaper.reset();
    compressor.reset();
    limiter.reset();
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool AureliaVocalAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& mainOutput = layouts.getMainOutputChannelSet();
    const auto& mainInput  = layouts.getMainInputChannelSet();

    if (mainOutput != juce::AudioChannelSet::mono()
     && mainOutput != juce::AudioChannelSet::stereo())
        return false;

    // Allow mono->stereo routing when running in Standalone mode for mono mics on stereo outputs
    if (juce::JUCEApplicationBase::isStandaloneApp()
        && mainInput == juce::AudioChannelSet::mono()
        && mainOutput == juce::AudioChannelSet::stereo())
    {
        return true;
    }

    return mainInput == mainOutput;
}
#endif

void AureliaVocalAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int totalNumInputChannels  = getTotalNumInputChannels();
    const int totalNumOutputChannels = getTotalNumOutputChannels();
    const int numChannels            = buffer.getNumChannels();
    const int numSamples             = buffer.getNumSamples();

    if (numChannels <= 0 || numSamples <= 0)
        return;

    // Handle mono-to-stereo duplication (e.g., mono mic in Standalone) or clear unused output channels
    if (totalNumInputChannels == 1 && numChannels > 1)
    {
        for (int ch = 1; ch < numChannels; ++ch)
            buffer.copyFrom (ch, 0, buffer, 0, 0, numSamples);
    }
    else
    {
        for (int ch = totalNumInputChannels; ch < totalNumOutputChannels; ++ch)
        {
            if (ch < numChannels)
                buffer.clear (ch, 0, numSamples);
        }
    }

    // Snapshot dry signal for click-free A/B bypass crossfading
    const int dryCopyChannels = juce::jmin (numChannels, dryBuffer.getNumChannels());
    const int dryCopySamples  = juce::jmin (numSamples, dryBuffer.getNumSamples());
    for (int ch = 0; ch < dryCopyChannels; ++ch)
        dryBuffer.copyFrom (ch, 0, buffer, ch, 0, dryCopySamples);

    // Measure raw input peak for metering
    float rawInPeak = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
        rawInPeak = juce::jmax (rawInPeak, buffer.getMagnitude (ch, 0, numSamples));
    inputPeakLinear.store (rawInPeak, std::memory_order_relaxed);

    // Update target values for smoothers
    smoothedInputGain.setTargetValue  (juce::Decibels::decibelsToGain (inputGainParam->load()));
    smoothedHpfFreq.setTargetValue    (hpfFreqParam->load());
    smoothedThickness.setTargetValue  (thicknessParam->load() * 0.01f);
    smoothedWarmth.setTargetValue     (warmthParam->load() * 0.01f);
    smoothedAir.setTargetValue        (airParam->load() * 0.01f);
    smoothedComp.setTargetValue       (compParam->load() * 0.01f);
    smoothedOutputGain.setTargetValue (juce::Decibels::decibelsToGain (outputLevelParam->load()));
    smoothedBypassWet.setTargetValue  (bypassParam->load() >= 0.5f ? 0.0f : 1.0f);

    // -------------------------------------------------------------------------
    // STAGE 1: Input Gain & Sub-Rumble Cleanup (HPF)
    // -------------------------------------------------------------------------
    for (int s = 0; s < numSamples; ++s)
    {
        const float gain = smoothedInputGain.getNextValue();
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.getWritePointer (ch)[s] *= gain;
    }

    const float hpfHz         = smoothedHpfFreq.skip (numSamples);
    const float thicknessNorm = juce::jlimit (0.0f, 1.0f, smoothedThickness.skip (numSamples));
    const float warmthNorm    = juce::jlimit (0.0f, 1.0f, smoothedWarmth.skip (numSamples));
    const float airNorm       = juce::jlimit (0.0f, 1.0f, smoothedAir.skip (numSamples));
    const float compNorm      = juce::jlimit (0.0f, 1.0f, smoothedComp.skip (numSamples));

    const float safeMaxFreq = static_cast<float> (currentSampleRate * 0.45);
    const float clampedHpf  = juce::jlimit (20.0f, safeMaxFreq, hpfHz);

    *hpfFilter.state = juce::dsp::IIR::ArrayCoefficients<float>::makeHighPass (
        currentSampleRate, clampedHpf, 0.70710678f);

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);
    hpfFilter.process (context);

    // -------------------------------------------------------------------------
    // STAGE 2: Boxiness Removal (420 Hz) & Proximity Thickening (145 Hz)
    // -------------------------------------------------------------------------
    const float activity  = juce::jlimit (0.0f, 1.0f, (thicknessNorm + airNorm) * 4.0f);
    const float mudCutDb  = -activity * (1.5f + 2.1f * thicknessNorm + 0.9f * airNorm);
    const float proxDb    = thicknessNorm * 6.5f;

    *mudCutFilter.state = juce::dsp::IIR::ArrayCoefficients<float>::makePeakFilter (
        currentSampleRate, juce::jmin (420.0f, safeMaxFreq), 1.4f,
        juce::Decibels::decibelsToGain (mudCutDb));

    *proximityFilter.state = juce::dsp::IIR::ArrayCoefficients<float>::makePeakFilter (
        currentSampleRate, juce::jmin (145.0f, safeMaxFreq), 0.8f,
        juce::Decibels::decibelsToGain (proxDb));

    mudCutFilter.process (context);
    proximityFilter.process (context);

    // -------------------------------------------------------------------------
    // STAGE 3: 4x Oversampled Analog Tube & Transformer Saturation
    // -------------------------------------------------------------------------
    tubeShaper.functionToUse.setWarmth (warmthNorm);
    if (oversampling != nullptr && warmthNorm > 0.0001f)
    {
        auto oversampledBlock = oversampling->processSamplesUp (block);
        juce::dsp::ProcessContextReplacing<float> satContext (oversampledBlock);
        tubeShaper.process (satContext);
        oversampling->processSamplesDown (block);

        *dcBlockFilter.state = juce::dsp::IIR::ArrayCoefficients<float>::makeHighPass (
            currentSampleRate, 22.0f, 0.70710678f);
        dcBlockFilter.process (context);
    }

    // -------------------------------------------------------------------------
    // STAGE 4: Silky "Air" Band (11.5 kHz High-Shelf)
    // -------------------------------------------------------------------------
    const float airBoostDb = airNorm * 5.5f;
    *airShelfFilter.state = juce::dsp::IIR::ArrayCoefficients<float>::makeHighShelf (
        currentSampleRate, juce::jmin (11500.0f, safeMaxFreq), 0.70710678f,
        juce::Decibels::decibelsToGain (airBoostDb));
    airShelfFilter.process (context);

    // -------------------------------------------------------------------------
    // STAGE 5: Broadcast Glue Compressor & Brickwall Safety Limiter
    // -------------------------------------------------------------------------
    const float compThresholdDb = compNorm * -24.0f; // 0 dB down to -24 dB
    compressor.setThreshold (compThresholdDb);

    float preCompRms = 0.0f;
    float postCompRms = 0.0f;
    float measuredGrDb = 0.0f;

    if (compNorm > 0.001f)
    {
        for (int ch = 0; ch < numChannels; ++ch)
            preCompRms += buffer.getRMSLevel (ch, 0, numSamples);
        preCompRms /= static_cast<float> (numChannels);

        compressor.process (context);

        for (int ch = 0; ch < numChannels; ++ch)
            postCompRms += buffer.getRMSLevel (ch, 0, numSamples);
        postCompRms /= static_cast<float> (numChannels);

        if (preCompRms > 1.0e-5f)
        {
            const float ratio = juce::jlimit (0.01f, 1.0f, postCompRms / preCompRms);
            measuredGrDb = juce::jmax (0.0f, -juce::Decibels::gainToDecibels (ratio));
        }
    }

    // Automatic compressor makeup gain + user Output Level trim
    const float compMakeupGain = juce::Decibels::decibelsToGain (compNorm * 4.5f);
    for (int s = 0; s < numSamples; ++s)
    {
        const float outGain = smoothedOutputGain.getNextValue() * compMakeupGain;
        for (int ch = 0; ch < numChannels; ++ch)
            buffer.getWritePointer (ch)[s] *= outGain;
    }

    // Brickwall Safety Limiter at -0.5 dBFS
    limiter.process (context);

    constexpr float ceilingLinear = 0.94406088f; // -0.5 dBFS
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* data = buffer.getWritePointer (ch);
        for (int s = 0; s < numSamples; ++s)
            data[s] = juce::jlimit (-ceilingLinear, ceilingLinear, data[s]);
    }

    // Click-free A/B Bypass crossfade
    if (smoothedBypassWet.isSmoothing() || smoothedBypassWet.getTargetValue() < 0.999f)
    {
        const int fadeChannels = juce::jmin (numChannels, dryBuffer.getNumChannels());
        const int fadeSamples  = juce::jmin (numSamples, dryBuffer.getNumSamples());

        for (int s = 0; s < fadeSamples; ++s)
        {
            const float wet = smoothedBypassWet.getNextValue();
            const float dry = 1.0f - wet;

            for (int ch = 0; ch < fadeChannels; ++ch)
            {
                auto* outPtr      = buffer.getWritePointer (ch);
                const auto* dryPtr = dryBuffer.getReadPointer (ch);
                outPtr[s] = dryPtr[s] * dry + outPtr[s] * wet;
            }
        }

        if (smoothedBypassWet.getTargetValue() < 0.001f && ! smoothedBypassWet.isSmoothing())
            measuredGrDb = 0.0f;
    }
    else
    {
        smoothedBypassWet.skip (numSamples);
    }

    gainReductionDb.store (measuredGrDb, std::memory_order_relaxed);

    // Measure final output peak for metering
    float outPeak = 0.0f;
    for (int ch = 0; ch < numChannels; ++ch)
        outPeak = juce::jmax (outPeak, buffer.getMagnitude (ch, 0, numSamples));
    outputPeakLinear.store (outPeak, std::memory_order_relaxed);
}

bool AureliaVocalAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* AureliaVocalAudioProcessor::createEditor()
{
    return new AureliaVocalAudioProcessorEditor (*this);
}

void AureliaVocalAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = presetManager.createStateXml())
        copyXmlToBinary (*xml, destData);
}

void AureliaVocalAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xmlState = getXmlFromBinary (data, sizeInBytes))
        presetManager.restoreStateFromXml (xmlState.get());
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AureliaVocalAudioProcessor();
}
