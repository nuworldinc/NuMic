//==============================================================================
/**
    NuMicRender — offline WAV renderer (mirrors NuVoxRender's role).

    Usage: NuMicRender <in.wav> <out.wav> <FlavorName> [key=value ...]
      keys: drive=0..100  color=CLEAN|TUBEWARM|IRON  auto=on|off
            gain=<dB>  drive is preamp DRIVE; bypass=on|off
            width=0..100  proximity=0..100  hp=<Hz>  lp=<Hz>
            pad=0|-10|-20  stereo=on|off  output=<dB>

    Runs the real NuMicProcessor. Mono input is duplicated to a stereo bus
    so the width stage is audible; output is always stereo, 24-bit WAV.
    The oversampler latency is compensated so output lines up with input
    and has the same length.
*/
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"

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
    if (argc < 4)
    {
        std::printf ("usage: NuMicRender <in.wav> <out.wav> <FlavorName> [key=value ...]\n");
        return 2;
    }
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File inFile { juce::String (argv[1]) };
    const juce::File outFile { juce::String (argv[2]) };
    const int flavor = micFlavorIndex (juce::String (argv[3]));

    float drive = 0.0f, gain = 0.0f, width = -1.0f, proximity = 50.0f, output = 0.0f;
    int color = 1, pad = 0;
    bool autoOn = true, bypass = false, stereo = true;
    float hp = 20.0f, lp = 20000.0f;
    juce::String settingsEcho = "flavor=" + juce::String (micFlavors()[(size_t) flavor].name);
    for (int i = 4; i < argc; ++i)
    {
        juce::String kv (argv[i]);
        auto key = kv.upToFirstOccurrenceOf ("=", false, false);
        auto val = kv.fromFirstOccurrenceOf ("=", false, false);
        settingsEcho += " " + kv;
        if (key == "drive") drive = val.getFloatValue();
        else if (key == "gain") gain = val.getFloatValue();
        else if (key == "width") width = val.getFloatValue();
        else if (key == "proximity") proximity = val.getFloatValue();
        else if (key == "output") output = val.getFloatValue();
        else if (key == "hp") hp = val.getFloatValue();
        else if (key == "lp") lp = val.getFloatValue();
        else if (key == "pad") pad = juce::jlimit (0, 2, -val.getIntValue() / 10);
        else if (key == "auto") autoOn = val.equalsIgnoreCase ("on");
        else if (key == "bypass") bypass = val.equalsIgnoreCase ("on");
        else if (key == "stereo") stereo = val.equalsIgnoreCase ("on");
        else if (key == "color")
            color = val.equalsIgnoreCase ("CLEAN") ? 0 : (val.equalsIgnoreCase ("IRON") ? 2 : 1);
    }

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (inFile));
    if (reader == nullptr)
    {
        std::printf ("ERROR: cannot read %s\n", argv[1]);
        return 1;
    }
    const int inCh = (int) reader->numChannels;
    const int len = (int) reader->lengthInSamples;
    const double sr = reader->sampleRate;
    juce::AudioBuffer<float> inBuf (std::max (1, inCh), len);
    reader->read (&inBuf, 0, len, 0, true, true);

    NuMicProcessor proc;
    proc.setPlayConfigDetails (2, 2, sr, 512);
    setParam (proc, "micModel", (float) flavor);
    setParam (proc, "preampDrive", drive);
    setParam (proc, "preampColor", (float) color);
    setParam (proc, "autoMatch", autoOn ? 1.0f : 0.0f);
    setParam (proc, "preampGain", gain);
    setParam (proc, "preampBypass", bypass ? 1.0f : 0.0f);
    setParam (proc, "proximity", proximity);
    setParam (proc, "highPass", hp);
    setParam (proc, "lowPass", lp);
    setParam (proc, "pad", (float) pad);
    setParam (proc, "stereoMode", stereo ? 1.0f : 0.0f);
    setParam (proc, "outputGain", output);
    proc.prepareToPlay (sr, 512);
    const int latency = proc.getLatencySamples();

    // Warmup block applies the flavor's default width before any explicit set.
    {
        juce::AudioBuffer<float> warm (2, 512); warm.clear();
        juce::MidiBuffer midi;
        proc.processBlock (warm, midi);
    }
    if (width >= 0.0f)
    {
        proc.setWidthTouched();
        setParam (proc, "width", width);
    }

    const int tail = 48000;
    juce::AudioBuffer<float> fullIn (2, len + tail);
    fullIn.clear();
    for (int i = 0; i < len; ++i)
    {
        const float m = inCh == 1 ? inBuf.getSample (0, i)
                                  : 0.5f * (inBuf.getSample (0, i) + inBuf.getSample (1, i));
        fullIn.setSample (0, i, inCh == 2 ? inBuf.getSample (0, i) : m);
        fullIn.setSample (1, i, inCh == 2 ? inBuf.getSample (1, i) : m);
    }
    juce::AudioBuffer<float> fullOut (2, len + tail);
    {
        juce::MidiBuffer midi;
        for (int pos = 0; pos < fullIn.getNumSamples(); pos += 512)
        {
            const int n = std::min (512, fullIn.getNumSamples() - pos);
            juce::AudioBuffer<float> block (2, 512);
            block.clear();
            for (int ch = 0; ch < 2; ++ch)
                block.copyFrom (ch, 0, fullIn, ch, pos, n);
            proc.processBlock (block, midi);
            for (int ch = 0; ch < 2; ++ch)
                fullOut.copyFrom (ch, pos, block, ch, 0, n);
        }
    }
    juce::AudioBuffer<float> out (2, len);
    for (int ch = 0; ch < 2; ++ch)
        out.copyFrom (ch, 0, fullOut, ch, latency, len);

    outFile.deleteFile();
    auto stream = outFile.createOutputStream();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> writer (
        wav.createWriterFor (stream.get(), sr, 2, 24, {}, 0));
    if (writer == nullptr)
    {
        std::printf ("ERROR: cannot write %s\n", argv[2]);
        return 1;
    }
    stream.release();
    writer->writeFromAudioSampleBuffer (out, 0, len);
    writer.reset();
    float peak = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        peak = std::max (peak, out.getMagnitude (ch, 0, len));
    std::printf ("rendered %s (stereo, %d samples @ %.0f Hz, peak %.3f) %s\n",
                 argv[2], len, sr, peak, settingsEcho.toRawUTF8());
    return 0;
}
