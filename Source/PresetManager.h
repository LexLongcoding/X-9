// X-9 Bass Synth Compressor - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <vector>

// Presets = every parameter with Params::Spec::inPatch, saved by name. Factory presets
// are built in (FactoryPresets.h); user presets are .x9preset files (small XML) in:
//   Windows  %APPDATA%\X-9 Bass Synth Compressor\Presets
//   macOS    ~/Library/X-9 Bass Synth Compressor/Presets
//   Linux    ~/.config/X-9 Bass Synth Compressor/Presets
// BYPASS, sidechain LISTEN and MIDI CC assignments are NOT part of a preset.
//
// Values are stored in real units (dB, Hz, seconds...) by parameter ID, so presets
// survive range changes, and parameters a preset doesn't mention load at their defaults.
// (Same system as Bassline YF-21's patches.)
class PresetManager : private juce::AudioProcessorValueTreeState::Listener
{
public:
    struct Entry
    {
        juce::String name;
        bool factory = false;
        int factoryIndex = -1;
        juce::File file;
    };

    explicit PresetManager (juce::AudioProcessorValueTreeState&);
    ~PresetManager() override;

    static juce::File getUserFolder();
    static constexpr const char* fileExtension = ".x9preset";

    void refresh();                                   // rescan factory + user patches
    const std::vector<Entry>& getEntries() const      { return entries; }
    int  getNumFactory() const;

    bool load (int index);                            // returns false if the file couldn't be read
    void loadNext (int direction);                    // +1 / -1, wraps
    bool saveUser (const juce::String& name);         // overwrites a user patch of the same name
    bool deleteUser (int index);
    bool userPatchExists (const juce::String& name) const;

    int  getCurrentIndex() const                      { return currentIndex; }
    juce::String getCurrentName() const               { return currentName; }
    bool isModified() const                           { return modified.load(); }
    bool isCurrentUserPatch() const;

    // Patch number shown on the LCD ("PRESET 07"), 1-based; 0 if not in the list.
    int  getDisplayNumber() const                     { return currentIndex + 1; }

    // Session state (saved with the DAW project).
    void restoreSession (const juce::String& name, bool wasModified);

    static juce::String sanitiseName (const juce::String&);

private:
    void parameterChanged (const juce::String&, float) override;
    void applyValues (const std::vector<std::pair<juce::String, float>>& values);
    void selectByName (const juce::String& name, bool factoryFirst);

    juce::AudioProcessorValueTreeState& state;
    std::vector<Entry> entries;
    int currentIndex = 0;
    juce::String currentName { "INIT" };
    std::atomic<bool> modified { false };
    std::atomic<bool> applying { false };   // CC moves can notify from the audio thread
};
