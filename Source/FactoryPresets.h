// X-9 Bass Synth Compressor - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <utility>
#include <vector>

// Built-in presets, ordered from 303 acid lines, through hybrids, to 808 subs. Each lists
// only what differs from the defaults (real units: dB, Hz, seconds, 0..1 amounts;
// choices and toggles as numbers). The name prefix groups them in the preset menu.
//   cmp_model: 0 VCA 1 OPTO 2 FET 3 DIODE     sc_source: 0 INTERNAL 1 EXTERNAL
//   cmp_reldiv: 0 1/64 1 1/32 2 1/16T 3 1/16 4 1/8T 5 1/16. 6 1/8 7 1/4T 8 1/8. 9 1/4 10 1/2 11 1 BAR
//
// Tuning notes (see Tests/dsp_test.cpp):
//  - 303: fast attack catches the resonance spike; SC FOCUS on the squelch (~1-1.5 kHz)
//    makes the detector hear the filter peak; ACCENT decides whether accents are evened
//    out (low) or allowed to snap (high).
//  - 808: SC HPF keeps the sub from pumping the detector; a fast attack plus ~100 ms
//    release lifts the tail (a long release just turns the whole hit down); a slow attack
//    lets the click / knock through; SUB COMP < 100% keeps the fundamental steady.
//  - out_gain trims level-match each preset to its input (within about 1.5 dB for a bassline
//    peaking at -6 dBFS, measured with the engine), so presets A/B fairly against bypass.
namespace FactoryPresets
{
    struct Value
    {
        const char* id;
        float value;
        Value (const char* i, double v) : id (i), value (static_cast<float> (v)) {}
    };

    struct Preset
    {
        const char* name;
        std::vector<Value> values;
    };

    // Menu groups: name prefix -> section header
    struct Group { const char* prefix; const char* title; };
    inline const std::vector<Group>& groups()
    {
        static const std::vector<Group> g { { "303/808 ", "HYBRID" }, { "303 ", "303 // ACID" },
                                            { "808 ", "808 // SUB" }, { "BASS ", "ANY BASS" } };
        return g;
    }

    inline const std::vector<Preset>& all()
    {
        static const std::vector<Preset> presets {
            { "INIT", {} },

            // ---------------------------------------------------------------- 303
            { "303 ACID GLUE", {
                { "cmp_thresh", -20.0 }, { "cmp_ratio", 3.0 }, { "cmp_attack", 0.004 }, { "cmp_release", 0.08 },
                { "cmp_knee", 8.0 }, { "cmp_accent", 0.35 }, { "sc_hpf", 60.0 } } },

            { "303 SQUELCH TAMER", {
                { "cmp_model", 3 }, { "cmp_thresh", -22.0 }, { "cmp_ratio", 6.0 }, { "cmp_attack", 0.0008 },
                { "cmp_release", 0.06 }, { "cmp_knee", 10.0 }, { "cmp_accent", 0.05 },
                { "sc_hpf", 120.0 }, { "sc_focus", 1200.0 }, { "sc_amount", 9.0 } } },

            { "303 ACCENT PUNCH", {
                { "cmp_thresh", -24.0 }, { "cmp_ratio", 4.0 }, { "cmp_attack", 0.012 }, { "cmp_release", 0.1 },
                { "cmp_knee", 4.0 }, { "cmp_accent", 0.9 }, { "sc_hpf", 80.0 } } },

            { "303 RESO LIMITER", {
                { "cmp_model", 2 }, { "cmp_thresh", -10.0 }, { "cmp_ratio", 20.0 }, { "cmp_attack", 0.0001 },
                { "cmp_release", 0.04 }, { "cmp_knee", 2.0 }, { "cmp_accent", 0.0 },
                { "sc_focus", 1500.0 }, { "sc_amount", 6.0 }, { "out_clip", 1 }, { "out_gain", 0.5 } } },

            { "303 ACID SMASH", {
                { "cmp_model", 2 }, { "cmp_thresh", -36.0 }, { "cmp_ratio", 12.0 }, { "cmp_attack", 0.0003 },
                { "cmp_release", 0.05 }, { "cmp_accent", 0.1 }, { "sc_hpf", 60.0 },
                { "out_drive", 0.45 }, { "out_mix", 0.55 }, { "out_gain", -2.0 } } },

            { "303 DIODE SQUASH", {
                { "cmp_model", 3 }, { "cmp_thresh", -30.0 }, { "cmp_ratio", 8.0 }, { "cmp_attack", 0.002 },
                { "cmp_release", 0.09 }, { "cmp_knee", 14.0 }, { "out_drive", 0.3 }, { "out_mix", 0.8 }, { "out_gain", -2.0 } } },

            { "303 TEMPO PUMP", {
                { "cmp_thresh", -28.0 }, { "cmp_ratio", 6.0 }, { "cmp_attack", 0.001 }, { "cmp_accent", 0.2 },
                { "cmp_relsync", 1 }, { "cmp_reldiv", 3 }, { "sc_hpf", 50.0 } } },

            // ---------------------------------------------------------------- in between
            { "303/808 RUBBER THUMP", {
                { "cmp_model", 1 }, { "cmp_thresh", -24.0 }, { "cmp_ratio", 4.0 }, { "cmp_attack", 0.006 },
                { "cmp_release", 0.15 }, { "sc_hpf", 60.0 },
                { "low_xover", 100.0 }, { "low_comp", 0.6 }, { "low_drive", 0.2 } } },

            { "303/808 SUB LAYER", {
                { "cmp_thresh", -22.0 }, { "cmp_ratio", 3.0 }, { "cmp_attack", 0.003 }, { "cmp_release", 0.1 },
                { "sc_hpf", 70.0 }, { "sc_focus", 900.0 }, { "sc_amount", 4.0 },
                { "low_xover", 90.0 }, { "low_comp", 0.4 }, { "low_level", 2.0 }, { "out_gain", -1.5 } } },

            { "303/808 VOLCA GRIT", {
                { "cmp_model", 3 }, { "cmp_thresh", -26.0 }, { "cmp_ratio", 5.0 }, { "cmp_attack", 0.002 },
                { "cmp_release", 0.08 }, { "low_xover", 140.0 }, { "low_comp", 0.7 }, { "low_drive", 0.35 },
                { "out_drive", 0.25 }, { "out_gain", -4.0 } } },

            // ---------------------------------------------------------------- 808
            { "808 SUSTAIN", {
                { "cmp_thresh", -30.0 }, { "cmp_ratio", 4.0 }, { "cmp_attack", 0.005 }, { "cmp_release", 0.1 },
                { "cmp_accent", 0.5 }, { "low_xover", 80.0 } } },

            { "808 OPTO TAIL", {
                { "cmp_model", 1 }, { "cmp_thresh", -32.0 }, { "cmp_ratio", 5.0 }, { "cmp_attack", 0.004 },
                { "cmp_release", 0.09 }, { "cmp_knee", 8.0 }, { "cmp_accent", 0.6 }, { "out_gain", 1.0 } } },

            { "808 KNOCK", {
                { "cmp_model", 2 }, { "cmp_thresh", -24.0 }, { "cmp_ratio", 6.0 }, { "cmp_attack", 0.03 },
                { "cmp_release", 0.12 }, { "cmp_knee", 4.0 }, { "cmp_accent", 0.8 }, { "sc_hpf", 60.0 },
                { "low_xover", 110.0 }, { "low_drive", 0.35 }, { "out_gain", -1.5 } } },

            { "808 SUB LOCK", {
                { "cmp_thresh", -26.0 }, { "cmp_ratio", 6.0 }, { "cmp_attack", 0.003 }, { "cmp_release", 0.1 },
                { "sc_hpf", 150.0 }, { "low_xover", 110.0 }, { "low_comp", 0.2 }, { "low_drive", 0.25 }, { "out_gain", -1.5 } } },

            { "808 TRAP DIRT", {
                { "cmp_model", 3 }, { "cmp_thresh", -28.0 }, { "cmp_ratio", 6.0 }, { "cmp_attack", 0.004 },
                { "cmp_release", 0.12 }, { "low_drive", 0.7 }, { "out_drive", 0.55 }, { "out_mix", 0.85 },
                { "out_clip", 1 }, { "out_gain", -6.0 } } },

            { "808 GLIDE SMOOTH", {
                { "cmp_model", 1 }, { "cmp_thresh", -28.0 }, { "cmp_ratio", 3.0 }, { "cmp_attack", 0.01 },
                { "cmp_release", 0.25 }, { "cmp_knee", 12.0 }, { "cmp_accent", 0.8 }, { "low_comp", 0.8 }, { "out_gain", 0.5 } } },

            // needs the kick routed to the sidechain input
            { "808 KICK DUCK", {
                { "sc_source", 1 }, { "cmp_thresh", -30.0 }, { "cmp_ratio", 10.0 }, { "cmp_attack", 0.0005 },
                { "cmp_knee", 4.0 }, { "cmp_accent", 0.0 }, { "cmp_auto", 0 }, { "cmp_relsync", 1 }, { "cmp_reldiv", 6 },
                { "sc_hpf", 30.0 } } },

            // ---------------------------------------------------------------- anything
            { "BASS PARALLEL PUNCH", {
                { "cmp_model", 2 }, { "cmp_thresh", -40.0 }, { "cmp_ratio", 20.0 }, { "cmp_attack", 0.0002 },
                { "cmp_release", 0.06 }, { "out_drive", 0.2 }, { "out_mix", 0.35 } } },

            { "BASS GENTLE LEVELER", {
                { "cmp_model", 1 }, { "cmp_thresh", -16.0 }, { "cmp_ratio", 2.0 }, { "cmp_attack", 0.01 },
                { "cmp_release", 0.3 }, { "cmp_knee", 12.0 }, { "cmp_accent", 0.5 }, { "out_gain", 0.5 } } },
        };
        return presets;
    }
}
