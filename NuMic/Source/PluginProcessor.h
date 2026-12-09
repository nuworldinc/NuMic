#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "MicModels.h"

//==============================================================================
/**
    NuMic v1.0.0 — mic-modeling plugin. "NuMic by Nu Legacy", NuWorld Inc.

    Locked chain: Mic Model -> PREAMP -> Proximity / High Pass / Low Pass /
    Pad -> Width (Mono/Stereo) -> Output.

    The model harmonics and the preamp DRIVE saturation run inside a 2x
    oversampler (alias guard at 48 kHz); the model EQ also runs at the
    oversampled rate so its coefficients match the saturators' rate.
*/
class NuMicProcessor : public juce::AudioProcessor
{
public:
    NuMicProcessor();
    ~NuMicProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "NuMic"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::AudioProcessorValueTreeState parameters;

    // Parameter value pointers (set in constructor).
    std::atomic<float>* micModelParam    = nullptr;
    std::atomic<float>* preampGainParam  = nullptr;
    std::atomic<float>* preampDriveParam = nullptr;
    std::atomic<float>* preampColorParam = nullptr;
    std::atomic<float>* autoParam        = nullptr;
    std::atomic<float>* preampBypassParam = nullptr;
    std::atomic<float>* proximityParam   = nullptr;
    std::atomic<float>* highPassParam    = nullptr;
    std::atomic<float>* lowPassParam     = nullptr;
    std::atomic<float>* padParam         = nullptr;
    std::atomic<float>* stereoParam      = nullptr;
    std::atomic<float>* widthParam       = nullptr;
    std::atomic<float>* outputGainParam  = nullptr;

    // Editor-facing live data.
    float getPeak (int ch) const { return peakLevels[(size_t) juce::jlimit (0, 1, ch)].load(); }

    // Live Response (Dec 8, Sonny's direction): spectrum tap taken
    // AFTER the mic-model stage (post oversampled section: model EQ +
    // harmonics + preamp), channel 0, copy only -- the tap never writes
    // audio. Audio thread writes via pushAnalyzerTap(); the editor
    // drains on its timer. Lock-free, drop-on-full, no allocation, no
    // DSP interaction.
    static constexpr int analyzerFifoSize = 16384;
    void pushAnalyzerTap (const float* data, int n)
    {
        int s1, n1, s2, n2;
        analyzerFifo.prepareToWrite (n, s1, n1, s2, n2);
        if (n1 > 0) std::memcpy (analyzerBuf.data() + (size_t) s1, data, (size_t) n1 * sizeof (float));
        if (n2 > 0) std::memcpy (analyzerBuf.data() + (size_t) s2, data + n1, (size_t) n2 * sizeof (float));
        analyzerFifo.finishedWrite (n1 + n2);
    }
    int drainAnalyzerTap (float* dst, int maxN)
    {
        int s1, n1, s2, n2;
        analyzerFifo.prepareToRead (maxN, s1, n1, s2, n2);
        if (n1 > 0) std::memcpy (dst, analyzerBuf.data() + (size_t) s1, (size_t) n1 * sizeof (float));
        if (n2 > 0) std::memcpy (dst + n1, analyzerBuf.data() + (size_t) s2, (size_t) n2 * sizeof (float));
        analyzerFifo.finishedRead (n1 + n2);
        return n1 + n2;
    }
    float getWidthVisual() const { return widthVisual.load(); }  // 0..1 spread
    bool isWidthTouched() const { return widthTouched.load(); }
    void setWidthTouched() { widthTouched.store (true); }
    double getCurrentSampleRate() const { return currentSampleRate; }

private:
    void updateModelCoefficients (int flavorIndex);
    void applyFlavorWidthDefault (int flavorIndex);
    float saturateModel (float x, float amount) const;
    float saturatePreamp (float x, float drive01, int color) const;

    double currentSampleRate = 48000.0;

    // Oversampled section: model EQ + model harmonics + preamp.
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    using IIRFilter = juce::dsp::IIR::Filter<float>;
    std::array<std::array<IIRFilter, 6>, 2> modelFilters;   // at 2x rate
    std::array<IIRFilter, 2> ironShelf;                     // at 2x rate

    // Base-rate filter row.
    std::array<IIRFilter, 2> proximityFilters;
    std::array<IIRFilter, 2> highPassFilters;
    std::array<IIRFilter, 2> lowPassFilters;
    float cachedProxGainDb = -999.0f, cachedHp = -1.0f, cachedLp = -1.0f;
    int cachedFlavorForFilters = -1;

    // Width (fix round 1, Duke verification §4): quadrature side generation.
    //
    // v1.0.0 generated the side with a two-stage allpass. An allpass is
    // magnitude-flat but NOT phase-quadrature: at low frequencies its phase
    // shift is near 0 deg, so the side stayed partly correlated with the
    // mid there and L = mid + w*side stacked the lows on the left
    // (Duke measured +4.1 dB broadband L-hot, +8.3 dB at 100-300 Hz,
    // -5.6 dB at 3-8 kHz). An earlier fix attempt (per-band Gram-Schmidt
    // orthogonalisation through one-pole crossovers) failed its own
    // measurement: the shallow bands overlap, so cross-band cross-terms
    // survived and the demos still measured -1.6..-2.0 dB.
    //
    // This stage instead builds the side with a true 90-degree phase
    // shift: a 1023-tap FIR Hilbert transformer (Blackman window), with
    // the mid passed through the matching 511-sample delay so the two are
    // time-aligned. At every frequency the side is in quadrature with the
    // mid, so the mid x side cross-term is zero per frequency, not just
    // broadband, and L/R carry equal energy per band. A slow leaky
    // normaliser (tau ~200 ms, gain clamped 0.5..2) scales the side to the
    // mid's RMS, compensating the Hilbert FIR's low-frequency roll-off so
    // the output side/mid energy stays width^2, as in v1.0.0. The 511
    // samples of delay are included in the reported plugin latency.
    struct WidthStage
    {
        static constexpr int delaySamples = 511;          // (numTaps-1)/2
        static constexpr int numTaps = 2 * delaySamples + 1;

        double sampleRate = 48000.0;
        std::array<float, numTaps> coeffs {};
        std::array<float, numTaps> ring {};
        int writePos = 0;
        double pMM = 0.0, pSS = 0.0;                      // leaky mid/side power

        void prepare (double sr)
        {
            sampleRate = sr;
            // Hilbert FIR: h[k] = 2/(pi*k) for odd k, 0 for even k,
            // Blackman-windowed, centred on the delay tap.
            for (int n = 0; n < numTaps; ++n)
            {
                const int k = n - delaySamples;
                double h = 0.0;
                if (k % 2 != 0)
                {
                    const double w = 0.42 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * n / (numTaps - 1))
                                          + 0.08 * std::cos (4.0 * juce::MathConstants<double>::pi * n / (numTaps - 1));
                    h = 2.0 / (juce::MathConstants<double>::pi * k) * w;
                }
                coeffs[(size_t) n] = (float) h;
            }
            reset();
        }
        void reset()
        {
            ring.fill (0.0f);
            writePos = 0;
            pMM = pSS = 0.0;
        }

        // Feeds one mid sample; outputs the time-aligned mid (delayed by
        // delaySamples) and its energy-normalised quadrature side.
        void process (float x, float& midOut, float& sideOut)
        {
            ring[(size_t) writePos] = x;
            double acc = 0.0;
            for (int n = 0; n < numTaps; ++n)
            {
                const float c = coeffs[(size_t) n];
                if (c != 0.0f)
                    acc += c * ring[(size_t) ((writePos - n + 2 * numTaps) % numTaps)];
            }
            midOut = ring[(size_t) ((writePos - delaySamples + 2 * numTaps) % numTaps)];
            writePos = (writePos + 1) % numTaps;

            const float side = (float) acc;
            const double lambda = 1.0 - std::exp (-1.0 / (0.2 * sampleRate));
            pMM += lambda * ((double) midOut * midOut - pMM);
            pSS += lambda * ((double) side * side - pSS);
            double gain = (pSS > 1e-12 && pMM > 1e-12) ? std::sqrt (pMM / pSS) : 1.0;
            gain = juce::jlimit (0.5, 2.0, gain);
            sideOut = (float) (side * gain);
        }
    };
    WidthStage widthStage;

    int lastFlavorIndex = -1;
    float lastAutoWidthValue = -1.0f;   // width value we last auto-set (normalised param is in real units here)
    std::atomic<bool> widthTouched { false };
    bool settingWidthFromFlavor = false;

    // Live Response: spectrum tap FIFO (audio writes, editor reads).
    juce::AbstractFifo analyzerFifo { analyzerFifoSize };
    std::array<float, analyzerFifoSize> analyzerBuf {};

    std::array<std::atomic<float>, 2> peakLevels { { 0.0f, 0.0f } };
    std::atomic<float> widthVisual { 0.0f };
    float widthVisualSmooth = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NuMicProcessor)
};
