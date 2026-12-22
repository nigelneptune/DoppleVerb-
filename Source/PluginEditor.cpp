#include "PluginEditor.h"
#include "Presets.h"

using namespace Neptune;
using Doppel::RandomTarget;
using Doppel::setReal;

// =============================================================================== Panel
DoppelVerbPanel::DoppelVerbPanel (DoppelVerbProcessor& p, SkinLookAndFeel& l)
    : proc (p), lnf (l), oled (p), meterBridge (p), about (p)
{
    hooks.touch    = [this] (const juce::String& id) { lastTouched = id; oled.showParam (id); };
    hooks.menu     = [this] (const juce::String& id) { showParamMenu (id); };
    hooks.isLocked = [this] (const juce::String& id) { return proc.isLocked (id); };

    auto& s = proc.apvts;
    auto K = [&] (const char* id, const char* legend) -> juce::Component* { return make<Knob> (s, id, legend, hooks); };
    auto T = [&] (TimedIds ids, const char* legend) -> juce::Component* { return make<TimedKnob> (s, ids, legend, hooks); };
    auto C = [&] (const char* id, const char* legend) -> juce::Component* { return make<ChoiceSwitch> (s, id, legend, hooks); };
    auto L = [&] (const char* id, const char* text) -> juce::Component* { return make<LedButton> (s, id, text, hooks); };

    sections.push_back ({ "REVERB ENGINE  (480L-INSPIRED)", { 20, 66, 760, 160 },
        { K (pid::revAlgo, "Algorithm"), K (pid::revSize, "Size"), K (pid::revDiff, "Diffusion"), K (pid::revEarly, "Early"),
          K (pid::revDamp, "Damping"), K (pid::revBass, "Bass Decay"), K (pid::revXover, "Crossover") } });
    sections.push_back ({ "DISPLAY", { 790, 66, 430, 160 }, {} });

    sections.push_back ({ "TIME", { 20, 236, 480, 172 },
        { T ({ pid::revPre, pid::revPreSync, pid::revPreGrid, pid::revPreFeel }, "Pre-Delay"),
          T ({ pid::revAtt, pid::revAttSync, pid::revAttGrid, pid::revAttFeel }, "Attack"),
          T ({ pid::revDec, pid::revDecSync, pid::revDecGrid, pid::revDecFeel }, "Decay") } });
    sections.push_back ({ "TANK MODULATION", { 510, 236, 270, 172 },
        { T ({ pid::modRate, pid::modRateSync, pid::modRateGrid, pid::modRateFeel }, "Mod Rate"), K (pid::modDepth, "Mod Depth") } });
    sections.push_back ({ "WET TONE", { 790, 236, 310, 172 },
        { K (pid::revLowCut, "Low Cut"), K (pid::revHighCut, "High Cut"), K (pid::revWidth, "Width") } });
    sections.push_back ({ "CLOCK", { 1110, 236, 110, 172 }, { K (pid::intTempo, "Int. Tempo") } });

    sections.push_back ({ "DOPPEL STAGE  (WET SIGNAL ONLY)", { 20, 418, 1200, 172 },
        { L (pid::dopOn, "DOPPEL"), K (pid::dopDepth, "Depth"),
          T ({ pid::dopRate, pid::dopRateSync, pid::dopRateGrid, pid::dopRateFeel }, "Rate"),
          C (pid::dopShape, "Shape"), K (pid::dopMotion, "L/R Motion"), K (pid::dopWidth, "Width"), K (pid::dopDist, "Distance"),
          C (pid::dopReverse, "Reverse"), C (pid::dopRoute, "Wet Route"), K (pid::dopMix, "Doppler Mix") } });

    sections.push_back ({ "RANDOMIZE", { 20, 600, 400, 160 }, {} });
    sections.push_back ({ "OUTPUT", { 430, 600, 560, 160 },
        { K (pid::outMix, "Dry/Wet"), K (pid::outWet, "Wet Trim"), K (pid::outBalance, "Wet Balance"), K (pid::outGain, "Output"),
          C (pid::outBoost, "Boost"), L (pid::outLimiter, "LIMITER"), K (pid::outCeiling, "Ceiling") } });
    sections.push_back ({ "METERS", { 1000, 600, 220, 160 }, {} });

    addAndMakeVisible (oled);
    addAndMakeVisible (meterBridge);

    // ---- randomize ----------------------------------------------------------------
    rndReverb.setTooltip ("New reverb settings only. Undoable; locked controls stay put.");
    rndDoppler.setTooltip ("New Doppler settings only. Undoable; locked controls stay put.");
    rndBoth.setTooltip ("A coordinated variation of both engines. Mix and output are never touched.");
    undoButton.setTooltip ("Undo the last randomize");
    redoButton.setTooltip ("Redo");
    rndReverb.onClick  = [this] { roll (RandomTarget::Reverb, "REVERB"); };
    rndDoppler.onClick = [this] { roll (RandomTarget::Doppler, "DOPPLER"); };
    rndBoth.onClick    = [this] { roll (RandomTarget::DoppelVerb, "DOPPELVERB"); };
    undoButton.onClick = [this] { undo(); };
    redoButton.onClick = [this] { redo(); };
    for (auto* b : { &rndReverb, &rndDoppler, &rndBoth, &undoButton, &redoButton }) addAndMakeVisible (b);

    // ---- header ----------------------------------------------------------------------
    emblem.onClick = [this] { showAbout (true); };
    addAndMakeVisible (emblem);
    abA.setTooltip ("A/B compare: slot A");
    abB.setTooltip ("A/B compare: slot B");
    abCopy.setTooltip ("Copy the current slot to the other one");
    abA.onClick = [this] { proc.selectAB (0); info ("A/B: slot A"); };
    abB.onClick = [this] { proc.selectAB (1); info ("A/B: slot B"); };
    abCopy.onClick = [this] { proc.copyABToOther(); info (proc.getABSlot() == 0 ? "Copied A > B" : "Copied B > A"); };
    menuButton.setTooltip ("Utilities: boost, UI scale, skins, MIDI learn, locks, presets, about");
    menuButton.onClick = [this] { showMainMenu(); };
    for (auto* b : { &abA, &abB, &abCopy, &menuButton }) addAndMakeVisible (b);

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setTextWhenNothingSelected ("USER PRESET");
    presetBox.setTooltip ("Factory presets (read-only). MENU > Presets saves your own.");
    presetBox.onChange = [this] { if (presetBox.getSelectedId() > 0) proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    skinBox.addItemList (skinNames(), 1);
    skinBox.onChange = [this] { applySkin (skinBox.getSelectedId() - 1, true); };
    addAndMakeVisible (skinBox);

    addChildComponent (about);
    setSize (W, H);
    applySkin (proc.getSkin(), false);
    timerCallback();
    startTimerHz (30);
}

DoppelVerbPanel::~DoppelVerbPanel() { stopTimer(); }

void DoppelVerbPanel::applySkin (int index, bool animate)
{
    index = juce::jlimit (0, kNumSkins - 1, index);
    if (animate && isShowing())
    {
        fadeSnapshot = createComponentSnapshot (getLocalBounds(), true, 1.f);
        fadeAlpha = 1.f;
    }
    proc.setSkin (index);
    lnf.setSkin (getSkin (index));
    plate = {};
    skinBox.setSelectedId (index + 1, juce::dontSendNotification);
    sendLookAndFeelChange();
    repaint();
}

void DoppelVerbPanel::showAbout (bool show)
{
    about.setVisible (show);
    if (show) about.toFront (true);
}

// ---- randomize -----------------------------------------------------------------------------
void DoppelVerbPanel::roll (RandomTarget t, const juce::String& name)
{
    const int n = proc.randomize (t);
    info (n > 0 ? "Random " + name + ": " + juce::String (n) + " changes  (undo available)" : juce::String ("Everything there is locked"));
}
void DoppelVerbPanel::undo() { info (proc.undoRandom() ? "Undo randomize" : "Nothing to undo"); }
void DoppelVerbPanel::redo() { info (proc.redoRandom() ? "Redo randomize" : "Nothing to redo"); }

// ---- menus ------------------------------------------------------------------------------------
void DoppelVerbPanel::mouseDown (const juce::MouseEvent& e) { if (e.mods.isPopupMenu()) showMainMenu(); }

void DoppelVerbPanel::showParamMenu (const juce::String& id)
{
    auto* p = proc.apvts.getParameter (id);
    if (p == nullptr) return;
    const int cc = proc.ccForParam (id);
    const bool locked = proc.isLocked (id);

    juce::PopupMenu m;
    m.addSectionHeader (p->getName (40) + "  =  " + valueText (*p));
    m.addItem ("MIDI Learn", [this, id] { proc.beginMidiLearn (id); info ("MIDI learn: move a controller"); });
    m.addItem (cc >= 0 ? "Clear MIDI mapping (CC " + juce::String (cc) + ")" : juce::String ("Clear MIDI mapping"),
               cc >= 0, false, [this, id] { proc.clearMidiMapping (id); info ("Mapping cleared"); });
    if (proc.isLearning()) m.addItem ("Cancel MIDI Learn", [this] { proc.cancelMidiLearn(); });
    m.addSeparator();
    m.addItem ("Lock (protect from Randomize)", true, locked, [this, id, locked]
    {
        proc.setLocked (id, ! locked); info (locked ? "Unlocked" : "Locked"); repaint();
    });
    m.addItem ("Reset to default", [this, id, p] { setReal (proc.apvts, id, p->convertFrom0to1 (p->getDefaultValue())); });
    m.addSeparator();
    m.addItem ("More utilities...", [this] { showMainMenu(); });
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

void DoppelVerbPanel::showMainMenu()
{
    auto val = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    auto put = [this] (const char* id, float v) { return [this, id, v] { setReal (proc.apvts, id, v); }; };
    juce::PopupMenu m;

    juce::PopupMenu out;
    const int b = juce::roundToInt (val (pid::outBoost));
    out.addItem ("0 dB (Default)", true, b == 0, put (pid::outBoost, 0.f));
    out.addItem ("+6 dB",          true, b == 1, put (pid::outBoost, 1.f));
    out.addItem ("+12 dB",         true, b == 2, put (pid::outBoost, 2.f));
    out.addSeparator();
    const bool lim = val (pid::outLimiter) > 0.5f, byp = val (pid::bypass) > 0.5f;
    out.addItem ("Safety Limiter", true, lim, put (pid::outLimiter, lim ? 0.f : 1.f));
    out.addItem ("Bypass", true, byp, put (pid::bypass, byp ? 0.f : 1.f));
    m.addSubMenu ("Output", out);

    juce::PopupMenu scale;
    for (int pct : { 75, 100, 125, 150 })
        scale.addItem (juce::String (pct) + "%", [this, pct] { if (onScale) onScale ((float) pct / 100.f); });
    scale.addItem ("Reset Size", [this] { if (onScale) onScale (0.9f); });
    m.addSubMenu ("UI Scale", scale);

    juce::PopupMenu skins;
    const auto names = skinNames();
    for (int i = 0; i < names.size(); ++i)
        skins.addItem (names[i], true, proc.getSkin() == i, [this, i] { applySkin (i, true); });
    m.addSubMenu ("Skin", skins);

    m.addSeparator();
    juce::PopupMenu rnd;
    rnd.addItem ("Randomize Reverb",     [this] { roll (RandomTarget::Reverb, "REVERB"); });
    rnd.addItem ("Randomize Doppler",    [this] { roll (RandomTarget::Doppler, "DOPPLER"); });
    rnd.addItem ("Randomize DoppelVerb", [this] { roll (RandomTarget::DoppelVerb, "DOPPELVERB"); });
    rnd.addSeparator();
    rnd.addItem ("Undo Randomize", proc.canUndoRandom(), false, [this] { undo(); });
    rnd.addItem ("Redo Randomize", proc.canRedoRandom(), false, [this] { redo(); });
    rnd.addItem ("Clear All Locks (" + juce::String (proc.numLocks()) + ")", proc.numLocks() > 0, false,
                 [this] { proc.clearLocks(); info ("All locks cleared"); repaint(); });
    m.addSubMenu ("Randomize", rnd);

    juce::PopupMenu midiMenu;
    auto* last = proc.apvts.getParameter (lastTouched);
    midiMenu.addItem (last != nullptr ? "MIDI Learn Last Touched (" + last->getName (24) + ")" : juce::String ("MIDI Learn Last Touched"),
                      last != nullptr, false, [this] { proc.beginMidiLearn (lastTouched); info ("MIDI learn: move a controller"); });
    midiMenu.addItem ("Clear MIDI Mappings (" + juce::String (proc.numMidiMappings()) + ")", proc.numMidiMappings() > 0, false,
                      [this] { proc.clearAllMidiMappings(); info ("All MIDI mappings cleared"); });
    m.addSubMenu ("MIDI", midiMenu);

    juce::PopupMenu presets;
    presets.addItem ("Init Controls", [this] { proc.initPatch(); info ("Init"); });
    presets.addItem ("Save User Preset...", [this] { saveUserPreset(); });
    presets.addItem ("Load User Preset...", [this] { loadUserPreset(); });
    m.addSubMenu ("Presets", presets);

    juce::PopupMenu ab;
    ab.addItem ("A", true, proc.getABSlot() == 0, [this] { proc.selectAB (0); });
    ab.addItem ("B", true, proc.getABSlot() == 1, [this] { proc.selectAB (1); });
    ab.addItem ("Copy Current to Other Slot", [this] { proc.copyABToOther(); });
    m.addSubMenu ("A/B Compare", ab);

    m.addSeparator();
    m.addItem ("About DoppelVerb...", [this] { showAbout (true); });
    m.showMenuAsync (juce::PopupMenu::Options().withMousePosition());
}

static juce::File userPresetDir()
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
               .getChildFile ("Neptune DoppelVerb").getChildFile ("User Presets");
}

void DoppelVerbPanel::saveUserPreset()
{
    userPresetDir().createDirectory();
    chooser = std::make_unique<juce::FileChooser> ("Save User Preset", userPresetDir().getChildFile ("My Space.doppelverb"), "*.doppelverb");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f == juce::File()) return;
                              f = f.withFileExtension ("doppelverb");
                              juce::MemoryBlock mb;
                              proc.getStateInformation (mb);
                              info (f.replaceWithData (mb.getData(), mb.getSize()) ? "Saved " + f.getFileName() : juce::String ("Save failed"));
                          });
}

void DoppelVerbPanel::loadUserPreset()
{
    chooser = std::make_unique<juce::FileChooser> ("Load User Preset", userPresetDir(), "*.doppelverb");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              juce::MemoryBlock mb;
                              if (f == juce::File() || ! f.loadFileAsData (mb)) return;
                              const int keepSkin = proc.getSkin();              // a preset is a sound, not a look
                              const float keepScale = proc.getEditorScale();
                              proc.setStateInformation (mb.getData(), (int) mb.getSize());
                              proc.setEditorScale (keepScale);
                              applySkin (keepSkin, false);
                              proc.markUserPreset();
                              info ("Loaded " + f.getFileNameWithoutExtension());
                          });
}

// ---- timer / layout / paint ------------------------------------------------------------
void DoppelVerbPanel::timerCallback()
{
    abA.setToggleState (proc.getABSlot() == 0, juce::dontSendNotification);
    abB.setToggleState (proc.getABSlot() == 1, juce::dontSendNotification);
    abCopy.setButtonText (proc.getABSlot() == 0 ? "A>B" : "B>A");
    undoButton.setEnabled (proc.canUndoRandom()); undoButton.setAlpha (proc.canUndoRandom() ? 1.f : 0.5f);
    redoButton.setEnabled (proc.canRedoRandom()); redoButton.setAlpha (proc.canRedoRandom() ? 1.f : 0.5f);

    if (proc.getSkin() != skinBox.getSelectedId() - 1) applySkin (proc.getSkin(), false);      // host recalled a state
    const int prog = proc.getDisplayedProgram();
    if (presetBox.getSelectedId() != prog + 1) presetBox.setSelectedId (prog + 1, juce::dontSendNotification);

    if (fadeAlpha > 0.f)
    {
        fadeAlpha = juce::jmax (0.f, fadeAlpha - 0.12f);
        if (fadeAlpha <= 0.f) fadeSnapshot = {};
        repaint();
    }
}

void DoppelVerbPanel::resized()
{
    for (auto& sec : sections)
    {
        auto area = sec.area.withTrimmedTop (22).reduced (6, 2);
        const int n = (int) sec.comps.size();
        for (int i = 0; i < n; ++i)
        {
            const int x0 = area.getX() + area.getWidth() * i / n, x1 = area.getX() + area.getWidth() * (i + 1) / n;
            const juce::Rectangle<int> cell (x0, area.getY(), x1 - x0, area.getHeight());
            auto* c = sec.comps[(size_t) i];
            if (dynamic_cast<juce::TextButton*> (c) != nullptr)          c->setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth() - 6, 84), 50));
            else if (dynamic_cast<TimedKnob*> (c) != nullptr)            c->setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth() - 4, 120), cell.getHeight()));
            else                                                         c->setBounds (cell.withSizeKeepingCentre (juce::jmin (cell.getWidth() - 2, 102), juce::jmin (cell.getHeight(), 130)));
        }
    }
    auto inner = [this] (const juce::String& title)
    {
        for (auto& sec : sections) if (sec.title == title) return sec.area.withTrimmedTop (22).reduced (4, 2);
        jassertfalse; return juce::Rectangle<int>();
    };
    oled.setBounds (inner ("DISPLAY"));
    meterBridge.setBounds (inner ("METERS"));

    auto r = inner ("RANDOMIZE");
    auto top = r.removeFromTop (r.getHeight() / 2).reduced (0, 3);
    rndReverb.setBounds (top.removeFromLeft (top.getWidth() / 2).reduced (3, 0));
    rndDoppler.setBounds (top.reduced (3, 0));
    auto bottom = r.reduced (0, 3);
    rndBoth.setBounds (bottom.removeFromLeft (bottom.getWidth() / 2).reduced (3, 0));
    undoButton.setBounds (bottom.removeFromLeft (bottom.getWidth() / 2).reduced (3, 0));
    redoButton.setBounds (bottom.reduced (3, 0));

    emblem.setBounds (20, 8, 44, 44);
    abA.setBounds (W - 640, 13, 42, 32);
    abB.setBounds (W - 595, 13, 42, 32);
    abCopy.setBounds (W - 550, 13, 50, 32);
    presetBox.setBounds (W - 490, 15, 230, 28);
    skinBox.setBounds (W - 250, 15, 160, 28);
    menuButton.setBounds (W - 80, 11, 60, 36);
    about.setBounds (getLocalBounds());
}

void DoppelVerbPanel::paint (juce::Graphics& g)
{
    const auto& s = lnf.skin();
    const float scale = juce::jmax (1.f, g.getInternalContext().getPhysicalPixelScaleFactor());

    // The brushed faceplate is expensive, so it is rendered once per skin / scale.
    if (plate.isNull() || plate.getWidth() != juce::roundToInt ((float) W * scale))
    {
        plate = juce::Image (juce::Image::RGB, juce::roundToInt ((float) W * scale), juce::roundToInt ((float) H * scale), true);
        juce::Graphics pg (plate);
        pg.addTransform (juce::AffineTransform::scale (scale));
        const juce::Rectangle<float> r (0.f, 0.f, (float) W, (float) H);
        pg.setGradientFill (juce::ColourGradient (s.panelTop, 0.f, 0.f, s.panelBottom, 0.f, r.getBottom(), false));
        pg.fillRect (r);
        if (s.brushed)
        {
            juce::Random rng (480);
            for (int i = 0; i < s.grainLines; ++i)
            {
                const float y = rng.nextFloat() * r.getHeight();
                pg.setColour (s.brushStreak.withMultipliedAlpha (0.4f + rng.nextFloat()));
                const float x0 = rng.nextFloat() * r.getWidth() * 0.5f;
                pg.drawHorizontalLine ((int) y, x0, r.getWidth() * (0.5f + rng.nextFloat() * 0.5f));
            }
            if (s.machined)
                for (int i = 0; i < s.grainLines / 2; ++i)
                {
                    const float y = rng.nextFloat() * r.getHeight();
                    pg.setColour (juce::Colours::black.withAlpha (0.035f + 0.04f * rng.nextFloat()));
                    const float x0 = rng.nextFloat() * r.getWidth() * 0.3f;
                    pg.drawHorizontalLine ((int) y, x0, r.getWidth() * (0.4f + rng.nextFloat() * 0.6f));
                }
        }
        if (s.screws)
        {
            pg.setColour (juce::Colours::white.withAlpha (0.12f)); pg.drawRect (r.reduced (1.f), 1.f);
            pg.setColour (juce::Colours::black.withAlpha (0.5f));  pg.drawRect (r, 1.f);
            for (auto pt : { juce::Point<float> (10.f, 10.f), juce::Point<float> ((float) W - 10.f, 10.f),
                             juce::Point<float> (10.f, (float) H - 10.f), juce::Point<float> ((float) W - 10.f, (float) H - 10.f) })
            {
                auto head = juce::Rectangle<float> (11.f, 11.f).withCentre (pt);
                pg.setGradientFill (juce::ColourGradient (juce::Colour (0xffe8ecf0), head.getX(), head.getY(),
                                                          juce::Colour (0xff5c646e), head.getRight(), head.getBottom(), false));
                pg.fillEllipse (head);
                pg.setColour (juce::Colours::black.withAlpha (0.6f));
                pg.drawEllipse (head, 0.8f);
                pg.drawLine (pt.x - 3.5f, pt.y + 1.f, pt.x + 3.5f, pt.y - 1.f, 1.4f);
            }
        }
    }
    g.drawImage (plate, getLocalBounds().toFloat());

    // ---- brand -----------------------------------------------------------------------
    g.setFont (panelFont (25.f));
    drawLegend (g, s, "DOPPELVERB", { 74.f, 6.f, 260.f, 30.f }, juce::Justification::centredLeft, s.legend);
    g.setFont (panelFont (10.5f, false));
    drawLegend (g, s, "NEPTUNE PRECISION AUDIOWARE  /  REVERB + DOPPLER", { 75.f, 34.f, 420.f, 16.f }, juce::Justification::centredLeft, s.legendDim);
    g.setFont (panelFont (10.f, false));
    drawLegend (g, s, juce::String ("v") + Doppel::kVersion, { (float) W - 140.f, (float) H - 18.f, 110.f, 14.f }, juce::Justification::centredRight, s.legendDim);

    for (auto& sec : sections)
    {
        auto bar = sec.area.withHeight (18).toFloat();
        if (s.engraved)                                                  // recessed module well
        {
            g.setColour (juce::Colours::black.withAlpha (0.10f)); g.fillRoundedRectangle (sec.area.toFloat(), 4.f);
            g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawRoundedRectangle (sec.area.toFloat().translated (0.f, 1.f), 4.f, 1.f);
        }
        g.setColour (s.sectionBar);
        g.fillRect (bar.withHeight (2.f));
        const auto font = panelFont (11.f);
        auto label = bar.withSizeKeepingCentre (juce::jmin (bar.getWidth() - 4.f, textWidth (font, sec.title) + 22.f), 16.f);
        g.fillRect (label);
        g.setColour (s.sectionText);
        g.setFont (font);
        g.drawText (sec.title, label, juce::Justification::centred, false);
    }
}

void DoppelVerbPanel::paintOverChildren (juce::Graphics& g)
{
    if (fadeAlpha > 0.f && fadeSnapshot.isValid())
    {
        g.setOpacity (fadeAlpha);
        g.drawImage (fadeSnapshot, getLocalBounds().toFloat());
    }
}

// ============================================================================== Editor
DoppelVerbEditor::DoppelVerbEditor (DoppelVerbProcessor& p)
    : AudioProcessorEditor (p), proc (p), panel (p, lnf)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);
    panel.onScale = [this] (float s)
    {
        setSize (juce::roundToInt ((float) DoppelVerbPanel::W * s), juce::roundToInt ((float) DoppelVerbPanel::H * s));
    };
    const float s = proc.getEditorScale();                 // read before setSize() -> resized() stores a new one
    setResizable (true, true);
    setResizeLimits (DoppelVerbPanel::W / 2, DoppelVerbPanel::H / 2, DoppelVerbPanel::W * 3 / 2, DoppelVerbPanel::H * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) DoppelVerbPanel::W / (double) DoppelVerbPanel::H);
    setSize (juce::roundToInt ((float) DoppelVerbPanel::W * s), juce::roundToInt ((float) DoppelVerbPanel::H * s));
}

DoppelVerbEditor::~DoppelVerbEditor() { setLookAndFeel (nullptr); }

void DoppelVerbEditor::resized()
{
    const float scale = (float) getWidth() / (float) DoppelVerbPanel::W;
    proc.setEditorScale (scale);
    panel.setBounds (0, 0, DoppelVerbPanel::W, DoppelVerbPanel::H);
    panel.setTransform (juce::AffineTransform::scale (scale));
}
