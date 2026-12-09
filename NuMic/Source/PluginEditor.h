#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "SpectrumAnalyzer.h"

//==============================================================================
/** Black-and-gold look matching the approved NuMic mockup: gold metallic
    knobs, silver metallic knobs (selected per-slider via the "metal"
    property), pill buttons lit gold when selected, a toggle-switch drawing
    for AUTO and a pill drawing for BYPASS. */
class NuMicLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NuMicLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h,
                           float sliderPos, float startAngle, float endAngle,
                           juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
};

//==============================================================================
/**
    NuMic editor v1.1.0 face (~1180x760), rebuilt to the approved mockup:
      LEFT   — realistic vector microphone (mesh grille, shaded body, gold
               Nu badge, per-flavor silhouette), flavor name with prev/next
               arrows, WIDTH cloud display with L/R corners.
      CENTRE — MIC MODEL: one row of 9 pills (OFF + 8 flavors);
               RESPONSE: grid + gold curve + frequency labels;
               PREAMP: BYPASS pill top-right, silver GAIN/DRIVE knobs,
               CLEAN/TUBE WARM/IRON pills, AUTO toggle switch, gold knob row
               (PROXIMITY, HIGH PASS, LOW PASS, PAD pills, WIDTH),
               MONO/STEREO pills.
      RIGHT  — OUTPUT: gold OUTPUT GAIN knob over two tall segmented
               gold L/R peak meters.
    DSP and parameter wiring are unchanged from v1.0.0.
*/
class NuMicEditor : public juce::AudioProcessorEditor,
                    private juce::Timer
{
public:
    explicit NuMicEditor (NuMicProcessor& p);
    ~NuMicEditor() override;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;
    void setupKnob (juce::Slider& s, juce::Label& l, const juce::String& name, bool silver);
    void setupToggle (juce::ToggleButton& b, const juce::String& text);
    void drawMic (juce::Graphics& g, juce::Rectangle<float> area, int flavor);
    void drawResponseCurve (juce::Graphics& g, juce::Rectangle<float> area);
    void drawWidthDisplay (juce::Graphics& g, juce::Rectangle<float> area);
    void drawMeters (juce::Graphics& g, juce::Rectangle<float> area);
    void drawPanel (juce::Graphics& g, juce::Rectangle<int> area);
    int currentFlavor() const;

    NuMicProcessor& processor;
    NuMicLookAndFeel lookAndFeel;

    juce::Label titleLabel;
    std::array<juce::TextButton, 9> flavorButtons;
    juce::Label flavorNameLabel, micModelTitle;
    juce::TextButton prevFlavorButton, nextFlavorButton;

    // Preamp
    juce::Slider preampGainSlider, preampDriveSlider;
    juce::Label preampGainLabel, preampDriveLabel, preampTitle, autoLabel, monoStereoLabel;
    std::array<juce::TextButton, 3> colorButtons;
    juce::ToggleButton autoToggle { "AUTO" }, bypassToggle { "BYPASS" };

    // Filter row
    juce::Slider proximitySlider, highPassSlider, lowPassSlider, widthSlider;
    juce::Label proximityLabel, highPassLabel, lowPassLabel, widthLabel;
    std::array<juce::TextButton, 3> padButtons;
    juce::Label padLabel;
    juce::TextButton monoButton { "MONO" }, stereoButton { "STEREO" };

    // Output
    juce::Slider outputGainSlider;
    juce::Label outputGainLabel, outputTitle, responseTitle, widthTitle;

    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SliderAttachment> preampGainAtt, preampDriveAtt, proximityAtt,
        highPassAtt, lowPassAtt, widthAtt, outputGainAtt;
    std::unique_ptr<ButtonAttachment> autoAtt, bypassAtt;

    // Layout rectangles computed in resized() and reused by paint(), so the
    // painted panels / mic / curve / meters always line up with the controls.
    juce::Rectangle<int> leftPanel, micModelPanel, responsePanel, preampPanel,
                         rightPanel, widthPanel, micArea, responseArea,
                         widthArea, meterArea;

    float displayedPeak[2] = { 0.0f, 0.0f };
    int lastFlavorShown = -1;

    // Live Response (Dec 8): editor-side spectrum analyzer, fed from
    // the processor's post-model tap on the 24 Hz timer. Display only.
    SpectrumAnalyzer analyzer;
    std::array<float, NuMicProcessor::analyzerFifoSize> analyzerScratch {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NuMicEditor)
};
