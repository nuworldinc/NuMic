// TEMPORARY face-render harness (Victor, clean-v2 re-render) — not shipped.
// Usage: NuMicFaceRender <rest|lit|nu12> <out.png>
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
}

int main (int argc, char* argv[])
{
    if (argc < 3) { std::printf ("usage: NuMicFaceRender <rest|lit|nu12> <out.png>\n"); return 2; }
    const juce::String mode (argv[1]);
    const juce::File outFile { juce::String (argv[2]) };

    juce::ScopedJuceInitialiser_GUI init;
    NuMicProcessor proc;
    proc.setPlayConfigDetails (2, 2, 48000.0, 512);
    setParam (proc, "micModel", mode == "nu12" ? 7.0f : 1.0f);
    proc.prepareToPlay (48000.0, 512);

    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    editor->setSize (1180, 760);

    if (mode == "lit")
    {
        // Decorrelated stereo noise: drives the width visual (side energy)
        // and the output peaks so the face renders in its lit state.
        juce::Random rngL (1234), rngR (9876);
        juce::MidiBuffer midi;
        for (int b = 0; b < 120; ++b)
        {
            juce::AudioBuffer<float> block (2, 512);
            for (int i = 0; i < 512; ++i)
            {
                block.setSample (0, i, (rngL.nextFloat() * 2.0f - 1.0f) * 0.30f);
                block.setSample (1, i, (rngR.nextFloat() * 2.0f - 1.0f) * 0.24f);
            }
            proc.processBlock (block, midi);
        }
        std::printf ("widthVisual=%.3f peakL=%.3f peakR=%.3f width=%.1f\n",
                     (double) proc.getWidthVisual(), (double) proc.getPeak (0),
                     (double) proc.getPeak (1), (double) proc.widthParam->load());
    }

    // Let the editor timer fire a few times (selector sync + peak display).
    juce::MessageManager::getInstance()->runDispatchLoopUntil (160);

    auto img = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
    outFile.deleteFile();
    auto stream = outFile.createOutputStream();
    juce::PNGImageFormat png;
    png.writeImageToStream (img, *stream);
    stream.reset();
    std::printf ("wrote %s (%dx%d)\n", argv[2], img.getWidth(), img.getHeight());
    return 0;
}
