// X-9 Bass Synth Compressor - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/Theme.h"
#include "UI/Widgets.h"
#include "UI/Panels.h"

// One page, Bassline YF-21 style: header (logo, GR readout, bypass, preset LCD, MIDI learn),
// then two rows of panels. Laid out on a fixed 1280x640 canvas, scaled to the window.
class X9AudioProcessorEditor : public juce::AudioProcessorEditor,
                               private juce::Timer
{
public:
    explicit X9AudioProcessorEditor (X9AudioProcessor&);
    ~X9AudioProcessorEditor() override;

    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void setLearnMode (bool on);

private:
    class Canvas : public juce::Component
    {
    public:
        void paint (juce::Graphics&) override;
    private:
        juce::Image background;
    };

    void timerCallback() override;
    void armKnobLearn (int param);
    void setLcd (const juce::String& t, juce::Colour c = Theme::cyan)
    {
        lcd.showMessage (t, c, ctx.learnMode && c == Theme::learn ? -1 : 2500);
    }
    void showPresetMenu();
    void saveAsDialog();
    void saveTo (const juce::String& name);
    void confirmDelete();
    void updatePresetText();

    X9AudioProcessor& comp;
    Theme::FontKeeper fonts;
    Theme::LookAndFeel lnf;
    UiContext ctx;

    Canvas canvas;
    GrDisplay grDisplay;
    ParamToggle bypassButton;
    LcdDisplay lcd;
    juce::ArrowButton prevPreset { "prev", 0.5f, Theme::orange }, nextPreset { "next", 0.0f, Theme::orange };
    juce::TextButton learnButton { "MIDI LEARN" };

    InputPanel input;
    CompPanel compressor;
    TransferPanel transfer;
    SidechainPanel sidechain;
    LowEndPanel lowEnd;
    HistoryPanel history;
    OutputPanel output;
    LearnOverlay overlay;
    juce::TooltipWindow tooltips { this, 700 };

    int seenCcLearnCount = 0, tickCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (X9AudioProcessorEditor)
};
