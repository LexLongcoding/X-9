// X-9 Bass Synth Compressor - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <algorithm>
#include <cmath>

// The X-9 compressor, JUCE-free so it can be unit tested (Tests/dsp_test.cpp).
//
//   in -> INPUT gain -+-> crossover --> sub band ---- x GR*SUB COMP x SUB LEVEL -> SUB DRIVE --+
//                     |             \-> upper band -- x GR ----------------------------------+-> MODEL colour
//                     |                                                                        -> DRIVE -> makeup
//                     +-> (dry, same crossover so MIX never combs) ------------------------------> MIX -> OUTPUT -> CLIP
//   sidechain (internal = post INPUT, or external bus) -> SC HPF x2 -> FOCUS peak -> detector -> GR
//
// The detector blends a fast peak follower with an RMS follower (ACCENT), runs a
// soft-knee gain computer and smooths the gain reduction in dB with attack / release.
// Each MODEL changes the ballistics and adds its own harmonic colour while working.
namespace x9
{
    constexpr float pi = 3.14159265358979f;

    inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
    inline float gainToDb (float g)  { return 20.0f * std::log10 (std::max (g, 1.0e-7f)); }
    inline float coeffFor (float seconds, float fs) { return std::exp (-1.0f / std::max (1.0e-6f, seconds * fs)); }

    // Topology-preserving-transform state variable filter (Zavalishin), one channel.
    struct Svf
    {
        float g = 0.0f, k = 1.414f, a1 = 0.0f, a2 = 0.0f, a3 = 0.0f, A = 1.0f;
        float ic1 = 0.0f, ic2 = 0.0f;

        void set (float freq, float q, float fs)
        {
            g = std::tan (pi * std::min (freq, fs * 0.45f) / fs);
            k = 1.0f / q;
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }
        // bell: A = sqrt(linear gain)
        void setBell (float freq, float q, float dbGain, float fs)
        {
            A = std::pow (10.0f, dbGain / 40.0f);
            g = std::tan (pi * std::min (freq, fs * 0.45f) / fs);
            k = 1.0f / (q * A);
            a1 = 1.0f / (1.0f + g * (g + k));
            a2 = g * a1;
            a3 = g * a2;
        }
        void reset() { ic1 = ic2 = 0.0f; }

        // returns low, band, high via refs
        inline void tick (float x, float& lp, float& bp, float& hp)
        {
            const float v3 = x - ic2;
            const float v1 = a1 * ic1 + a2 * v3;
            const float v2 = ic2 + a2 * ic1 + a3 * v3;
            ic1 = 2.0f * v1 - ic1;
            ic2 = 2.0f * v2 - ic2;
            lp = v2; bp = v1; hp = x - k * v1 - v2;
        }
        inline float highpass (float x) { float l, b, h; tick (x, l, b, h); return h; }
        inline float lowpass (float x)  { float l, b, h; tick (x, l, b, h); return l; }
        inline float bell (float x)     { float l, b, h; tick (x, l, b, h); return x + k * (A * A - 1.0f) * b; }
    };

    // Linkwitz-Riley 4th order crossover (two Butterworth stages per side): low + high
    // sums to an all-pass, so splitting is transparent when nothing is changed.
    struct Crossover
    {
        Svf lp1, lp2, hp1, hp2;
        void set (float freq, float fs)
        {
            for (auto* f : { &lp1, &lp2, &hp1, &hp2 }) f->set (freq, 0.70710678f, fs);
        }
        void reset() { for (auto* f : { &lp1, &lp2, &hp1, &hp2 }) f->reset(); }
        inline void split (float x, float& lo, float& hi)
        {
            lo = lp2.lowpass (lp1.lowpass (x));
            hi = hp2.highpass (hp1.highpass (x));
        }
    };

    struct Settings
    {
        float inputDb = 0.0f;
        int   model = 0;                 // 0 VCA, 1 OPTO, 2 FET, 3 DIODE
        float thresholdDb = -18.0f, ratio = 4.0f, kneeDb = 6.0f;
        float attack = 0.005f, release = 0.12f;  // seconds (release already tempo-resolved)
        float accent = 0.3f;             // 0 peak .. 1 RMS detection
        float makeupDb = 0.0f;
        bool  autoMakeup = true;
        bool  externalSidechain = false;
        float scHpf = 20.0f, scFocus = 1000.0f, scBoostDb = 0.0f;
        bool  listen = false;
        float xover = 120.0f, subComp = 1.0f, subDrive = 0.0f, subLevelDb = 0.0f;
        float drive = 0.0f, mix = 1.0f, outputDb = 0.0f;
        bool  clip = false, bypass = false;
    };

    // Level of the gain computer for an input level (dB); returns gain change (<= 0).
    inline float gainComputer (float x, float t, float r, float w)
    {
        const float over = x - t;
        if (w > 0.0f && 2.0f * std::abs (over) <= w)
        {
            const float o = over + w * 0.5f;
            return (1.0f / r - 1.0f) * o * o / (2.0f * w);
        }
        return over > 0.0f ? over * (1.0f / r - 1.0f) : 0.0f;
    }

    // Effective knee / ratio after the model's own character (for drawing the curve too).
    inline float modelKnee (int model, float knee)
    {
        if (model == 1) return knee + 6.0f;            // opto: soft by nature
        if (model == 3) return std::max (knee, 10.0f); // diode: always a wide knee
        return knee;
    }

    // AUTO makeup is adaptive: it compares the long-term RMS (about 1.5 s, held while the
    // input is silent) of the signal before and after gain reduction and adds back the
    // difference, so the output stays level with the input whatever level the bass arrives
    // at - fair A/B against bypass. Drive, colour and SUB LEVEL stay audible on top.
    constexpr float autoMakeupTau = 1.5f, autoMakeupGateDb = -50.0f, autoMakeupMaxDb = 30.0f;

    struct Smoothed
    {
        float value = 0.0f, target = 0.0f, k = 0.002f;
        void snap (float v) { value = target = v; }
        inline float next() { value += (target - value) * k; return value; }
    };

    class Engine
    {
    public:
        void prepare (double sampleRate)
        {
            fs = static_cast<float> (sampleRate);
            const float smoothK = 1.0f - std::exp (-1.0f / (0.02f * fs));   // 20 ms parameter smoothing
            for (auto* sm : { &inG, &hiG, &loG, &mixS, &outG, &driveS, &subDriveS, &bypassS })
                sm->k = smoothK;
            reset();
            primed = false;
        }

        void reset()
        {
            for (auto& c : xo) c.reset();
            for (auto& c : xoAuto) c.reset();
            for (int c = 0; c < 2; ++c) { hpA[c].reset(); hpB[c].reset(); bellF[c].reset(); dcState[c] = dcPrev[c] = 0.0f; }
            peakEnv = 0.0f; rmsEnv = 0.0f; grEnv = 0.0f; heldGr = 0.0f; dryMs = wetMs = 0.0f; autoGain = 0.0f;
        }

        void setSettings (const Settings& ns)
        {
            s = ns;
            for (auto& c : xo) c.set (s.xover, fs);
            for (auto& c : xoAuto) c.set (s.xover, fs);
            for (int c = 0; c < 2; ++c)
            {
                hpA[c].set (s.scHpf, 0.70710678f, fs);
                hpB[c].set (s.scHpf, 0.70710678f, fs);
                bellF[c].setBell (s.scFocus, 1.2f, s.scBoostDb, fs);
            }
            inG.target  = dbToGain (s.inputDb);
            hiG.target  = s.makeupDb;   // manual makeup in dB, applied with GR
            loG.target  = s.subLevelDb;
            mixS.target = s.mix;
            outG.target = dbToGain (s.outputDb);
            driveS.target = s.drive;
            subDriveS.target = s.subDrive;
            bypassS.target = s.bypass ? 1.0f : 0.0f;
            if (! primed)
            {
                for (auto* sm : { &inG, &hiG, &loG, &mixS, &outG, &driveS, &subDriveS, &bypassS }) sm->snap (sm->target);
                primed = true;
            }
        }

        struct Stats { float inPeak = 0, outPeak = 0, minGr = 0, detDb = -100.0f, autoMakeupDb = 0.0f; };

        // In place on L/R; scL/scR = external sidechain (used if externalSidechain is set).
        Stats process (float* L, float* R, const float* scL, const float* scR, int n)
        {
            Stats st;
            const int model = s.model;
            float att = s.attack, rel = s.release;
            if (model == 1) att = std::max (att * 2.0f, 0.002f);
            if (model == 2) { att *= 0.4f; rel *= 0.8f; }
            if (model == 3) att *= 1.3f;
            const float cAtt = coeffFor (att, fs);
            const float cPeak = coeffFor (0.006f, fs);
            const float cRms = coeffFor (model == 1 ? 0.03f : 0.012f, fs);
            const float cHeld = coeffFor (1.2f, fs);
            const float knee = modelKnee (model, s.kneeDb);
            const float accent = std::clamp (s.accent, 0.0f, 1.0f);
            const float cDc = coeffFor (1.0f / (2.0f * pi * 8.0f), fs);   // 8 Hz DC blocker on the wet path
            const float cAvg = coeffFor (autoMakeupTau, fs);
            const float cAuto = coeffFor (0.05f, fs);   // on / off without a jump

            for (int i = 0; i < n; ++i)
            {
                const float rawL = L[i], rawR = R[i];
                const float ig = inG.next();
                const float xl = rawL * ig, xr = rawR * ig;

                // ---- detector
                float dl = s.externalSidechain ? scL[i] : xl;
                float dr = s.externalSidechain ? scR[i] : xr;
                dl = bellF[0].bell (hpB[0].highpass (hpA[0].highpass (dl)));
                dr = bellF[1].bell (hpB[1].highpass (hpA[1].highpass (dr)));
                const float a = std::max (std::abs (dl), std::abs (dr));
                peakEnv = std::max (a, peakEnv * cPeak);
                rmsEnv = cRms * rmsEnv + (1.0f - cRms) * 0.5f * (dl * dl + dr * dr);
                const float rmsLin = std::sqrt (2.0f * rmsEnv);           // sine RMS reads as its peak
                const float level = peakEnv + (rmsLin - peakEnv) * accent;
                const float levelDb = gainToDb (level);

                const float target = gainComputer (levelDb, s.thresholdDb, s.ratio, knee);
                float relNow = rel;
                if (model == 1)   // opto: the longer it has been working, the slower it lets go
                {
                    heldGr = cHeld * heldGr + (1.0f - cHeld) * std::min (1.0f, -grEnv / 12.0f);
                    relNow = rel * (0.35f + 2.2f * heldGr);
                }
                if (target < grEnv) grEnv = cAtt * grEnv + (1.0f - cAtt) * target;
                else
                {
                    const float cRel = coeffFor (relNow, fs);
                    grEnv = cRel * grEnv + (1.0f - cRel) * target;
                }
                const float gr = grEnv;
                st.minGr = std::min (st.minGr, gr);
                st.detDb = levelDb;
                // AUTO makeup: RMS before vs after the gain reduction (no makeup, drive or sub level)
                {
                    const float gHi = dbToGain (gr), gLo = dbToGain (gr * s.subComp);
                    float ms0 = 0.0f, ms1 = 0.0f;
                    for (int c = 0; c < 2; ++c)
                    {
                        float lo, hi;
                        xoAuto[c].split (c == 0 ? xl : xr, lo, hi);
                        ms0 += (lo + hi) * (lo + hi);
                        const float w = lo * gLo + hi * gHi;
                        ms1 += w * w;
                    }
                    if (levelDb > autoMakeupGateDb)
                    {
                        dryMs = cAvg * dryMs + (1.0f - cAvg) * ms0;
                        wetMs = cAvg * wetMs + (1.0f - cAvg) * ms1;
                    }
                    const float autoTarget = s.autoMakeup && wetMs > 1.0e-12f
                                           ? std::clamp (10.0f * std::log10 (dryMs / wetMs), 0.0f, autoMakeupMaxDb) : 0.0f;
                    autoGain = cAuto * autoGain + (1.0f - cAuto) * autoTarget;
                }

                // ---- gain stage, split so the sub can be treated on its own
                const float makeup = hiG.next() + autoGain;
                const float hiGain = dbToGain (gr + makeup);
                const float loGain = dbToGain (gr * s.subComp + makeup + loG.next());
                const float grAmt = std::min (1.0f, -gr / 12.0f);
                const float drv = driveS.next();
                const float sdrv = subDriveS.next();
                const float mix = mixS.next();
                const float og = outG.next();
                const float byp = bypassS.next();

                float out[2];
                const float xin[2] = { xl, xr };
                const float raw[2] = { rawL, rawR };
                for (int c = 0; c < 2; ++c)
                {
                    float lo, hi;
                    xo[c].split (xin[c], lo, hi);
                    const float dry = lo + hi;
                    float wet = hi * hiGain + subSaturate (lo * loGain, sdrv);
                    wet = colour (wet, model, grAmt);
                    wet = driveStage (wet, drv);
                    // DC blocker (the asymmetric stages make a little)
                    const float y = wet - dcPrev[c] + cDc * dcState[c];
                    dcPrev[c] = wet; dcState[c] = y;
                    wet = y;

                    float o = (dry + (wet - dry) * mix) * og;
                    if (s.clip) o = softClip (o);
                    if (s.listen) o = c == 0 ? dl : dr;
                    out[c] = o + (raw[c] - o) * byp;
                }
                st.inPeak = std::max (st.inPeak, std::max (std::abs (xl), std::abs (xr)));
                st.outPeak = std::max (st.outPeak, std::max (std::abs (out[0]), std::abs (out[1])));
                L[i] = out[0];
                R[i] = out[1];
            }
            st.autoMakeupDb = autoGain;
            return st;
        }

        // ---- non-linear stages (also used by the tests)
        static inline float subSaturate (float x, float amt)
        {
            if (amt <= 0.0005f) return x;
            // asymmetric tanh: 2nd + 3rd harmonics so an 808's sub is heard on small speakers.
            // Normalised so a -6 dBFS peak comes out at about the same level.
            const float k = 1.0f + amt * 6.0f, bias = 0.18f * amt;
            const float y = (std::tanh (k * (x + bias)) - std::tanh (k * bias)) * (0.5f / std::tanh (k * 0.5f));
            return x + (y - x) * std::min (1.0f, amt * 2.5f);
        }

        static inline float colour (float x, int model, float grAmt)
        {
            switch (model)
            {
                case 1: { const float k = 1.0f + 0.4f * grAmt; return std::tanh (k * x) / k; }                    // opto: barely
                case 2: { const float k = 1.0f + 1.8f * grAmt; return std::tanh (k * x) / k; }                    // fet: odd bite
                case 3: { const float y = x + 0.22f * grAmt * x * std::abs (x); const float k = 1.0f + 0.8f * grAmt;
                          return std::tanh (k * y) / k; }                                                         // diode: even warmth
                default: return x;                                                                                // vca: clean
            }
        }

        static inline float driveStage (float x, float amt)
        {
            if (amt <= 0.0005f) return x;
            const float k = 1.0f + amt * 6.0f;   // normalised at -6 dBFS like the sub drive
            const float y = std::tanh (k * x) * (0.5f / std::tanh (k * 0.5f));
            return x + (y - x) * std::min (1.0f, amt * 3.0f);
        }

        static inline float softClip (float x)
        {
            const float a = std::abs (x), t = 0.7f;
            if (a <= t) return x;
            const float y = t + (1.0f - t) * std::tanh ((a - t) / (1.0f - t));
            return x < 0.0f ? -y : y;
        }

        const Settings& settings() const { return s; }

    private:
        float fs = 48000.0f;
        Settings s;
        bool primed = false;
        Crossover xo[2], xoAuto[2];
        Svf hpA[2], hpB[2], bellF[2];
        float peakEnv = 0.0f, rmsEnv = 0.0f, grEnv = 0.0f, heldGr = 0.0f, dryMs = 0.0f, wetMs = 0.0f, autoGain = 0.0f;
        float dcState[2] {}, dcPrev[2] {};
        Smoothed inG, hiG, loG, mixS, outG, driveS, subDriveS, bypassS;
    };
}
