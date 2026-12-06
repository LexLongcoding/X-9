// X-9 Bass Synth Compressor - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "Theme.h"
#include "../PluginProcessor.h"
#include <functional>
#include <memory>

// Shared by every widget: the processor plus callbacks into the editor.
struct UiContext
{
    explicit UiContext (X9AudioProcessor& p) : proc (p) {}

    X9AudioProcessor& proc;
    bool learnMode = false;
    std::function<void (const juce::String&, juce::Colour)> setLcd;
    std::function<void (int param)> armKnobLearn;    // from a control's right-click menu
};

// Any control bound to a parameter carries this property; MIDI learn finds them by it.
constexpr const char* learnProperty = "x9Param";

juce::String groupTitleFor (const juce::String& paramId);
juce::String paramTitle (int paramIndex);           // "COMP THRESHOLD"
void showParamMenu (UiContext&, juce::Component& target, int paramIndex, std::function<void()> reset);

//==============================================================================
// A parameter knob with its label underneath; right-click for MIDI CC learn.
class Knob : public juce::Component
{
public:
    Knob (UiContext&, const char* paramId, juce::Colour accent, bool large = false);
    ~Knob() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;   // via listener on the slider
    void setHelp (const juce::String& t) { slider.setTooltip (juce::String (Params::specs[paramIndex].name) + " - " + t); }

private:
    void reportValue();

    UiContext& ctx;
    const int paramIndex;
    const bool isLarge;
    juce::String label;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Latching button bound to a bool parameter (AUTO, SYNC, CLIP, BYPASS ...).
class ParamToggle : public juce::TextButton
{
public:
    ParamToggle (UiContext&, const char* paramId, const juce::String& text, juce::Colour accent);
    void mouseDown (const juce::MouseEvent&) override;

private:
    UiContext& ctx;
    const int paramIndex;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

// Drop-down bound to a choice parameter.
class ParamCombo : public juce::ComboBox
{
public:
    ParamCombo (UiContext&, const char* paramId, juce::Colour accent);
    void mouseDown (const juce::MouseEvent&) override;

private:
    UiContext& ctx;
    const int paramIndex;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

//==============================================================================
// LCD showing a name ("PRESET 03 // 303 SQUELCH TAMER *"), temporarily replaced by
// messages (knob values, MIDI learn). Click for its menu.
class LcdDisplay : public juce::Component
{
public:
    explicit LcdDisplay (juce::Colour c = Theme::cyan) : colour (c) {}
    void setText (const juce::String& t);
    void showMessage (const juce::String& t, juce::Colour c, int holdMs = 2500);   // holdMs < 0: until cleared
    void clearMessage();
    void tick();
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }

    std::function<void()> onClick;

private:
    juce::Colour colour;
    juce::String text, message;
    juce::Colour messageColour { Theme::cyan };
    juce::uint32 messageUntil = 0;
    bool persistent = false;
    bool showingMessage() const;
};

class LevelMeter : public juce::Component
{
public:
    void setLevel (float linearPeak);
    void paint (juce::Graphics&) override;

private:
    float level = 0.0f;
};

// Header LCD (where YF-21 shows its tempo): gain reduction now and the held peak.
class GrDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit GrDisplay (UiContext&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { heldPeak = 0.0f; repaint(); }
    void tick();

private:
    UiContext& ctx;
    float shown = 1.0f, heldPeak = 0.0f, shownPeak = 1.0f;
    juce::uint32 peakAt = 0;
    bool shownMissing = false;
};

// Vertical gain-reduction meter: grows down from the top, 0 .. -24 dB, with a peak tick.
class GrMeter : public juce::Component
{
public:
    void setGr (float db);
    void paint (juce::Graphics&) override;

private:
    float gr = 0.0f, peak = 0.0f;
    juce::uint32 peakAt = 0;
};

// Transfer curve (input dB -> output dB) with the threshold, knee and makeup, and a dot
// where the detector is right now.
class TransferDisplay : public juce::Component
{
public:
    explicit TransferDisplay (UiContext& c) : ctx (c) {}
    void paint (juce::Graphics&) override;
    void tick();

private:
    juce::Point<float> toScreen (float inDb, float outDb) const;
    UiContext& ctx;
    x9::Settings shown;
    float dotDb = -100.0f, shownAuto = 0.0f;
    bool first = true;
};

// Scrolling 3 s history: input level (filled), output level (line), gain reduction (from the top).
class HistoryDisplay : public juce::Component
{
public:
    explicit HistoryDisplay (UiContext& c) : ctx (c) {}
    void paint (juce::Graphics&) override;
    void tick() { repaint(); }

private:
    UiContext& ctx;
    std::array<X9AudioProcessor::Frame, X9AudioProcessor::historySize> frames {};
};
// MIDI learn mode: dims the editor, outlines every learnable control with its CC.
// Click one, then move a knob / fader on your controller. Right-click clears.
class LearnOverlay : public juce::Component
{
public:
    LearnOverlay (UiContext&, juce::Component& root);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

    std::function<void (int param)> onArmed;
    std::function<void()> onCancelled;

private:
    std::vector<std::pair<int, juce::Rectangle<int>>> targets();
    UiContext& ctx;
    juce::Component& root;
};
