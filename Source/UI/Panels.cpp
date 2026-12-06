// X-9 Bass Synth Compressor - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "Panels.h"

using namespace Theme;

void Panel::grid (juce::Rectangle<int> area, int cols, std::initializer_list<juce::Component*> items)
{
    const int n = static_cast<int> (items.size());
    const int rows = (n + cols - 1) / cols;
    const int cw = area.getWidth() / cols, ch = area.getHeight() / juce::jmax (1, rows);
    int i = 0;
    for (auto* c : items)
    {
        if (c != nullptr)
            c->setBounds (area.getX() + (i % cols) * cw, area.getY() + (i / cols) * ch, cw, ch);
        ++i;
    }
}

//==============================================================================
InputPanel::InputPanel (UiContext& c) : Panel (c, "INPUT", orange, orange)
{
    gain = &add<Knob> (ctx, "in_gain", orange, true);
    gain->setHelp ("Input gain: drives the signal into the compressor (and its colour)");
    addAndMakeVisible (meter);
}

void InputPanel::resized()
{
    auto r = getLocalBounds().reduced (12, 0);
    r.removeFromTop (titleH + 6);
    r.removeFromBottom (12);
    meter.setBounds (r.removeFromRight (14));
    r.removeFromRight (8);
    readout = r.removeFromBottom (28);
    r.removeFromBottom (10);
    gain->setBounds (r.withSizeKeepingCentre (r.getWidth(), juce::jmin (r.getHeight(), 150)));
}

void InputPanel::tick()
{
    const float pk = ctx.proc.getInMeter();
    meter.setLevel (pk);
    const float db = juce::Decibels::gainToDecibels (pk, -100.0f);
    const auto now = juce::Time::getMillisecondCounter();
    if (db > peakDb || now - peakAt > 1500) { peakDb = db; peakAt = now; }
    const float shownNow = std::round (peakDb * 10.0f) / 10.0f;
    if (! juce::exactlyEqual (shownNow, shownDb)) { shownDb = shownNow; repaint (readout); }
}

void InputPanel::paint (juce::Graphics& g)
{
    Panel::paint (g);
    drawLcd (g, readout.toFloat(), orange);
    g.setFont (mono (13.0f));
    g.setColour (shownDb > -0.5f ? pink : orange);
    g.drawText (shownDb <= -99.0f ? juce::String ("-INF") : juce::String (shownDb, 1), readout.reduced (8, 0),
                juce::Justification::centredLeft, false);
    g.setFont (mono (10.0f));
    g.setColour (dim);
    g.drawText ("PEAK dB", readout.reduced (8, 0), juce::Justification::centredRight, false);
}

//==============================================================================
namespace
{
    const char* modelHints[Params::numModels] = {
        "VCA // CLEAN AND EXACT - THE ALL-ROUNDER",
        "OPTO // SMOOTH, RELEASE FOLLOWS THE NOTE - 808 TAILS",
        "FET // FAST AND GRABBY, ODD-HARMONIC BITE - ACID",
        "DIODE // WIDE KNEE, WARM EVEN HARMONICS - 303 SQUASH" };
}

CompPanel::CompPanel (UiContext& c) : Panel (c, "COMPRESSOR", cyan, pink)
{
    model   = &add<ParamCombo> (ctx, "cmp_model", cyan);
    thresh  = &add<Knob> (ctx, "cmp_thresh", cyan, true);
    ratio   = &add<Knob> (ctx, "cmp_ratio", pink, true);
    attack  = &add<Knob> (ctx, "cmp_attack", cyan);
    release = &add<Knob> (ctx, "cmp_release", cyan);
    knee    = &add<Knob> (ctx, "cmp_knee", cyan);
    accentK = &add<Knob> (ctx, "cmp_accent", pink);
    makeup  = &add<Knob> (ctx, "cmp_makeup", pink);
    autoMk  = &add<ParamToggle> (ctx, "cmp_auto", "AUTO", pink);
    relSync = &add<ParamToggle> (ctx, "cmp_relsync", "SYNC", cyan);
    relDiv  = &add<ParamCombo> (ctx, "cmp_reldiv", cyan);
    accentK->setHelp ("Accent pass. Low: peak detection flattens 303 accents and resonance spikes. "
                         "High: RMS detection lets accents and transients punch through.");
    autoMk->setTooltip ("Auto makeup: follows the average gain reduction and adds it back, so the output stays "
                        "level with the input (fair A/B against bypass)");
    relSync->setTooltip ("Release follows the DAW's tempo (division on the right)");
}

void CompPanel::resized()
{
    auto r = getLocalBounds().reduced (12, 0);
    model->setBounds (r.getRight() - 150, 9, 150, 24);
    r.removeFromTop (titleH + 6);
    hintArea = r.removeFromBottom (22);
    r.removeFromBottom (2);
    auto big = r.removeFromLeft (r.getWidth() * 42 / 100);
    grid (big.withSizeKeepingCentre (big.getWidth(), juce::jmin (big.getHeight(), 180)), 2, { thresh, ratio });
    r.removeFromLeft (8);

    const int cw = r.getWidth() / 3, ch = r.getHeight() / 2;
    grid (r, 3, { attack, release, knee, accentK, makeup, nullptr });
    auto cell = juce::Rectangle<int> (r.getX() + 2 * cw, r.getY() + ch, cw, ch).reduced (10, 0);
    auto stack = cell.withSizeKeepingCentre (cell.getWidth(), 24 * 3 + 2 * 7);
    autoMk->setBounds (stack.removeFromTop (24));
    stack.removeFromTop (7);
    relSync->setBounds (stack.removeFromTop (24));
    stack.removeFromTop (7);
    relDiv->setBounds (stack.removeFromTop (24));
}

void CompPanel::tick()
{
    auto& apvts = ctx.proc.apvts;
    const bool synced = apvts.getRawParameterValue ("cmp_relsync")->load() >= 0.5f;
    release->setEnabled (! synced);
    relDiv->setEnabled (synced);
    const int m = static_cast<int> (apvts.getRawParameterValue ("cmp_model")->load());
    if (m != shownModel) { shownModel = m; repaint (hintArea); }
}

void CompPanel::paint (juce::Graphics& g)
{
    Panel::paint (g);
    g.setColour (dim);
    g.setFont (mono (10.0f));
    g.drawFittedText (modelHints[juce::jlimit (0, Params::numModels - 1, shownModel)], hintArea,
                      juce::Justification::centred, 1, 0.8f);
}

//==============================================================================
TransferPanel::TransferPanel (UiContext& c) : Panel (c, "TRANSFER // GR", cyan, cyan), curve (c)
{
    addAndMakeVisible (curve);
    addAndMakeVisible (grMeter);
}

void TransferPanel::resized()
{
    auto r = getLocalBounds().reduced (12, 0);
    r.removeFromTop (titleH + 6);
    r.removeFromBottom (12);
    const int side = r.getHeight();
    curve.setBounds (r.removeFromLeft (side));
    r.removeFromLeft (14);
    grMeter.setBounds (r.removeFromLeft (50));
    r.removeFromLeft (8);
    readout = r;
}

void TransferPanel::tick()
{
    curve.tick();
    const float gr = ctx.proc.getGrDb();
    grMeter.setGr (gr);
    const auto s = ctx.proc.currentSettings();
    auto db = [] (float lin) { const float d = juce::Decibels::gainToDecibels (lin, -100.0f);
                               return d <= -99.0f ? juce::String ("-INF") : juce::String (d, 1); };
    juce::String next[4] = {
        "IN   " + db (ctx.proc.getInMeter()),
        "OUT  " + db (ctx.proc.getOutMeter()),
        "MKUP " + juce::String (s.makeupDb + ctx.proc.getAutoMakeupDb(), 1) + (s.autoMakeup ? " A" : ""),
        "SC   " + juce::String (ctx.proc.isSidechainMissing() ? "NO INPUT" : (s.externalSidechain ? "EXT" : "INT"))
              + (s.listen ? " LISTEN" : "") };
    bool changed = false;
    for (int i = 0; i < 4; ++i)
        if (next[i] != lines[i]) { lines[i] = next[i]; changed = true; }
    if (changed) repaint (readout);
}

void TransferPanel::paint (juce::Graphics& g)
{
    Panel::paint (g);
    drawLcd (g, readout.toFloat(), cyan);
    auto r = readout.reduced (8, 10);
    const int h = r.getHeight() / 4;
    g.setFont (mono (12.0f));
    for (int i = 0; i < 4; ++i)
    {
        const bool warn = i == 3 && (lines[3].contains ("NO INPUT") || lines[3].contains ("LISTEN"));
        g.setColour (warn ? pink : (i == 2 ? orange : cyan));
        g.drawFittedText (lines[i], r.removeFromTop (h), juce::Justification::centredLeft, 1, 0.7f);
    }
}

//==============================================================================
SidechainPanel::SidechainPanel (UiContext& c) : Panel (c, "SIDECHAIN", orange, orange)
{
    source = &add<ParamCombo> (ctx, "sc_source", orange);
    listen = &add<ParamToggle> (ctx, "sc_listen", "LISTEN", pink);
    for (auto* id : { "sc_hpf", "sc_focus", "sc_amount" })
        add<Knob> (ctx, id, orange);
    source->setTooltip ("INTERNAL: the bass itself drives the compressor. EXTERNAL: the plug-in's sidechain input "
                        "(route a kick there to duck the bass)");
    listen->setTooltip ("Hear what the detector hears (after SC HPF and FOCUS)");
    help (owned[2].get(), "Sidechain high-pass: stops the sub from pumping the compressor");
    help (owned[3].get(), "Focus frequency: put it on the 303's squelch to make the detector react to the resonance");
    help (owned[4].get(), "Focus boost: how much the detector hears the focus band");
}

void SidechainPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 0);
    source->setBounds (r.getRight() - 112, 9, 112, 24);
    listen->setBounds (r.getRight() - 112 - 8 - 62, 11, 62, 20);
    r.removeFromTop (titleH + 6);
    r.removeFromBottom (12);
    grid (r, 3, { owned[2].get(), owned[3].get(), owned[4].get() });
}

//==============================================================================
LowEndPanel::LowEndPanel (UiContext& c) : Panel (c, "LOW END // 808", pink, pink)
{
    for (auto* id : { "low_xover", "low_comp", "low_drive", "low_level" })
        add<Knob> (ctx, id, pink);
    help (owned[0].get(), "Crossover: everything below is the sub band");
    help (owned[1].get(), "How much of the gain reduction reaches the sub band. 0 = the sub is never compressed");
    help (owned[2].get(), "Saturates the sub band: adds harmonics so an 808 is heard on small speakers");
    help (owned[3].get(), "Sub band level");
}

void LowEndPanel::resized()
{
    auto r = getLocalBounds().reduced (10, 0);
    r.removeFromTop (titleH + 6);
    r.removeFromBottom (12);
    grid (r, 4, { owned[0].get(), owned[1].get(), owned[2].get(), owned[3].get() });
}

//==============================================================================
HistoryPanel::HistoryPanel (UiContext& c) : Panel (c, "GR HISTORY", cyan, cyan), history (c)
{
    addAndMakeVisible (history);
}

void HistoryPanel::resized()
{
    auto r = getLocalBounds().reduced (12, 0);
    r.removeFromTop (titleH + 4);
    r.removeFromBottom (12);
    history.setBounds (r);
}

//==============================================================================
OutputPanel::OutputPanel (UiContext& c) : Panel (c, "OUTPUT", pink, pink)
{
    clip = &add<ParamToggle> (ctx, "out_clip", "CLIP", pink);
    for (auto* id : { "out_drive", "out_mix", "out_gain" })
        add<Knob> (ctx, id, pink);
    clip->setTooltip ("Soft clipper: the output never goes over 0 dBFS");
    help (owned[1].get(), "Saturation on the compressed signal");
    help (owned[2].get(), "Dry / wet: below 100% = parallel compression");
    addAndMakeVisible (meter);
}

void OutputPanel::resized()
{
    auto r = getLocalBounds().reduced (12, 0);
    clip->setBounds (r.getRight() - 52, 11, 52, 20);
    r.removeFromTop (titleH + 6);
    r.removeFromBottom (12);
    meter.setBounds (r.removeFromRight (14));
    r.removeFromRight (10);
    grid (r, 3, { owned[1].get(), owned[2].get(), owned[3].get() });
}
