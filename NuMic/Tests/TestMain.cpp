//==============================================================================
/**
    NuMicTest — Duke's verification harness for NuMic v1.0.0.

    Instantiates the real NuMicProcessor headless at 48 kHz / 512 and checks:
      1. silence in -> finite, silent out
      2. every flavor x AUTO on/off x preamp-bypass on/off: sine + noise in,
         finite out, no peak above 0 dBFS at defaults on a -12 dBFS sine
      3. spectral tilt ordering: Nu800 brighter than Nu5047 brighter than Nu12
         (HF/LF energy ratio on white noise)
      4. AUTO level-match: Nu12 vs Nu149 RMS within 1.5 dB with AUTO on,
         >= 4 dB apart with AUTO off
      5. preamp BYPASS: GAIN +20 bypassed == GAIN 0 not bypassed (<= 1e-4)
      6. width: stereo channels differ with width up in STEREO, identical in MONO
      7. width rule: flavor loads its default width until the user touches it
*/
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <cstdio>
#include <memory>
#include "PluginProcessor.h"

namespace
{
int failures = 0;
int checks = 0;
void report (const juce::String& name, bool pass, const juce::String& detail = {})
{
    ++checks;
    if (! pass) ++failures;
    std::printf ("[%s] %s%s%s\n", pass ? "PASS" : "FAIL", name.toRawUTF8(),
                 detail.isEmpty() ? "" : " — ", detail.toRawUTF8());
}

constexpr double SR = 48000.0;
constexpr int BLOCK = 512;

void setParam (NuMicProcessor& p, const char* id, float realValue)
{
    auto* param = p.parameters.getParameter (id);
    jassert (param != nullptr);
    param->setValueNotifyingHost (param->convertTo0to1 (realValue));
}

struct Settings
{
    int flavor = 1;
    bool autoOn = true;
    bool bypass = false;
    float gainDb = 0.0f;
    float drive = 0.0f;
    int color = 1;
    bool stereo = true;
    float width = -1.0f; // <0: leave at flavor default
};

std::unique_ptr<NuMicProcessor> makeProcessor (const Settings& s)
{
    auto p = std::make_unique<NuMicProcessor>();
    p->setPlayConfigDetails (2, 2, SR, BLOCK);
    setParam (*p, "micModel", (float) s.flavor);
    setParam (*p, "autoMatch", s.autoOn ? 1.0f : 0.0f);
    setParam (*p, "preampBypass", s.bypass ? 1.0f : 0.0f);
    setParam (*p, "preampGain", s.gainDb);
    setParam (*p, "preampDrive", s.drive);
    setParam (*p, "preampColor", (float) s.color);
    setParam (*p, "stereoMode", s.stereo ? 1.0f : 0.0f);
    p->prepareToPlay (SR, BLOCK);
    // One warmup block so the flavor's default width is applied first.
    juce::AudioBuffer<float> warm (2, BLOCK);
    warm.clear();
    juce::MidiBuffer midi;
    p->processBlock (warm, midi);
    if (s.width >= 0.0f)
    {
        p->setWidthTouched();
        setParam (*p, "width", s.width);
    }
    return p;
}

juce::AudioBuffer<float> render (NuMicProcessor& p, const juce::AudioBuffer<float>& input)
{
    juce::AudioBuffer<float> out (2, input.getNumSamples());
    juce::MidiBuffer midi;
    for (int pos = 0; pos < input.getNumSamples(); pos += BLOCK)
    {
        const int n = std::min (BLOCK, input.getNumSamples() - pos);
        juce::AudioBuffer<float> block (2, BLOCK);
        block.clear();
        for (int ch = 0; ch < 2; ++ch)
            block.copyFrom (ch, 0, input, ch, pos, n);
        p.processBlock (block, midi);
        for (int ch = 0; ch < 2; ++ch)
            out.copyFrom (ch, pos, block, ch, 0, n);
    }
    return out;
}

juce::AudioBuffer<float> makeSine (double freq, float dbfs, int seconds = 1)
{
    const int len = (int) (SR * seconds);
    juce::AudioBuffer<float> buf (2, len);
    const float amp = juce::Decibels::decibelsToGain (dbfs);
    for (int ch = 0; ch < 2; ++ch)
    {
        auto* d = buf.getWritePointer (ch);
        for (int i = 0; i < len; ++i)
            d[i] = amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi * freq * i / SR);
    }
    return buf;
}

juce::AudioBuffer<float> makeNoise (float rmsDbfs, int seconds = 1)
{
    const int len = (int) (SR * seconds);
    juce::AudioBuffer<float> buf (2, len);
    juce::Random rng (42);
    const float target = juce::Decibels::decibelsToGain (rmsDbfs);
    const float scale = target / 0.57735f; // RMS of uniform -1..1
    for (int ch = 0; ch < 2; ++ch)
    {
        auto* d = buf.getWritePointer (ch);
        for (int i = 0; i < len; ++i)
            d[i] = scale * (rng.nextFloat() * 2.0f - 1.0f);
    }
    return buf;
}

bool allFinite (const juce::AudioBuffer<float>& b)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (ch, i)))
                return false;
    return true;
}

float peakOf (const juce::AudioBuffer<float>& b)
{
    float peak = 0.0f;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        peak = std::max (peak, b.getMagnitude (ch, 0, b.getNumSamples()));
    return peak;
}

double rmsDb (const juce::AudioBuffer<float>& b, int skip = 4096)
{
    double sum = 0.0; int n = 0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = skip; i < b.getNumSamples(); ++i)
        {
            const double v = b.getSample (ch, i);
            sum += v * v; ++n;
        }
    return juce::Decibels::gainToDecibels (std::sqrt (sum / std::max (1, n)), -120.0);
}

double hfLfRatio (const juce::AudioBuffer<float>& b)
{
    juce::dsp::FFT fft (12); // 4096
    const int N = 4096;
    std::vector<float> data ((size_t) N * 2, 0.0f);
    const int start = (b.getNumSamples() - N) / 2;
    for (int i = 0; i < N; ++i)
    {
        const float w = 0.5f - 0.5f * (float) std::cos (2.0 * juce::MathConstants<double>::pi * i / (N - 1));
        data[(size_t) i] = b.getSample (0, start + i) * w;
    }
    fft.performFrequencyOnlyForwardTransform (data.data());
    auto bandPower = [&] (double f0, double f1)
    {
        const int b0 = (int) (f0 * N / SR), b1 = (int) (f1 * N / SR);
        double s = 0.0;
        for (int i = b0; i < b1; ++i)
            s += (double) data[(size_t) i] * data[(size_t) i];
        return s;
    };
    const double lf = bandPower (100.0, 500.0);
    const double hf = bandPower (4000.0, 10000.0);
    return hf / std::max (lf, 1e-12);
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI init;
    std::printf ("NuMicTest v1.0.0 — 48 kHz / 512, headless processor\n\n");

    // 1. Silence ------------------------------------------------------------
    {
        Settings s;
        auto p = makeProcessor (s);
        juce::AudioBuffer<float> silence (2, (int) SR);
        silence.clear();
        auto out = render (*p, silence);
        report ("silence: finite + silent head", allFinite (out) && peakOf (out) < 1e-4,
                "peak=" + juce::String (peakOf (out), 6));
    }

    // 2. Every flavor x AUTO x bypass --------------------------------------
    {
        auto sine = makeSine (1000.0, -12.0f);
        auto noise = makeNoise (-18.0f);
        bool allOk = true;
        juce::String worst;
        for (int flavor = 0; flavor <= 8; ++flavor)
            for (bool autoOn : { true, false })
                for (bool bypass : { false, true })
                {
                    Settings s; s.flavor = flavor; s.autoOn = autoOn; s.bypass = bypass;
                    auto p = makeProcessor (s);
                    auto outSine = render (*p, sine);
                    auto p2 = makeProcessor (s);
                    auto outNoise = render (*p2, noise);
                    const float pk = peakOf (outSine);
                    if (! allFinite (outSine) || ! allFinite (outNoise) || pk > 1.0f)
                    {
                        allOk = false;
                        worst = juce::String (micFlavors()[(size_t) flavor].name)
                              + " auto=" + (autoOn ? "on" : "off")
                              + " bypass=" + (bypass ? "on" : "off")
                              + " peak=" + juce::String (pk, 4);
                    }
                }
        report ("all flavors x AUTO x bypass: finite, sine peak <= 0 dBFS", allOk,
                allOk ? "36 combos" : worst);
    }

    // 3. Spectral tilt ordering ----------------------------------------------
    {
        auto noise = makeNoise (-18.0f);
        auto ratioFor = [&] (int flavor)
        {
            Settings s; s.flavor = flavor;
            auto p = makeProcessor (s);
            return hfLfRatio (render (*p, noise));
        };
        const double r800 = ratioFor (2), r5047 = ratioFor (8), r12 = ratioFor (7);
        report ("spectral tilt: Nu800 > Nu5047 > Nu12 (HF/LF)",
                r800 > r5047 && r5047 > r12,
                "Nu800=" + juce::String (r800, 4) + " Nu5047=" + juce::String (r5047, 4)
                    + " Nu12=" + juce::String (r12, 4));
    }

    // 4. AUTO level-match ------------------------------------------------------
    {
        auto sine = makeSine (1000.0, -18.0f);
        auto rmsFor = [&] (int flavor, bool autoOn)
        {
            Settings s; s.flavor = flavor; s.autoOn = autoOn;
            auto p = makeProcessor (s);
            return rmsDb (render (*p, sine));
        };
        const double onDiff = std::abs (rmsFor (7, true) - rmsFor (6, true));
        const double offDiff = std::abs (rmsFor (7, false) - rmsFor (6, false));
        report ("AUTO on: Nu12 vs Nu149 RMS within 1.5 dB", onDiff <= 1.5,
                "diff=" + juce::String (onDiff, 2) + " dB");
        report ("AUTO off: Nu12 vs Nu149 RMS >= 4 dB apart", offDiff >= 4.0,
                "diff=" + juce::String (offDiff, 2) + " dB");
    }

    // 5. Preamp bypass equality --------------------------------------------------
    {
        auto sine = makeSine (1000.0, -18.0f);
        Settings a; a.flavor = 1; a.autoOn = false; a.gainDb = 20.0f; a.bypass = true;
        Settings b; b.flavor = 1; b.autoOn = false; b.gainDb = 0.0f; b.bypass = false;
        auto pa = makeProcessor (a);
        auto outA = render (*pa, sine);
        auto pb = makeProcessor (b);
        auto outB = render (*pb, sine);
        float maxDiff = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 4096; i < outA.getNumSamples(); ++i)
                maxDiff = std::max (maxDiff, std::abs (outA.getSample (ch, i) - outB.getSample (ch, i)));
        report ("BYPASS: GAIN +20 bypassed == GAIN 0 live (<= 1e-4)", maxDiff <= 1e-4f,
                "maxDiff=" + juce::String (maxDiff, 8));
    }

    // 6. Width -------------------------------------------------------------------
    {
        auto input = makeNoise (-18.0f);
        Settings s; s.flavor = 1; s.width = 80.0f; s.stereo = true;
        auto p = makeProcessor (s);
        auto out = render (*p, input);
        float maxDiff = 0.0f;
        for (int i = 4096; i < out.getNumSamples(); ++i)
            maxDiff = std::max (maxDiff, std::abs (out.getSample (0, i) - out.getSample (1, i)));
        report ("width: STEREO + width 80 -> channels differ", maxDiff > 1e-3,
                "max|L-R|=" + juce::String (maxDiff, 5));

        Settings m; m.flavor = 1; m.width = 80.0f; m.stereo = false;
        auto pm = makeProcessor (m);
        auto outM = render (*pm, input);
        float maxDiffM = 0.0f;
        for (int i = 4096; i < outM.getNumSamples(); ++i)
            maxDiffM = std::max (maxDiffM, std::abs (outM.getSample (0, i) - outM.getSample (1, i)));
        report ("width: MONO -> channels identical", maxDiffM <= 1e-6,
                "max|L-R|=" + juce::String (maxDiffM, 8));
    }

    // 7. Width default rule --------------------------------------------------------
    {
        Settings s; s.flavor = 2; // Nu800, default width 45
        auto p = makeProcessor (s);
        const float w0 = p->widthParam->load();
        report ("width rule: Nu800 loads default width 45", std::abs (w0 - 45.0f) < 0.1f,
                "width=" + juce::String (w0, 1));
        setParam (*p, "width", 10.0f); // user touch (direct set counts via detector)
        juce::AudioBuffer<float> warm (2, BLOCK); warm.clear();
        juce::MidiBuffer midi;
        p->processBlock (warm, midi);
        setParam (*p, "micModel", 7.0f); // switch to Nu12 (default width 35)
        p->processBlock (warm, midi);
        const float w1 = p->widthParam->load();
        report ("width rule: after user touch, flavor switch leaves width at 10",
                std::abs (w1 - 10.0f) < 0.1f, "width=" + juce::String (w1, 1));
    }

    std::printf ("\n%d checks, %d failure(s)\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
