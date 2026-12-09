//==============================================================================
/**
    NuMicAnalyzerTest — Live Response verification (Dec 8, 2026).

    The tap sits AFTER the mic-model stage (post oversampled section:
    model EQ cascade + harmonics + preamp; before the filter row, pad,
    width and output gain) — Sonny's direction: when the mic changes,
    the live response must match the new mic's specs.

    Stage 1 (flavor-switch direction): the SAME white noise through
    Nu47 and Nu800 must produce tap spectra whose high/low tilt differs
    in the same direction (and roughly the size) as the two flavors'
    gold-curve tilts computed from modelResponseMagnitude().
    Stage 2 (tap purity): identical input + settings through two fresh
    processors must drain bit-identical tap streams — the tap is a pure
    copy of the post-model signal, nothing added, nothing random.
    Stage 3 (analyzer unit accuracy): a -6 dBFS 1 kHz sine reads ~-6 dB
    at 1 kHz, far below that away from the tone, and silence lets the
    display fall toward the floor (no frozen stale spectrum).

    Exit code 0 = all stages PASS.
*/
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <cstdio>
#include <cmath>
#include "PluginProcessor.h"
#include "SpectrumAnalyzer.h"
#include "MicModels.h"

namespace
{
int failures = 0;
void check (bool ok, const char* what, const juce::String& detail = {})
{
    std::printf ("%s  %s%s%s\n", ok ? "PASS" : "FAIL", what,
                 detail.isEmpty() ? "" : "  -- ", detail.toUTF8().getAddress());
    if (! ok) ++failures;
}

void setParam (NuMicProcessor& p, const char* id, float realValue)
{
    auto* param = p.parameters.getParameter (id);
    if (param != nullptr)
        param->setValueNotifyingHost (param->convertTo0to1 (realValue));
}

// Feeds 2 s of seeded white noise through a fresh processor at the
// given flavor, draining the tap continuously; returns the drained
// samples (and optionally fills a display analyzer with them).
std::vector<float> tapForFlavor (int flavor, SpectrumAnalyzer* anOut)
{
    NuMicProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    setParam (proc, "micModel", (float) flavor);
    proc.prepareToPlay (48000.0, 512);

    juce::Random rng (1234);
    juce::AudioBuffer<float> block (2, 512);
    juce::MidiBuffer midi;
    std::vector<float> drainedAll;
    std::array<float, NuMicProcessor::analyzerFifoSize> scratch {};
    for (int b = 0; b < 188; ++b)
    {
        for (int i = 0; i < 512; ++i)
        {
            const float v = (rng.nextFloat() * 2.0f - 1.0f) * 0.3f;
            block.setSample (0, i, v);
            block.setSample (1, i, v);
        }
        proc.processBlock (block, midi);
        const int n = proc.drainAnalyzerTap (scratch.data(), (int) scratch.size());
        drainedAll.insert (drainedAll.end(), scratch.begin(), scratch.begin() + n);
    }
    if (anOut != nullptr)
    {
        anOut->setSampleRate (48000.0);
        anOut->pushSamples (drainedAll.data(), (int) drainedAll.size());
        anOut->update();
    }
    return drainedAll;
}

double goldTiltDb (int flavor, double sr)
{
    const double hi = juce::Decibels::gainToDecibels ((double) modelResponseMagnitude (flavor, sr, 10000.0), -60.0);
    const double lo = juce::Decibels::gainToDecibels ((double) modelResponseMagnitude (flavor, sr, 300.0), -60.0);
    return hi - lo;
}
}

int main()
{
    juce::ScopedJuceInitialiser_GUI init;

    // ---- Stage 1: flavor switch moves the live spectrum ------------------
    {
        SpectrumAnalyzer an47, an800;
        tapForFlavor (1, &an47);    // Nu47
        tapForFlavor (2, &an800);   // Nu800
        const double tilt47  = (double) an47.getDisplayDbAt (10000.0)  - (double) an47.getDisplayDbAt (300.0);
        const double tilt800 = (double) an800.getDisplayDbAt (10000.0) - (double) an800.getDisplayDbAt (300.0);
        const double gold47 = goldTiltDb (1, 48000.0), gold800 = goldTiltDb (2, 48000.0);
        const double measuredDiff = tilt800 - tilt47;
        const double goldDiff = gold800 - gold47;
        std::printf ("tilt Nu47=%+.2f dB  Nu800=%+.2f dB  measured diff=%+.2f dB | gold diff=%+.2f dB\n",
                     tilt47, tilt800, measuredDiff, goldDiff);
        check (goldDiff > 1.0, "stage 1a: gold curves say Nu800 lifts the top vs Nu47",
               "gold diff " + juce::String (goldDiff, 2) + " dB");
        check (measuredDiff > 0.5 && (measuredDiff > 0) == (goldDiff > 0),
               "stage 1b: live spectrum tilt follows the flavor switch in the gold direction",
               "measured diff " + juce::String (measuredDiff, 2) + " dB");
        check (std::abs (measuredDiff - goldDiff) <= 3.5,
               "stage 1c: live tilt diff roughly matches the gold tilt diff",
               "|diff| " + juce::String (std::abs (measuredDiff - goldDiff), 2) + " dB (bar 3.5)");
    }

    // ---- Stage 2: tap purity (deterministic, pure copy) ------------------
    {
        auto a = tapForFlavor (1, nullptr);
        auto b = tapForFlavor (1, nullptr);
        bool exact = a.size() == b.size() && ! a.empty();
        if (exact)
            for (size_t i = 0; i < a.size(); ++i)
                if (a[i] != b[i]) { exact = false; break; }
        check (exact, "stage 2: identical runs drain bit-identical tap streams",
               "samples=" + juce::String ((int) a.size()));
    }

    // ---- Stage 3: analyzer unit accuracy + silence fall ------------------
    {
        SpectrumAnalyzer an;
        an.setSampleRate (48000.0);
        const float amp = (float) juce::Decibels::decibelsToGain (-6.0);
        std::vector<float> sine (48000);
        for (int i = 0; i < 48000; ++i)
            sine[(size_t) i] = amp * (float) std::sin (2.0 * juce::MathConstants<double>::pi
                                                       * 1000.0 * (double) i / 48000.0);
        an.pushSamples (sine.data(), (int) sine.size());
        an.update();
        const float at1k = an.getDisplayDbAt (1000.0);
        const float at5k = an.getDisplayDbAt (5000.0);
        check (std::abs (at1k - (-6.0f)) <= 2.0f, "stage 3a: -6 dBFS 1 kHz sine reads ~-6 dB at 1 kHz",
               "read " + juce::String (at1k, 2) + " dB");
        check (at5k < at1k - 25.0f, "stage 3b: 5 kHz sits >25 dB below the tone",
               "read " + juce::String (at5k, 2) + " dB");

        for (int i = 0; i < 40; ++i) an.update();   // empty stream -> decay
        const float after = an.getDisplayDbAt (1000.0);
        check (after < at1k - 20.0f, "stage 3c: silence lets the display fall (no frozen spectrum)",
               "fell to " + juce::String (after, 2) + " dB");
    }

    std::printf (failures == 0 ? "ALL PASS\n" : "%d FAILURE(S)\n", failures);
    return failures == 0 ? 0 : 1;
}
