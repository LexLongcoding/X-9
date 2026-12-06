// X-9 Bass Synth Compressor - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <array>

// Single source of truth for every parameter (same scheme as Bassline YF-21). The
// processor builds its APVTS layout from this table; the editor uses it for labels;
// MIDI CC learn and preset files store values by these IDs.
namespace Params
{
    enum class Unit { Percent, Bipolar, Hz, Time, Db, Ratio, Toggle, Choice };

    struct Spec
    {
        const char* id;      // APVTS parameter ID (also the CC-map / preset key)
        const char* name;    // full name shown to the host
        const char* knob;    // short label under the control
        float min, max;
        float centre;        // skew centre; <= 0 means linear
        float def;
        Unit unit;
        const char* choices; // Choice: "A|B|C" (min 0, max n-1)
        bool inPatch;        // false: not part of a preset (bypass)
    };

    struct Group { const char* prefix; const char* title; };
    constexpr std::array<Group, 5> groups {{
        { "in", "INPUT" }, { "cmp", "COMP" }, { "sc", "SIDECHAIN" }, { "low", "LOW END" }, { "out", "OUTPUT" } }};

    // VCA: clean and exact. OPTO: slower attack, program-dependent release (long notes
    // release slowly, short stabs quickly) - smooth on 808 tails. FET: fast, grabby,
    // odd harmonics as it works. DIODE: wide soft knee and warm even harmonics, a nod
    // to the 303's diode ladder.
    constexpr const char* modelChoices = "VCA|OPTO|FET|DIODE";
    constexpr int numModels = 4;

    // Tempo-synced release lengths, shortest first.
    constexpr const char* relDivChoices = "1/64|1/32|1/16T|1/16|1/8T|1/16.|1/8|1/4T|1/8.|1/4|1/2|1 BAR";
    constexpr int numRelDivs = 12;
    constexpr float relDivBeats[numRelDivs] = { 1.0f / 16.0f, 0.125f, 1.0f / 6.0f, 0.25f, 1.0f / 3.0f, 0.375f,
                                                0.5f, 2.0f / 3.0f, 0.75f, 1.0f, 2.0f, 4.0f };

    constexpr const char* scSourceChoices = "INTERNAL|EXTERNAL";

    using U = Unit;
    constexpr Spec specs[] = {
        // ---- input
        { "in_gain",     "Input Gain",          "INPUT",     -24.0f, 24.0f, 0, 0.0f, U::Db, nullptr, true },

        // ---- compressor
        { "cmp_model",   "Model",               "MODEL",     0, 3, 0, 0, U::Choice, modelChoices, true },
        { "cmp_thresh",  "Threshold",           "THRESHOLD", -48.0f, 0.0f, 0, -18.0f, U::Db, nullptr, true },
        { "cmp_ratio",   "Ratio",               "RATIO",     1.0f, 20.0f, 4.0f, 4.0f, U::Ratio, nullptr, true },
        { "cmp_attack",  "Attack",              "ATTACK",    0.00005f, 0.1f, 0.008f, 0.005f, U::Time, nullptr, true },
        { "cmp_release", "Release",             "RELEASE",   0.01f, 2.0f, 0.2f, 0.12f, U::Time, nullptr, true },
        { "cmp_knee",    "Knee",                "KNEE",      0.0f, 24.0f, 0, 6.0f, U::Db, nullptr, true },
        // 0: peak detection - flattens 303 accents and resonance spikes.
        // 100%: RMS detection - accents and transients punch through before it reacts.
        { "cmp_accent",  "Accent Pass",         "ACCENT",    0, 1, 0, 0.3f, U::Percent, nullptr, true },
        { "cmp_makeup",  "Makeup Gain",         "MAKEUP",    -12.0f, 24.0f, 0, 0.0f, U::Db, nullptr, true },
        { "cmp_auto",    "Auto Makeup",         "AUTO",      0, 1, 0, 1, U::Toggle, nullptr, true },
        { "cmp_relsync", "Release Tempo Sync",  "SYNC",      0, 1, 0, 0, U::Toggle, nullptr, true },
        { "cmp_reldiv",  "Release Division",    "DIV",       0, 11, 0, 6, U::Choice, relDivChoices, true },

        // ---- sidechain (detector only - never heard unless LISTEN is on)
        { "sc_source",   "Sidechain Source",    "SOURCE",    0, 1, 0, 0, U::Choice, scSourceChoices, true },
        { "sc_hpf",      "Sidechain High-Pass", "SC HPF",    20.0f, 500.0f, 90.0f, 20.0f, U::Hz, nullptr, true },
        { "sc_focus",    "Sidechain Focus Freq","FOCUS",     150.0f, 6000.0f, 1000.0f, 1000.0f, U::Hz, nullptr, true },
        { "sc_amount",   "Sidechain Focus Boost","BOOST",    0.0f, 12.0f, 0, 0.0f, U::Db, nullptr, true },
        { "sc_listen",   "Sidechain Listen",    "LISTEN",    0, 1, 0, 0, U::Toggle, nullptr, false },

        // ---- low end: a crossover splits off the sub so it can be compressed less,
        // saturated for small speakers, and levelled on its own
        { "low_xover",   "Sub Crossover",       "X-OVER",    40.0f, 300.0f, 110.0f, 120.0f, U::Hz, nullptr, true },
        { "low_comp",    "Sub Compression",     "SUB COMP",  0, 1, 0, 1.0f, U::Percent, nullptr, true },
        { "low_drive",   "Sub Drive",           "SUB DRIVE", 0, 1, 0, 0.0f, U::Percent, nullptr, true },
        { "low_level",   "Sub Level",           "SUB LEVEL", -12.0f, 12.0f, 0, 0.0f, U::Db, nullptr, true },

        // ---- output
        { "out_drive",   "Output Drive",        "DRIVE",     0, 1, 0, 0.0f, U::Percent, nullptr, true },
        { "out_mix",     "Dry/Wet Mix",         "MIX",       0, 1, 0, 1.0f, U::Percent, nullptr, true },
        { "out_gain",    "Output Gain",         "OUTPUT",    -24.0f, 12.0f, 0, 0.0f, U::Db, nullptr, true },
        { "out_clip",    "Soft Clip",           "CLIP",      0, 1, 0, 0, U::Toggle, nullptr, true },
        { "out_bypass",  "Bypass",              "BYPASS",    0, 1, 0, 0, U::Toggle, nullptr, false },
    };

    constexpr int numParams = static_cast<int> (sizeof (specs) / sizeof (specs[0]));
}
