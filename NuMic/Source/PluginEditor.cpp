#include "PluginEditor.h"

namespace
{
const juce::Colour kBlack  (0xff0a0a0c);
const juce::Colour kPanel  (0xff16161a);
const juce::Colour kPanel2 (0xff1e1e24);
const juce::Colour kGold   (0xffd4a017);
const juce::Colour kGoldDim (0xff8a6d1f);
const juce::Colour kText   (0xffe8e2d0);
}

//==============================================================================
NuMicLookAndFeel::NuMicLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, kText);
    setColour (juce::Slider::textBoxBackgroundColourId, kPanel);
    setColour (juce::Slider::textBoxOutlineColourId, kGoldDim);
    setColour (juce::Label::textColourId, kText);
    setColour (juce::TextButton::buttonColourId, kPanel2);
    setColour (juce::TextButton::buttonOnColourId, kGold);
    setColour (juce::TextButton::textColourOffId, kText);
    setColour (juce::TextButton::textColourOnId, juce::Colours::black);
    setColour (juce::ToggleButton::textColourId, kText);
    setColour (juce::ToggleButton::tickColourId, kGold);
}

void NuMicLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h,
                                         float sliderPos, float startAngle, float endAngle,
                                         juce::Slider& slider)
{
    auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = std::min (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);

    g.setColour (juce::Colour (0xff232329));
    g.fillEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f);
    g.setColour (kGoldDim);
    g.drawEllipse (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f, 1.5f);

    // Value arc in gold.
    juce::Path arc;
    arc.addCentredArc (centre.x, centre.y, radius - 3.0f, radius - 3.0f, 0.0f,
                       startAngle, angle, true);
    g.setColour (slider.isEnabled() ? kGold : kGoldDim);
    g.strokePath (arc, juce::PathStrokeType (3.0f));

    // Pointer.
    juce::Path p;
    const float len = radius - 8.0f;
    p.addRectangle (-2.0f, -len, 4.0f, len * 0.75f);
    p.applyTransform (juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
    g.setColour (slider.isEnabled() ? kGold : kGoldDim);
    g.fillPath (p);
}

void NuMicLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b,
                                         bool, bool)
{
    auto area = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? kGold : kPanel2);
    g.fillRoundedRectangle (area, 4.0f);
    g.setColour (kGoldDim);
    g.drawRoundedRectangle (area, 4.0f, 1.0f);
    g.setColour (on ? juce::Colours::black : kText);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, false);
}

//==============================================================================
NuMicEditor::NuMicEditor (NuMicProcessor& p)
    : AudioProcessorEditor (&p), processor (p)
{
    setLookAndFeel (&lookAndFeel);
    setSize (1100, 760);

    titleLabel.setText ("NuMic by Nu Legacy", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (juce::Font::getDefaultSerifFontName(), 30.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, kGold);
    titleLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (titleLabel);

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
    flavorButtons[1].setToggleState (true, juce::dontSendNotification);

    flavorNameLabel.setJustificationType (juce::Justification::centred);
    flavorNameLabel.setFont (juce::FontOptions (18.0f, juce::Font::bold));
    flavorNameLabel.setColour (juce::Label::textColourId, kGold);
    addAndMakeVisible (flavorNameLabel);

    responseTitle.setText ("RESPONSE", juce::dontSendNotification);
    responseTitle.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (responseTitle);
    widthTitle.setText ("WIDTH", juce::dontSendNotification);
    widthTitle.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (widthTitle);

    auto setupSectionTitle = [this] (juce::Label& l, const juce::String& t)
    {
        l.setText (t, juce::dontSendNotification);
        l.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        l.setColour (juce::Label::textColourId, kGold);
        l.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (l);
    };
    setupSectionTitle (preampTitle, "PREAMP");
    setupSectionTitle (outputTitle, "OUTPUT");

    setupKnob (preampGainSlider, preampGainLabel, "GAIN");
    setupKnob (preampDriveSlider, preampDriveLabel, "DRIVE");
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

    setupKnob (proximitySlider, proximityLabel, "PROXIMITY");
    setupKnob (highPassSlider, highPassLabel, "HIGH PASS");
    setupKnob (lowPassSlider, lowPassLabel, "LOW PASS");
    setupKnob (widthSlider, widthLabel, "WIDTH");
    proximityAtt.reset (new SliderAttachment (processor.parameters, "proximity", proximitySlider));
    highPassAtt.reset (new SliderAttachment (processor.parameters, "highPass", highPassSlider));
    lowPassAtt.reset (new SliderAttachment (processor.parameters, "lowPass", lowPassSlider));
    widthAtt.reset (new SliderAttachment (processor.parameters, "width", widthSlider));
    widthSlider.onDragStart = [this] { processor.setWidthTouched(); };

    padLabel.setText ("PAD", juce::dontSendNotification);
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

    setupKnob (outputGainSlider, outputGainLabel, "GAIN");
    outputGainAtt.reset (new SliderAttachment (processor.parameters, "outputGain", outputGainSlider));

    startTimerHz (24);
}

NuMicEditor::~NuMicEditor()
{
    setLookAndFeel (nullptr);
}

void NuMicEditor::setupKnob (juce::Slider& s, juce::Label& l, const juce::String& name)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 18);
    addAndMakeVisible (s);
    l.setText (name, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.attachToComponent (&s, false);
    addAndMakeVisible (l);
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
    // Keep selector buttons in sync with the parameter (host automation too).
    const int fl = currentFlavor();
    if (fl != lastFlavorShown)
    {
        lastFlavorShown = fl;
        for (int i = 0; i < 9; ++i)
            flavorButtons[(size_t) i].setToggleState (i == fl, juce::dontSendNotification);
        flavorNameLabel.setText (micFlavors()[(size_t) fl].name, juce::dontSendNotification);
    }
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
    titleLabel.setBounds (area.removeFromTop (40));
    area.removeFromTop (6);

    // Left column: mic picture, flavor name, width display.
    auto left = area.removeFromLeft (250);
    auto micArea = left.removeFromTop (330);
    juce::ignoreUnused (micArea); // painted
    flavorNameLabel.setBounds (left.removeFromTop (26));
    left.removeFromTop (8);
    widthTitle.setBounds (left.removeFromTop (18));
    left.removeFromTop (64); // width display painted below title
    auto selector = left;
    selector.removeFromTop (10);
    for (int r = 0; r < 3; ++r)
    {
        auto row = selector.removeFromTop (34);
        for (int c = 0; c < 3; ++c)
            flavorButtons[(size_t) (r * 3 + c)].setBounds (row.removeFromLeft (80).reduced (2));
        selector.removeFromTop (4);
    }

    area.removeFromLeft (12);
    // Right side: response curve on top.
    auto response = area.removeFromTop (200);
    responseTitle.setBounds (response.removeFromTop (18));
    area.removeFromTop (10);

    // Preamp row.
    auto preamp = area.removeFromTop (190);
    preampTitle.setBounds (preamp.removeFromTop (20));
    auto preampBody = preamp;
    preampGainSlider.setBounds (preampBody.removeFromLeft (120).withSizeKeepingCentre (110, 130));
    preampDriveSlider.setBounds (preampBody.removeFromLeft (120).withSizeKeepingCentre (110, 130));
    auto colorCol = preampBody.removeFromLeft (240);
    for (auto& b : colorButtons)
    {
        b.setBounds (colorCol.removeFromTop (36).reduced (2));
        colorCol.removeFromTop (4);
    }
    auto toggleCol = preampBody;
    autoToggle.setBounds (toggleCol.removeFromTop (40).reduced (2));
    toggleCol.removeFromTop (6);
    bypassToggle.setBounds (toggleCol.removeFromTop (40).reduced (2));

    area.removeFromTop (10);
    // Filter row.
    auto filters = area.removeFromTop (170);
    proximitySlider.setBounds (filters.removeFromLeft (120).withSizeKeepingCentre (110, 130));
    highPassSlider.setBounds (filters.removeFromLeft (120).withSizeKeepingCentre (110, 130));
    lowPassSlider.setBounds (filters.removeFromLeft (120).withSizeKeepingCentre (110, 130));
    auto padCol = filters.removeFromLeft (170);
    padLabel.setBounds (padCol.removeFromTop (18));
    for (auto& b : padButtons)
    {
        b.setBounds (padCol.removeFromTop (34).reduced (2));
        padCol.removeFromTop (3);
    }
    widthSlider.setBounds (filters.removeFromLeft (120).withSizeKeepingCentre (110, 130));
    auto msCol = filters;
    monoButton.setBounds (msCol.removeFromTop (38).reduced (2));
    msCol.removeFromTop (4);
    stereoButton.setBounds (msCol.removeFromTop (38).reduced (2));

    // Output strip at the bottom of the right side.
    auto out = area;
    outputTitle.setBounds (out.removeFromLeft (90).removeFromTop (20));
    outputGainSlider.setBounds (out.removeFromLeft (120).withSizeKeepingCentre (100, 120));
    // meters painted in remaining space
}

//==============================================================================
void NuMicEditor::paint (juce::Graphics& g)
{
    g.fillAll (kBlack);
    auto area = getLocalBounds().reduced (14);
    area.removeFromTop (46);

    // Panels.
    auto left = area.removeFromLeft (250);
    g.setColour (kPanel);
    g.fillRoundedRectangle (left.toFloat(), 8.0f);
    g.setColour (kGoldDim);
    g.drawRoundedRectangle (left.toFloat(), 8.0f, 1.0f);
    area.removeFromLeft (12);
    g.setColour (kPanel);
    g.fillRoundedRectangle (area.toFloat(), 8.0f);
    g.drawRoundedRectangle (area.toFloat(), 8.0f, 1.0f);

    // Mic picture (top of left column) + width display under the flavor name.
    auto micArea = left.removeFromTop (330).reduced (14).toFloat();
    drawMic (g, micArea, currentFlavor());
    left.removeFromTop (26 + 8);
    auto widthArea = left.removeFromTop (18 + 64);
    widthArea.removeFromTop (18);
    drawWidthDisplay (g, widthArea.reduced (10, 4).toFloat());

    // Response curve (top of right column).
    auto response = area.removeFromTop (200);
    response.removeFromTop (18);
    drawResponseCurve (g, response.reduced (12, 6).toFloat());

    // Meters: bottom-right strip next to the output gain knob.
    auto out = area;
    out.removeFromTop (190 + 10 + 170); // skip preamp + filter rows (approx: paint at bottom)
    auto meterArea = getLocalBounds().reduced (14);
    meterArea.removeFromTop (46);
    meterArea.removeFromLeft (250 + 12);
    meterArea.removeFromLeft (90 + 120 + 20);
    meterArea = meterArea.removeFromBottom (110);
    drawMeters (g, meterArea.toFloat());
}

void NuMicEditor::drawMic (juce::Graphics& g, juce::Rectangle<float> area, int flavor)
{
    // Stylized vector mics in the approved silhouettes (v1 art, drawn — not
    // embedded images). Proportions vary a little per flavor; every mic
    // carries a small gold Nu badge where the maker's badge would sit.
    const float cx = area.getCentreX();
    const bool off = flavor == 0;
    g.setColour (off ? juce::Colour (0xff3a3a40) : kGoldDim);
    // Body proportions per flavor: {width frac, height frac}
    const float wf[9] = { 0.34f, 0.40f, 0.42f, 0.36f, 0.38f, 0.38f, 0.46f, 0.30f, 0.40f };
    const float hf[9] = { 0.72f, 0.80f, 0.76f, 0.78f, 0.74f, 0.74f, 0.74f, 0.82f, 0.62f };
    const float bw = area.getWidth() * wf[juce::jlimit (0, 8, flavor)];
    const float bh = area.getHeight() * hf[juce::jlimit (0, 8, flavor)];
    auto body = juce::Rectangle<float> (cx - bw * 0.5f, area.getY() + 6.0f, bw, bh);
    g.setColour (juce::Colour (0xff26262c));
    g.fillRoundedRectangle (body, bw * 0.32f);
    g.setColour (off ? juce::Colour (0xff55555c) : kGold);
    g.drawRoundedRectangle (body, bw * 0.32f, 2.0f);
    // Grille lines on the top half.
    g.setColour (juce::Colour (0xff4a4a52));
    for (int i = 1; i <= 5; ++i)
    {
        const float y = body.getY() + body.getHeight() * 0.10f * (float) i;
        g.drawLine (body.getX() + 5.0f, y, body.getRight() - 5.0f, y, 1.0f);
    }
    if (flavor == 2) // Nu800: heat-sink fins at the back/top
    {
        g.setColour (kGoldDim);
        for (int i = 0; i < 4; ++i)
            g.drawLine (body.getRight() + 2.0f + (float) i * 4.0f, body.getY() + 8.0f,
                        body.getRight() + 2.0f + (float) i * 4.0f, body.getY() + 46.0f, 2.0f);
    }
    // Gold Nu badge.
    auto badge = juce::Rectangle<float> (cx - 13.0f, body.getCentreY() - 4.0f, 26.0f, 26.0f);
    g.setColour (off ? juce::Colour (0xff55555c) : kGold);
    g.fillEllipse (badge);
    g.setColour (juce::Colours::black);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("Nu", badge, juce::Justification::centred, false);
    // Stand mount.
    g.setColour (juce::Colour (0xff4a4a52));
    g.fillRect (cx - 3.0f, body.getBottom(), 6.0f, 22.0f);
    g.fillRect (cx - 26.0f, body.getBottom() + 22.0f, 52.0f, 5.0f);
}

void NuMicEditor::drawWidthDisplay (juce::Graphics& g, juce::Rectangle<float> area)
{
    // Gold field whose spread follows the live width-visual value: a centre
    // line blooms outward as the stereo image widens.
    g.setColour (juce::Colour (0xff101014));
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour (kGoldDim);
    g.drawRoundedRectangle (area, 5.0f, 1.0f);
    const float spread = juce::jlimit (0.0f, 1.0f, processor.getWidthVisual());
    const float cx = area.getCentreX();
    const float half = spread * area.getWidth() * 0.48f;
    juce::ColourGradient grad (kGold, cx, area.getCentreY(), juce::Colours::transparentBlack,
                               cx - std::max (half, 1.0f), area.getCentreY(), false);
    grad.addColour (0.5, kGold);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (juce::Rectangle<float> (cx - half, area.getY() + 3.0f,
                                                    half * 2.0f, area.getHeight() - 6.0f), 4.0f);
    g.setColour (kGold);
    g.drawLine (cx, area.getY() + 3.0f, cx, area.getBottom() - 3.0f, 1.5f);
}

void NuMicEditor::drawResponseCurve (juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour (juce::Colour (0xff101014));
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour (kGoldDim);
    g.drawRoundedRectangle (area, 5.0f, 1.0f);
    const int fl = currentFlavor();
    const double sr = processor.getCurrentSampleRate();
    juce::Path path;
    const int steps = 96;
    for (int i = 0; i <= steps; ++i)
    {
        const float frac = (float) i / (float) steps;
        const double freq = 20.0 * std::pow (1000.0, (double) frac); // 20 Hz..20 kHz log
        const float mag = modelResponseMagnitude (fl, sr, freq);
        const float db = juce::Decibels::gainToDecibels (mag, -24.0f);
        const float x = area.getX() + frac * area.getWidth();
        const float y = area.getCentreY() - (db / 12.0f) * (area.getHeight() * 0.5f);
        if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
    }
    g.setColour (kGold);
    g.strokePath (path, juce::PathStrokeType (2.0f));
    g.setColour (juce::Colour (0x66d4a017));
    g.drawLine (area.getX(), area.getCentreY(), area.getRight(), area.getCentreY(), 1.0f);
}

void NuMicEditor::drawMeters (juce::Graphics& g, juce::Rectangle<float> area)
{
    const char* names[2] = { "L", "R" };
    for (int ch = 0; ch < 2; ++ch)
    {
        auto bar = area.removeFromLeft (26.0f);
        area.removeFromLeft (8.0f);
        const float level = juce::jlimit (0.0f, 1.0f, displayedPeak[ch]);
        const float db = juce::Decibels::gainToDecibels (level, -48.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
        g.setColour (juce::Colour (0xff101014));
        g.fillRect (bar);
        g.setColour (level > 0.95f ? juce::Colours::red : kGold);
        g.fillRect (bar.withTrimmedTop (bar.getHeight() * (1.0f - frac)));
        g.setColour (kText);
        g.setFont (11.0f);
        g.drawText (names[ch], juce::Rectangle<float> (bar.getX() - 4.0f, bar.getBottom() + 2.0f, 34.0f, 12.0f),
                    juce::Justification::centred, false);
    }
}
