#pragma once

#include <juce_dsp/juce_dsp.h>
#include <array>

//==============================================================================
/**
    NuMic mic-model data (Duke's spec, Dec 8 2026).

    Each flavor is an EQ profile implemented as a biquad cascade:
      low shelf 200 Hz, peak 500 Hz Q0.9, peak 1 kHz Q0.9, peak 3 kHz Q0.9,
      peak 6 kHz Q0.8, high shelf 10 kHz
    gains in dB in that order [LS, P500, P1k, P3k, P6k, HS], plus a harmonic
    (saturation) amount, a proximity-effect strength multiplier, a default
    stereo width, and the PREAMP AUTO level-match offset (dB) derived from
    the real microphone's published sensitivity (referenced to 25 mV/Pa).

    Index 0 is OFF (no EQ / no harmonics — raw passthrough of the model stage).
*/
struct MicFlavor
{
    const char* name;
    float gainsDb[6];
    float harmonics;     // 0..1 saturation blend for the model stage
    float proximity;     // multiplier on the proximity low-shelf boost
    float defaultWidth;  // 0..100, applied on flavor load until user touches Width
    float autoOffsetDb;  // PREAMP AUTO level-match offset
};

inline const std::array<MicFlavor, 9>& micFlavors()
{
    static const std::array<MicFlavor, 9> flavors {{
        // name      LS    P500  P1k   P3k   P6k   HS     harm  prox  width  auto
        { "OFF",   { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f }, 0.00f, 0.00f, 35.0f,  0.0f },
        { "Nu47",  { 2.0f, 0.5f, 1.5f, 1.0f, 0.0f,-1.5f }, 0.35f, 1.00f, 35.0f,  0.2f },
        { "Nu800", { 0.0f, 0.0f, 0.0f, 1.0f, 2.0f, 3.5f }, 0.12f, 0.70f, 45.0f,  0.0f },
        { "Nu251", { 1.5f, 0.0f, 0.5f, 0.5f, 1.5f, 2.0f }, 0.25f, 0.85f, 40.0f,  3.4f },
        { "Nu87",  { 0.0f, 0.0f, 0.0f, 1.5f, 0.5f, 0.5f }, 0.03f, 0.70f, 25.0f, -1.0f },
        { "Nu67",  { 0.5f, 0.0f, 0.5f, 0.0f,-0.5f,-2.0f }, 0.20f, 0.80f, 30.0f,  0.4f },
        { "Nu149", { 2.0f, 0.0f, 0.5f, 1.0f, 1.0f, 2.0f }, 0.18f, 0.90f, 40.0f, -5.5f },
        { "Nu12",  { 2.0f, 1.0f, 0.5f, 0.0f, 1.0f,-1.0f }, 0.30f, 1.00f, 35.0f,  8.0f },
        { "Nu5047",{ 0.3f, 0.0f, 0.0f, 0.0f, 0.0f, 0.3f }, 0.06f, 0.60f, 30.0f, -3.0f },
    }};
    return flavors;
}

inline int micFlavorIndex (const juce::String& name)
{
    auto& f = micFlavors();
    for (int i = 0; i < (int) f.size(); ++i)
        if (name.equalsIgnoreCase (f[(size_t) i].name))
            return i;
    return 1; // Nu47
}

//==============================================================================
/** Builds the 6 biquad coefficient sets for a flavor at a given sample rate.
    Used by BOTH the processor (at the oversampled rate) and the editor's
    RESPONSE display (at the host rate), so the curve shown is computed from
    the selected flavor's actual filter magnitudes. */
inline std::array<juce::dsp::IIR::Coefficients<float>::Ptr, 6>
makeModelCoefficients (int flavorIndex, double sampleRate)
{
    using Coef = juce::dsp::IIR::Coefficients<float>;
    const auto& fl = micFlavors()[(size_t) juce::jlimit (0, 8, flavorIndex)];
    auto g = [&fl] (int i) { return juce::Decibels::decibelsToGain (fl.gainsDb[i]); };
    const double sr = sampleRate;
    std::array<Coef::Ptr, 6> c;
    c[0] = Coef::makeLowShelf  (sr, 200.0,   0.707, g (0));
    c[1] = Coef::makePeakFilter (sr, 500.0,   0.9,   g (1));
    c[2] = Coef::makePeakFilter (sr, 1000.0,  0.9,   g (2));
    c[3] = Coef::makePeakFilter (sr, 3000.0,  0.9,   g (3));
    c[4] = Coef::makePeakFilter (sr, 6000.0,  0.8,   g (4));
    c[5] = Coef::makeHighShelf (sr, 10000.0, 0.707, g (5));
    return c;
}

/** Combined magnitude response (linear) of a flavor's cascade at freq Hz. */
inline float modelResponseMagnitude (int flavorIndex, double sampleRate, double freq)
{
    if (flavorIndex <= 0)
        return 1.0f;
    auto coeffs = makeModelCoefficients (flavorIndex, sampleRate);
    double mag = 1.0;
    for (auto& c : coeffs)
        mag *= c->getMagnitudeForFrequency (freq, sampleRate);
    return (float) mag;
}
