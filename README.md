# X-9 Bass Synth Compressor
A compressor tailored to bass synths, from squelchy 303 acid lines to long 808 subs (JUCE, VST3 + Standalone).
Same look as [Bassline YF-21](https://github.com/LexLongcoding/BasslineYF21) and Decu6000. Free and open source - see [License](#license).

**[User manual (PDF)](docs/X9Compressor-User-Manual.pdf)** - installing, every control, presets, sidechain routing,
303 / 808 recipes, using it with Bassline YF-21 and troubleshooting. Included in every download.

![X-9 Bass Synth Compressor](docs/images/editor.png)

## Why a bass-synth compressor
A general compressor fights a bass synth in two ways: the sub pumps the detector (so the whole sound breathes),
and the 303's resonance spikes and accents jump out or get flattened in the wrong way. X-9 is built around those:

- **ACCENT** (detector blend): low = peak detection, evens out 303 accents and resonance spikes;
  high = RMS detection, accents and transients punch through before it reacts.
- **SIDECHAIN FOCUS**: a bell in the detector. Put **FOCUS** on the squelch (~1-1.5 kHz) and raise **BOOST**, and
  the compressor reacts to the filter peak rather than the fundamental. **SC HPF** stops the sub from pumping it.
- **LOW END // 808**: a Linkwitz-Riley crossover splits off the sub. **SUB COMP** sets how much of the gain reduction
  reaches it (0 = the sub is never compressed), **SUB DRIVE** adds harmonics so an 808 is heard on small speakers,
  **SUB LEVEL** balances it. The dry path uses the same crossover, so MIX never combs.
- **Four models**: **VCA** (clean, exact), **OPTO** (smooth; release slows down the longer it works - good on 808
  tails), **FET** (fast, grabby, odd-harmonic bite - acid), **DIODE** (wide knee, warm even harmonics - a nod to the
  303's diode ladder).
- **AUTO makeup** compares the long-term level before and after the gain reduction and adds the difference back,
  so the output stays level with the input whatever level the bass arrives at: A/B against BYPASS is fair.
- **Release SYNC** to the DAW tempo (1/64 to 1 bar) for pumping in time.
- **External sidechain** input: route a kick to it and pick EXTERNAL to duck the bass under the kick.

## Controls
| Panel | Controls |
|---|---|
| Header | **GR** readout (gain reduction now + 2 s peak; click to reset; shows NO SC if EXTERNAL has nothing routed), **BYPASS** (the same switch as the DAW's), preset LCD with arrows (click for the menu), **MIDI LEARN** |
| INPUT | INPUT gain (-24..+24 dB) drives the compressor and its colour; input meter and peak readout |
| COMPRESSOR | MODEL, **THRESHOLD** (-48..0 dB), **RATIO** (1:1..20:1), ATTACK (0.05..100 ms), RELEASE (10 ms..2 s), KNEE (0..24 dB), ACCENT, MAKEUP (-12..+24 dB), AUTO, release SYNC + division |
| TRANSFER // GR | Transfer curve with threshold and makeup, a live dot for the detector, GR meter (0..-24 dB), IN / OUT / MKUP / SC readouts |
| SIDECHAIN | SOURCE (INTERNAL / EXTERNAL), LISTEN (hear the detector), SC HPF (20..500 Hz), FOCUS (150 Hz..6 kHz), BOOST (0..+12 dB) |
| LOW END // 808 | X-OVER (40..300 Hz), SUB COMP, SUB DRIVE, SUB LEVEL (-12..+12 dB) |
| GR HISTORY | 3 s of input (filled), output (line) and gain reduction (pink, from the top) |
| OUTPUT | DRIVE (saturation on the compressed signal), MIX (dry/wet, parallel compression), OUTPUT (-24..+12 dB), CLIP (soft clipper, never over 0 dBFS) |

Every knob, button and menu can be MIDI-learned (MIDI LEARN in the header, or right-click a control). Double-click a
knob for its default. Signal flow: INPUT -> crossover -> gain reduction (sub band scaled by SUB COMP) -> SUB DRIVE ->
model colour -> DRIVE -> makeup -> MIX with dry -> OUTPUT -> CLIP. Everything runs at 2x oversampling;
latency is 3 samples (reported to the host).

## Presets
20 factory presets, ordered from 303 to 808 and grouped in the preset menu. All are level-matched to their input
(within about 1.5 dB for a bassline peaking at -6 dBFS), so you can flip through them by ear.

| Group | Presets |
|---|---|
| 303 // ACID | ACID GLUE, SQUELCH TAMER, ACCENT PUNCH, RESO LIMITER, ACID SMASH (parallel), DIODE SQUASH, TEMPO PUMP (release 1/16) |
| HYBRID | RUBBER THUMP, SUB LAYER, VOLCA GRIT |
| 808 // SUB | SUSTAIN, OPTO TAIL, KNOCK (slow attack lets the click through), SUB LOCK (sub stays steady), TRAP DIRT, GLIDE SMOOTH, KICK DUCK (needs the kick on the sidechain input) |
| ANY BASS | PARALLEL PUNCH, GENTLE LEVELER |

Tips that went into them:
- 303: a fast attack catches the resonance spike; SC FOCUS on the squelch makes the detector hear the filter peak.
- 808 sustain: a fast attack with a release around 100 ms lifts the tail; a long release just turns the whole hit down.
- 808 knock: a slow attack (20-30 ms) lets the click through before the compressor clamps.
- Pumping sub: raise SC HPF, or lower SUB COMP so the fundamental is left alone.

Your own presets: preset LCD -> Save As. Stored as `.x9preset` files (small XML) in
`%APPDATA%\X-9 Bass Synth Compressor\Presets` (Windows) or `~/.config/X-9 Bass Synth Compressor/Presets` (Linux).
BYPASS, LISTEN and MIDI CC assignments are not part of a preset.

## Using the sidechain
- **Reaper**: give the track 4 channels, send the kick to channels 3/4, set X-9 SOURCE to EXTERNAL.
- **Ableton Live 11+**: in the device's sidechain section pick the kick track.
- **Bitwig / Cubase / Studio One**: enable the plug-in's sidechain input and route the kick to it.
- If EXTERNAL is selected but nothing is routed, X-9 falls back to the bass itself and the GR readout shows **NO SC**.

## Getting builds
### Easiest: let GitHub build it (Windows + Linux, no compiler needed)
Push this folder (including the hidden `.github` folder) to a GitHub repository. On the **Actions** tab a
"Build X-9 Bass Synth Compressor" run starts by itself (~10 minutes). Download **X9Compressor-Windows** and/or
**X9Compressor-Linux** from the run's *Artifacts*. Each zip has an INSTALL file.

To publish a release: Actions -> *Build X-9 Bass Synth Compressor* -> *Run workflow*, enter a version such as `v0.1.0`.

### Build it yourself
Requires CMake 3.22+, a C++17 compiler, and internet access (JUCE 8.0.4 is fetched on first configure).

**Windows** - Visual Studio 2022 or newer ("Desktop development with C++") and CMake:

    cmake -B build -A x64
    cmake --build build --config Release

**Linux** (Debian/Ubuntu package names):

    sudo apt install build-essential cmake git libasound2-dev libjack-jackd2-dev \
        libfreetype6-dev libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev \
        libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libgl1-mesa-dev
    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --parallel

Output: `build/X9Compressor_artefacts/Release/VST3/X-9 Bass Synth Compressor.vst3` and `.../Standalone/`.

### Tests
- `Tests/dsp_test.cpp` - DSP only, no JUCE (43 checks): gain computer, every model on a 303 line, ACCENT, SC FOCUS,
  SC HPF on an 808, sustain lift, SUB COMP / SUB DRIVE, MIX, BYPASS, CLIP, extreme settings, and every factory
  preset level-matched. `g++ -std=c++17 -O2 -ISource Tests/dsp_test.cpp -o dsp_test && ./dsp_test`
- `-DX9_BUILD_TESTS=ON` builds `X9Tests` (38 checks: every preset through the plug-in, bypass, external sidechain and
  its fallback, tempo-synced release, mono, odd block sizes, CC learn, state round trip, editor screenshots) and
  `X9HostTest` (loads the built .vst3 like a DAW).

### User manual
`docs/X9Compressor-User-Manual.pdf` is generated by `python3 docs/manual/make_manual.py` (needs `pip install reportlab pillow`).
Ranges and defaults come from `Source/Parameters.h` and the preset table from `Source/FactoryPresets.h`, so re-run it
after changing either. Panel pictures are cropped from `docs/images/editor.png` (written by `X9Tests`).

## License
X-9 Bass Synth Compressor is free software: GNU Affero General Public License v3.0 or later (see `LICENSE`).
It shares its UI code, fonts and preset system with Bassline YF-21 (same license).
JUCE is used under its AGPLv3 option. Fonts: SIL Open Font License (see `Resources/Fonts`).
See `THIRD-PARTY-NOTICES.md`.

Not affiliated with Roland. "VST" is a trademark of Steinberg Media Technologies GmbH.
