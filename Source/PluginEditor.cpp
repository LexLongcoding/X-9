// X-9 Bass Synth Compressor - Copyright (C) 2026 LexLongcoding
// SPDX-License-Identifier: AGPL-3.0-or-later

#include "PluginEditor.h"
#include "FactoryPresets.h"

using namespace Theme;

namespace
{
    constexpr int row1Y = 105, row1H = 290;
    constexpr int row2Y = row1Y + row1H + 10, row2H = 215;
}

//==============================================================================
void X9AudioProcessorEditor::Canvas::paint (juce::Graphics& g)
{
    if (background.isNull())
    {
        background = juce::Image (juce::Image::RGB, designWidth, designHeight, true);
        juce::Graphics bgG (background);
        bgG.fillAll (bg);
        bgG.setColour (cyan.withAlpha (0.035f));   // scanlines
        for (int y = 0; y < designHeight; y += 3)
            bgG.fillRect (0, y, designWidth, 1);

        // logo
        auto logo = juce::Rectangle<int> (20, 20, 520, 40);
        bgG.setFont (display (32.0f, true));
        const juce::String word ("X-9 ");
        const int w = juce::GlyphArrangement::getStringWidthInt (bgG.getCurrentFont(), word);
        bgG.setColour (pink.withAlpha (0.35f));
        bgG.drawText (word, logo.translated (0, 1), juce::Justification::centredLeft, false);
        bgG.setColour (pink);
        bgG.drawText (word, logo, juce::Justification::centredLeft, false);
        bgG.setColour (orange);
        bgG.drawText ("COMPRESSOR", logo.withTrimmedLeft (w), juce::Justification::centredLeft, false);
        bgG.setColour (text);
        bgG.setFont (mono (11.0f));
        bgG.drawText ("BASS SYNTH COMPRESSOR // TUNED FOR 303 ACID + 808 SUB", 21, 60, 520, 14, juce::Justification::centredLeft, false);

        // tri-colour bar
        const int barY = 82, x0 = 20, bw = designWidth - 40;
        bgG.setColour (orange); bgG.fillRect (x0, barY, bw * 3 / 6, 3);
        bgG.setColour (pink);   bgG.fillRect (x0 + bw * 3 / 6, barY, bw * 2 / 6, 3);
        bgG.setColour (cyan);   bgG.fillRect (x0 + bw * 5 / 6, barY, bw - bw * 5 / 6, 3);
    }
    g.drawImageAt (background, 0, 0);
}

//==============================================================================
X9AudioProcessorEditor::X9AudioProcessorEditor (X9AudioProcessor& p)
    : AudioProcessorEditor (p), comp (p), ctx (p),
      grDisplay (ctx), bypassButton (ctx, "out_bypass", "BYPASS", pink),
      input (ctx), compressor (ctx), transfer (ctx), sidechain (ctx), lowEnd (ctx), history (ctx), output (ctx),
      overlay (ctx, canvas)
{
    setLookAndFeel (&lnf);
    setWantsKeyboardFocus (true);

    ctx.setLcd       = [this] (const juce::String& t, juce::Colour c) { setLcd (t, c); };
    ctx.armKnobLearn = [this] (int param) { armKnobLearn (param); };

    addAndMakeVisible (canvas);
    canvas.setBounds (0, 0, designWidth, designHeight);

    bypassButton.setTooltip ("Bypass (the same switch as your DAW's bypass)");
    learnButton.setClickingTogglesState (true);
    learnButton.setColour (juce::TextButton::buttonOnColourId, learn);
    learnButton.onClick = [this] { setLearnMode (learnButton.getToggleState()); };
    lcd.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    lcd.onClick = [this] { showPresetMenu(); };
    prevPreset.onClick = [this] { comp.presets.loadNext (-1); updatePresetText(); lcd.clearMessage(); };
    nextPreset.onClick = [this] { comp.presets.loadNext (+1); updatePresetText(); lcd.clearMessage(); };

    for (juce::Component* c : std::initializer_list<juce::Component*> {
             &grDisplay, &bypassButton, &lcd, &prevPreset, &nextPreset, &learnButton,
             &input, &compressor, &transfer, &sidechain, &lowEnd, &history, &output })
        canvas.addAndMakeVisible (c);
    canvas.addChildComponent (overlay);
    overlay.onArmed = [this] (int param) { setLcd ("LEARN: MOVE A KNOB OR FADER FOR " + paramTitle (param), learn); };
    overlay.onCancelled = [this] { setLcd ("LEARN: CLICK A CONTROL  //  ESC TO EXIT", learn); };

    updatePresetText();
    seenCcLearnCount = comp.getCcLearnCount();
    sendLookAndFeelChange();

    const float savedScale = juce::jlimit (0.5f, 1.5f, comp.uiScale);
    setResizable (true, true);
    setResizeLimits (designWidth / 2, designHeight / 2, designWidth * 3 / 2, designHeight * 3 / 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (static_cast<double> (designWidth) / designHeight);
    setSize (juce::roundToInt (designWidth * savedScale), juce::roundToInt (designHeight * savedScale));
    startTimerHz (30);
}

X9AudioProcessorEditor::~X9AudioProcessorEditor()
{
    comp.armCcLearn (-1);
    setLookAndFeel (nullptr);
}

void X9AudioProcessorEditor::setLearnMode (bool on)
{
    ctx.learnMode = on;
    learnButton.setToggleState (on, juce::dontSendNotification);
    comp.armCcLearn (-1);
    overlay.setVisible (on);
    overlay.toFront (false);
    if (on) setLcd ("LEARN: CLICK A CONTROL  //  ESC TO EXIT", learn);
    else    lcd.clearMessage();
}

void X9AudioProcessorEditor::armKnobLearn (int param)
{
    comp.armCcLearn (param);
    setLcd ("LEARN: MOVE A KNOB OR FADER FOR " + paramTitle (param) + "  //  ESC CANCELS", learn);
}

bool X9AudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    if (key != juce::KeyPress::escapeKey)
        return false;
    if (comp.getArmedCcParam() >= 0)
    {
        comp.armCcLearn (-1);
        setLcd (ctx.learnMode ? "LEARN: CANCELLED  //  CLICK A CONTROL" : "LEARN: CANCELLED", learn);
        overlay.repaint();
        return true;
    }
    if (ctx.learnMode) { setLearnMode (false); return true; }
    return false;
}

void X9AudioProcessorEditor::timerCallback()
{
    updatePresetText();
    lcd.tick();
    grDisplay.tick();
    for (Panel* p : std::initializer_list<Panel*> { &input, &compressor, &transfer, &sidechain, &lowEnd, &history, &output })
        p->tick();

    bool learnChanged = false;
    if (const int n = comp.getCcLearnCount(); n != seenCcLearnCount)
    {
        seenCcLearnCount = n;
        learnChanged = true;
        const int cc = comp.getLastLearnedCc();
        for (int i = 0; i < Params::numParams; ++i)
            if (comp.ccForParam (i) == cc)
                setLcd (paramTitle (i) + " <- CC " + juce::String (cc), learn);
    }
    if (overlay.isVisible() && (learnChanged || ++tickCount % 3 == 0))
        overlay.repaint();
}

void X9AudioProcessorEditor::resized()
{
    if (getWidth() <= 0) return;
    const float scale = static_cast<float> (getWidth()) / static_cast<float> (designWidth);
    canvas.setTransform (juce::AffineTransform::scale (scale));
    comp.uiScale = scale;

    // header, right-aligned
    auto header = juce::Rectangle<int> (20, 26, designWidth - 40, 38);
    learnButton.setBounds (header.removeFromRight (130).reduced (0, 2));
    header.removeFromRight (16);
    nextPreset.setBounds (header.removeFromRight (26).reduced (4, 10));
    header.removeFromRight (2);
    lcd.setBounds (header.removeFromRight (320).reduced (0, 2));
    header.removeFromRight (2);
    prevPreset.setBounds (header.removeFromRight (26).reduced (4, 10));
    header.removeFromRight (24);
    bypassButton.setBounds (header.removeFromRight (84).reduced (0, 4));
    header.removeFromRight (8);
    grDisplay.setBounds (header.removeFromRight (150));

    int x = 20;
    auto place = [&x] (juce::Component& c, int y, int w, int h) { c.setBounds (x, y, w, h); x += w + 10; };
    // row 1: INPUT, COMPRESSOR, TRANSFER // GR
    place (input, row1Y, 170, row1H);
    place (compressor, row1Y, 600, row1H);
    place (transfer, row1Y, designWidth - 20 - x, row1H);

    // row 2: SIDECHAIN, LOW END, GR HISTORY, OUTPUT
    x = 20;
    place (sidechain, row2Y, 290, row2H);
    place (lowEnd, row2Y, 340, row2H);
    place (history, row2Y, 310, row2H);
    place (output, row2Y, designWidth - 20 - x, row2H);

    overlay.setBounds (0, row1Y - 8, designWidth, designHeight - row1Y + 8);
}

//==============================================================================
// Presets (same flow as Bassline YF-21's patches)
void X9AudioProcessorEditor::updatePresetText()
{
    auto& pm = comp.presets;
    const int n = pm.getDisplayNumber();
    lcd.setText ("PRESET " + (n > 0 ? juce::String (n).paddedLeft ('0', 2) : juce::String ("--"))
                 + " // " + pm.getCurrentName() + (pm.isModified() ? " *" : ""));
}

void X9AudioProcessorEditor::showPresetMenu()
{
    auto& pm = comp.presets;
    pm.refresh();
    const auto& entries = pm.getEntries();

    enum { saveId = 1, saveAsId, deleteId, folderId, loadBase = 1000 };
    juce::PopupMenu m;
    // factory presets, grouped by their name prefix (303 -> hybrid -> 808 -> any bass)
    auto groupOf = [] (const juce::String& name) -> juce::String
    {
        for (const auto& g : FactoryPresets::groups())
            if (name.startsWith (g.prefix)) return g.title;
        return "FACTORY";
    };
    juce::String lastGroup;
    for (int i = 0; i < static_cast<int> (entries.size()); ++i)
    {
        const auto& e = entries[static_cast<size_t> (i)];
        if (! e.factory) continue;
        const auto grp = groupOf (e.name);
        if (grp != lastGroup) { m.addSectionHeader (grp); lastGroup = grp; }
        m.addItem (loadBase + i, e.name, true, i == pm.getCurrentIndex());
    }
    m.addSectionHeader ("USER");
    if (static_cast<int> (entries.size()) == pm.getNumFactory())
        m.addItem (-1, "(no user presets yet - use Save As)", false);
    for (int i = 0; i < static_cast<int> (entries.size()); ++i)
        if (! entries[static_cast<size_t> (i)].factory)
            m.addItem (loadBase + i, entries[static_cast<size_t> (i)].name, true, i == pm.getCurrentIndex());
    m.addSeparator();
    m.addItem (saveId, "Save \"" + pm.getCurrentName() + "\"", pm.isCurrentUserPatch());
    m.addItem (saveAsId, "Save As...");
    m.addItem (deleteId, "Delete \"" + pm.getCurrentName() + "\"...", pm.isCurrentUserPatch());
    m.addSeparator();
    m.addItem (folderId, "Open preset folder");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&lcd),
                     [safe = juce::Component::SafePointer<X9AudioProcessorEditor> (this)] (int r)
                     {
                         if (safe == nullptr || r == 0) return;
                         auto& p = safe->comp.presets;
                         if (r >= loadBase)
                         {
                             if (! p.load (r - loadBase)) safe->setLcd ("COULDN'T READ THAT PRESET FILE", pink);
                             else safe->lcd.clearMessage();
                         }
                         else if (r == saveId)   safe->saveTo (p.getCurrentName());
                         else if (r == saveAsId) safe->saveAsDialog();
                         else if (r == deleteId) safe->confirmDelete();
                         else if (r == folderId)
                         {
                             const auto folder = PresetManager::getUserFolder();
                             folder.createDirectory();
                             folder.startAsProcess();
                         }
                         safe->updatePresetText();
                     });
}

void X9AudioProcessorEditor::saveAsDialog()
{
    auto* w = new juce::AlertWindow ("SAVE PRESET", "Name for this preset:", juce::MessageBoxIconType::NoIcon, this);
    const auto& pm = comp.presets;
    w->addTextEditor ("name", pm.isCurrentUserPatch() || pm.getCurrentName() != "INIT" ? pm.getCurrentName() : "MY PRESET");
    w->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create (
        [safe = juce::Component::SafePointer<X9AudioProcessorEditor> (this), w] (int result)
        {
            if (safe == nullptr || result != 1) return;
            const auto name = PresetManager::sanitiseName (w->getTextEditorContents ("name"));
            if (name.isEmpty()) { safe->setLcd ("PRESET NAME CAN'T BE EMPTY", pink); return; }
            if (safe->comp.presets.userPatchExists (name) && name != safe->comp.presets.getCurrentName())
            {
                juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                                  .withIconType (juce::MessageBoxIconType::QuestionIcon)
                                                  .withTitle ("REPLACE PRESET?")
                                                  .withMessage ("A preset called \"" + name + "\" already exists. Replace it?")
                                                  .withButton ("REPLACE").withButton ("CANCEL")
                                                  .withAssociatedComponent (safe.getComponent()),
                                              [safe, name] (int r) { if (safe != nullptr && r == 1) safe->saveTo (name); });
                return;
            }
            safe->saveTo (name);
        }), true);
}

void X9AudioProcessorEditor::saveTo (const juce::String& name)
{
    if (comp.presets.saveUser (name)) setLcd ("SAVED: " + PresetManager::sanitiseName (name), orange);
    else setLcd ("COULDN'T SAVE - CHECK THE PRESET FOLDER", pink);
    updatePresetText();
}

void X9AudioProcessorEditor::confirmDelete()
{
    const auto name = comp.presets.getCurrentName();
    juce::AlertWindow::showAsync (juce::MessageBoxOptions()
                                      .withIconType (juce::MessageBoxIconType::WarningIcon)
                                      .withTitle ("DELETE PRESET?")
                                      .withMessage ("Delete the preset \"" + name + "\"? The current settings stay loaded.")
                                      .withButton ("DELETE").withButton ("CANCEL")
                                      .withAssociatedComponent (this),
                                  [safe = juce::Component::SafePointer<X9AudioProcessorEditor> (this), name] (int r)
                                  {
                                      if (safe == nullptr || r != 1) return;
                                      auto& pm = safe->comp.presets;
                                      if (pm.deleteUser (pm.getCurrentIndex())) safe->setLcd ("DELETED: " + name, orange);
                                      safe->updatePresetText();
                                  });
}
