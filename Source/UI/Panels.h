// X-9 Bass Synth Compressor - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later

#pragma once
#include "Widgets.h"
#include <vector>

// A panel in the Bassline YF-21 / Decu6000 style: coloured top bar, title, controls.
class Panel : public juce::Component
{
public:
    Panel (UiContext& c, juce::String t, juce::Colour a, juce::Colour a2) : ctx (c), title (std::move (t)), accent (a), accent2 (a2) {}
    void paint (juce::Graphics& g) override { Theme::drawPanel (g, getLocalBounds(), title, accent, accent2); }
    virtual void tick() {}

protected:
    template <typename T, typename... Args>
    T& add (Args&&... args)
    {
        auto c = std::make_unique<T> (std::forward<Args> (args)...);
        auto& ref = *c;
        addAndMakeVisible (ref);
        owned.push_back (std::move (c));
        return ref;
    }
    // lays components out in a grid of equal cells
    static void grid (juce::Rectangle<int> area, int cols, std::initializer_list<juce::Component*> items);
    static constexpr int titleH = 34;   // top bar + title row
    static void help (juce::Component* c, const juce::String& t)
    {
        if (auto* k = dynamic_cast<Knob*> (c)) k->setHelp (t);
        else if (auto* s = dynamic_cast<juce::SettableTooltipClient*> (c)) s->setTooltip (t);
    }

    UiContext& ctx;
    juce::String title;
    juce::Colour accent, accent2;
    std::vector<std::unique_ptr<juce::Component>> owned;
};

//==============================================================================
class InputPanel : public Panel
{
public:
    explicit InputPanel (UiContext&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;

private:
    Knob* gain = nullptr;
    LevelMeter meter;
    juce::Rectangle<int> readout, scaleArea;
    float peakDb = -100.0f, shownDb = 1.0f;
    juce::uint32 peakAt = 0;
};

class CompPanel : public Panel
{
public:
    explicit CompPanel (UiContext&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;

private:
    ParamCombo* model = nullptr;
    Knob *thresh = nullptr, *ratio = nullptr, *attack = nullptr, *release = nullptr, *knee = nullptr,
         *accentK = nullptr, *makeup = nullptr;
    ParamToggle *autoMk = nullptr, *relSync = nullptr;
    ParamCombo* relDiv = nullptr;
    juce::Rectangle<int> hintArea;
    int shownModel = -1;
};

class TransferPanel : public Panel
{
public:
    explicit TransferPanel (UiContext&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;

private:
    TransferDisplay curve;
    GrMeter grMeter;
    juce::Rectangle<int> readout;
    juce::String lines[4];
};

class SidechainPanel : public Panel
{
public:
    explicit SidechainPanel (UiContext&);
    void resized() override;

private:
    ParamCombo* source = nullptr;
    ParamToggle* listen = nullptr;
};

class LowEndPanel : public Panel
{
public:
    explicit LowEndPanel (UiContext&);
    void resized() override;
};

class HistoryPanel : public Panel
{
public:
    explicit HistoryPanel (UiContext&);
    void resized() override;
    void tick() override { history.tick(); }

private:
    HistoryDisplay history;
};

class OutputPanel : public Panel
{
public:
    explicit OutputPanel (UiContext&);
    void resized() override;
    void tick() override { meter.setLevel (ctx.proc.getOutMeter()); }

private:
    ParamToggle* clip = nullptr;
    LevelMeter meter;
};
