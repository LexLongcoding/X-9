// X-9 Bass Synth Compressor - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Loads the built .vst3 the way a DAW does, runs a bass signal through it and checks the
// output, the state and the editor. Usage: X9HostTest "path/to/X-9 Bass Synth Compressor.vst3"

#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    if (argc < 2) { std::printf ("usage: X9HostTest <plugin.vst3>\n"); return 2; }

    juce::VST3PluginFormat format;
    juce::OwnedArray<juce::PluginDescription> found;
    format.findAllTypesForFile (found, juce::String (argv[1]));
    if (found.isEmpty()) { std::printf ("FAIL  no plugin found in %s\n", argv[1]); return 1; }
    const auto& d = *found[0];
    std::printf ("found: %s by %s, category=%s, instrument=%d, inputs=%d outputs=%d\n", d.name.toRawUTF8(),
                 d.manufacturerName.toRawUTF8(), d.category.toRawUTF8(), d.isInstrument ? 1 : 0, d.numInputChannels, d.numOutputChannels);

    juce::String error;
    auto plugin = format.createInstanceFromDescription (d, 48000.0, 512, error);
    if (plugin == nullptr) { std::printf ("FAIL  couldn't load: %s\n", error.toRawUTF8()); return 1; }
    plugin->enableAllBuses();
    plugin->prepareToPlay (48000.0, 512);
    std::printf ("parameters: %d, latency %d, buses in %d\n", plugin->getParameters().size(), plugin->getLatencySamples(),
                 plugin->getBusCount (true));

    juce::AudioBuffer<float> buf (juce::jmax (plugin->getTotalNumInputChannels(), plugin->getTotalNumOutputChannels()), 512);
    double inSq = 0, outSq = 0; bool finite = true; long n = 0; double phase = 0;
    for (int b = 0; b < 200; ++b)   // ~2.1 s of a decaying 50 Hz "808" every half second
    {
        juce::MidiBuffer midi;
        buf.clear();
        for (int i = 0; i < 512; ++i)
        {
            const double t = std::fmod ((b * 512 + i) / 48000.0, 0.5);
            phase += 50.0 / 48000.0;
            const float x = static_cast<float> (0.9 * std::sin (2.0 * juce::MathConstants<double>::pi * phase) * std::exp (-t / 0.3));
            buf.setSample (0, i, x); buf.setSample (1, i, x);
            inSq += x * x;
        }
        plugin->processBlock (buf, midi);
        for (int i = 0; i < 512; ++i) { const float v = buf.getSample (0, i); finite = finite && std::isfinite (v); outSq += v * v; ++n; }
    }
    const double inRms = std::sqrt (inSq / n), outRms = std::sqrt (outSq / n);
    juce::MemoryBlock state;
    plugin->getStateInformation (state);
    plugin->setStateInformation (state.getData(), static_cast<int> (state.getSize()));

    std::unique_ptr<juce::AudioProcessorEditor> ed (plugin->createEditorIfNeeded());
    const bool editorOk = ed != nullptr && ed->getWidth() > 300;
    std::printf ("editor: %dx%d\n", ed ? ed->getWidth() : 0, ed ? ed->getHeight() : 0);
    ed.reset();
    plugin->releaseResources();

    const bool ok = finite && outRms > 0.05 && ! d.isInstrument && state.getSize() > 500 && editorOk;
    std::printf ("%s  VST3 host test: in rms %.3f, out rms %.3f, state %d bytes\n", ok ? "ok  " : "FAIL", inRms, outRms,
                 static_cast<int> (state.getSize()));
    return ok ? 0 : 1;
}
