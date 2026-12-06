// X-9 Bass Synth Compressor - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later
//
// DSP-only checks, no JUCE:  g++ -std=c++17 -O2 -ISource Tests/dsp_test.cpp -o dsp_test && ./dsp_test
// Renders a 303-style resonant saw line and an 808-style sub with a long tail through the
// engine and checks gain reduction, levels, the sub crossover, bypass and stability.

#include "X9Engine.h"
#include "Parameters.h"
#include "FactoryPresets.h"
#include <cstring>
#include <cstdio>
#include <vector>

namespace
{
    int failures = 0, checks = 0;
    void check (bool ok, const char* what, double value = 0.0)
    {
        ++checks;
        if (! ok) ++failures;
        std::printf ("%s  %-58s %.3f\n", ok ? "ok  " : "FAIL", what, value);
    }

    constexpr float fs = 96000.0f;   // the plugin runs the engine at 2x

    // 303-ish: saw through a resonant low-pass whose cutoff decays each 16th; accents louder
    std::vector<float> acidLine (float seconds)
    {
        std::vector<float> out (static_cast<size_t> (seconds * fs));
        x9::Svf f;
        float phase = 0.0f;
        const int step = static_cast<int> (fs * 0.125f);   // 16ths at 120 BPM
        const float notes[] = { 55.0f, 55.0f, 110.0f, 55.0f, 82.4f, 55.0f, 65.4f, 98.0f };
        for (size_t i = 0; i < out.size(); ++i)
        {
            const int s = static_cast<int> (i) / step;
            const float t = static_cast<float> (static_cast<int> (i) % step) / fs;
            const bool accent = s % 4 == 2;
            const float freq = notes[s % 8];
            phase += freq / fs;
            if (phase >= 1.0f) phase -= 1.0f;
            const float saw = 2.0f * phase - 1.0f;
            const float cutoff = 300.0f + (accent ? 3500.0f : 1800.0f) * std::exp (-t / (accent ? 0.08f : 0.15f));
            f.set (cutoff, 6.0f, fs);
            const float env = t < 0.1f ? std::exp (-t / 0.4f) : 0.0f;   // gate ~80% of the step
            out[i] = 0.35f * f.lowpass (saw) * env * (accent ? 1.8f : 1.0f);
        }
        return out;
    }

    // 808-ish: pitch-dropping sine with a click and a long decay
    std::vector<float> sub808 (float seconds)
    {
        std::vector<float> out (static_cast<size_t> (seconds * fs));
        float phase = 0.0f;
        for (size_t i = 0; i < out.size(); ++i)
        {
            const float t = static_cast<float> (i % static_cast<size_t> (fs)) / fs;   // retrigger every second
            const float freq = 45.0f + 120.0f * std::exp (-t / 0.02f);
            phase += freq / fs;
            out[i] = 0.9f * std::sin (2.0f * x9::pi * phase) * std::exp (-t / 0.6f);
        }
        return out;
    }

    struct Result { float peakIn = 0, peakOut = 0, rmsIn = 0, rmsOut = 0, minGr = 0; bool finite = true; };

    Result run (const x9::Settings& s, const std::vector<float>& in, std::vector<float>* outCopy = nullptr)
    {
        x9::Engine e;
        e.prepare (fs);
        e.setSettings (s);
        std::vector<float> L (in), R (in);
        Result r;
        double si = 0, so = 0;
        for (size_t off = 0; off < in.size(); off += 256)
        {
            const int n = static_cast<int> (std::min<size_t> (256, in.size() - off));
            const auto st = e.process (L.data() + off, R.data() + off, L.data() + off, R.data() + off, n);
            r.minGr = std::min (r.minGr, st.minGr);
        }
        for (size_t i = 0; i < in.size(); ++i)
        {
            r.finite = r.finite && std::isfinite (L[i]) && std::isfinite (R[i]);
            r.peakIn = std::max (r.peakIn, std::abs (in[i]));
            r.peakOut = std::max (r.peakOut, std::abs (L[i]));
            si += in[i] * in[i]; so += L[i] * L[i];
        }
        r.rmsIn = static_cast<float> (std::sqrt (si / in.size()));
        r.rmsOut = static_cast<float> (std::sqrt (so / in.size()));
        if (outCopy) *outCopy = L;
        return r;
    }

    // a factory preset as engine settings (release SYNC resolved at 120 BPM)
    x9::Settings fromPreset (const FactoryPresets::Preset& p)
    {
        float v[Params::numParams];
        for (int i = 0; i < Params::numParams; ++i) v[i] = Params::specs[i].def;
        for (const auto& kv : p.values)
            for (int i = 0; i < Params::numParams; ++i)
                if (! std::strcmp (Params::specs[i].id, kv.id)) v[i] = kv.value;
        auto g = [&] (const char* id) { for (int i = 0; i < Params::numParams; ++i) if (! std::strcmp (Params::specs[i].id, id)) return v[i]; return 0.0f; };
        x9::Settings s;
        s.inputDb = g ("in_gain"); s.model = static_cast<int> (g ("cmp_model")); s.thresholdDb = g ("cmp_thresh");
        s.ratio = g ("cmp_ratio"); s.kneeDb = g ("cmp_knee"); s.attack = g ("cmp_attack");
        s.release = g ("cmp_relsync") > 0.5f ? Params::relDivBeats[static_cast<int> (g ("cmp_reldiv"))] * 0.5f : g ("cmp_release");
        s.accent = g ("cmp_accent"); s.makeupDb = g ("cmp_makeup"); s.autoMakeup = g ("cmp_auto") > 0.5f;
        s.externalSidechain = g ("sc_source") > 0.5f; s.scHpf = g ("sc_hpf"); s.scFocus = g ("sc_focus"); s.scBoostDb = g ("sc_amount");
        s.xover = g ("low_xover"); s.subComp = g ("low_comp"); s.subDrive = g ("low_drive"); s.subLevelDb = g ("low_level");
        s.drive = g ("out_drive"); s.mix = g ("out_mix"); s.outputDb = g ("out_gain"); s.clip = g ("out_clip") > 0.5f;
        return s;
    }

    float rmsDb (const std::vector<float>& v, size_t from, size_t to)
    {
        double e = 0; for (size_t i = from; i < to && i < v.size(); ++i) e += v[i] * v[i];
        return x9::gainToDb (static_cast<float> (std::sqrt (e / static_cast<double> (to - from))));
    }
    // 303 line: level difference (dB) between accented and plain notes - compression narrows it
    float accentSpread (const std::vector<float>& v)
    {
        const size_t step = static_cast<size_t> (fs * 0.125f), gate = static_cast<size_t> (fs * 0.1f);
        double acc = 0, plain = 0; int na = 0, np = 0;
        for (size_t s = 4; s < v.size() / step; ++s)
        {
            const float d = rmsDb (v, s * step, s * step + gate);
            if (s % 4 == 2) { acc += d; ++na; } else { plain += d; ++np; }
        }
        return static_cast<float> (acc / na - plain / np);
    }
    // 808: tail (0.5-0.9 s) relative to the head (5-80 ms) of each hit - sustain raises it
    float tailToHead (const std::vector<float>& v)
    {
        double sum = 0; int n = 0;
        for (size_t hit = 1; (hit + 1) * static_cast<size_t> (fs) <= v.size(); ++hit, ++n)
        {
            const size_t o = hit * static_cast<size_t> (fs);
            sum += rmsDb (v, o + static_cast<size_t> (0.5f * fs), o + static_cast<size_t> (0.9f * fs))
                 - rmsDb (v, o + static_cast<size_t> (0.005f * fs), o + static_cast<size_t> (0.08f * fs));
        }
        return static_cast<float> (sum / n);
    }
}

int main()
{
    const auto acid = acidLine (4.0f);
    const auto boom = sub808 (4.0f);

    // gain computer
    check (std::abs (x9::gainComputer (-30.0f, -18.0f, 4.0f, 0.0f)) < 1e-6f, "below threshold: no gain change");
    check (std::abs (x9::gainComputer (-6.0f, -18.0f, 4.0f, 0.0f) + 9.0f) < 1e-4f, "12 dB over at 4:1 -> -9 dB", x9::gainComputer (-6.0f, -18.0f, 4.0f, 0.0f));
    check (x9::gainComputer (-18.0f, -18.0f, 4.0f, 6.0f) < 0.0f, "soft knee starts working below threshold");

    // neutral settings (ratio 1, no colour) are transparent in level
    {
        x9::Settings s; s.ratio = 1.0f; s.autoMakeup = false;
        const auto r = run (s, acid);
        check (r.finite && std::abs (x9::gainToDb (r.rmsOut / r.rmsIn)) < 0.2f, "ratio 1:1 = unity (crossover all-pass)", x9::gainToDb (r.rmsOut / r.rmsIn));
    }

    // every model compresses the 303 line and stays finite
    for (int m = 0; m < 4; ++m)
    {
        x9::Settings s; s.model = m; s.thresholdDb = -24.0f; s.ratio = 6.0f; s.attack = 0.002f; s.release = 0.08f;
        s.accent = 0.0f; s.autoMakeup = false;
        std::vector<float> out;
        const auto r = run (s, acid, &out);
        const char* names[] = { "VCA", "OPTO", "FET", "DIODE" };
        char label[96];
        std::snprintf (label, sizeof label, "%s: 303 line compressed (min GR dB)", names[m]);
        check (r.finite && r.minGr < -6.0f, label, r.minGr);
        std::snprintf (label, sizeof label, "%s: accent vs plain note spread narrowed (dB)", names[m]);
        check (accentSpread (out) < accentSpread (acid) - 2.0f, label, accentSpread (acid) - accentSpread (out));
    }

    // ACCENT: RMS detection lets the accents through -> higher output peak than peak detection
    {
        x9::Settings s; s.thresholdDb = -26.0f; s.ratio = 8.0f; s.attack = 0.001f; s.release = 0.08f; s.autoMakeup = false;
        s.accent = 0.0f; const auto flat = run (s, acid);
        s.accent = 1.0f; const auto punch = run (s, acid);
        check (punch.peakOut > flat.peakOut * 1.1f, "ACCENT 100% lets accents punch through (peak ratio)", punch.peakOut / flat.peakOut);
    }

    // SC FOCUS: boosting the resonance region in the detector causes more reduction
    {
        x9::Settings s; s.thresholdDb = -24.0f; s.ratio = 4.0f; s.autoMakeup = false;
        const auto a = run (s, acid);
        s.scFocus = 1200.0f; s.scBoostDb = 12.0f;
        const auto b = run (s, acid);
        check (b.minGr < a.minGr - 1.0f, "SC FOCUS boost reacts more to the squelch", a.minGr - b.minGr);
    }

    // 808: SC HPF stops the sub from driving the detector
    {
        x9::Settings s; s.thresholdDb = -20.0f; s.ratio = 6.0f; s.attack = 0.02f; s.release = 0.3f; s.autoMakeup = false;
        const auto full = run (s, boom);
        s.scHpf = 200.0f;
        const auto hp = run (s, boom);
        check (hp.minGr > full.minGr + 6.0f, "808: SC HPF 200 Hz -> far less pumping (dB)", hp.minGr - full.minGr);
    }

    // 808: fast attack + a release about as long as the tail's decay steps lifts the tail (sustain)
    for (int m : { 0, 1 })
    {
        x9::Settings s; s.model = m; s.thresholdDb = -30.0f; s.ratio = 4.0f; s.attack = 0.005f; s.release = 0.1f;
        std::vector<float> out;
        const auto r = run (s, boom, &out);
        check (r.finite && tailToHead (out) > tailToHead (boom) + (m == 0 ? 4.0f : 3.0f),
               m == 0 ? "808 VCA sustain: tail lifted vs head (dB)" : "808 OPTO sustain: tail lifted vs head (dB)",
               tailToHead (out) - tailToHead (boom));
    }

    // SUB COMP 0: the sub band ignores the gain reduction
    {
        x9::Settings s; s.thresholdDb = -30.0f; s.ratio = 10.0f; s.autoMakeup = false; s.xover = 150.0f;
        s.subComp = 1.0f; const auto squashed = run (s, boom);
        s.subComp = 0.0f; const auto locked = run (s, boom);
        check (locked.rmsOut > squashed.rmsOut * 1.5f, "SUB COMP 0 keeps the 808 sub untouched (rms ratio)", locked.rmsOut / squashed.rmsOut);
        check (std::abs (x9::gainToDb (locked.rmsOut / locked.rmsIn)) < 1.0f, "  ... and at its original level (dB)", x9::gainToDb (locked.rmsOut / locked.rmsIn));
    }

    // SUB DRIVE adds harmonics (more energy above 120 Hz) but keeps roughly the level
    {
        x9::Settings s; s.ratio = 1.0f; s.autoMakeup = false;
        std::vector<float> clean, driven;
        run (s, boom, &clean);
        s.subDrive = 0.8f;
        const auto r = run (s, boom, &driven);
        auto hfEnergy = [] (const std::vector<float>& v)
        {
            x9::Svf hp; hp.set (300.0f, 0.707f, fs);
            double e = 0; for (float x : v) { const float h = hp.highpass (x); e += h * h; } return e;
        };
        check (r.finite && hfEnergy (driven) > 2.5 * hfEnergy (clean), "SUB DRIVE adds upper harmonics (energy ratio)", hfEnergy (driven) / hfEnergy (clean));
    }

    // MIX 0 = dry (in level), bypass = exactly the input
    {
        x9::Settings s; s.thresholdDb = -40.0f; s.ratio = 20.0f; s.mix = 0.0f;
        const auto r = run (s, acid);
        check (std::abs (x9::gainToDb (r.rmsOut / r.rmsIn)) < 0.2f, "MIX 0 = dry level (dB)", x9::gainToDb (r.rmsOut / r.rmsIn));
        s.mix = 1.0f; s.bypass = true; s.drive = 1.0f; s.inputDb = 12.0f;
        std::vector<float> out;
        run (s, acid, &out);
        float maxDiff = 0; for (size_t i = 0; i < out.size(); ++i) maxDiff = std::max (maxDiff, std::abs (out[i] - acid[i]));
        check (maxDiff < 1.0e-6f, "BYPASS = input, sample for sample", maxDiff);
    }

    // CLIP keeps the output under 0 dBFS even when pushed
    {
        x9::Settings s; s.ratio = 1.0f; s.outputDb = 12.0f; s.clip = true; s.autoMakeup = false;
        const auto r = run (s, boom);
        check (r.peakOut <= 1.0f, "CLIP ceiling holds at +12 dB output", r.peakOut);
    }

    // extreme settings stay finite
    {
        x9::Settings s; s.model = 2; s.inputDb = 24.0f; s.thresholdDb = -48.0f; s.ratio = 20.0f; s.attack = 0.00005f;
        s.release = 0.01f; s.makeupDb = 24.0f; s.drive = 1.0f; s.subDrive = 1.0f; s.subLevelDb = 12.0f; s.scBoostDb = 12.0f;
        s.scHpf = 500.0f; s.scFocus = 6000.0f; s.xover = 300.0f;
        const auto r = run (s, boom);
        check (r.finite, "extreme settings stay finite", r.peakOut);
    }

    // every factory preset (except the external-sidechain one) is level-matched: a bassline
    // peaking at -6 dBFS comes out within 2 dB of where it went in (after 0.5 s to settle)
    {
        auto scaled = [] (std::vector<float> v)
        {
            float pk = 0;
            for (float x : v) pk = std::max (pk, std::abs (x));
            for (auto& x : v) x *= 0.5f / pk;
            return v;
        };
        const auto a = scaled (acid), b = scaled (boom);
        const size_t settle = static_cast<size_t> (0.5f * fs);
        for (const auto& p : FactoryPresets::all())
        {
            const auto s = fromPreset (p);
            if (s.externalSidechain) continue;
            std::vector<float> oa, ob;
            run (s, a, &oa); run (s, b, &ob);
            const float da = rmsDb (oa, settle, oa.size()) - rmsDb (a, settle, a.size());
            const float db = rmsDb (ob, settle, ob.size()) - rmsDb (b, settle, b.size());
            char label[96];
            std::snprintf (label, sizeof label, "preset %-22s level-matched (worst dB)", p.name);
            check (std::abs (da) < 2.0f && std::abs (db) < 2.0f, label, std::abs (da) > std::abs (db) ? da : db);
        }
    }

    std::printf ("\n%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
