# X-9 Bass Synth Compressor - project notes (for contributors and for resuming work)

Last updated: 2026-12-06, version 0.1.0. License: AGPL-3.0-or-later, copyright LexLongcoding.
Sister projects: Bassline YF-21 (acid synth) and Decu6000 (drum machine) - same fonts, colours, knob drawing,
LCD, panel style, preset system and MIDI learn. `Source/UI/Theme.*` is YF-21's file with a 1280x640 canvas.

## What it is
Stereo / mono compressor effect for bass synths, VST3 + Standalone, Windows + Linux, JUCE 8.0.4 (fetched by CMake).
Optional stereo sidechain bus. MIDI input only for CC learn.

## Design decisions (and why)
- **One page**, YF-21 layout language: header (logo, GR LCD where YF-21 has its tempo LCD, BYPASS, preset LCD,
  MIDI LEARN), row 1 INPUT / COMPRESSOR / TRANSFER // GR, row 2 SIDECHAIN / LOW END // 808 / GR HISTORY / OUTPUT.
  1280x640 design canvas scaled to the window (50%-150%).
- **DSP is JUCE-free** (`X9Engine.h`) so it's unit tested without a host. The processor 2x-oversamples (JUCE
  polyphase IIR, 3 samples latency, reported) a 4-channel block: main L/R + sidechain L/R.
- **Detector**: SC HPF (2x 12 dB TPT SVF) -> FOCUS bell -> blend of a peak follower (6 ms decay) and an RMS follower
  (12 ms, 30 ms in OPTO) set by ACCENT -> soft-knee gain computer (Giannoulis) -> attack/release smoothing in dB.
  Stereo-linked (max of channels).
- **Models**: VCA plain; OPTO attack x2 (min 2 ms), +6 dB knee, release x(0.35..2.55) following a 1.2 s "how long
  has it been working" envelope; FET attack x0.4, release x0.8, odd tanh colour scaled by GR; DIODE knee >= 10 dB,
  attack x1.3, even (x|x|) + tanh colour scaled by GR.
- **Low end**: LR4 crossover per channel; sub band gain = GR x SUB COMP (+ SUB LEVEL), upper band = full GR.
  The dry path is the same crossover's sum (all-pass), so MIX doesn't comb. SUB DRIVE = asymmetric tanh.
- **AUTO makeup** (changed during tuning): first version was static (half the GR at 0 dBFS) and was +2..+15 dB off
  at normal levels; then average-GR-in-dB, which under-compensates (loud moments are reduced most). Final: RMS of
  the signal before vs after gain reduction (a second crossover so SUB COMP is included), 1.5 s, frozen below
  -50 dB detector level, clamped 0..30 dB. Drive / colour / SUB LEVEL stay on top of it.
- **Drive stages** are normalised at -6 dBFS (`tanh(kx) * 0.5 / tanh(0.5k)`), not at 0 dBFS, so turning DRIVE up
  doesn't jump +10 dB at normal bass levels.
- **808 sustain tuning** (found by sweeping, see dsp_test): fast attack + ~100 ms release lifts the tail 4-6 dB;
  release >= 400 ms only lifts 1-2 dB (the whole hit stays turned down).
- **Presets** = parameters with `inPatch = true` (BYPASS and LISTEN are not). Not host programs (Decu lesson).
  Factory presets in `FactoryPresets.h`, grouped in the menu by name prefix (303 / 303/808 / 808 / BASS).
  Each was level-matched with `out_gain` against the engine (dsp_test enforces +-2 dB at -6 dBFS peak input).
- **Bypass** is a parameter and the host's bypass parameter (`getBypassParameter`), 20 ms crossfade to the raw input.
- **EXTERNAL with no sidechain routed** falls back to internal; the GR LCD shows NO SC, the readout NO INPUT.
- **MIDI learn**: identical to YF-21 (`x9Param` component property, CC map saved with the project, not in presets).

## Source map
| File | Role |
|---|---|
| `Source/Parameters.h` | All 26 parameters (id, name, label, range, skew, default, unit, choices, inPatch) |
| `Source/X9Engine.h` | Filters, crossover, detector, gain computer, models, drive, mix, clip, bypass (no JUCE) |
| `Source/PluginProcessor.*` | Buses, oversampling, host tempo for release sync, meters + 3 s history, CC learn, state |
| `Source/PresetManager.*`, `FactoryPresets.h` | Presets (YF-21's PatchManager, renamed) |
| `Source/PluginEditor.*` | Header, layout, preset menu / dialogs, learn mode |
| `Source/UI/Theme.*` | Colours, embedded fonts, knob / panel / LCD drawing (from YF-21) |
| `Source/UI/Widgets.*` | Knob, ParamToggle, ParamCombo, LCD, meter, learn overlay (from YF-21) + GR LCD, GR meter, transfer curve, history |
| `Source/UI/Panels.*` | INPUT, COMPRESSOR, TRANSFER // GR, SIDECHAIN, LOW END // 808, GR HISTORY, OUTPUT |
| `docs/manual/make_manual.py` | Builds `docs/X9Compressor-User-Manual.pdf` (reads Parameters.h + FactoryPresets.h, crops panels from editor.png) |

## Testing
- `Tests/dsp_test.cpp` (no JUCE) - 43 checks incl. every preset level-matched.
- `X9Tests` (`-DX9_BUILD_TESTS=ON`) - 38 checks + editor screenshots (`docs/images`); `X9HostTest` loads the .vst3.
- Headless Linux machines without ALSA / Xrandr headers: configure with `-DX9_HEADLESS_TEST_BUILD=ON`
  and `CXXFLAGS="-DJUCE_USE_XRANDR=0 -DJUCE_USE_XINERAMA=0 -DJUCE_USE_XCURSOR=0 -DJUCE_USE_XRENDER=0"`.

## Status at 2026-12-06
- Linux Release VST3 + Standalone build (headless config) with zero warnings from our code; all tests pass;
  the VST3 loads in a host test, processes, round-trips state, opens its editor.
- User manual (21-page PDF, same layout as YF-21's) generated and included in the CI downloads.
- Not yet: Windows build (CI workflow included), a real DAW session, real audio hardware.

## Possible next steps
- Listen in a real DAW with YF-21 in front of it; adjust preset thresholds to YF-21's output level.
- Lookahead option (would add latency), mid/side.
