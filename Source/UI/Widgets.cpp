// X-9 Bass Synth Compressor - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "Widgets.h"

using namespace Theme;

juce::String groupTitleFor (const juce::String& paramId)
{
    const auto prefix = paramId.upToFirstOccurrenceOf ("_", false, false);
    for (const auto& g : Params::groups)
        if (prefix == g.prefix)
            return g.title;
    return prefix.toUpperCase();
}

juce::String paramTitle (int paramIndex)
{
    if (paramIndex < 0 || paramIndex >= Params::numParams) return {};
    const auto& s = Params::specs[paramIndex];
    return groupTitleFor (s.id) + " " + s.knob;
}

void showParamMenu (UiContext& ctx, juce::Component& target, int paramIndex, std::function<void()> reset)
{
    const int cc = ctx.proc.ccForParam (paramIndex);
    juce::PopupMenu m;
    m.addSectionHeader (Params::specs[paramIndex].name);
    m.addItem (1, "Learn MIDI CC...");
    m.addItem (2, cc >= 0 ? "Clear MIDI CC (CC " + juce::String (cc) + ")" : juce::String ("Clear MIDI CC"), cc >= 0);
    if (reset) m.addItem (3, "Reset to default");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&target),
                     [&ctx, paramIndex, reset, safe = juce::Component::SafePointer<juce::Component> (&target)] (int r)
                     {
                         if (safe == nullptr) return;
                         if (r == 1 && ctx.armKnobLearn) ctx.armKnobLearn (paramIndex);
                         if (r == 2) ctx.proc.clearCcForParam (paramIndex);
                         if (r == 3 && reset) reset();
                     });
}

//==============================================================================
Knob::Knob (UiContext& c, const char* paramId, juce::Colour accent, bool large)
    : ctx (c), paramIndex (X9AudioProcessor::paramIndexForId (paramId)), isLarge (large)
{
    jassert (paramIndex >= 0);
    const auto& spec = Params::specs[paramIndex];
    label = spec.knob;
    getProperties().set (learnProperty, paramIndex);

    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setTooltip (spec.name);
    slider.setMouseDragSensitivity (large ? 320 : 220);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (ctx.proc.apvts, spec.id, slider);
    slider.setDoubleClickReturnValue (true, spec.def);
    slider.onDragStart   = [this] { reportValue(); };
    slider.onValueChange = [this] { if (slider.isMouseButtonDown()) reportValue(); };
    slider.addMouseListener (this, false);
    addAndMakeVisible (slider);
}

Knob::~Knob() { slider.removeMouseListener (this); }

void Knob::reportValue()
{
    if (ctx.setLcd == nullptr) return;
    if (auto* p = ctx.proc.apvts.getParameter (Params::specs[paramIndex].id))
        ctx.setLcd (paramTitle (paramIndex) + "  " + p->getCurrentValueAsText(), cyan);
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
        showParamMenu (ctx, slider, paramIndex, [safe = juce::Component::SafePointer<Knob> (this)]
                       { if (safe) safe->slider.setValue (Params::specs[safe->paramIndex].def, juce::sendNotificationSync); });
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom (isLarge ? 22 : 15);
    const int size = juce::jmin (r.getWidth(), r.getHeight());
    slider.setBounds (r.withSizeKeepingCentre (size, size));
}

void Knob::paint (juce::Graphics& g)
{
    g.setColour (text);
    g.setFont (isLarge ? display (12.0f) : mono (10.0f));
    g.drawFittedText (label, getLocalBounds().removeFromBottom (isLarge ? 20 : 14), juce::Justification::centred, 1, 0.55f);
}

//==============================================================================
ParamToggle::ParamToggle (UiContext& c, const char* paramId, const juce::String& t, juce::Colour accent)
    : juce::TextButton (t), ctx (c), paramIndex (X9AudioProcessor::paramIndexForId (paramId))
{
    jassert (paramIndex >= 0);
    getProperties().set (learnProperty, paramIndex);
    setClickingTogglesState (true);
    setColour (juce::TextButton::buttonOnColourId, accent);
    setTooltip (Params::specs[paramIndex].name);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (ctx.proc.apvts, paramId, *this);
}

void ParamToggle::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showParamMenu (ctx, *this, paramIndex, {}); return; }
    juce::TextButton::mouseDown (e);
}

ParamCombo::ParamCombo (UiContext& c, const char* paramId, juce::Colour accent)
    : ctx (c), paramIndex (X9AudioProcessor::paramIndexForId (paramId))
{
    jassert (paramIndex >= 0);
    getProperties().set (learnProperty, paramIndex);
    const auto& spec = Params::specs[paramIndex];
    addItemList (juce::StringArray::fromTokens (spec.choices, "|", ""), 1);
    setColour (juce::ComboBox::outlineColourId, accent);
    setColour (juce::ComboBox::arrowColourId, accent);
    setTooltip (Params::specs[paramIndex].name);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (ctx.proc.apvts, paramId, *this);
}

void ParamCombo::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { showParamMenu (ctx, *this, paramIndex, {}); return; }
    juce::ComboBox::mouseDown (e);
}

//==============================================================================
void LcdDisplay::setText (const juce::String& t)
{
    if (t != text) { text = t; if (! showingMessage()) repaint(); }
}

void LcdDisplay::showMessage (const juce::String& t, juce::Colour c, int holdMs)
{
    message = t;
    messageColour = c;
    persistent = holdMs < 0;
    messageUntil = juce::Time::getMillisecondCounter() + static_cast<juce::uint32> (juce::jmax (0, holdMs));
    repaint();
}

void LcdDisplay::clearMessage() { message.clear(); persistent = false; repaint(); }

bool LcdDisplay::showingMessage() const
{
    return message.isNotEmpty() && (persistent || juce::Time::getMillisecondCounter() < messageUntil);
}

void LcdDisplay::tick()
{
    if (message.isNotEmpty() && ! showingMessage())
        clearMessage();
}

void LcdDisplay::paint (juce::Graphics& g)
{
    drawLcd (g, getLocalBounds().toFloat(), colour);
    const bool msg = showingMessage();
    g.setColour (msg ? messageColour : colour);
    g.setFont (mono (13.0f));
    g.drawFittedText ((msg ? message : text).toUpperCase(), getLocalBounds().reduced (12, 0).withTrimmedRight (onClick ? 12 : 0),
                      juce::Justification::centredLeft, 1, 0.8f);
    if (! msg && onClick)
    {
        juce::Path arrow;
        const float ax = static_cast<float> (getWidth()) - 14.0f, ay = static_cast<float> (getHeight()) * 0.5f;
        arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
        g.setColour (colour.withAlpha (0.6f));
        g.fillPath (arrow);
    }
}

//==============================================================================
void LevelMeter::setLevel (float peak)
{
    const float db = juce::Decibels::gainToDecibels (peak, -60.0f);
    const float target = juce::jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
    const float next = juce::jmax (target, level * 0.86f);
    if (std::abs (next - level) > 0.002f) { level = next; repaint(); }
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    juce::ColourGradient grad (cyan, 0.0f, r.getBottom(), pink, 0.0f, r.getY(), false);
    grad.addColour (0.75, orange);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, 2.0f);
    g.setColour (bg);
    g.fillRect (r.withHeight (r.getHeight() * (1.0f - level)));
}

//==============================================================================
GrDisplay::GrDisplay (UiContext& c) : ctx (c)
{
    setTooltip ("Gain reduction now, and the deepest reduction of the last 2 seconds. Click to reset the peak.");
}

void GrDisplay::tick()
{
    const float gr = ctx.proc.getGrDb();
    const auto now = juce::Time::getMillisecondCounter();
    if (gr < heldPeak || now - peakAt > 2000) { heldPeak = gr; peakAt = now; }
    const float display = std::round (gr * 10.0f) / 10.0f, pk = std::round (heldPeak * 10.0f) / 10.0f;
    const bool missing = ctx.proc.isSidechainMissing();
    if (! juce::exactlyEqual (display, shown) || ! juce::exactlyEqual (pk, shownPeak) || missing != shownMissing)
    {
        shown = display; shownPeak = pk; shownMissing = missing;
        repaint();
    }
}

void GrDisplay::paint (juce::Graphics& g)
{
    drawLcd (g, getLocalBounds().toFloat(), orange);
    auto r = getLocalBounds().reduced (10, 0);
    g.setColour (orange);
    g.setFont (mono (22.0f));
    const float v = shown > -0.05f ? 0.0f : shown;
    g.drawText (juce::String (v, 1), r.removeFromLeft (r.getWidth() - 40), juce::Justification::centredRight, false);
    g.setFont (mono (10.0f));
    auto tag = r.withTrimmedLeft (6);
    g.setColour (text.withAlpha (0.8f));
    g.drawText ("GR dB", tag.removeFromTop (getHeight() / 2).withTrimmedTop (3), juce::Justification::bottomLeft, false);
    g.setColour (shownMissing ? pink : cyan);
    g.drawText (shownMissing ? "NO SC" : juce::String (shownPeak > -0.05f ? 0.0f : shownPeak, 1),
                tag.withTrimmedBottom (3), juce::Justification::topLeft, false);

    // activity light: on while the compressor is working
    if (shown < -0.5f)
    {
        g.setColour (pink);
        g.fillEllipse (6.0f, getHeight() * 0.5f - 3.0f, 6.0f, 6.0f);
    }
}

//==============================================================================
void GrMeter::setGr (float db)
{
    const float next = juce::jmin (db, gr * 0.8f);   // fast down, eased back up
    const auto now = juce::Time::getMillisecondCounter();
    if (db < peak || now - peakAt > 1500) { peak = db; peakAt = now; }
    if (std::abs (next - gr) > 0.02f || std::abs (db - gr) > 0.02f) { gr = next; repaint(); }
}

void GrMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.0f, 6.0f);   // room for the scale's end labels
    auto bar = r.removeFromLeft (16.0f);
    constexpr float range = 24.0f;
    g.setColour (lcdBg);
    g.fillRoundedRectangle (bar, 2.0f);
    const float h = bar.getHeight() * juce::jlimit (0.0f, 1.0f, -gr / range);
    juce::ColourGradient grad (orange, 0.0f, bar.getY(), pink, 0.0f, bar.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (bar.withHeight (h), 2.0f);
    const float py = bar.getY() + bar.getHeight() * juce::jlimit (0.0f, 1.0f, -peak / range);
    g.setColour (text);
    g.fillRect (bar.getX(), py - 1.0f, bar.getWidth(), 2.0f);

    g.setFont (mono (10.0f));
    for (float db : { 0.0f, -3.0f, -6.0f, -9.0f, -12.0f, -18.0f, -24.0f })
    {
        const float y = bar.getY() + bar.getHeight() * (-db / range);
        g.setColour (dim.withAlpha (0.6f));
        g.fillRect (bar.getRight() + 2.0f, y, 4.0f, 1.0f);
        g.setColour (dim);
        g.drawText (juce::String (juce::roundToInt (db)), juce::Rectangle<float> (bar.getRight() + 8.0f, y - 6.0f, 30.0f, 12.0f),
                    juce::Justification::centredLeft, false);
    }
}

//==============================================================================
namespace
{
    constexpr float tLo = -60.0f, tHi = 6.0f;
}

juce::Point<float> TransferDisplay::toScreen (float inDb, float outDb) const
{
    auto a = getLocalBounds().toFloat().reduced (8.0f);
    const float x = a.getX() + a.getWidth() * (inDb - tLo) / (tHi - tLo);
    const float y = a.getBottom() - a.getHeight() * (juce::jlimit (tLo, tHi, outDb) - tLo) / (tHi - tLo);
    return { x, y };
}

void TransferDisplay::tick()
{
    const auto s = ctx.proc.currentSettings();
    const float d = ctx.proc.getDetectorDb();
    auto differs = [] (float a, float b) { return std::abs (a - b) > 1.0e-4f; };
    const bool changed = first || differs (s.thresholdDb, shown.thresholdDb) || differs (s.ratio, shown.ratio)
                      || differs (s.kneeDb, shown.kneeDb) || differs (s.makeupDb, shown.makeupDb)
                      || s.autoMakeup != shown.autoMakeup || s.model != shown.model
                      || std::abs (d - dotDb) > 0.3f || std::abs (ctx.proc.getAutoMakeupDb() - shownAuto) > 0.1f;
    if (changed) { shown = s; dotDb = d; shownAuto = ctx.proc.getAutoMakeupDb(); first = false; repaint(); }
}

void TransferDisplay::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    drawLcd (g, area, cyan);
    auto a = area.reduced (8.0f);

    // graticule every 12 dB
    g.setFont (mono (9.0f));
    for (float db = -48.0f; db <= 0.0f; db += 12.0f)
    {
        const auto p = toScreen (db, db);
        g.setColour (cyan.withAlpha (0.10f));
        g.fillRect (p.x, a.getY(), 1.0f, a.getHeight());
        g.fillRect (a.getX(), p.y, a.getWidth(), 1.0f);
        g.setColour (dim.withAlpha (0.7f));
        g.drawText (juce::String (juce::roundToInt (db)), juce::Rectangle<float> (p.x + 2.0f, a.getBottom() - 12.0f, 28.0f, 11.0f),
                    juce::Justification::centredLeft, false);
    }
    // unity line
    {
        juce::Path unity;
        unity.startNewSubPath (toScreen (tLo, tLo));
        unity.lineTo (toScreen (tHi, tHi));
        const float dashes[] = { 4.0f, 4.0f };
        juce::Path dashed;
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, unity, dashes, 2);
        g.setColour (dim.withAlpha (0.5f));
        g.fillPath (dashed);
    }
    const float knee = x9::modelKnee (shown.model, shown.kneeDb);
    const float makeup = shown.makeupDb + shownAuto;
    // threshold marker
    const auto tp = toScreen (shown.thresholdDb, tLo);
    g.setColour (pink.withAlpha (0.35f));
    g.fillRect (tp.x, a.getY(), 1.0f, a.getHeight());

    juce::Path curve;
    for (int i = 0; i <= 132; ++i)
    {
        const float in = tLo + (tHi - tLo) * static_cast<float> (i) / 132.0f;
        const float out = in + x9::gainComputer (in, shown.thresholdDb, shown.ratio, knee) + makeup;
        const auto p = toScreen (in, out);
        if (i == 0) curve.startNewSubPath (p); else curve.lineTo (p);
    }
    g.saveState();
    g.reduceClipRegion (a.toNearestInt());
    g.setColour (cyan.withAlpha (0.25f));
    g.strokePath (curve, juce::PathStrokeType (4.0f));
    g.setColour (cyan);
    g.strokePath (curve, juce::PathStrokeType (1.8f));

    if (dotDb > tLo)
    {
        const float in = juce::jmin (dotDb, tHi);
        const auto p = toScreen (in, in + x9::gainComputer (in, shown.thresholdDb, shown.ratio, knee) + makeup);
        g.setColour (orange.withAlpha (0.3f));
        g.fillEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre (p));
        g.setColour (orange);
        g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (p));
    }
    g.restoreState();

    g.setColour (dim);
    g.setFont (mono (9.0f));
    g.drawText ("OUT", a.withHeight (12.0f).translated (2.0f, 0.0f), juce::Justification::centredLeft, false);
    g.drawText ("IN", a.withTrimmedTop (a.getHeight() - 24.0f).withHeight (11.0f), juce::Justification::centredRight, false);
}

//==============================================================================
void HistoryDisplay::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    drawLcd (g, area, cyan);
    auto a = area.reduced (6.0f);
    const int n = static_cast<int> (frames.size());
    ctx.proc.copyHistory (frames.data(), n);

    g.setColour (cyan.withAlpha (0.10f));     // graticule: 0.5 s columns, 12 dB rows
    for (int i = 1; i < 6; ++i)
        g.fillRect (a.getX() + a.getWidth() * i / 6.0f, a.getY(), 1.0f, a.getHeight());
    for (int i = 1; i < 4; ++i)
        g.fillRect (a.getX(), a.getY() + a.getHeight() * i / 4.0f, a.getWidth(), 1.0f);

    constexpr float levelRange = 48.0f, grRange = 24.0f;
    auto levelY = [&] (float db) { return a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (db + levelRange) / levelRange); };
    auto grY    = [&] (float db) { return a.getY() + a.getHeight() * juce::jlimit (0.0f, 1.0f, -db / grRange); };
    auto xAt    = [&] (int i) { return a.getX() + a.getWidth() * static_cast<float> (i) / static_cast<float> (n - 1); };

    juce::Path in, out, gr;
    in.startNewSubPath (a.getX(), a.getBottom());
    gr.startNewSubPath (a.getX(), a.getY());
    for (int i = 0; i < n; ++i)
    {
        const auto& f = frames[static_cast<size_t> (i)];
        in.lineTo (xAt (i), levelY (f.inDb));
        gr.lineTo (xAt (i), grY (f.grDb));
        if (i == 0) out.startNewSubPath (xAt (i), levelY (f.outDb)); else out.lineTo (xAt (i), levelY (f.outDb));
    }
    in.lineTo (a.getRight(), a.getBottom());
    in.closeSubPath();
    juce::Path grLine (gr);
    gr.lineTo (a.getRight(), a.getY());
    gr.closeSubPath();

    g.setColour (cyan.withAlpha (0.16f));
    g.fillPath (in);
    g.setColour (cyan.withAlpha (0.25f));
    g.strokePath (out, juce::PathStrokeType (4.0f));
    g.setColour (cyan);
    g.strokePath (out, juce::PathStrokeType (1.4f));
    g.setColour (pink.withAlpha (0.22f));
    g.fillPath (gr);
    g.setColour (pink);
    g.strokePath (grLine, juce::PathStrokeType (1.4f));

    g.setFont (mono (9.0f));
    g.setColour (pink.withAlpha (0.8f));
    g.drawText ("GR", a.reduced (4.0f, 2.0f), juce::Justification::topRight, false);
    g.setColour (cyan.withAlpha (0.8f));
    g.drawText ("IN / OUT", a.reduced (4.0f, 2.0f), juce::Justification::bottomRight, false);
}

//==============================================================================
LearnOverlay::LearnOverlay (UiContext& c, juce::Component& r) : ctx (c), root (r) {}

std::vector<std::pair<int, juce::Rectangle<int>>> LearnOverlay::targets()
{
    std::vector<std::pair<int, juce::Rectangle<int>>> out;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
    {
        for (auto* child : c.getChildren())
        {
            if (child == this || ! child->isVisible()) continue;
            if (child->getProperties().contains (learnProperty))
                out.emplace_back (static_cast<int> (child->getProperties()[learnProperty]),
                                  getLocalArea (child, child->getLocalBounds()));
            else
                walk (*child);
        }
    };
    walk (root);
    return out;
}

void LearnOverlay::paint (juce::Graphics& g)
{
    g.fillAll (bg.withAlpha (0.45f));
    const int armed = ctx.proc.getArmedCcParam();
    for (const auto& [param, r] : targets())
    {
        const bool isArmed = param == armed;
        const int cc = ctx.proc.ccForParam (param);
        const bool mapped = cc >= 0;
        const auto rf = r.toFloat().reduced (1.0f);
        if (isArmed)
        {
            g.setColour (learn.withAlpha (0.28f));
            g.fillRoundedRectangle (rf, 4.0f);
        }
        g.setColour (learn.withAlpha (isArmed ? 1.0f : (mapped ? 0.85f : 0.4f)));
        g.drawRoundedRectangle (rf, 4.0f, isArmed ? 2.5f : 1.2f);

        const juce::String badge = isArmed ? "MOVE CC" : (mapped ? "CC " + juce::String (cc) : juce::String ("--"));
        g.setFont (mono (10.0f));
        const int bw = juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), badge) + 8;
        auto br = juce::Rectangle<int> (r.getRight() - bw - 2, r.getY() + 2, bw, 13).toFloat();
        g.setColour (mapped || isArmed ? learn : panelLo);
        g.fillRoundedRectangle (br, 3.0f);
        g.setColour (mapped || isArmed ? bg : dim);
        g.drawText (badge, br.toNearestInt(), juce::Justification::centred, false);
    }
}

void LearnOverlay::mouseDown (const juce::MouseEvent& e)
{
    // smallest target under the mouse (a toggle inside a panel beats the panel)
    int best = -1, bestArea = 1 << 30;
    for (const auto& [param, r] : targets())
        if (r.contains (e.getPosition()) && r.getWidth() * r.getHeight() < bestArea)
        {
            best = param;
            bestArea = r.getWidth() * r.getHeight();
        }

    if (best >= 0 && e.mods.isPopupMenu())
        ctx.proc.clearCcForParam (best);
    else if (best >= 0 && ctx.proc.getArmedCcParam() != best)
    {
        ctx.proc.armCcLearn (best);
        if (onArmed) onArmed (best);
    }
    else
    {
        ctx.proc.armCcLearn (-1);
        if (onCancelled) onCancelled();
    }
    repaint();
}
