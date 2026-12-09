#include "PluginProcessor.h"
#include "PluginEditor.h"

//==============================================================================
NuMicProcessor::NuMicProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      parameters (*this, nullptr, "PARAMETERS", createParameterLayout())
{
    micModelParam     = parameters.getRawParameterValue ("micModel");
    preampGainParam   = parameters.getRawParameterValue ("preampGain");
    preampDriveParam  = parameters.getRawParameterValue ("preampDrive");
    preampColorParam  = parameters.getRawParameterValue ("preampColor");
    autoParam         = parameters.getRawParameterValue ("autoMatch");
    preampBypassParam = parameters.getRawParameterValue ("preampBypass");
    proximityParam    = parameters.getRawParameterValue ("proximity");
    highPassParam     = parameters.getRawParameterValue ("highPass");
    lowPassParam      = parameters.getRawParameterValue ("lowPass");
    padParam          = parameters.getRawParameterValue ("pad");
    stereoParam       = parameters.getRawParameterValue ("stereoMode");
    widthParam        = parameters.getRawParameterValue ("width");
    outputGainParam   = parameters.getRawParameterValue ("outputGain");
}

juce::AudioProcessorValueTreeState::ParameterLayout NuMicProcessor::createParameterLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> params;

    StringArray flavorNames;
    for (auto& f : micFlavors())
        flavorNames.add (f.name);
    params.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { "micModel", 1 }, "Mic Model", flavorNames, 1)); // Nu47

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "preampGain", 1 }, "Preamp Gain",
        NormalisableRange<float> (-12.0f, 36.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "preampDrive", 1 }, "Preamp Drive",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { "preampColor", 1 }, "Preamp Color",
        StringArray { "Clean", "Tube Warm", "Iron" }, 1)); // Tube Warm

    params.push_back (std::make_unique<AudioParameterBool> (
        ParameterID { "autoMatch", 1 }, "Auto Level Match", true));

    params.push_back (std::make_unique<AudioParameterBool> (
        ParameterID { "preampBypass", 1 }, "Preamp Bypass", false));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "proximity", 1 }, "Proximity",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "highPass", 1 }, "High Pass",
        NormalisableRange<float> (20.0f, 300.0f, 1.0f, 0.45f), 20.0f,
        AudioParameterFloatAttributes().withLabel ("Hz")));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "lowPass", 1 }, "Low Pass",
        NormalisableRange<float> (4000.0f, 20000.0f, 10.0f, 0.6f), 20000.0f,
        AudioParameterFloatAttributes().withLabel ("Hz")));

    params.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { "pad", 1 }, "Pad",
        StringArray { "0 dB", "-10 dB", "-20 dB" }, 0));

    params.push_back (std::make_unique<AudioParameterBool> (
        ParameterID { "stereoMode", 1 }, "Stereo", true));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "width", 1 }, "Width",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 35.0f,
        AudioParameterFloatAttributes().withLabel ("%")));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { "outputGain", 1 }, "Output Gain",
        NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")));

    return { params.begin(), params.end() };
}

//==============================================================================
void NuMicProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate;
    oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
        2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true);
    oversampler->initProcessing (samplesPerBlock);
    setLatencySamples ((int) std::ceil (oversampler->getLatencyInSamples())
                       + WidthStage::delaySamples);

    lastFlavorIndex = -1;
    cachedFlavorForFilters = -1;
    cachedProxGainDb = -999.0f; cachedHp = -1.0f; cachedLp = -1.0f;
    widthStage.prepare (sampleRate);
    widthVisualSmooth = 0.0f;

    for (auto& ch : modelFilters)     for (auto& f : ch) f.reset();
    for (auto& f : ironShelf)         f.reset();
    for (auto& f : proximityFilters)  f.reset();
    for (auto& f : highPassFilters)   f.reset();
    for (auto& f : lowPassFilters)    f.reset();
}

bool NuMicProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (in != out)
        return false;
    return in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
}

void NuMicProcessor::updateModelCoefficients (int flavorIndex)
{
    auto coeffs = makeModelCoefficients (flavorIndex, currentSampleRate * 2.0);
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 6; ++i)
            modelFilters[(size_t) ch][(size_t) i].coefficients = coeffs[(size_t) i];
    cachedFlavorForFilters = flavorIndex;
}

void NuMicProcessor::applyFlavorWidthDefault (int flavorIndex)
{
    // RULE: a flavor loads its own default width ONLY until the user touches
    // the Width knob. After that the app never auto-moves Width again.
    if (widthTouched.load())
        return;
    auto* p = parameters.getParameter ("width");
    if (p == nullptr)
        return;
    const float def = micFlavors()[(size_t) juce::jlimit (0, 8, flavorIndex)].defaultWidth;
    settingWidthFromFlavor = true;
    p->setValueNotifyingHost (p->convertTo0to1 (def));
    lastAutoWidthValue = def;
    settingWidthFromFlavor = false;
}

float NuMicProcessor::saturateModel (float x, float amount) const
{
    if (amount <= 0.001f)
        return x;
    // Even-harmonic-leaning soft saturation: tanh core blended by flavor amount.
    const float sat = std::tanh (2.2f * x) / 2.2f * 1.35f; // ~unity small-signal, gentle peak compression
    return x + amount * (sat - x) * 0.9f + amount * 0.06f * x * std::abs (x); // slight even-order asymmetry warmth
}

float NuMicProcessor::saturatePreamp (float x, float drive01, int color) const
{
    if (color == 0) // CLEAN: no harmonics; soft clip guard only near full scale
    {
        const float a = std::abs (x);
        if (a <= 0.85f)
            return x;
        const float s = x < 0.0f ? -1.0f : 1.0f;
        return s * (0.85f + 0.15f * std::tanh ((a - 0.85f) / 0.15f));
    }
    if (drive01 <= 0.001f)
        return x;
    if (color == 2) // IRON: firmer saturation, unity small-signal gain
    {
        const float k = 1.0f + 8.0f * drive01;
        return std::tanh (k * x) / k * (1.0f + 0.35f * drive01);
    }
    // TUBE WARM: soft, round, even-order leaning
    const float k = 1.0f + 4.0f * drive01;
    float y = std::tanh (k * x) / k * (1.0f + 0.2f * drive01);
    y += 0.05f * drive01 * x * std::abs (x); // even-order asymmetry
    return y;
}

//==============================================================================
void NuMicProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh = std::min (buffer.getNumChannels(), 2);
    const int numSamples = buffer.getNumSamples();
    if (numCh == 0 || numSamples == 0)
        return;

    const int flavor = juce::jlimit (0, 8, (int) std::lround (micModelParam->load()));
    if (flavor != lastFlavorIndex)
    {
        applyFlavorWidthDefault (flavor);
        lastFlavorIndex = flavor;
    }
    if (flavor != cachedFlavorForFilters)
        updateModelCoefficients (flavor);

    // Detect a user Width change (any change not made by applyFlavorWidthDefault).
    const float widthVal = widthParam->load();
    if (! settingWidthFromFlavor && ! widthTouched.load()
        && lastAutoWidthValue >= 0.0f && std::abs (widthVal - lastAutoWidthValue) > 0.05f)
        widthTouched.store (true);

    const auto& fl = micFlavors()[(size_t) flavor];

    // --- Preamp state -------------------------------------------------------
    const bool bypass = preampBypassParam->load() > 0.5f;
    const bool autoOn = autoParam->load() > 0.5f;
    float preampGainDb = 0.0f;
    float drive01 = 0.0f;
    int color = 1;
    if (! bypass)
    {
        preampGainDb = preampGainParam->load() + (autoOn ? fl.autoOffsetDb : 0.0f);
        drive01 = preampDriveParam->load() * 0.01f;
        color = juce::jlimit (0, 2, (int) std::lround (preampColorParam->load()));
    }
    const float preampGainLin = juce::Decibels::decibelsToGain (preampGainDb);

    // IRON low-mid weight shelf (at 2x rate), amount follows drive.
    {
        const float ironDb = (color == 2 && ! bypass) ? 1.5f * drive01 : 0.0f;
        auto shelf = juce::dsp::IIR::Coefficients<float>::makeLowShelf (
            currentSampleRate * 2.0, 300.0, 0.707,
            juce::Decibels::decibelsToGain (ironDb));
        for (auto& f : ironShelf)
            f.coefficients = shelf;
    }

    // --- Oversampled section: Mic Model -> PREAMP ---------------------------
    {
        juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numCh, (size_t) numSamples);
        auto osBlock = oversampler->processSamplesUp (block);
        const int osSamples = (int) osBlock.getNumSamples();
        for (int ch = 0; ch < numCh; ++ch)
        {
            float* d = osBlock.getChannelPointer ((size_t) ch);
            for (int i = 0; i < osSamples; ++i)
            {
                float x = d[i];
                if (flavor > 0)
                {
                    for (int f = 0; f < 6; ++f)
                        x = modelFilters[(size_t) ch][(size_t) f].processSample (x);
                    x = saturateModel (x, fl.harmonics);
                    // The flavor's raw sensitivity character: the model stage
                    // imposes the real mic's output level (-autoOffset), so
                    // with AUTO off you hear the true level differences
                    // between mics. The preamp's AUTO offset (+autoOffset)
                    // is the compensation that level-matches them.
                    x *= juce::Decibels::decibelsToGain (-fl.autoOffsetDb);
                }
                if (! bypass)
                {
                    x *= preampGainLin;
                    if (color == 2)
                        x = ironShelf[(size_t) ch].processSample (x);
                    x = saturatePreamp (x, drive01, color);
                }
                d[i] = x;
            }
        }
        oversampler->processSamplesDown (block);
    }

    // Live Response tap (Dec 8, Sonny's direction): copy channel 0 into
    // the analyzer FIFO HERE -- after the oversampled section, so the
    // spectrum is the voice AS SHAPED BY THE SELECTED MIC MODEL (model
    // EQ cascade + harmonics + sensitivity) and the preamp (gain /
    // drive / colour + AUTO offset). Switching flavors therefore
    // changes the live spectrum to match the new mic's specs, in step
    // with the gold curve and the mic picture. The tap sits BEFORE the
    // base-rate filter row (proximity / high-pass / low-pass), the pad,
    // the width stage and the output gain -- those do not shape the
    // displayed spectrum. Read-only copy: the audio path is untouched
    // and bit-identical.
    pushAnalyzerTap (buffer.getReadPointer (0), numSamples);

    // --- Filter row (base rate) ---------------------------------------------
    const float proxDb = proximityParam->load() * 0.01f * 6.0f * fl.proximity;
    const float hpFreq = highPassParam->load();
    const float lpFreq = lowPassParam->load();
    if (std::abs (proxDb - cachedProxGainDb) > 0.01f)
    {
        auto c = juce::dsp::IIR::Coefficients<float>::makeLowShelf (
            currentSampleRate, 180.0, 0.707, juce::Decibels::decibelsToGain (proxDb));
        for (auto& f : proximityFilters) f.coefficients = c;
        cachedProxGainDb = proxDb;
    }
    if (std::abs (hpFreq - cachedHp) > 0.5f)
    {
        auto c = juce::dsp::IIR::Coefficients<float>::makeHighPass (
            currentSampleRate, (double) hpFreq, 0.707);
        for (auto& f : highPassFilters) f.coefficients = c;
        cachedHp = hpFreq;
    }
    if (std::abs (lpFreq - cachedLp) > 5.0f)
    {
        auto c = juce::dsp::IIR::Coefficients<float>::makeLowPass (
            currentSampleRate, (double) lpFreq, 0.707);
        for (auto& f : lowPassFilters) f.coefficients = c;
        cachedLp = lpFreq;
    }
    const float padLin = juce::Decibels::decibelsToGain (
        -10.0f * (float) juce::jlimit (0, 2, (int) std::lround (padParam->load())));

    for (int ch = 0; ch < numCh; ++ch)
    {
        float* d = buffer.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
        {
            float x = d[i];
            x = proximityFilters[(size_t) ch].processSample (x);
            x = highPassFilters[(size_t) ch].processSample (x);
            x = lowPassFilters[(size_t) ch].processSample (x);
            d[i] = x * padLin;
        }
    }

    // --- Width ---------------------------------------------------------------
    const bool stereo = stereoParam->load() > 0.5f;
    const float width01 = widthVal * 0.01f;
    if (numCh == 2)
    {
        float* L = buffer.getWritePointer (0);
        float* R = buffer.getWritePointer (1);
        double sideEnergy = 0.0, totalEnergy = 0.0;
        for (int i = 0; i < numSamples; ++i)
        {
            const float midIn = 0.5f * (L[i] + R[i]);
            float mid, side;
            widthStage.process (midIn, mid, side);
            float outL = mid, outR = mid;
            if (stereo && width01 > 0.001f)
            {
                outL = mid + width01 * side;
                outR = mid - width01 * side;
            }
            L[i] = outL; R[i] = outR;
            const double s = 0.5 * (outL - outR), t = 0.5 * (outL + outR);
            sideEnergy += s * s; totalEnergy += t * t + s * s;
        }
        const float spread = totalEnergy > 1e-12
            ? (float) std::sqrt (sideEnergy / totalEnergy) : 0.0f;
        widthVisualSmooth = 0.85f * widthVisualSmooth + 0.15f * spread;
        widthVisual.store (widthVisualSmooth);
    }
    else
    {
        // Mono bus: still run the stage's delay line (side discarded) so
        // the reported latency is the same on every bus layout.
        float* d = buffer.getWritePointer (0);
        for (int i = 0; i < numSamples; ++i)
        {
            float mid, side;
            widthStage.process (d[i], mid, side);
            d[i] = mid;
        }
        widthVisual.store (0.0f);
    }

    // --- Output ---------------------------------------------------------------
    const float outLin = juce::Decibels::decibelsToGain (outputGainParam->load());
    for (int ch = 0; ch < numCh; ++ch)
    {
        float* d = buffer.getWritePointer (ch);
        float peak = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            d[i] *= outLin;
            peak = std::max (peak, std::abs (d[i]));
        }
        peakLevels[(size_t) ch].store (peak);
    }
    if (numCh == 1)
        peakLevels[1].store (peakLevels[0].load());
}

juce::AudioProcessorEditor* NuMicProcessor::createEditor()
{
    return new NuMicEditor (*this);
}

void NuMicProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = parameters.copyState();
    state.setProperty ("widthTouched", widthTouched.load(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void NuMicProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (parameters.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            widthTouched.store ((bool) tree.getProperty ("widthTouched", false));
            parameters.replaceState (tree);
        }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new NuMicProcessor();
}
