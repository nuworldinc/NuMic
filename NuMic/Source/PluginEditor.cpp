#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
//==============================================================================
// Approved face artwork (Design's assets — face-assets/SPEC.md). These are
// the actual mockup pictures, embedded via BinaryData and drawn as-is.
// Victor's job is wiring only: no redrawing, no substitutes.
juce::Image loadAssetImage (const char* data, int size)
{
    return juce::ImageFileFormat::loadFrom (data, (size_t) size);
}

const juce::Image& micImageForFlavor (int flavor)
{
    static const juce::Image images[9] = {
        juce::Image(), // 0 OFF — no picture
        loadAssetImage (BinaryData::micnu47_png,   BinaryData::micnu47_pngSize),
        loadAssetImage (BinaryData::micnu800_png,  BinaryData::micnu800_pngSize),
        loadAssetImage (BinaryData::micnu251_png,  BinaryData::micnu251_pngSize),
        loadAssetImage (BinaryData::micnu87_png,   BinaryData::micnu87_pngSize),
        loadAssetImage (BinaryData::micnu67_png,   BinaryData::micnu67_pngSize),
        loadAssetImage (BinaryData::micnu149_png,  BinaryData::micnu149_pngSize),
        loadAssetImage (BinaryData::micnu12_png,   BinaryData::micnu12_pngSize),
        loadAssetImage (BinaryData::micnu5047_png, BinaryData::micnu5047_pngSize),
    };
    return images[juce::jlimit (0, 8, flavor)];
}

const juce::Image& knobImage (bool silver)
{
    static const juce::Image silverImg = loadAssetImage (BinaryData::knobsilver_png, BinaryData::knobsilver_pngSize);
    static const juce::Image goldImg   = loadAssetImage (BinaryData::knobgold_png,   BinaryData::knobgold_pngSize);
    return silver ? silverImg : goldImg;
}

const juce::Image& widthCloudImage (bool full)
{
    static const juce::Image fullImg = loadAssetImage (BinaryData::widthcloudfull_png, BinaryData::widthcloudfull_pngSize);
    static const juce::Image ovalImg = loadAssetImage (BinaryData::widthcloudoval_png, BinaryData::widthcloudoval_pngSize);
    return full ? fullImg : ovalImg;
}

const juce::Colour kBlack   (0xff070708);
const juce::Colour kPanel   (0xff111114);
const juce::Colour kPanel2  (0xff1c1c21);
const juce::Colour kGold    (0xffd4a017);
const juce::Colour kGoldHi  (0xfff3d27a);
const juce::Colour kChampagne (0xffe9d8a6); // mockup's pale title gold

// Readout formatting, one system everywhere: grouped thousands, a fixed
// number of decimals per control type, and a unit suffix ("20 Hz",
// "20,000 Hz", "0.0 dB", "50.0 %").
juce::String formatReadout (double v, int decimals)
{
    auto s = juce::String (v, decimals);
    auto sign = s.startsWith ("-") ? juce::String ("-") : juce::String();
    if (sign.isNotEmpty()) s = s.substring (1);
    auto intPart = s.upToFirstOccurrenceOf (".", false, false);
    auto fracPart = s.fromFirstOccurrenceOf (".", false, false);
    juce::String grouped;
    int run = 0;
    for (int i = intPart.length() - 1; i >= 0; --i)
    {
        grouped = juce::String::charToString (intPart[i]) + grouped;
        if (++run == 3 && i > 0) { grouped = "," + grouped; run = 0; }
    }
    return sign + grouped + (fracPart.isNotEmpty() ? "." + fracPart : juce::String());
}
const juce::Colour kGoldDim (0xff8a6d1f);
const juce::Colour kText    (0xffe8e2d0);
const juce::Colour kDimText (0xff9a917c);
}

//==============================================================================
NuMicLookAndFeel::NuMicLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, kDimText);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xff0c0c0e));
    setColour (juce::Slider::textBoxOutlineColourId, kGoldDim.withAlpha (0.5f));
    setColour (juce::Label::textColourId, kText);
    setColour (juce::TextButton::buttonColourId, kPanel2);
    setColour (juce::TextButton::buttonOnColourId, kGold);
    setColour (juce::TextButton::textColourOffId, kText);
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    setColour (juce::ToggleButton::textColourId, kText);
    setColour (juce::ToggleButton::tickColourId, kGold);
}

void NuMicLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b,
                                             const juce::Colour& backgroundColour,
                                             bool highlighted, bool down)
{
    // Pill shape for every TextButton (flavor / color / pad / mono-stereo /
    // prev-next), lit gold by the caller through buttonOnColourId.
    // ROUND 2 FIX (Nia item 1): the round-1 glow was drawn on rectangles
    // EXPANDED BEYOND the button's local bounds. Component painting is
    // clipped to a rectangle at those bounds, so the glow's rounded corners
    // were sheared off square — the rectangular backing bleeding behind
    // Nu47 / TUBE WARM / PAD "0" / STEREO. The glow now lives entirely
    // INSIDE the component: the pill is inset 3.5px and the glow is three
    // inset rounded layers of falling alpha around it, so nothing is ever
    // drawn outside the clip and no square corner can appear.
    auto bounds = b.getLocalBounds().toFloat();
    auto col = backgroundColour;
    if (down) col = col.darker (0.25f);
    else if (highlighted) col = col.brighter (0.18f);
    const bool on = b.getToggleState();
    auto area = bounds.reduced (3.5f);
    if (on)
    {
        const float alphas[3] = { 0.10f, 0.16f, 0.24f };
        for (int i = 0; i < 3; ++i)
        {
            auto glowRect = area.expanded ((float) (3 - i) * 1.1f);
            g.setColour (kGold.withAlpha (alphas[i]));
            g.fillRoundedRectangle (glowRect, glowRect.getHeight() * 0.5f);
        }
    }
    {
        juce::ColourGradient grad (col.brighter (0.22f), area.getX(), area.getY(),
                                   col.darker (0.18f), area.getX(), area.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (area, area.getHeight() * 0.5f);
    }
    g.setColour (juce::Colours::white.withAlpha (on ? 0.35f : 0.10f));
    g.drawLine (area.getX() + area.getHeight() * 0.5f, area.getY() + 1.0f,
                area.getRight() - area.getHeight() * 0.5f, area.getY() + 1.0f, 1.0f);
    g.setColour (on ? kGoldHi : kGoldDim.withAlpha (0.75f));
    g.drawRoundedRectangle (area, area.getHeight() * 0.5f, 1.0f);
}

void NuMicLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                         float sliderPos, float startAngle, float endAngle,
                                         juce::Slider& slider)
{
    // Approved knob artwork (SPEC \u00a72): the delivered silver/gold knob
    // picture, rotated whole about its centre by the slider's rotary
    // angle. The image's pointer sits at top-centre at rotation 0, which
    // matches the JUCE rotary convention (angle 0 = pointer up). No code
    // pointer, no glossy-ball drawing, no tick ring, no extra shadow \u2014
    // the machined face and (on silver) the bezel ring are in the art.
    const int side = std::min (w, h);
    auto cell = juce::Rectangle<float> ((float) x + (float) (w - side) * 0.5f, (float) y,
                                        (float) side, (float) side);
    auto bounds = cell.withSizeKeepingCentre (side * 0.80f, side * 0.80f);
    const auto centre = bounds.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    const bool silver = slider.getProperties().getWithDefault ("metal", "gold").toString() == "silver";

    const auto& img = knobImage (silver);
    if (! img.isValid())
        return;

    if (! slider.isEnabled())
        g.setOpacity (0.55f);

    const float iw = (float) img.getWidth(), ih = (float) img.getHeight();
    auto transform = juce::AffineTransform::translation (-iw * 0.5f, -ih * 0.5f)
                         .followedBy (juce::AffineTransform::scale (bounds.getWidth() / iw,
                                                                    bounds.getHeight() / ih))
                         .followedBy (juce::AffineTransform::rotation (angle))
                         .followedBy (juce::AffineTransform::translation (centre.x, centre.y));
    g.drawImageTransformed (img, transform, false);
    g.setOpacity (1.0f);
}

void NuMicLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b,
                                         bool, bool)
{
    auto area = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();

    if (b.getButtonText() == "AUTO")
    {
        // Toggle switch: dark track, sliding knob, gold track when on.
        auto track = area.withSizeKeepingCentre (std::min (area.getWidth(), 58.0f),
                                                 std::min (area.getHeight(), 24.0f));
        g.setColour (on ? kGold : juce::Colour (0xff2a2a30));
        g.fillRoundedRectangle (track, track.getHeight() * 0.5f);
        g.setColour (kGoldDim);
        g.drawRoundedRectangle (track, track.getHeight() * 0.5f, 1.0f);
        const float d = track.getHeight() - 6.0f;
        auto knob = juce::Rectangle<float> (on ? track.getRight() - d - 3.0f : track.getX() + 3.0f,
                                            track.getY() + 3.0f, d, d);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillEllipse (knob.translated (0.0f, 1.2f));
        juce::ColourGradient grad (juce::Colour (0xfff4f4f6), knob.getX(), knob.getY(),
                                   juce::Colour (0xff8f9298), knob.getRight(), knob.getBottom(), true);
        g.setGradientFill (grad);
        g.fillEllipse (knob);
        return;
    }

    // BYPASS: a pill, lit gold when bypass is ON (gradient, same finish
    // language as the other pills).
    {
        auto base = on ? kGold : kPanel2;
        juce::ColourGradient grad (base.brighter (0.22f), area.getX(), area.getY(),
                                   base.darker (0.18f), area.getX(), area.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (area, area.getHeight() * 0.5f);
    }
    g.setColour (on ? kGoldHi : kGoldDim.withAlpha (0.8f));
    g.drawRoundedRectangle (area, area.getHeight() * 0.5f, 1.0f);
    g.setColour (on ? juce::Colours::black : kText);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
}

//==============================================================================
NuMicEditor::NuMicEditor (NuMicProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lookAndFeel);
    setSize (1180, 760);

    titleLabel.setText ("NuMic by Nu Legacy", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (juce::Font::getDefaultSerifFontName(), 34.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, kChampagne);
    titleLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (titleLabel);

    auto setupPanelTitle = [this] (juce::Label& l, const juce::String& t)
    {
        l.setText (t, juce::dontSendNotification);
        l.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        l.setColour (juce::Label::textColourId, kText);
        l.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (l);
    };
    setupPanelTitle (micModelTitle, "MIC MODEL");
    setupPanelTitle (responseTitle, "RESPONSE");
    setupPanelTitle (preampTitle, "PREAMP");
    setupPanelTitle (outputTitle, "OUTPUT");
    setupPanelTitle (widthTitle, "WIDTH");

    // Mic model selector: OFF + 8 flavors (radio behaviour, writes choice param).
    for (int i = 0; i < 9; ++i)
    {
        auto& b = flavorButtons[(size_t) i];
        b.setButtonText (micFlavors()[(size_t) i].name);
        b.setClickingTogglesState (true);
        b.setRadioGroupId (42);
        b.onClick = [this, i] {
            if (flavorButtons[(size_t) i].getToggleState())
                if (auto* param = processor.parameters.getParameter ("micModel"))
                    param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
        };
        addAndMakeVisible (b);
    }
    flavorButtons[(size_t) currentFlavor()].setToggleState (true, juce::dontSendNotification);

    flavorNameLabel.setJustificationType (juce::Justification::centred);
    flavorNameLabel.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    flavorNameLabel.setColour (juce::Label::textColourId, kGold);
    flavorNameLabel.setText (micFlavors()[(size_t) currentFlavor()].name, juce::dontSendNotification);
    lastFlavorShown = currentFlavor();
    addAndMakeVisible (flavorNameLabel);

    // Prev / next flavor arrows beside the flavor name (same param write).
    auto cycleFlavor = [this] (int delta) {
        const int next = (currentFlavor() + delta + 9) % 9;
        if (auto* param = processor.parameters.getParameter ("micModel"))
            param->setValueNotifyingHost (param->convertTo0to1 ((float) next));
    };
    prevFlavorButton.setButtonText (juce::String::charToString (juce::juce_wchar (0x2190))); // left arrow
    nextFlavorButton.setButtonText (juce::String::charToString (juce::juce_wchar (0x2192))); // right arrow
    prevFlavorButton.onClick = [cycleFlavor] { cycleFlavor (-1); };
    nextFlavorButton.onClick = [cycleFlavor] { cycleFlavor (+1); };
    addAndMakeVisible (prevFlavorButton);
    addAndMakeVisible (nextFlavorButton);

    setupKnob (preampGainSlider, preampGainLabel, "GAIN", true);
    setupKnob (preampDriveSlider, preampDriveLabel, "DRIVE", true);
    preampGainAtt.reset (new SliderAttachment (processor.parameters, "preampGain", preampGainSlider));
    preampDriveAtt.reset (new SliderAttachment (processor.parameters, "preampDrive", preampDriveSlider));

    const char* colorNames[3] = { "CLEAN", "TUBE WARM", "IRON" };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = colorButtons[(size_t) i];
        b.setButtonText (colorNames[i]);
        b.setClickingTogglesState (true);
        b.setRadioGroupId (43);
        b.onClick = [this, i] {
            if (colorButtons[(size_t) i].getToggleState())
                if (auto* param = processor.parameters.getParameter ("preampColor"))
                    param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
        };
        addAndMakeVisible (b);
    }
    colorButtons[1].setToggleState (true, juce::dontSendNotification);

    setupToggle (autoToggle, "AUTO");
    setupToggle (bypassToggle, "BYPASS");
    autoAtt.reset (new ButtonAttachment (processor.parameters, "autoMatch", autoToggle));
    bypassAtt.reset (new ButtonAttachment (processor.parameters, "preampBypass", bypassToggle));
    autoLabel.setText ("AUTO", juce::dontSendNotification);
    autoLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    autoLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (autoLabel);

    setupKnob (proximitySlider, proximityLabel, "PROXIMITY", false);
    setupKnob (highPassSlider, highPassLabel, "HIGH PASS", false);
    setupKnob (lowPassSlider, lowPassLabel, "LOW PASS", false);
    setupKnob (widthSlider, widthLabel, "WIDTH", false);
    proximityAtt.reset (new SliderAttachment (processor.parameters, "proximity", proximitySlider));
    highPassAtt.reset (new SliderAttachment (processor.parameters, "highPass", highPassSlider));
    lowPassAtt.reset (new SliderAttachment (processor.parameters, "lowPass", lowPassSlider));
    widthAtt.reset (new SliderAttachment (processor.parameters, "width", widthSlider));
    widthSlider.onDragStart = [this] { processor.setWidthTouched(); };

    padLabel.setText ("PAD", juce::dontSendNotification);
    padLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    padLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (padLabel);
    const char* padNames[3] = { "0", "-10", "-20" };
    for (int i = 0; i < 3; ++i)
    {
        auto& b = padButtons[(size_t) i];
        b.setButtonText (padNames[i]);
        b.setClickingTogglesState (true);
        b.setRadioGroupId (44);
        b.onClick = [this, i] {
            if (padButtons[(size_t) i].getToggleState())
                if (auto* param = processor.parameters.getParameter ("pad"))
                    param->setValueNotifyingHost (param->convertTo0to1 ((float) i));
        };
        addAndMakeVisible (b);
    }
    padButtons[0].setToggleState (true, juce::dontSendNotification);

    monoStereoLabel.setText ("MONO / STEREO", juce::dontSendNotification);
    monoStereoLabel.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    monoStereoLabel.setJustificationType (juce::Justification::centredRight);
    addAndMakeVisible (monoStereoLabel);
    monoButton.setClickingTogglesState (true);
    stereoButton.setClickingTogglesState (true);
    monoButton.setRadioGroupId (45);
    stereoButton.setRadioGroupId (45);
    monoButton.onClick = [this] {
        if (monoButton.getToggleState())
            if (auto* param = processor.parameters.getParameter ("stereoMode"))
                param->setValueNotifyingHost (0.0f);
    };
    stereoButton.onClick = [this] {
        if (stereoButton.getToggleState())
            if (auto* param = processor.parameters.getParameter ("stereoMode"))
                param->setValueNotifyingHost (1.0f);
    };
    stereoButton.setToggleState (true, juce::dontSendNotification);
    addAndMakeVisible (monoButton);
    addAndMakeVisible (stereoButton);

    setupKnob (outputGainSlider, outputGainLabel, "OUTPUT GAIN", false);
    outputGainAtt.reset (new SliderAttachment (processor.parameters, "outputGain", outputGainSlider));

    // Small, dim value boxes under the knobs.
    for (auto* s : { &preampGainSlider, &preampDriveSlider, &proximitySlider, &highPassSlider,
                     &lowPassSlider, &widthSlider, &outputGainSlider })
        s->setColour (juce::Slider::textBoxTextColourId, kDimText);

    // ROUND 2 (item 12): readouts kept per Sonny's call, but unified into
    // ONE format system — grouped thousands, consistent decimals per unit
    // (1 decimal for dB and %, 0 for Hz), and a unit on every readout:
    // "0.0 dB", "50.0 %", "20 Hz", "20,000 Hz". (Round 1 mixed "50.0",
    // "20" and a bare unit-less "20000".)
    auto setReadout = [] (juce::Slider& s, int decimals, const juce::String& unit) {
        s.textFromValueFunction = [decimals, unit] (double v) {
            return formatReadout (v, decimals) + " " + unit;
        };
        s.updateText(); // attachments already set the value; refresh the box now
        s.valueFromTextFunction = [] (const juce::String& t) {
            return t.retainCharacters ("-0123456789.").getDoubleValue();
        };
    };
    setReadout (preampGainSlider, 1, "dB");
    setReadout (preampDriveSlider, 1, "%");
    setReadout (proximitySlider, 1, "%");
    setReadout (highPassSlider, 0, "Hz");
    setReadout (lowPassSlider, 0, "Hz");
    setReadout (widthSlider, 1, "%");
    setReadout (outputGainSlider, 1, "dB");

    analyzer.setSampleRate (processor.getCurrentSampleRate());
    startTimerHz (24);
}

NuMicEditor::~NuMicEditor()
{
    setLookAndFeel (nullptr);
}

void NuMicEditor::setupKnob (juce::Slider& s, juce::Label& l, const juce::String& name, bool silver)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 86, 15);
    s.getProperties().set ("metal", silver ? "silver" : "gold");
    addAndMakeVisible (s);
    l.setText (name, juce::dontSendNotification);
    l.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    l.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (l); // bounds set explicitly in resized()
}

void NuMicEditor::setupToggle (juce::ToggleButton& b, const juce::String& text)
{
    b.setButtonText (text);
    addAndMakeVisible (b);
}

int NuMicEditor::currentFlavor() const
{
    return juce::jlimit (0, 8, (int) std::lround (processor.micModelParam->load()));
}

void NuMicEditor::timerCallback()
{
    // Live Response (Dec 8): drain the processor's post-model tap and
    // run the FFT here on the message thread, so paint() can draw the
    // live spectrum -- the voice as shaped by the selected mic --
    // behind the gold response curve.
    {
        const int n = processor.drainAnalyzerTap (analyzerScratch.data(),
                                                  (int) analyzerScratch.size());
        if (n > 0)
            analyzer.pushSamples (analyzerScratch.data(), n);
        analyzer.setSampleRate (processor.getCurrentSampleRate());
        analyzer.update();
    }

    // Keep selector buttons in sync with the parameters (host automation too).
    const int fl = currentFlavor();
    if (fl != lastFlavorShown)
    {
        lastFlavorShown = fl;
        for (int i = 0; i < 9; ++i)
            flavorButtons[(size_t) i].setToggleState (i == fl, juce::dontSendNotification);
        flavorNameLabel.setText (micFlavors()[(size_t) fl].name, juce::dontSendNotification);
    }
    const int col = juce::jlimit (0, 2, (int) std::lround (processor.preampColorParam->load()));
    for (int i = 0; i < 3; ++i)
        if (colorButtons[(size_t) i].getToggleState() != (i == col))
            colorButtons[(size_t) i].setToggleState (i == col, juce::dontSendNotification);
    const int pad = juce::jlimit (0, 2, (int) std::lround (processor.padParam->load()));
    for (int i = 0; i < 3; ++i)
        if (padButtons[(size_t) i].getToggleState() != (i == pad))
            padButtons[(size_t) i].setToggleState (i == pad, juce::dontSendNotification);
    const bool stereo = processor.stereoParam->load() > 0.5f;
    if (monoButton.getToggleState() == stereo)   monoButton.setToggleState (! stereo, juce::dontSendNotification);
    if (stereoButton.getToggleState() != stereo) stereoButton.setToggleState (stereo, juce::dontSendNotification);

    // Dim the whole preamp section while BYPASS is active (button stays lit).
    const bool bypassed = processor.preampBypassParam->load() > 0.5f;
    const float alpha = bypassed ? 0.35f : 1.0f;
    preampGainSlider.setAlpha (alpha);
    preampDriveSlider.setAlpha (alpha);
    for (auto& b : colorButtons) b.setAlpha (alpha);
    autoToggle.setAlpha (alpha);

    for (int ch = 0; ch < 2; ++ch)
    {
        const float p = processor.getPeak (ch);
        displayedPeak[ch] = std::max (p, displayedPeak[ch] * 0.92f);
    }
    repaint();
}

//==============================================================================
void NuMicEditor::resized()
{
    auto area = getLocalBounds().reduced (14);
    titleLabel.setBounds (area.removeFromTop (42));
    area.removeFromTop (8);
    auto main = area; // 1152 x 682 at the design size

    leftPanel  = main.removeFromLeft (262);
    main.removeFromLeft (10);
    rightPanel = main.removeFromRight (262);
    main.removeFromRight (10);
    auto center = main; // 608 wide

    micModelPanel = center.removeFromTop (88);
    center.removeFromTop (8);
    responsePanel = center.removeFromTop (218);
    center.removeFromTop (8);
    preampPanel = center;

    // ---- Left column -------------------------------------------------------
    micArea = leftPanel.reduced (18, 0);
    micArea.setY (leftPanel.getY() + 16);
    micArea.setHeight (322);
    {
        auto row = juce::Rectangle<int> (leftPanel.getX(), micArea.getBottom() + 4,
                                         leftPanel.getWidth(), 32);
        auto nameRow = row.withSizeKeepingCentre (190, 32);
        prevFlavorButton.setBounds (nameRow.removeFromLeft (36).reduced (2));
        nextFlavorButton.setBounds (nameRow.removeFromRight (36).reduced (2));
        flavorNameLabel.setBounds (nameRow);
        widthPanel = juce::Rectangle<int> (leftPanel.getX() + 10, row.getBottom() + 10,
                                           leftPanel.getWidth() - 20,
                                           leftPanel.getBottom() - 12 - (row.getBottom() + 10));
        auto wp = widthPanel;
        widthTitle.setBounds (wp.removeFromTop (20));
        widthArea = wp.reduced (8, 4);
    }

    // ---- MIC MODEL panel ---------------------------------------------------
    {
        auto p = micModelPanel;
        micModelTitle.setBounds (p.removeFromTop (24));
        p.removeFromTop (8);
        auto row = p.reduced (10, 0).removeFromTop (34);
        for (int i = 0; i < 9; ++i)
        {
            flavorButtons[(size_t) i].setBounds (row.removeFromLeft (61).reduced (2, 1));
            row.removeFromLeft (4);
        }
    }

    // ---- RESPONSE panel ----------------------------------------------------
    {
        auto p = responsePanel;
        responseTitle.setBounds (p.removeFromTop (24));
        responseArea = p.reduced (12, 6);
    }

    // ---- PREAMP panel ------------------------------------------------------
    {
        auto p = preampPanel;
        preampTitle.setBounds (juce::Rectangle<int> (p.getX(), p.getY() + 6, p.getWidth(), 22));
        bypassToggle.setBounds (p.getRight() - 98, p.getY() + 6, 86, 26);

        // Row 1: silver GAIN / DRIVE, color pills, AUTO switch.
        auto row1 = juce::Rectangle<int> (p.getX() + 12, p.getY() + 38, p.getWidth() - 24, 102);
        auto gainCol = row1.removeFromLeft (104);
        preampGainLabel.setBounds (gainCol.removeFromTop (16));
        preampGainSlider.setBounds (gainCol);
        row1.removeFromLeft (8);
        auto driveCol = row1.removeFromLeft (104);
        preampDriveLabel.setBounds (driveCol.removeFromTop (16));
        preampDriveSlider.setBounds (driveCol);
        row1.removeFromLeft (18);
        // ROUND 2 (item 14): colour pills and the AUTO row share one
        // explicit column block — the AUTO label/toggle now align to the
        // pill row above them (toggle's right edge flush with the pills'
        // right edge) instead of floating in open space. The PREAMP
        // heading above is centred on the panel's full width.
        const int blockX = row1.getX();
        const int blockW = 282;
        auto colorRow = juce::Rectangle<int> (blockX, row1.getY(), blockW, 34);
        colorButtons[0].setBounds (colorRow.removeFromLeft (80).reduced (2));
        colorButtons[1].setBounds (colorRow.removeFromLeft (120).reduced (2));
        colorButtons[2].setBounds (colorRow.removeFromLeft (80).reduced (2));
        auto autoRow = juce::Rectangle<int> (blockX, row1.getY() + 46, blockW, 28);
        autoToggle.setBounds (autoRow.removeFromRight (66));
        autoRow.removeFromRight (8);
        autoLabel.setBounds (autoRow);

        // Row 2: gold knob row — PROXIMITY, LOW PASS, HIGH PASS, PAD,
        // WIDTH. (Dec 8, Sonny's direction: LOW PASS and HIGH PASS swap
        // places — low pass on the left of the pair. Layout only: each
        // slider keeps its own parameter attachment and readout; labels
        // move with their knobs.)
        auto row2 = juce::Rectangle<int> (p.getX() + 12, p.getY() + 152, p.getWidth() - 24, 118);
        auto placeKnob = [&row2] (juce::Label& l, juce::Slider& s) {
            auto col = row2.removeFromLeft (112);
            l.setBounds (col.removeFromTop (16));
            s.setBounds (col.withSizeKeepingCentre (100, col.getHeight()));
            row2.removeFromLeft (6);
        };
        placeKnob (proximityLabel, proximitySlider);
        placeKnob (lowPassLabel, lowPassSlider);
        placeKnob (highPassLabel, highPassSlider);
        {
            auto col = row2.removeFromLeft (112);
            padLabel.setBounds (col.removeFromTop (16));
            col.removeFromTop (6);
            for (auto& b : padButtons)
            {
                b.setBounds (col.removeFromTop (24).reduced (10, 1));
                col.removeFromTop (5);
            }
            row2.removeFromLeft (6);
        }
        placeKnob (widthLabel, widthSlider);

        // Mono / stereo row.
        auto msRow = juce::Rectangle<int> (p.getX(), p.getY() + 282, p.getWidth(), 30);
        auto group = msRow.withSizeKeepingCentre (330, 30);
        monoStereoLabel.setBounds (group.removeFromLeft (140));
        group.removeFromLeft (10);
        monoButton.setBounds (group.removeFromLeft (78).reduced (2));
        stereoButton.setBounds (group.removeFromLeft (92).reduced (2));
    }

    // ---- OUTPUT panel ------------------------------------------------------
    {
        auto p = rightPanel;
        outputTitle.setBounds (juce::Rectangle<int> (p.getX(), p.getY() + 12, p.getWidth(), 22));
        outputGainSlider.setBounds (juce::Rectangle<int> (p.getCentreX() - 55, p.getY() + 42, 110, 116));
        outputGainLabel.setBounds (juce::Rectangle<int> (p.getX(), p.getY() + 162, p.getWidth(), 16));
        meterArea = juce::Rectangle<int> (p.getX() + 16, p.getY() + 196,
                                          p.getWidth() - 32, p.getBottom() - 14 - (p.getY() + 196));
    }
}

//==============================================================================
void NuMicEditor::drawPanel (juce::Graphics& g, juce::Rectangle<int> a)
{
    // Cleanup pass: subtle depth like the mockup — a very subtle vertical
    // gradient (lighter at the top), a faint inner top highlight line, and
    // one consistent 1px gold-dim border on every panel.
    auto f = a.toFloat();
    {
        juce::ColourGradient grad (kPanel2, f.getX(), f.getY(),
                                   kPanel.darker (0.35f), f.getX(), f.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (f, 8.0f);
    }
    {
        // ROUND 2 (item 13): subtle depth/sheen so panels stop reading
        // flat matte — a soft sheen washing down from the top edge and a
        // gentle inner shade pooling at the bottom, both clipped to the
        // panel's rounded shape.
        juce::Graphics::ScopedSaveState saved (g);
        juce::Path clip; clip.addRoundedRectangle (f, 8.0f);
        g.reduceClipRegion (clip);
        juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.065f), f.getX(), f.getY(),
                                    juce::Colours::white.withAlpha (0.0f), f.getX(), f.getY() + f.getHeight() * 0.45f, false);
        g.setGradientFill (sheen);
        g.fillRect (f.withHeight (f.getHeight() * 0.45f));
        juce::ColourGradient shade (juce::Colours::black.withAlpha (0.0f), f.getX(), f.getBottom() - f.getHeight() * 0.30f,
                                    juce::Colours::black.withAlpha (0.20f), f.getX(), f.getBottom(), false);
        g.setGradientFill (shade);
        g.fillRect (f.withTop (f.getBottom() - f.getHeight() * 0.30f));
    }
    g.setColour (juce::Colours::white.withAlpha (0.055f));
    g.drawLine (f.getX() + 9.0f, f.getY() + 1.0f, f.getRight() - 9.0f, f.getY() + 1.0f, 1.0f);
    g.setColour (kGoldDim.withAlpha (0.65f));
    g.drawRoundedRectangle (f.reduced (0.5f), 8.0f, 1.0f);
}

void NuMicEditor::paint (juce::Graphics& g)
{
    // Smooth near-black vertical gradient with a soft gold glow pooled
    // behind the title (the mockup's finish is lit, not flat black).
    {
        juce::ColourGradient bg (juce::Colour (0xff101013), 0.0f, 0.0f,
                                 kBlack, 0.0f, (float) getHeight(), false);
        g.setGradientFill (bg);
        g.fillAll();
        auto glow = juce::Rectangle<float> ((float) getWidth() * 0.5f - 320.0f, -70.0f, 640.0f, 190.0f);
        juce::ColourGradient halo (kGold.withAlpha (0.10f), glow.getCentreX(), glow.getCentreY(),
                                   kGold.withAlpha (0.0f), glow.getX(), glow.getCentreY(), true);
        g.setGradientFill (halo);
        g.fillEllipse (glow);
    }

    // Thin gold frame around the whole control surface, as in the mockup.
    auto frame = getLocalBounds().reduced (14);
    frame.removeFromTop (50);
    g.setColour (kGoldDim.withAlpha (0.55f));
    g.drawRoundedRectangle (frame.toFloat().reduced (0.5f), 10.0f, 1.0f);
    // Divider flourish under the title, cleaned up: two even hairlines with
    // a small centred diamond and two tiny side dots, all ON the line. (The
    // old version drew one line through the title text plus a filled circle
    // hanging below it — the stray-dot artifact.)
    {
        // ROUND 2 (item 13): a more delicate flourish in the mockup's
        // spirit — hairlines that FADE toward their outer ends (drawn as
        // thin gradient-filled strips), a small champagne centre diamond,
        // two tiny flanking diamonds and two pin dots, all on the line.
        const float cx = (float) getWidth() * 0.5f;
        const float y = 58.0f;
        auto strip = [&] (float x0, float x1, bool fadeLeft) {
            juce::ColourGradient grad (kChampagne.withAlpha (fadeLeft ? 0.0f : 0.85f), x0, y,
                                       kChampagne.withAlpha (fadeLeft ? 0.85f : 0.0f), x1, y, false);
            g.setGradientFill (grad);
            g.fillRect (juce::Rectangle<float> (x0, y - 0.5f, x1 - x0, 1.0f));
        };
        strip (cx - 150.0f, cx - 26.0f, true);
        strip (cx + 26.0f, cx + 150.0f, false);
        auto tinyDiamond = [&] (float dx, float r) {
            juce::Path d;
            d.startNewSubPath (cx + dx, y - r);
            d.lineTo (cx + dx + r, y);
            d.lineTo (cx + dx, y + r);
            d.lineTo (cx + dx - r, y);
            d.closeSubPath();
            g.setColour (kChampagne);
            g.fillPath (d);
        };
        tinyDiamond (0.0f, 4.5f);
        tinyDiamond (-19.0f, 2.6f);
        tinyDiamond (19.0f, 2.6f);
        g.fillEllipse (cx - 27.0f, y - 1.0f, 2.0f, 2.0f);
        g.fillEllipse (cx + 25.0f, y - 1.0f, 2.0f, 2.0f);
    }

    drawPanel (g, leftPanel);
    drawPanel (g, micModelPanel);
    drawPanel (g, responsePanel);
    drawPanel (g, preampPanel);
    drawPanel (g, rightPanel);
    drawPanel (g, widthPanel);

    drawMic (g, micArea.toFloat(), currentFlavor());
    drawWidthDisplay (g, widthArea.toFloat());
    drawResponseCurve (g, responseArea.toFloat());
    drawMeters (g, meterArea.toFloat());
}

//==============================================================================
void NuMicEditor::drawMic (juce::Graphics& g, juce::Rectangle<float> area, int flavor)
{
    // Approved mic artwork (SPEC \u00a71): the selected flavor's actual
    // picture, centred in the mic area, scaled to fit the area height,
    // aspect preserved. OFF (0) has no picture \u2014 the mic area stays
    // empty/dark. Nothing is drawn in code in place of the art.
    if (flavor == 0)
        return;

    const auto& img = micImageForFlavor (flavor);
    if (! img.isValid())
        return;

    const float scale = area.getHeight() / (float) img.getHeight();
    auto dest = juce::Rectangle<float> (area.getCentreX() - (float) img.getWidth() * scale * 0.5f,
                                        area.getY(),
                                        (float) img.getWidth() * scale,
                                        area.getHeight());
    g.drawImage (img, dest, juce::RectanglePlacement::stretchToFit, false);
}

void NuMicEditor::drawWidthDisplay (juce::Graphics& g, juce::Rectangle<float> area)
{
    // Approved width-cloud artwork (SPEC \u00a73): the oval cloud at low
    // width/signal cross-fades and scales up to the full bloom as WIDTH
    // rises; overall brightness follows the smoothed signal level (the
    // processor's existing width visual). Panel fill, border and the
    // L / R labels stay as the current build has them.
    // CLEAN-V2 send-back fix (Nia item c): the re-cut art's surround is
    // pure black (RGB 0,0,0), so the display area is first filled with
    // the art's own black -- the scaled cloud then sits on a field of
    // exactly its own black at every scale, and no straight image
    // rectangle edge can show at rest or lit. The bloom amount is
    // driven by BOTH the WIDTH value and the signal level
    // (bloom = 1-(1-w)(1-s)): turning WIDTH up grows the oval toward
    // the full edge-to-edge bloom (scale 0.55 -> 1.0 of the display
    // area), and a hot signal grows it too, so the lit state visibly
    // blooms larger, not only brighter.
    g.setColour (juce::Colour (0xff000000));
    g.fillRoundedRectangle (area, 5.0f);

    const float w = juce::jlimit (0.0f, 1.0f, processor.widthParam->load() / 100.0f);
    const float s = juce::jlimit (0.0f, 1.0f, processor.getWidthVisual());
    const float brightness = 0.35f + 0.65f * s;
    const float bloom = 1.0f - (1.0f - w) * (1.0f - s);
    const float scale = 0.55f + 0.45f * bloom;
    auto dest = area.withSizeKeepingCentre (area.getWidth() * scale, area.getHeight() * scale);

    const auto& oval = widthCloudImage (false);
    const auto& full = widthCloudImage (true);
    {
        juce::Graphics::ScopedSaveState saved (g);
        juce::Path clip; clip.addRoundedRectangle (area, 5.0f);
        g.reduceClipRegion (clip);
        if (oval.isValid())
        {
            g.setOpacity (brightness * (1.0f - bloom));
            g.drawImage (oval, dest, juce::RectanglePlacement::stretchToFit, false);
        }
        if (full.isValid())
        {
            g.setOpacity (brightness * bloom);
            g.drawImage (full, dest, juce::RectanglePlacement::stretchToFit, false);
        }
        g.setOpacity (1.0f);
    }
    g.setColour (kGoldDim.withAlpha (0.55f));
    g.drawRoundedRectangle (area.reduced (0.5f), 5.0f, 1.0f);

    g.setColour (kDimText);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("L", juce::Rectangle<float> (area.getX() + 5.0f, area.getBottom() - 16.0f, 14.0f, 12.0f),
                juce::Justification::centredLeft, false);
    g.drawText ("R", juce::Rectangle<float> (area.getRight() - 19.0f, area.getBottom() - 16.0f, 14.0f, 12.0f),
                juce::Justification::centredRight, false);
}

void NuMicEditor::drawResponseCurve (juce::Graphics& g, juce::Rectangle<float> area)
{
    // Plot area with a 16px strip reserved underneath for frequency labels.
    auto plot = area.withTrimmedBottom (16.0f);
    {
        // ROUND 2 (Nia item 9): the panel no longer sits flat black — a
        // gentle vertical gradient plus a soft gold ambience pooled behind
        // the plot, like the mockup's lit response panel.
        juce::ColourGradient bg (juce::Colour (0xff15151a), plot.getX(), plot.getY(),
                                 juce::Colour (0xff0b0b0e), plot.getX(), plot.getBottom(), false);
        g.setGradientFill (bg);
        g.fillRoundedRectangle (plot, 5.0f);
        juce::Graphics::ScopedSaveState saved (g);
        juce::Path clip; clip.addRoundedRectangle (plot, 5.0f);
        g.reduceClipRegion (clip);
        auto amb = juce::Rectangle<float> (plot.getCentreX() - plot.getWidth() * 0.30f,
                                           plot.getCentreY() - plot.getHeight() * 0.55f,
                                           plot.getWidth() * 0.60f, plot.getHeight() * 1.10f);
        juce::ColourGradient halo (kGold.withAlpha (0.10f), amb.getCentreX(), amb.getCentreY(),
                                   kGold.withAlpha (0.0f), amb.getX(), amb.getCentreY(), true);
        g.setGradientFill (halo);
        g.fillEllipse (amb);
    }
    g.setColour (kGoldDim.withAlpha (0.6f));
    g.drawRoundedRectangle (plot, 5.0f, 1.0f);

    // Grid: ROUND 2 — fine and dense like the mockup (20 vertical x 10
    // horizontal hairlines at low alpha), centre line first so the curve
    // sits cleanly over it.
    g.setColour (juce::Colour (0xff26262c));
    for (int i = 1; i < 20; ++i)
    {
        const float x = plot.getX() + plot.getWidth() * (float) i / 20.0f;
        g.drawLine (x, plot.getY() + 3.0f, x, plot.getBottom() - 3.0f, 0.5f);
    }
    for (int i = 1; i < 10; ++i)
    {
        const float y = plot.getY() + plot.getHeight() * (float) i / 10.0f;
        g.drawLine (plot.getX() + 3.0f, y, plot.getRight() - 3.0f, y, 0.5f);
    }
    g.setColour (kGold.withAlpha (0.14f));
    g.drawLine (plot.getX() + 3.0f, plot.getCentreY(), plot.getRight() - 3.0f, plot.getCentreY(), 1.0f);

    // Live Response (Dec 8, Sonny's direction -- "can we have that live
    // as well?"): the live spectrum of the voice AS SHAPED BY THE
    // SELECTED MIC MODEL (post-model tap) BEHIND the gold response
    // curve, in the NuVox Live Analyzer Rev 2 visual language -- a
    // silver-grey filled silhouette (alpha 0.42) with a bright silver
    // top edge (1.4 px, alpha 0.75), 0 dBFS at the top of the plot,
    // -80 dBFS at the bottom, log frequency axis matching the curve's
    // own 20 Hz..20 kHz sweep. Drawn after the grid, under the curve's
    // gold fill and line, so the gold stays on top and reads first.
    {
        juce::Path sp;
        bool started = false;
        const int pxSteps = juce::jmax (2, (int) plot.getWidth());
        for (int px = 0; px <= pxSteps; ++px)
        {
            const float frac = (float) px / (float) pxSteps;
            const double freq = 20.0 * std::pow (1000.0, (double) frac);
            const float db = analyzer.getDisplayDbAt (freq);
            const float x = plot.getX() + frac * plot.getWidth();
            const float y = juce::jlimit (plot.getY(), plot.getBottom(),
                                          plot.getY() + (0.0f - db) / 80.0f * plot.getHeight());
            if (! started) { sp.startNewSubPath (x, y); started = true; }
            else sp.lineTo (x, y);
        }
        juce::Path sarea = sp;
        sarea.lineTo (plot.getRight(), plot.getBottom());
        sarea.lineTo (plot.getX(), plot.getBottom());
        sarea.closeSubPath();
        juce::Graphics::ScopedSaveState saved (g);
        juce::Path clip; clip.addRoundedRectangle (plot, 5.0f);
        g.reduceClipRegion (clip);
        g.setColour (juce::Colour (0xff9aa0a8).withAlpha (0.42f));
        g.fillPath (sarea);
        g.setColour (juce::Colour (0xffc9ced6).withAlpha (0.75f));
        g.strokePath (sp, juce::PathStrokeType (1.4f));
    }
    // Legend, top-right INSIDE the plot (NuVox Rev 2 language): gold =
    // the model's RESPONSE curve, silver = the live VOICE spectrum.
    {
        const float ly = plot.getY() + 7.0f;
        float lx = plot.getRight() - 118.0f;
        g.setFont (juce::FontOptions (9.5f));
        g.setColour (juce::Colour (0xffffe9a8));
        g.fillRect (lx, ly + 3.0f, 14.0f, 2.4f);
        g.setColour (juce::Colour (0xffe8e4da));
        g.drawText ("RESPONSE", juce::Rectangle<float> (lx + 17.0f, ly - 2.0f, 52.0f, 11.0f),
                    juce::Justification::centredLeft, false);
        lx += 72.0f;
        g.setColour (juce::Colour (0xffc9ced6));
        g.fillRect (lx, ly + 3.0f, 14.0f, 2.4f);
        g.setColour (juce::Colour (0xffe8e4da));
        g.drawText ("VOICE", juce::Rectangle<float> (lx + 17.0f, ly - 2.0f, 34.0f, 11.0f),
                    juce::Justification::centredLeft, false);
    }

    const int fl = currentFlavor();
    const double sr = processor.getCurrentSampleRate();
    juce::Path path, fillPath;
    const int steps = 160;
    for (int i = 0; i <= steps; ++i)
    {
        const float frac = (float) i / (float) steps;
        const double freq = 20.0 * std::pow (1000.0, (double) frac); // 20 Hz..20 kHz log
        const float mag = modelResponseMagnitude (fl, sr, freq);
        const float db = juce::Decibels::gainToDecibels (mag, -24.0f);
        const float x = plot.getX() + frac * plot.getWidth();
        const float y = juce::jlimit (plot.getY() + 2.0f, plot.getBottom() - 2.0f,
                                      plot.getCentreY() - (db / 12.0f) * (plot.getHeight() * 0.5f));
        if (i == 0) { path.startNewSubPath (x, y); fillPath.startNewSubPath (x, y); }
        else { path.lineTo (x, y); fillPath.lineTo (x, y); }
    }
    // Soft light fill under the curve (the mockup's panel glows beneath
    // the line): the curve's own shape closed down to the plot floor,
    // filled with a gold gradient that fades out downward, clipped to the
    // plot so nothing spills.
    {
        fillPath.lineTo (plot.getRight(), plot.getBottom());
        fillPath.lineTo (plot.getX(), plot.getBottom());
        fillPath.closeSubPath();
        juce::Graphics::ScopedSaveState saved (g);
        juce::Path clip; clip.addRoundedRectangle (plot, 5.0f);
        g.reduceClipRegion (clip);
        juce::ColourGradient fill (kGold.withAlpha (0.16f), plot.getX(), plot.getY(),
                                   kGold.withAlpha (0.0f), plot.getX(), plot.getBottom(), false);
        g.setGradientFill (fill);
        g.fillPath (fillPath);
    }
    // ONE clean curve: a single wide, very soft glow pass directly under
    // one single-weight pale-gold line. (The old 4.5px / 0.35-alpha glow
    // plus a second centre line read as a smudged double line.)
    g.setColour (kGold.withAlpha (0.13f));
    g.strokePath (path, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));
    g.setColour (juce::Colour (0xffffe9a8));
    g.strokePath (path, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved,
                                              juce::PathStrokeType::rounded));

    // Frequency labels under the axis (log positions).
    const double freqs[7] = { 20.0, 100.0, 500.0, 1000.0, 5000.0, 10000.0, 20000.0 };
    const char* texts[7] = { "20Hz", "100Hz", "500Hz", "1kHz", "5kHz", "10kHz", "20kHz" };
    g.setColour (kDimText);
    g.setFont (juce::FontOptions (10.5f));
    for (int i = 0; i < 7; ++i)
    {
        const float frac = (float) (std::log10 (freqs[i] / 20.0) / 3.0);
        // ROUND 2: clamp every label fully inside the plot — "20Hz" and
        // "20kHz" were centred on the plot edges and clipped in round 1.
        const float x = juce::jlimit (plot.getX() + 24.0f, plot.getRight() - 24.0f,
                                      plot.getX() + frac * plot.getWidth());
        g.drawText (texts[i], juce::Rectangle<float> (x - 24.0f, area.getBottom() - 15.0f, 48.0f, 12.0f),
                    juce::Justification::centred, false);
    }
}

void NuMicEditor::drawMeters (juce::Graphics& g, juce::Rectangle<float> area)
{
    // ROUND 2 (Nia item 10): FOUR slim towers, as in the mockup — each
    // channel is a close pair of slim segmented columns (the second column
    // rides a touch lower, like the mockup's paired ladders). 54 fine
    // segments per tower. Segment colour is part of the design at rest
    // too: gold body, amber for the top six, red for the top two — shown
    // DIM at rest and bright when lit, so the amber/red zones are visible
    // in both states (round 1's rest segments were one flat dark brown).
    const char* names[2] = { "L", "R" };
    auto bars = area.withTrimmedBottom (18.0f);
    const float barW = 16.0f, pairGap = 5.0f, groupGap = 46.0f;
    const float groupW = barW * 2.0f + pairGap;
    const float totalW = groupW * 2.0f + groupGap;
    const float x0 = area.getCentreX() - totalW * 0.5f;
    const int numSegs = 54;
    const float segH = bars.getHeight() / (float) numSegs;

    for (int ch = 0; ch < 2; ++ch)
    {
        const float groupX = x0 + (float) ch * (groupW + groupGap);
        const float level = juce::jlimit (0.0f, 1.0f, displayedPeak[ch]);
        const float db = juce::Decibels::gainToDecibels (level, -48.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
        for (int col = 0; col < 2; ++col)
        {
            auto bar = juce::Rectangle<float> (groupX + (float) col * (barW + pairGap),
                                               bars.getY(), barW, bars.getHeight());
            const int lit = (int) std::lround (frac * (col == 0 ? 1.0f : 0.93f) * (float) numSegs);
            for (int s = 0; s < numSegs; ++s)
            {
                const float segTop = std::round (bar.getBottom() - (float) (s + 1) * segH) + 0.75f;
                auto seg = juce::Rectangle<float> (bar.getX(), segTop, barW,
                                                   std::max (segH - 1.5f, 1.2f));
                juce::Colour on = kGold, off = juce::Colour (0xff2e2818);
                if (s >= numSegs - 2)      { on = juce::Colour (0xffe23b2e); off = juce::Colour (0xff421511); }
                else if (s >= numSegs - 6) { on = juce::Colour (0xfff08c1a); off = juce::Colour (0xff40260e); }
                if (s < lit)
                {
                    const float t = numSegs > 1 ? (float) s / (float) (numSegs - 1) : 0.0f;
                    auto c = on.interpolatedWith (on == kGold ? kGoldHi : on.brighter (0.3f), t * 0.55f);
                    juce::ColourGradient grad (c.brighter (0.12f), seg.getX(), seg.getY(),
                                               c.darker (0.12f), seg.getX(), seg.getBottom(), false);
                    g.setGradientFill (grad);
                    g.fillRoundedRectangle (seg, 0.8f);
                }
                else
                {
                    g.setColour (off);
                    g.fillRoundedRectangle (seg, 0.8f);
                }
            }
        }
        g.setColour (kText);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (names[ch], juce::Rectangle<float> (groupX, area.getBottom() - 16.0f, groupW, 13.0f),
                    juce::Justification::centred, false);
    }
}
