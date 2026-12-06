// X-9 Bass Synth Compressor - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Plugin-level tests: every factory preset, bypass, external sidechain (and the fallback
// when none is routed), tempo-synced release, mono layout, MIDI CC learn, state round
// trip, and editor screenshots. Usage: X9Tests <output folder>

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "FactoryPresets.h"
#include <cstdio>

namespace
{
    int failures = 0, checks = 0;
    void check (bool ok, const juce::String& what)
    {
        ++checks;
        if (! ok) ++failures;
        std::printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8());
    }

    struct TestPlayHead : juce::AudioPlayHead
    {
        double bpm = 120.0;
        juce::Optional<PositionInfo> getPosition() const override
        {
            PositionInfo p;
            p.setIsPlaying (true);
            p.setBpm (bpm);
            return p;
        }
    };

    constexpr double fs = 48000.0;
    constexpr int blockSize = 512;

    // a bassline: 303-ish resonant saw 16ths alternating with an 808-ish sub hit each bar
    struct BassSource
    {
        double t = 0.0, phase = 0.0, subPhase = 0.0;
        float lp = 0.0f, bp = 0.0f;
        float next()
        {
            const double stepLen = 0.125, barLen = 2.0;
            const double ts = std::fmod (t, stepLen), tb = std::fmod (t, barLen);
            const int step = static_cast<int> (t / stepLen);
            const bool accent = step % 4 == 2;
            const double f = (step % 3 == 0 ? 55.0 : 110.0);
            phase += f / fs; if (phase >= 1.0) phase -= 1.0;
            const float saw = static_cast<float> (2.0 * phase - 1.0);
            const float cutoff = static_cast<float> (300.0 + (accent ? 3000.0 : 1500.0) * std::exp (-ts / 0.1));
            const float g = 2.0f * std::sin (juce::MathConstants<float>::pi * cutoff / static_cast<float> (fs));
            const float hp = saw - lp - 0.15f * bp;   // Chamberlin SVF, high resonance
            bp += g * hp; lp += g * bp;
            const float acid = (ts < 0.1 ? 1.0f : 0.0f) * lp * (accent ? 0.5f : 0.28f);
            subPhase += (45.0 + 100.0 * std::exp (-tb / 0.02)) / fs;
            const float sub = static_cast<float> (0.6 * std::sin (2.0 * juce::MathConstants<double>::pi * subPhase) * std::exp (-tb / 0.7));
            t += 1.0 / fs;
            return acid + sub;
        }
    };

    struct Stats { double rmsIn = 0, rmsOut = 0; float peakOut = 0, minGr = 0; bool finite = true; };

    Stats render (X9AudioProcessor& p, double seconds, BassSource& src, float scLevel = -1.0f)
    {
        const int sc = p.getBus (true, 1) != nullptr && p.getBus (true, 1)->isEnabled() ? 2 : 0;
        juce::AudioBuffer<float> buf (2 + sc, blockSize);
        juce::MidiBuffer midi;
        Stats s;
        double si = 0, so = 0; long n = 0;
        const int blocks = static_cast<int> (seconds * fs / blockSize);
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < blockSize; ++i)
            {
                const float x = src.next();
                buf.setSample (0, i, x); buf.setSample (1, i, x);
                si += x * x;
                if (sc) { const float k = scLevel < 0.0f ? 0.0f : scLevel * ((i / 64) % 2 ? 1.0f : -1.0f);
                          buf.setSample (2, i, k); buf.setSample (3, i, k); }
            }
            p.processBlock (buf, midi);
            for (int i = 0; i < blockSize; ++i)
            {
                const float y = buf.getSample (0, i);
                s.finite = s.finite && std::isfinite (y);
                s.peakOut = juce::jmax (s.peakOut, std::abs (y));
                so += y * y; ++n;
            }
            s.minGr = juce::jmin (s.minGr, p.getGrDb());
        }
        s.rmsIn = std::sqrt (si / static_cast<double> (n));
        s.rmsOut = std::sqrt (so / static_cast<double> (n));
        return s;
    }

    void setParam (X9AudioProcessor& p, const char* id, float realValue)
    {
        auto* param = p.apvts.getParameter (id);
        param->setValueNotifyingHost (param->convertTo0to1 (realValue));
    }
    float getParam (X9AudioProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); }

    std::unique_ptr<X9AudioProcessor> makeProcessor (bool sidechain, bool mono = false)
    {
        auto p = std::make_unique<X9AudioProcessor>();
        auto layout = p->getBusesLayout();
        layout.inputBuses.getReference (0) = mono ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
        layout.outputBuses.getReference (0) = layout.inputBuses[0];
        layout.inputBuses.getReference (1) = sidechain ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::disabled();
        const bool ok = p->setBusesLayout (layout);
        jassert (ok); juce::ignoreUnused (ok);
        p->prepareToPlay (fs, blockSize);
        return p;
    }

    void saveSnapshot (juce::Component& c, const juce::File& f)
    {
        auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
        f.deleteFile();
        juce::FileOutputStream out (f);
        juce::PNGImageFormat().writeImageToStream (img, out);
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir = argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                       : juce::File::getCurrentWorkingDirectory();
    outDir.createDirectory();

    // ---------------------------------------------------------------- basics
    {
        auto p = makeProcessor (false);
        BassSource src;
        const auto s = render (*p, 3.0, src);
        check (s.finite && s.minGr < -3.0f, "INIT compresses a bassline (min GR " + juce::String (s.minGr, 1) + " dB)");
        check (p->getLatencySamples() >= 0 && p->getLatencySamples() < 16, "latency is small (" + juce::String (p->getLatencySamples()) + " samples)");
        check (p->getBypassParameter() == p->apvts.getParameter ("out_bypass"), "BYPASS is the host bypass parameter");
    }

    // ---------------------------------------------------------------- every preset
    {
        auto p = makeProcessor (true);
        const auto& all = FactoryPresets::all();
        check (all.size() >= 18, "factory presets: " + juce::String (static_cast<int> (all.size())));
        p->presets.refresh();
        for (int i = 0; i < static_cast<int> (all.size()); ++i)
        {
            const bool loaded = p->presets.load (i);
            BassSource src;
            const auto s = render (*p, 2.0, src, 0.5f);
            const bool ok = loaded && s.finite && s.peakOut < 4.0f && s.rmsOut > 0.01 && s.minGr < -0.5f
                         && ! p->presets.isModified();
            check (ok, juce::String ("preset ") + all[static_cast<size_t> (i)].name + ": GR " + juce::String (s.minGr, 1)
                       + " dB, out/in " + juce::String (juce::Decibels::gainToDecibels (s.rmsOut / s.rmsIn), 1) + " dB, peak "
                       + juce::String (s.peakOut, 2));
        }
        // presets with the same name prefix sit together and run 303 -> 808
        int first808 = -1, last303 = -1;
        for (int i = 0; i < static_cast<int> (all.size()); ++i)
        {
            const juce::String n (all[static_cast<size_t> (i)].name);
            if (n.startsWith ("303 ")) last303 = i;
            if (n.startsWith ("808 ") && first808 < 0) first808 = i;
        }
        check (last303 >= 0 && first808 > last303, "presets ordered from 303 to 808");
    }

    // ---------------------------------------------------------------- bypass
    {
        auto p = makeProcessor (false);
        p->presets.load (5);   // something heavy
        setParam (*p, "out_bypass", 1.0f);
        BassSource warm; render (*p, 0.5, warm);   // let the bypass ramp finish
        BassSource src;
        const auto s = render (*p, 2.0, src);
        const float diff = juce::Decibels::gainToDecibels (static_cast<float> (s.rmsOut / s.rmsIn));
        check (std::abs (diff) < 0.2f, "BYPASS passes the input level (" + juce::String (diff, 2) + " dB)");
    }

    // ---------------------------------------------------------------- sidechain
    {
        auto p = makeProcessor (true);
        setParam (*p, "sc_source", 1.0f);
        setParam (*p, "cmp_thresh", -30.0f);
        BassSource a;
        const auto quiet = render (*p, 1.5, a, 0.0f);
        check (quiet.minGr > -0.5f && ! p->isSidechainMissing(), "EXTERNAL, silent sidechain: no reduction");
        BassSource b;
        const auto loud = render (*p, 1.5, b, 0.8f);
        check (loud.minGr < -6.0f, "EXTERNAL, loud sidechain: ducks (" + juce::String (loud.minGr, 1) + " dB)");

        auto q = makeProcessor (false);
        setParam (*q, "sc_source", 1.0f);
        BassSource c;
        const auto fb = render (*q, 1.0, c);
        check (q->isSidechainMissing() && fb.minGr < -1.0f, "EXTERNAL with no sidechain routed: falls back to internal and says so");
    }

    // ---------------------------------------------------------------- tempo sync
    {
        auto p = makeProcessor (false);
        TestPlayHead head; head.bpm = 140.0;
        p->setPlayHead (&head);
        setParam (*p, "cmp_relsync", 1.0f);
        setParam (*p, "cmp_reldiv", 6.0f);   // 1/8
        BassSource src; render (*p, 0.1, src);
        const float rel = p->currentSettings().release;
        check (std::abs (rel - 0.5f * 60.0f / 140.0f) < 1.0e-4f, "release SYNC 1/8 at 140 BPM = " + juce::String (rel * 1000.0f, 1) + " ms");
        p->setPlayHead (nullptr);
    }

    // ---------------------------------------------------------------- mono
    {
        auto p = makeProcessor (false, true);
        juce::AudioBuffer<float> buf (1, blockSize);
        juce::MidiBuffer midi;
        BassSource src;
        bool finite = true; float pk = 0.0f;
        for (int b = 0; b < 100; ++b)
        {
            for (int i = 0; i < blockSize; ++i) buf.setSample (0, i, src.next());
            p->processBlock (buf, midi);
            for (int i = 0; i < blockSize; ++i) { finite = finite && std::isfinite (buf.getSample (0, i)); pk = juce::jmax (pk, std::abs (buf.getSample (0, i))); }
        }
        check (finite && pk > 0.05f && p->getGrDb() <= 0.0f, "mono in / mono out works");
    }

    // ---------------------------------------------------------------- odd host block sizes
    {
        auto p = makeProcessor (false);
        juce::AudioBuffer<float> buf (2, 1500);   // bigger than prepared
        juce::MidiBuffer midi;
        BassSource src;
        for (int i = 0; i < 1500; ++i) { const float x = src.next(); buf.setSample (0, i, x); buf.setSample (1, i, x); }
        p->processBlock (buf, midi);
        bool finite = true; for (int i = 0; i < 1500; ++i) finite = finite && std::isfinite (buf.getSample (1, i));
        check (finite, "a block larger than prepareToPlay's is processed in pieces");
    }

    // ---------------------------------------------------------------- MIDI CC learn + state
    {
        auto p = makeProcessor (false);
        const int thr = X9AudioProcessor::paramIndexForId ("cmp_thresh");
        p->armCcLearn (thr);
        juce::AudioBuffer<float> buf (2, blockSize);
        buf.clear();
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::controllerEvent (1, 21, 0), 0);
        p->processBlock (buf, midi);
        check (p->ccForParam (thr) == 21 && std::abs (getParam (*p, "cmp_thresh") + 48.0f) < 0.01f, "CC 21 learned for THRESHOLD and moves it");

        p->presets.load (12);
        setParam (*p, "cmp_ratio", 7.5f);
        setParam (*p, "low_drive", 0.42f);
        p->uiScale = 1.1f;
        juce::MemoryBlock state;
        p->getStateInformation (state);

        auto q = makeProcessor (false);
        q->setStateInformation (state.getData(), static_cast<int> (state.getSize()));
        check (std::abs (getParam (*q, "cmp_ratio") - 7.5f) < 0.01f && std::abs (getParam (*q, "low_drive") - 0.42f) < 0.001f,
               "state round trip: parameters");
        check (q->ccForParam (thr) == 21, "state round trip: CC map");
        check (q->presets.getCurrentName() == p->presets.getCurrentName() && q->presets.isModified(),
               "state round trip: preset name (" + q->presets.getCurrentName() + ") and modified flag");
        check (std::abs (q->uiScale - 1.1f) < 0.001f, "state round trip: window size");
    }

    // ---------------------------------------------------------------- editor screenshots
    {
        auto p = makeProcessor (true);
        p->uiScale = 1.0f;
        p->presets.refresh();
        int idx = 0;
        for (int i = 0; i < static_cast<int> (FactoryPresets::all().size()); ++i)
            if (juce::String (FactoryPresets::all()[static_cast<size_t> (i)].name) == "303 SQUELCH TAMER") idx = i;
        p->presets.load (idx);
        std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
        ed->setVisible (true);
        BassSource src;
        for (int i = 0; i < 40; ++i)
        {
            render (*p, 0.08, src);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (35);
        }
        const auto f = outDir.getChildFile ("editor.png");
        saveSnapshot (*ed, f);
        check (f.getSize() > 20000 && ed->getWidth() == Theme::designWidth, "editor screenshot written (" + juce::String (ed->getWidth()) + "x" + juce::String (ed->getHeight()) + ")");

        for (int i = 0; i < static_cast<int> (FactoryPresets::all().size()); ++i)
            if (juce::String (FactoryPresets::all()[static_cast<size_t> (i)].name) == "808 SUB LOCK") idx = i;
        p->presets.load (idx);
        for (int i = 0; i < 40; ++i)
        {
            render (*p, 0.08, src);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (35);
        }
        saveSnapshot (*ed, outDir.getChildFile ("editor_808.png"));

        if (auto* x9ed = dynamic_cast<X9AudioProcessorEditor*> (ed.get()))
        {
            x9ed->setLearnMode (true);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (100);
            saveSnapshot (*ed, outDir.getChildFile ("learn_mode.png"));
            x9ed->setLearnMode (false);
        }
        ed.reset();
    }

    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
