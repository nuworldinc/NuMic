//==============================================================================
/**
    NuMicKnobSwapShot — HP/LP swap wiring proof (Dec 8, 2026).

    Usage: NuMicKnobSwapShot <outDir>

    Renders the face three times at identical settings except one
    parameter moved per render:
      knob-default.png  (hp=20,   lp=20000)
      knob-lp4000.png   (lp=4000 only)
      knob-hp300.png    (hp=300 only)
    Diffing each moved render against default localises exactly one
    knob (its indicator + readout): the lp render must move the knob
    in the SECOND filter column (under the "LOW PASS" label after the
    swap) and the hp render the knob in the THIRD column ("HIGH PASS").
*/
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <cstdio>
#include <memory>
#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
void setParam (NuMicProcessor& p, const char* id, float realValue)
{
    auto* param = p.parameters.getParameter (id);
    if (param != nullptr)
        param->setValueNotifyingHost (param->convertTo0to1 (realValue));
}

void render (const juce::String& path, float hp, float lp)
{
    NuMicProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    setParam (proc, "micModel", 1.0f);
    setParam (proc, "highPass", hp);
    setParam (proc, "lowPass", lp);
    proc.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    editor->setSize (1180, 760);
    juce::MessageManager::getInstance()->runDispatchLoopUntil (120);
    auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
    juce::File outFile { path };
    outFile.deleteFile();
    auto stream = outFile.createOutputStream();
    juce::PNGImageFormat png;
    png.writeImageToStream (img, *stream);
    stream.reset();
    std::printf ("wrote %s (hp=%.0f lp=%.0f)\n", path.toUTF8().getAddress(), (double) hp, (double) lp);
}
}

int main (int argc, char* argv[])
{
    if (argc < 2) { std::printf ("usage: NuMicKnobSwapShot <outDir>\n"); return 2; }
    juce::ScopedJuceInitialiser_GUI init;
    const juce::String dir (argv[1]);
    juce::File (dir).createDirectory();
    render (dir + "/knob-default.png", 20.0f, 20000.0f);
    render (dir + "/knob-lp4000.png", 20.0f, 4000.0f);
    render (dir + "/knob-hp300.png", 300.0f, 20000.0f);
    return 0;
}
