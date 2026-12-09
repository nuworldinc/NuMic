//==============================================================================
/**
    NuMicLiveFaceShot — Live Response motion-proof harness (Dec 8, 2026).

    Usage: NuMicLiveFaceShot <in.wav> <outPrefix> [flavorIndex]

    Runs the REAL processor + editor on a real WAV: audio is fed in
    512-sample blocks and the message loop is pumped between chunks so
    the editor's 24 Hz timer drains the analyzer tap exactly as it does
    in a host. Four face snapshots are written at spread points across
    the file (<outPrefix>-frame1..4.png) so the live spectrum's motion
    behind the gold response curve can be verified frame to frame.
*/
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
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

void snap (juce::AudioProcessorEditor& editor, const juce::String& path)
{
    auto img = editor.createComponentSnapshot (editor.getLocalBounds(), true, 2.0f);
    juce::File outFile { path };
    outFile.deleteFile();
    auto stream = outFile.createOutputStream();
    juce::PNGImageFormat png;
    png.writeImageToStream (img, *stream);
    stream.reset();
    std::printf ("wrote %s\n", path.toUTF8().getAddress());
}
}

int main (int argc, char* argv[])
{
    if (argc < 3) { std::printf ("usage: NuMicLiveFaceShot <in.wav> <outPrefix> [flavorIndex]\n"); return 2; }
    const juce::File inFile { juce::String (argv[1]) };
    const juce::String prefix (argv[2]);
    const float flavor = argc > 3 ? (float) juce::String (argv[3]).getDoubleValue() : 1.0f;

    juce::ScopedJuceInitialiser_GUI init;
    juce::AudioFormatManager formats;
    formats.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (inFile));
    if (reader == nullptr) { std::printf ("cannot read %s\n", argv[1]); return 2; }
    const double sr = reader->sampleRate;
    const int total = (int) reader->lengthInSamples;
    std::printf ("input: %d samples @ %.0f Hz, %d ch\n", total, sr, (int) reader->numChannels);

    NuMicProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, 512);
    setParam (proc, "micModel", flavor);
    proc.prepareToPlay (sr, 512);

    std::unique_ptr<juce::AudioProcessorEditor> editor (proc.createEditor());
    editor->setSize (1180, 760);

    juce::AudioBuffer<float> fileBuf (2, total);
    reader->read (&fileBuf, 0, total, 0, true, reader->numChannels > 1);

    juce::MidiBuffer midi;
    const int blockSize = 512;
    const int totalBlocks = total / blockSize;
    const int snapAt[4] = { totalBlocks / 5, (2 * totalBlocks) / 5,
                            (3 * totalBlocks) / 5, (4 * totalBlocks) / 5 };
    int snapIdx = 0;
    juce::AudioBuffer<float> block (2, blockSize);
    for (int b = 0; b < totalBlocks; ++b)
    {
        for (int ch = 0; ch < 2; ++ch)
            block.copyFrom (ch, 0, fileBuf, ch % (int) reader->numChannels, b * blockSize, blockSize);
        proc.processBlock (block, midi);
        if (b % 40 == 39)
            juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
        if (snapIdx < 4 && b >= snapAt[snapIdx])
        {
            juce::MessageManager::getInstance()->runDispatchLoopUntil (120);
            snap (*editor, prefix + "-frame" + juce::String (snapIdx + 1) + ".png");
            ++snapIdx;
        }
    }
    while (snapIdx < 4)
    {
        juce::MessageManager::getInstance()->runDispatchLoopUntil (120);
        snap (*editor, prefix + "-frame" + juce::String (snapIdx + 1) + ".png");
        ++snapIdx;
    }
    return 0;
}
