#include "Widgets.h"
#include "../PluginProcessor.h"

namespace Neptune
{
const Skin& skinOf (juce::Component& c)
{
    if (auto* lf = dynamic_cast<SkinLookAndFeel*> (&c.getLookAndFeel())) return lf->skin();
    return getSkin (HardwareEdition);
}

juce::Font monoFont (float h, bool bold)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, bold ? juce::Font::bold : juce::Font::plain));
}

float textWidth (const juce::Font& f, const juce::String& text)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, text, 0.f, 0.f);
    return ga.getBoundingBox (0, -1, true).getWidth();
}

juce::String tooltipFor (const juce::RangedAudioParameter& p)
{
    return p.getName (64) + ": " + valueText (p) + "   (right-click: MIDI learn, lock, reset)";
}

void styleReadout (InlineValueEditor& r, const Skin& s)
{
    r.textColour = s.oledText;
    r.backColour = s.oledBg.withAlpha (0.75f);
    r.editBack   = s.oledBg;
    r.accent     = s.knobArc;
}

/** Legend, with a small padlock when the control is locked against randomization. */
static void drawControlLegend (juce::Graphics& g, const Skin& s, const juce::String& text, juce::Rectangle<float> area, bool locked)
{
    const auto font = panelFont (10.5f);
    g.setFont (font);
    drawLegend (g, s, text.toUpperCase(), area, juce::Justification::centred, s.legend);
    if (! locked) return;
    const float w = textWidth (font, text.toUpperCase());
    auto body = juce::Rectangle<float> (7.f, 5.5f).withCentre ({ juce::jmin (area.getRight() - 5.f, area.getCentreX() + w * 0.5f + 8.f), area.getCentreY() + 1.5f });
    g.setColour (s.ledOn);
    g.fillRoundedRectangle (body, 1.f);
    juce::Path shackle;
    shackle.addCentredArc (body.getCentreX(), body.getY(), 2.3f, 3.2f, 0.f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
    g.strokePath (shackle, juce::PathStrokeType (1.2f));
}

// ====================================================================== PanelSlider
void PanelSlider::setup (const PanelHooks& h, const juce::String& id)
{
    setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
    setPopupDisplayEnabled (false, false, nullptr);
    onDragStart   = [&h, id] { if (h.touch) h.touch (id); };
    onValueChange = [this, &h, id] { if (h.touch && isMouseButtonDown()) h.touch (id); };
    onRightClick  = [&h, id] { if (h.touch) h.touch (id); if (h.menu) h.menu (id); };
}

void PanelSlider::mouseDown (const juce::MouseEvent& e)
{
    rightClicked = e.mods.isPopupMenu();
    if (rightClicked) { if (onRightClick) onRightClick(); return; }
    juce::Slider::mouseDown (e);
}
void PanelSlider::mouseDrag (const juce::MouseEvent& e) { if (! rightClicked) juce::Slider::mouseDrag (e); }
void PanelSlider::mouseUp (const juce::MouseEvent& e)   { if (! rightClicked) juce::Slider::mouseUp (e); rightClicked = false; }
void PanelSlider::mouseDoubleClick (const juce::MouseEvent& e) { if (! e.mods.isPopupMenu()) juce::Slider::mouseDoubleClick (e); }

static double defaultReal (juce::RangedAudioParameter& p) { return (double) p.convertFrom0to1 (p.getDefaultValue()); }

// ============================================================================ Knob
Knob::Knob (APVTS& s, const juce::String& paramId, const juce::String& text, const PanelHooks& h)
    : slider (*s.getParameter (paramId)), readout (*s.getParameter (paramId)), id (paramId), legend (text), hooks (h)
{
    slider.setup (h, id);
    addAndMakeVisible (slider);
    addAndMakeVisible (readout);
    readout.onCommitted  = [this] { if (hooks.touch) hooks.touch (id); };
    readout.onRightClick = slider.onRightClick;
    att = std::make_unique<APVTS::SliderAttachment> (s, id, slider);
    slider.setDoubleClickReturnValue (true, defaultReal (*s.getParameter (id)));
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom (15);
    readout.setBounds (r.removeFromBottom (17).reduced (juce::jmax (2, getWidth() / 12), 1));
    slider.setBounds (r);
}

void Knob::paint (juce::Graphics& g)
{
    const auto& s = skinOf (*this);
    styleReadout (readout, s);
    drawControlLegend (g, s, legend, getLocalBounds().removeFromBottom (15).toFloat(), hooks.isLocked && hooks.isLocked (id));
}

// ========================================================================= MiniKey
void MiniKey::mouseDown (const juce::MouseEvent& e)
{
    rightClicked = e.mods.isPopupMenu();
    if (rightClicked) { if (onRightClick) onRightClick(); return; }
    juce::Button::mouseDown (e);
}
void MiniKey::mouseUp (const juce::MouseEvent& e)
{
    if (rightClicked) { rightClicked = false; return; }
    juce::Button::mouseUp (e);
}

void MiniKey::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& s = skinOf (*this);
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (s.buttonEdge); g.fillRoundedRectangle (r, 3.f);
    auto face = r.reduced (1.2f);
    auto col = s.buttonBody;
    if (down) col = col.darker (0.25f); else if (over) col = col.brighter (0.08f);
    g.setGradientFill (juce::ColourGradient (col.brighter (0.15f), face.getTopLeft(), col.darker (0.2f), face.getBottomLeft(), false));
    g.fillRoundedRectangle (face, 2.f);
    const bool on = getToggleState();
    g.setColour (on ? s.ledOn : s.ledOff);
    g.fillEllipse (juce::Rectangle<float> (5.f, 5.f).withCentre ({ face.getX() + 7.f, face.getCentreY() }));
    if (on) { g.setColour (s.ledOn.withAlpha (0.3f)); g.fillEllipse (juce::Rectangle<float> (10.f, 10.f).withCentre ({ face.getX() + 7.f, face.getCentreY() })); }
    g.setColour ((s.buttonBody.getPerceivedBrightness() > 0.5f ? juce::Colour (0xff111111) : s.legend).withAlpha (isEnabled() ? 1.f : 0.4f));
    g.setFont (panelFont (10.f));
    g.drawText (getButtonText(), face.withTrimmedLeft (11.f), juce::Justification::centred, false);
}

// ======================================================================= TimedKnob
TimedKnob::TimedKnob (APVTS& s, TimedIds i, const juce::String& text, const PanelHooks& h)
    : state (s), ids (i), legend (text), hooks (h),
      timeSlider (*s.getParameter (i.time)), gridSlider (*s.getParameter (i.grid)),
      timeReadout (*s.getParameter (i.time)), gridReadout (*s.getParameter (i.grid))
{
    timeSlider.setup (h, ids.time);
    gridSlider.setup (h, ids.grid);
    for (auto* c : std::initializer_list<juce::Component*> { &timeSlider, &gridSlider, &timeReadout, &gridReadout, &syncKey, &feelKey })
        addAndMakeVisible (c);
    timeAtt = std::make_unique<APVTS::SliderAttachment> (s, ids.time, timeSlider);
    gridAtt = std::make_unique<APVTS::SliderAttachment> (s, ids.grid, gridSlider);
    timeSlider.setDoubleClickReturnValue (true, defaultReal (*s.getParameter (ids.time)));
    gridSlider.setDoubleClickReturnValue (true, defaultReal (*s.getParameter (ids.grid)));

    gridReadout.displayText = [this]
    {
        return Doppel::divisionText (juce::roundToInt (state.getRawParameterValue (ids.grid)->load()), feel);
    };
    timeReadout.setTooltip ("Double-click to type: \"250 ms\", \"1.2 s\", or a division such as \"1/28\" to switch to tempo sync");
    gridReadout.setTooltip ("Double-click to type: \"1/16\", \"1/8T\", \"1/4 dotted\", \"1/28\", \"2 bars\", or a time such as \"250 ms\"");
    for (auto* r : { &timeReadout, &gridReadout })
    {
        r->interceptText = [this] (const juce::String& t) { return commitText (t); };
        r->onCommitted   = [this] { if (hooks.touch) hooks.touch (synced ? ids.grid : ids.time); };
    }
    timeReadout.onRightClick = timeSlider.onRightClick;
    gridReadout.onRightClick = gridSlider.onRightClick;

    syncKey.setButtonText ("SYNC");
    syncKey.setTooltip (legend + ": tempo sync on / off");
    syncKey.onClick = [this] { syncAtt->setValueAsCompleteGesture (synced ? 0.f : 1.f); if (hooks.touch) hooks.touch (ids.sync); };
    syncKey.onRightClick = [this] { if (hooks.menu) hooks.menu (ids.sync); };
    feelKey.setTooltip (legend + ": Straight / Triplet / Dotted");
    feelKey.onClick = [this] { feelAtt->setValueAsCompleteGesture ((float) ((feel + 1) % 3)); if (hooks.touch) hooks.touch (ids.feel); };
    feelKey.onRightClick = [this] { if (hooks.menu) hooks.menu (ids.feel); };

    syncAtt = std::make_unique<juce::ParameterAttachment> (*s.getParameter (ids.sync), [this] (float v) { synced = v > 0.5f; refresh(); }, nullptr);
    feelAtt = std::make_unique<juce::ParameterAttachment> (*s.getParameter (ids.feel), [this] (float v) { feel = juce::roundToInt (v); refresh(); }, nullptr);
    syncAtt->sendInitialUpdate();
    feelAtt->sendInitialUpdate();
}

void TimedKnob::refresh()
{
    timeSlider.setVisible (! synced); timeReadout.setVisible (! synced);
    gridSlider.setVisible (synced);   gridReadout.setVisible (synced);
    syncKey.setToggleState (synced, juce::dontSendNotification);
    feelKey.setButtonText (Doppel::feelNames()[juce::jlimit (0, 2, feel)]);
    feelKey.setToggleState (synced && feel != 0, juce::dontSendNotification);
    feelKey.setEnabled (synced);
    gridReadout.refresh();
    repaint();
}

bool TimedKnob::commitText (const juce::String& text)
{
    if (auto d = Doppel::parseDivision (text, synced))
    {
        Doppel::setReal (state, ids.grid, (float) d->grid);
        Doppel::setReal (state, ids.feel, (float) d->feel);
        if (! synced) Doppel::setReal (state, ids.sync, 1.f);
        return true;
    }

    auto& p = *state.getParameter (ids.time);
    const auto lower = text.trim().toLowerCase().removeCharacters (" ");
    if (! lower.containsAnyOf ("0123456789") || lower.containsChar ('/')) return false;

    std::optional<float> norm;
    if (p.getLabel() == "Hz" && lower.endsWithChar ('s'))                // "500 ms" / "2 s" as a cycle length
    {
        const float secs = lower.getFloatValue() * (lower.endsWith ("ms") ? 0.001f : 1.f);
        if (secs <= 0.f) return false;
        const auto r = p.getNormalisableRange();
        norm = p.convertTo0to1 (juce::jlimit (r.start, r.end, 1.f / secs));
    }
    else norm = parseValueText (p, text);
    if (! norm) return false;

    Doppel::setReal (state, ids.time, p.convertFrom0to1 (*norm));
    if (synced) Doppel::setReal (state, ids.sync, 0.f);
    return true;
}

void TimedKnob::resized()
{
    auto r = getLocalBounds();
    auto keys = r.removeFromBottom (18);
    syncKey.setBounds (keys.removeFromLeft (keys.getWidth() * 3 / 5).reduced (1, 0));
    feelKey.setBounds (keys.reduced (1, 0));
    r.removeFromBottom (15);
    const auto ro = r.removeFromBottom (17).reduced (juce::jmax (2, getWidth() / 12), 1);
    timeReadout.setBounds (ro); gridReadout.setBounds (ro);
    timeSlider.setBounds (r); gridSlider.setBounds (r);
}

void TimedKnob::paint (juce::Graphics& g)
{
    const auto& s = skinOf (*this);
    styleReadout (timeReadout, s); styleReadout (gridReadout, s);
    drawControlLegend (g, s, legend, getLocalBounds().withTrimmedBottom (18).removeFromBottom (15).toFloat(),
                       hooks.isLocked && hooks.isLocked (ids.time));
}

// ===================================================================== ChoiceSwitch
ChoiceSwitch::ChoiceSwitch (APVTS& s, const juce::String& id, const juce::String& text, const PanelHooks& h)
    : param (*s.getParameter (id)),
      att (param, [this] (float v) { index = juce::roundToInt (v); repaint(); }, nullptr),
      readout (param), legend (text), hooks (h)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (&param)) count = juce::jmax (2, c->choices.size());
    addAndMakeVisible (readout);
    readout.onCommitted  = [this] { if (hooks.touch) hooks.touch (param.getParameterID()); };
    readout.onRightClick = [this] { if (hooks.menu) hooks.menu (param.getParameterID()); };
    att.sendInitialUpdate();
}

void ChoiceSwitch::mouseDown (const juce::MouseEvent& e)
{
    if (hooks.touch) hooks.touch (param.getParameterID());
    if (e.mods.isPopupMenu()) { if (hooks.menu) hooks.menu (param.getParameterID()); return; }
    att.setValueAsCompleteGesture ((float) ((index + 1) % count));
}

void ChoiceSwitch::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom (15);
    readout.setBounds (r.removeFromBottom (17).reduced (2, 1));
}

void ChoiceSwitch::paint (juce::Graphics& g)
{
    const auto& s = skinOf (*this);
    styleReadout (readout, s);
    auto r = getLocalBounds().toFloat();
    drawControlLegend (g, s, legend, r.removeFromBottom (15.f), hooks.isLocked && hooks.isLocked (param.getParameterID()));
    r.removeFromBottom (17.f);

    const float d = juce::jmin (r.getWidth(), r.getHeight()) * 0.52f;
    auto plate = r.withSizeKeepingCentre (d, d);
    const auto c = plate.getCentre();
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillEllipse (plate.translated (0.f, 2.f));
    g.setGradientFill (juce::ColourGradient (s.knobRim, plate.getX(), plate.getY(), s.knobBody.darker (0.3f), plate.getRight(), plate.getBottom(), false));
    g.fillEllipse (plate);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (plate.reduced (d * 0.2f));

    // position dots
    const float travel = d * 0.62f;
    for (int i = 0; i < count; ++i)
    {
        const float y = c.y - travel + 2.f * travel * (float) i / (float) (count - 1);
        g.setColour (i == index ? s.ledOn : s.ledOff);
        g.fillEllipse (juce::Rectangle<float> (4.5f, 4.5f).withCentre ({ c.x + d * 0.75f, y }));
    }

    // bat handle
    const float t = (float) index / (float) (count - 1);
    const juce::Point<float> tip (c.x, c.y - travel + 2.f * travel * t);
    const auto metal = s.machined ? s.knobCap : s.knobPointer;
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawLine ({ c.translated (1.5f, 2.f), tip.translated (1.5f, 2.f) }, d * 0.2f);
    g.setColour (metal.darker (0.25f));
    g.drawLine ({ c, tip }, d * 0.18f);
    auto ball = juce::Rectangle<float> (d * 0.36f, d * 0.36f).withCentre (tip);
    g.setGradientFill (juce::ColourGradient (metal.brighter (0.5f), ball.getX(), ball.getY(), metal.darker (0.5f), ball.getRight(), ball.getBottom(), false));
    g.fillEllipse (ball);
}

// ======================================================================= LedButton
LedButton::LedButton (APVTS& s, const juce::String& id, const juce::String& text, const PanelHooks& h)
    : juce::TextButton (text), param (*s.getParameter (id)), hooks (h)
{
    setClickingTogglesState (true);
    onClick = [this] { if (hooks.touch) hooks.touch (param.getParameterID()); };
    att = std::make_unique<APVTS::ButtonAttachment> (s, id, *this);
}

void LedButton::mouseDown (const juce::MouseEvent& e)
{
    rightClicked = e.mods.isPopupMenu();
    if (rightClicked) { if (hooks.menu) hooks.menu (param.getParameterID()); return; }
    juce::TextButton::mouseDown (e);
}

void LedButton::mouseUp (const juce::MouseEvent& e)
{
    if (rightClicked) { rightClicked = false; return; }
    juce::TextButton::mouseUp (e);
}

// ===================================================================== OledDisplay
OledDisplay::OledDisplay (DoppelVerbProcessor& p) : proc (p) { startTimerHz (30); }

void OledDisplay::showParam (const juce::String& id)
{
    touchedId = id;
    touchedAt = juce::Time::getMillisecondCounterHiRes();
    messageAt = -1.0e9;
    repaint();
}

void OledDisplay::showMessage (const juce::String& text)
{
    message = text;
    messageAt = juce::Time::getMillisecondCounterHiRes();
    repaint();
}

void OledDisplay::paint (juce::Graphics& g)
{
    const auto& s = skinOf (*this);
    auto r = getLocalBounds().toFloat();
    g.setColour (s.oledFrame); g.fillRoundedRectangle (r, 6.f);
    auto screen = r.reduced (5.f);
    g.setColour (s.oledBg); g.fillRoundedRectangle (screen, 3.f);

    auto area = screen.reduced (10.f, 6.f);
    auto radar = area.removeFromRight (area.getHeight() * 1.35f);
    auto& st = proc.apvts;
    const bool dopOn = st.getRawParameterValue (pid::dopOn)->load() > 0.5f;

    // ---- text side ---------------------------------------------------------------
    g.setColour (s.oledText);
    g.setFont (monoFont (12.5f, true));
    auto line = area.removeFromTop (16.f);
    g.drawText (juce::String (proc.liveBpm.load(), 1) + " BPM  [" + (proc.getABSlot() == 0 ? "A" : "B") + "]", line, juce::Justification::centredLeft);

    const double now = juce::Time::getMillisecondCounterHiRes();
    auto foot = area.removeFromBottom (16.f);
    if (proc.isLearning())
    {
        g.setFont (monoFont (12.f)); g.setColour (s.oledText.withAlpha (0.7f));
        g.drawText ("MIDI LEARN - MOVE A CONTROLLER", area.removeFromTop (16.f), juce::Justification::centredLeft);
        g.setColour (s.oledText); g.setFont (monoFont (20.f, true));
        if (auto* p = st.getParameter (proc.learningParamId())) g.drawText (p->getName (32).toUpperCase(), area, juce::Justification::centredLeft);
    }
    else if (now - messageAt < 3000.0)
    {
        g.setFont (monoFont (13.f, true));
        g.drawFittedText (message.toUpperCase(), area.toNearestInt(), juce::Justification::centredLeft, 3, 0.8f);
    }
    else if (auto* p = now - touchedAt < 2500.0 ? st.getParameter (touchedId) : nullptr)
    {
        g.setFont (monoFont (12.f)); g.setColour (s.oledText.withAlpha (0.7f));
        auto name = p->getName (32).toUpperCase();
        const int cc = proc.ccForParam (touchedId);
        if (cc >= 0) name << "   CC " << cc;
        if (proc.isLocked (touchedId)) name << "   LOCKED";
        g.drawText (name, area.removeFromTop (16.f), juce::Justification::centredLeft);
        g.setColour (s.oledText); g.setFont (monoFont (juce::jmin (28.f, area.getHeight() * 0.8f), true));
        g.drawText (valueText (*p), area, juce::Justification::centredLeft);
    }
    else
    {
        g.setFont (monoFont (juce::jmin (24.f, area.getHeight() * 0.45f), true));
        g.drawText ("DOPPELVERB", area.removeFromTop (area.getHeight() * 0.58f), juce::Justification::centredLeft);
        g.setFont (monoFont (12.f)); g.setColour (s.oledText.withAlpha (0.7f));
        const int prog = proc.getDisplayedProgram();
        g.drawText (prog >= 0 ? proc.getProgramName (prog).toUpperCase() : juce::String ("USER PRESET"), area, juce::Justification::topLeft);
    }
    const float gr = proc.meters.grDb.load();
    g.setFont (monoFont (11.5f)); g.setColour (s.oledText.withAlpha (0.8f));
    juce::String info;
    if (dopOn) info << "PITCH " << (proc.livePitch.load() >= 0.f ? "+" : "") << juce::String (proc.livePitch.load(), 2) << " ST";
    else       info << "DOPPEL OFF";
    if (proc.numLocks() > 0) info << "  LOCKS " << proc.numLocks();
    if (gr < -0.3f) info << "  LIM " << juce::String (gr, 1);
    g.drawText (info, foot, juce::Justification::centredLeft);

    // ---- motion field: listener at the bottom centre, source moving around it --------------
    const juce::Point<float> ear (radar.getCentreX(), radar.getBottom() - 8.f);
    const float reach = juce::jmin (radar.getWidth() * 0.5f - 4.f, radar.getHeight() - 14.f);
    g.setColour (s.oledDim);
    for (int i = 1; i <= 3; ++i)
    {
        juce::Path arc;
        const float rad = reach * (float) i / 3.f;
        arc.addCentredArc (ear.x, ear.y, rad, rad, 0.f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
        g.strokePath (arc, juce::PathStrokeType (1.f));
    }
    g.setFont (monoFont (10.f));
    g.drawText ("L", juce::Rectangle<float> (12.f, 12.f).withCentre ({ ear.x - reach + 2.f, ear.y - 8.f }), juce::Justification::centred);
    g.drawText ("R", juce::Rectangle<float> (12.f, 12.f).withCentre ({ ear.x + reach - 2.f, ear.y - 8.f }), juce::Justification::centred);
    g.setColour (s.oledText);
    g.fillEllipse (juce::Rectangle<float> (6.f, 6.f).withCentre (ear));
    if (dopOn)
    {
        const float a = proc.livePan.load() * juce::MathConstants<float>::halfPi * 0.95f;
        const auto pt = ear.getPointOnCircumference (reach * (0.28f + 0.7f * proc.liveDist.load()), a);
        trail[trailPos] = pt; trailPos = (trailPos + 1) % trail.size();
        for (size_t i = 0; i < trail.size(); ++i)
        {
            const auto q = trail[(trailPos + i) % trail.size()];
            if (q.isOrigin()) continue;
            g.setColour (s.oledText.withAlpha (0.35f * (float) i / (float) trail.size()));
            g.fillEllipse (juce::Rectangle<float> (4.f, 4.f).withCentre (q));
        }
        g.setColour (s.ledOn);
        g.fillEllipse (juce::Rectangle<float> (9.f, 9.f).withCentre (pt));
    }
}

// ===================================================================== MeterBridge
static float toDb (float v) { return juce::Decibels::gainToDecibels (v, -60.f); }
static float meterPos (float db) { return juce::jlimit (0.f, 1.f, (db + 60.f) / 66.f); }      // -60 .. +6 dBFS

MeterBridge::MeterBridge (DoppelVerbProcessor& p) : proc (p)
{
    level.fill (-60.f); hold.fill (-60.f);
    setTooltip ("Input, wet and output peak levels (dBFS), with limiter gain reduction. Click to reset the peak hold.");
    startTimerHz (30);
}

void MeterBridge::mouseDown (const juce::MouseEvent&) { hold.fill (-60.f); repaint(); }

void MeterBridge::timerCallback()
{
    std::atomic<float>* src[] = { &proc.meters.in, &proc.meters.wet, &proc.meters.outL, &proc.meters.outR };
    for (size_t i = 0; i < 4; ++i)
    {
        const float db = toDb (src[i]->exchange (0.f));
        level[i] = juce::jmax (db, level[i] - 1.1f);                    // ~33 dB/s fall
        hold[i] = juce::jmax (hold[i], db);
    }
    gr = proc.meters.grDb.load();
    repaint();
}

void MeterBridge::paint (juce::Graphics& g)
{
    const auto& s = skinOf (*this);
    auto r = getLocalBounds().toFloat();
    g.setColour (s.oledFrame); g.fillRoundedRectangle (r, 5.f);
    r = r.reduced (3.f);
    g.setColour (s.oledBg); g.fillRoundedRectangle (r, 3.f);
    r = r.reduced (6.f, 5.f);

    static const char* names[] = { "IN", "WET", "L", "R" };
    const float rowH = r.getHeight() / 5.f;
    for (size_t i = 0; i < 4; ++i)
    {
        auto row = r.removeFromTop (rowH).reduced (0.f, 1.5f);
        g.setColour (s.oledText.withAlpha (0.8f)); g.setFont (monoFont (10.5f, true));
        g.drawText (names[i], row.removeFromLeft (28.f), juce::Justification::centredLeft);
        auto num = row.removeFromRight (36.f);
        g.setColour (hold[i] > 0.f ? s.ledOn : s.oledText.withAlpha (0.8f));
        g.drawText (hold[i] <= -59.9f ? juce::String ("-inf") : juce::String (hold[i], 1), num, juce::Justification::centredRight);
        row = row.withTrimmedRight (4.f);
        const int segs = juce::jmax (8, (int) (row.getWidth() / 5.f));
        const float sw = row.getWidth() / (float) segs;
        for (int k = 0; k < segs; ++k)
        {
            const float at = ((float) k + 0.5f) / (float) segs;
            const bool lit = at <= meterPos (level[i]), peak = std::abs (at - meterPos (hold[i])) < 0.5f / (float) segs && hold[i] > -59.f;
            const auto col = at > meterPos (0.f) ? juce::Colour (0xffff3b30) : at > meterPos (-9.f) ? s.gridAccent : s.oledText;
            g.setColour (lit || peak ? col : s.oledDim.withAlpha (0.45f));
            g.fillRect (row.getX() + (float) k * sw, row.getY(), sw - 1.2f, row.getHeight());
        }
    }
    auto row = r.reduced (0.f, 1.5f);
    g.setColour (s.oledText.withAlpha (0.8f)); g.setFont (monoFont (10.5f, true));
    g.drawText ("GR", row.removeFromLeft (28.f), juce::Justification::centredLeft);
    auto num = row.removeFromRight (36.f);
    g.drawText (juce::String (juce::jmin (0.f, gr), 1), num, juce::Justification::centredRight);
    row = row.withTrimmedRight (4.f);
    g.setColour (s.oledDim.withAlpha (0.45f)); g.fillRect (row);
    g.setColour (s.gridAccent); g.fillRect (row.removeFromRight (row.getWidth() * juce::jlimit (0.f, 1.f, -gr / 18.f)));
}
} // namespace Neptune
