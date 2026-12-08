#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

//==============================================================================
/** Gold-on-black look: gold rotary knobs, gold lettering on black panels. */
class NuMicLookAndFeel : public juce::LookAndFeel_V4
{
public:
    NuMicLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h,
                           float sliderPos, float startAngle, float endAngle,
                           juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&,
                           bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override;
};

//==============================================================================
/**
    NuMic editor (~1100x760): mic picture + width display on the left,
    OFF+8 model selector, RESPONSE curve, PREAMP (Gain / Drive / color /
    AUTO / BYPASS), filter row (Proximity, High Pass, Low Pass, Pad, Width),
    Mono/Stereo switch, OUTPUT gain + L/R peak meters.

    The mic is drawn as clean vector art per flavor (v1) — no embedded
    mockup images. All controls are bound via APVTS attachments.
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
    void setupKnob (juce::Slider& s, juce::Label& l, const juce::String& name);
    void setupToggle (juce::ToggleButton& b, const juce::String& text);
    void drawMic (juce::Graphics& g, juce::Rectangle<float> area, int flavor);
    void drawResponseCurve (juce::Graphics& g, juce::Rectangle<float> area);
    void drawWidthDisplay (juce::Graphics& g, juce::Rectangle<float> area);
    void drawMeters (juce::Graphics& g, juce::Rectangle<float> area);
    int currentFlavor() const;

    NuMicProcessor& processor;
    NuMicLookAndFeel lookAndFeel;

    juce::Label titleLabel;
    std::array<juce::TextButton, 9> flavorButtons;
    juce::Label flavorNameLabel;

    // Preamp
    juce::Slider preampGainSlider, preampDriveSlider;
    juce::Label preampGainLabel, preampDriveLabel, preampTitle;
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

    float displayedPeak[2] = { 0.0f, 0.0f };
    int lastFlavorShown = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NuMicEditor)
};
