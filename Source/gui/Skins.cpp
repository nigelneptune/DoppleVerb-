#include "Skins.h"

namespace Neptune
{
using juce::Colour;

static std::array<Skin, kNumSkins> makeSkins()
{
    std::array<Skin, kNumSkins> s;

    // 1. Neptune Blue — brushed metallic blue, SynchroComp 5000 family look.
    auto& b = s[0];
    b.name = "Neptune Blue";
    b.panelTop = Colour (0xff2c5f9e); b.panelBottom = Colour (0xff163764); b.brushStreak = Colour (0x14ffffff); b.brushed = true;
    b.legend = Colour (0xffeef4ff); b.legendDim = Colour (0xffa9c2e6);
    b.sectionBar = Colour (0xffd9e6f7); b.sectionText = Colour (0xff10284a);
    b.knobBody = Colour (0xff1a1f2a); b.knobRim = Colour (0xff8ea6c8); b.knobCap = Colour (0xff303848);
    b.knobPointer = Colour (0xffffffff); b.knobArc = Colour (0xff6fd3ff);
    b.buttonBody = Colour (0xffc9d3e0); b.buttonEdge = Colour (0xff0d1c33);
    b.ledOn = Colour (0xff4fe3ff); b.ledOff = Colour (0xff22344f);
    b.oledBg = Colour (0xff02070d); b.oledText = Colour (0xff7fe6ff); b.oledDim = Colour (0xff1f5a6e); b.oledFrame = Colour (0xff0b1a2c);
    b.gridBg = Colour (0xff0f2443); b.gridLine = Colour (0xff2c4f7c); b.gridOn = Colour (0xff7fe6ff);
    b.gridAccent = Colour (0xffffc04d); b.gridSlide = Colour (0xff9d8cff); b.gridPlayhead = Colour (0x55ffffff);

    // 2. Neptune Green — brushed metallic green chassis, high-contrast legends, mint OLED.
    auto& n = s[1];
    n.name = "Neptune Green";
    n.panelTop = Colour (0xff2f7a55); n.panelBottom = Colour (0xff17432d); n.brushStreak = Colour (0x16ffffff); n.brushed = true;
    n.legend = Colour (0xfff2fff6); n.legendDim = Colour (0xffb5dcc4);
    n.sectionBar = Colour (0xffe1f3e7); n.sectionText = Colour (0xff0f2e1d);
    n.knobBody = Colour (0xff17201b); n.knobRim = Colour (0xff93bca4); n.knobCap = Colour (0xff2c3a32);
    n.knobPointer = Colour (0xffffffff); n.knobArc = Colour (0xff7dffb2);
    n.buttonBody = Colour (0xffcfdcd3); n.buttonEdge = Colour (0xff0b2116);
    n.ledOn = Colour (0xff6dffa8); n.ledOff = Colour (0xff1d3a29);
    n.oledBg = Colour (0xff020a05); n.oledText = Colour (0xff8affbf); n.oledDim = Colour (0xff1f5c3a); n.oledFrame = Colour (0xff0b2416);
    n.gridBg = Colour (0xff10301f); n.gridLine = Colour (0xff2f6247); n.gridOn = Colour (0xff8affbf);
    n.gridAccent = Colour (0xffffd166); n.gridSlide = Colour (0xff9ad7ff); n.gridPlayhead = Colour (0x55ffffff);

    // 3. Classic 1997 — industrial grey/silver, high-contrast red LEDs.
    auto& c = s[2];
    c.name = "Classic 1997";
    c.panelTop = Colour (0xffb9bcbf); c.panelBottom = Colour (0xff8d9094); c.brushStreak = Colour (0x10ffffff); c.brushed = true;
    c.legend = Colour (0xff111111); c.legendDim = Colour (0xff3b3d40);
    c.sectionBar = Colour (0xff151515); c.sectionText = Colour (0xffe9e9e9);
    c.knobBody = Colour (0xff141414); c.knobRim = Colour (0xff505050); c.knobCap = Colour (0xff262626);
    c.knobPointer = Colour (0xfff2f2f2); c.knobArc = Colour (0xffe8341c);
    c.buttonBody = Colour (0xff2a2a2a); c.buttonEdge = Colour (0xff000000);
    c.ledOn = Colour (0xffff2a12); c.ledOff = Colour (0xff4a1610);
    c.oledBg = Colour (0xff1a0402); c.oledText = Colour (0xffff4a2a); c.oledDim = Colour (0xff5a1a10); c.oledFrame = Colour (0xff222222);
    c.gridBg = Colour (0xff2b2c2e); c.gridLine = Colour (0xff4b4d50); c.gridOn = Colour (0xffe9e9e9);
    c.gridAccent = Colour (0xffff3a1c); c.gridSlide = Colour (0xffffb000); c.gridPlayhead = Colour (0x44ff2a12);

    // 4. 2026 Reissue — dark matte chassis, white legends, amber OLED framing.
    auto& r = s[3];
    r.name = "2026 Reissue";
    r.panelTop = Colour (0xff2a2b2e); r.panelBottom = Colour (0xff1c1d1f); r.brushStreak = Colour (0x00000000); r.brushed = false;
    r.legend = Colour (0xfff4f4f4); r.legendDim = Colour (0xffb5b5b5);
    r.sectionBar = Colour (0xffe9e9e9); r.sectionText = Colour (0xff1c1d1f);
    r.knobBody = Colour (0xff121214); r.knobRim = Colour (0xff3d3e42); r.knobCap = Colour (0xff1d1e21);
    r.knobPointer = Colour (0xffffffff); r.knobArc = Colour (0xffffb43a);
    r.buttonBody = Colour (0xffd4d4d4); r.buttonEdge = Colour (0xff0c0c0c);
    r.ledOn = Colour (0xffffb43a); r.ledOff = Colour (0xff3a2a14);
    r.oledBg = Colour (0xff050505); r.oledText = Colour (0xfff3f3f3); r.oledDim = Colour (0xff4a4a4a); r.oledFrame = Colour (0xffffb43a);
    r.gridBg = Colour (0xff17181a); r.gridLine = Colour (0xff3a3b3f); r.gridOn = Colour (0xfff3f3f3);
    r.gridAccent = Colour (0xffffb43a); r.gridSlide = Colour (0xff7ec8ff); r.gridPlayhead = Colour (0x40ffffff);

    // 5. Hardware Edition — anodised graphite / slate-blue faceplate, engraved legends,
    //    machined silver knobs, bevelled tactile switches: a studio unit on screen.
    auto& h = s[4];
    h.name = "Hardware Edition";
    h.panelTop = Colour (0xff3a4452); h.panelBottom = Colour (0xff232a34); h.brushStreak = Colour (0x0dffffff); h.brushed = true;
    h.legend = Colour (0xffdfe6ee); h.legendDim = Colour (0xff9aa7b6);
    h.sectionBar = Colour (0xffb9c4d0); h.sectionText = Colour (0xff1a2029);
    h.knobBody = Colour (0xff8e959e); h.knobRim = Colour (0xffe9edf1); h.knobCap = Colour (0xffc9ced4);
    h.knobPointer = Colour (0xff15191f); h.knobArc = Colour (0xffff8a3d);
    h.buttonBody = Colour (0xff2b313a); h.buttonEdge = Colour (0xff0b0e12);
    h.ledOn = Colour (0xffff6a2a); h.ledOff = Colour (0xff3a2219);
    h.oledBg = Colour (0xff050807); h.oledText = Colour (0xffffb15a); h.oledDim = Colour (0xff5a3a1c); h.oledFrame = Colour (0xff12161b);
    h.gridBg = Colour (0xff161b22); h.gridLine = Colour (0xff36404c); h.gridOn = Colour (0xffffd29a);
    h.gridAccent = Colour (0xffff6a2a); h.gridSlide = Colour (0xff8fc8ff); h.gridPlayhead = Colour (0x40ffffff);
    h.machined = true; h.engraved = true; h.screws = true; h.grainLines = 1400;

    // 6. Neptune Ice — light brushed aluminium, ink legends, ice-blue accents.
    auto& ice = s[5];
    ice.name = "Neptune Ice";
    ice.panelTop = Colour (0xffe4e9ee); ice.panelBottom = Colour (0xffbfc8d1); ice.brushStreak = Colour (0x18ffffff); ice.brushed = true;
    ice.legend = Colour (0xff17212c); ice.legendDim = Colour (0xff4a5866);
    ice.sectionBar = Colour (0xff1d2b3a); ice.sectionText = Colour (0xffeaf3fb);
    ice.knobBody = Colour (0xff1a2230); ice.knobRim = Colour (0xff5a6b80); ice.knobCap = Colour (0xff2a3546);
    ice.knobPointer = Colour (0xffffffff); ice.knobArc = Colour (0xff2fa8ff);
    ice.buttonBody = Colour (0xfff4f7fa); ice.buttonEdge = Colour (0xff5d6b79);
    ice.ledOn = Colour (0xff2fa8ff); ice.ledOff = Colour (0xff9fb0c2);
    ice.oledBg = Colour (0xff04101c); ice.oledText = Colour (0xff9fdcff); ice.oledDim = Colour (0xff24506e); ice.oledFrame = Colour (0xff4a5866);
    ice.gridBg = Colour (0xff0d1a28); ice.gridLine = Colour (0xff2b4560); ice.gridOn = Colour (0xff9fdcff);
    ice.gridAccent = Colour (0xffffb02e); ice.gridSlide = Colour (0xffb99cff); ice.gridPlayhead = Colour (0x55ffffff);
    ice.engraved = true; ice.grainLines = 900;
    return s;
}

void drawLegend (juce::Graphics& g, const Skin& s, const juce::String& text, juce::Rectangle<float> area,
                 juce::Justification just, juce::Colour colour)
{
    if (s.engraved)
    {
        // Cut into the metal: dark lip above-left, catch-light below-right.
        const bool light = s.panelTop.getPerceivedBrightness() > 0.5f;
        g.setColour ((light ? juce::Colours::white : juce::Colours::black).withAlpha (light ? 0.7f : 0.55f));
        g.drawText (text, area.translated (0.f, 1.f), just, false);
        g.setColour ((light ? juce::Colours::black : juce::Colours::white).withAlpha (0.18f));
        g.drawText (text, area.translated (0.f, -0.7f), just, false);
    }
    g.setColour (colour);
    g.drawText (text, area, just, false);
}

const Skin& getSkin (int index)
{
    static const auto skins = makeSkins();
    return skins[(size_t) juce::jlimit (0, kNumSkins - 1, index)];
}

juce::StringArray skinNames() { return { "Neptune Blue", "Neptune Green", "Classic 1997", "2026 Reissue", "Hardware Edition", "Neptune Ice" }; }

juce::Font panelFont (float height, bool bold)
{
    static const juce::String face = []
    {
        const auto installed = juce::Font::findAllTypefaceNames();
        for (auto* candidate : { "Eurostile", "Eurostile LT Std", "Microgramma", "Michroma", "Bahnschrift", "Arial" })
            if (installed.contains (candidate)) return juce::String (candidate);
        return juce::Font::getDefaultSansSerifFontName();
    }();
    return juce::Font (juce::FontOptions (face, height, bold ? juce::Font::bold : juce::Font::plain))
               .withHorizontalScale (face.startsWith ("Euro") || face == "Microgramma" ? 1.0f : 1.12f);
}

void SkinLookAndFeel::setSkin (const Skin& s)
{
    current = &s;
    setColour (juce::ComboBox::backgroundColourId, s.oledBg);
    setColour (juce::ComboBox::textColourId, s.oledText);
    setColour (juce::ComboBox::outlineColourId, s.oledFrame);
    setColour (juce::ComboBox::arrowColourId, s.oledText);
    setColour (juce::PopupMenu::backgroundColourId, s.oledBg);
    setColour (juce::PopupMenu::textColourId, s.oledText);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, s.oledDim);
    setColour (juce::Label::textColourId, s.legend);
    setColour (juce::TextButton::textColourOffId, s.legend);
    setColour (juce::TooltipWindow::backgroundColourId, s.oledBg);
    setColour (juce::TooltipWindow::textColourId, s.oledText);
    setColour (juce::TooltipWindow::outlineColourId, s.oledFrame);
    setColour (juce::Slider::backgroundColourId, s.oledBg);
    setColour (juce::Slider::trackColourId, s.knobArc.withAlpha (0.55f));
    setColour (juce::Slider::textBoxTextColourId, s.oledText);
    setColour (juce::Slider::textBoxOutlineColourId, s.oledFrame);
    setColour (juce::AlertWindow::backgroundColourId, s.panelBottom);
    setColour (juce::AlertWindow::textColourId, s.legend);
}

void SkinLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float start, float end, juce::Slider&)
{
    const auto& s = *current;
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.f);
    const float d = juce::jmin (bounds.getWidth(), bounds.getHeight());
    auto r = bounds.withSizeKeepingCentre (d, d);
    const auto c = r.getCentre();
    const float angle = start + pos * (end - start);

    // tick ring (hardware-style skirt markings)
    g.setColour (s.legendDim.withAlpha (0.8f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = start + (end - start) * (float) i / 10.f;
        auto p1 = c.getPointOnCircumference (d * 0.5f, a), p2 = c.getPointOnCircumference (d * 0.43f, a);
        g.drawLine ({ p1, p2 }, i % 5 == 0 ? 1.4f : 0.8f);
    }

    // value arc
    juce::Path arc;
    arc.addCentredArc (c.x, c.y, d * 0.41f, d * 0.41f, 0.f, start, angle, true);
    g.setColour (s.knobArc.withAlpha (0.9f));
    g.strokePath (arc, juce::PathStrokeType (d * 0.035f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (s.machined)
    {
        // Machined aluminium: shadow, fine-knurled skirt, brushed cap with a radial
        // specular highlight and an engraved pointer line.
        auto body = r.reduced (d * 0.12f);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (body.translated (0.f, d * 0.035f).expanded (d * 0.01f));

        g.setGradientFill (juce::ColourGradient (s.knobRim, body.getX(), body.getY(), s.knobBody.darker (0.35f),
                                                 body.getRight(), body.getBottom(), false));
        g.fillEllipse (body);
        const int teeth = 48;
        for (int i = 0; i < teeth; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / (float) teeth + angle;
            const float lit = 0.5f + 0.5f * std::cos (a + 0.8f);               // light from upper-left
            g.setColour ((i % 2 ? juce::Colours::black : juce::Colours::white).withAlpha (0.10f + 0.18f * lit));
            g.drawLine ({ c.getPointOnCircumference (body.getWidth() * 0.5f, a),
                          c.getPointOnCircumference (body.getWidth() * 0.41f, a) }, 1.1f);
        }

        auto cap = body.reduced (body.getWidth() * 0.1f);
        g.setGradientFill (juce::ColourGradient (s.knobCap.brighter (0.35f), cap.getX(), cap.getY(),
                                                 s.knobCap.darker (0.45f), cap.getRight(), cap.getBottom(), false));
        g.fillEllipse (cap);
        // concentric lathe rings
        for (float k = 0.25f; k < 0.95f; k += 0.14f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.drawEllipse (cap.withSizeKeepingCentre (cap.getWidth() * k, cap.getHeight() * k), 0.8f);
        }
        // specular hot-spot
        juce::ColourGradient spec (juce::Colours::white.withAlpha (0.55f), cap.getX() + cap.getWidth() * 0.32f, cap.getY() + cap.getHeight() * 0.28f,
                                   juce::Colours::white.withAlpha (0.f), cap.getX() + cap.getWidth() * 0.32f, cap.getY() + cap.getHeight() * 0.85f, true);
        g.setGradientFill (spec);
        g.fillEllipse (cap);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawEllipse (cap, 1.f);

        // engraved pointer (dark groove + light lip)
        const auto p0 = c.getPointOnCircumference (cap.getWidth() * 0.08f, angle);
        const auto p1 = c.getPointOnCircumference (body.getWidth() * 0.47f, angle);
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.drawLine ({ p0.translated (0.7f, 0.7f), p1.translated (0.7f, 0.7f) }, d * 0.045f);
        g.setColour (s.knobPointer);
        g.drawLine ({ p0, p1 }, d * 0.045f);
        return;
    }

    // knurled body
    auto body = r.reduced (d * 0.14f);
    g.setGradientFill (juce::ColourGradient (s.knobRim, body.getTopLeft(), s.knobBody, body.getBottomRight(), false));
    g.fillEllipse (body);
    g.setColour (s.knobBody.darker (0.6f));
    for (int i = 0; i < 24; ++i)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) i / 24.f + angle;
        g.drawLine ({ c.getPointOnCircumference (body.getWidth() * 0.5f, a),
                      c.getPointOnCircumference (body.getWidth() * 0.44f, a) }, 1.f);
    }
    auto cap = body.reduced (body.getWidth() * 0.12f);
    g.setGradientFill (juce::ColourGradient (s.knobCap.brighter (0.25f), cap.getTopLeft(), s.knobCap.darker (0.3f), cap.getBottomRight(), false));
    g.fillEllipse (cap);

    // pointer
    g.setColour (s.knobPointer);
    g.drawLine ({ c.getPointOnCircumference (cap.getWidth() * 0.12f, angle),
                  c.getPointOnCircumference (body.getWidth() * 0.48f, angle) }, d * 0.05f);
}

void SkinLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    const auto& s = *current;
    auto r = b.getLocalBounds().toFloat().reduced (1.5f);
    g.setColour (s.buttonEdge);
    g.fillRoundedRectangle (r, 3.f);
    auto face = r.reduced (2.f);
    auto col = s.buttonBody;
    if (down) col = col.darker (0.25f); else if (over) col = col.brighter (0.08f);
    g.setGradientFill (juce::ColourGradient (col.brighter (0.15f), face.getTopLeft(), col.darker (0.2f), face.getBottomLeft(), false));
    g.fillRoundedRectangle (face, 2.f);
    if (s.machined)
    {
        // tactile cap: top bevel catch-light, bottom shadow, travel when pressed
        g.setColour (juce::Colours::white.withAlpha (down ? 0.05f : 0.16f));
        g.drawLine (face.getX() + 3.f, face.getY() + 1.f, face.getRight() - 3.f, face.getY() + 1.f, 1.2f);
        g.setColour (juce::Colours::black.withAlpha (down ? 0.15f : 0.4f));
        g.drawLine (face.getX() + 3.f, face.getBottom() - 1.f, face.getRight() - 3.f, face.getBottom() - 1.f, 1.5f);
    }

    // LED window
    const bool on = b.getToggleState();
    auto led = face.removeFromTop (juce::jmin (8.f, face.getHeight() * 0.3f)).withSizeKeepingCentre (10.f, 5.f).translated (0.f, 3.f);
    g.setColour (on ? s.ledOn : s.ledOff);
    g.fillRoundedRectangle (led, 1.5f);
    if (on) { g.setColour (s.ledOn.withAlpha (0.35f)); g.fillRoundedRectangle (led.expanded (3.f), 4.f); }
}

void SkinLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const auto& s = *current;
    g.setFont (panelFont (juce::jmin (11.f, b.getHeight() * 0.32f)));
    g.setColour (s.buttonBody.getPerceivedBrightness() > 0.5f ? juce::Colour (0xff111111) : s.legend);
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (3).withTrimmedTop (b.getHeight() / 3), juce::Justification::centred, 1);
}

void SkinLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    const auto& s = *current;
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (s.oledBg); g.fillRoundedRectangle (r, 3.f);
    g.setColour (s.oledFrame); g.drawRoundedRectangle (r, 3.f, 1.f);
    juce::Path tri; tri.addTriangle ((float) w - 14.f, h * 0.4f, (float) w - 6.f, h * 0.4f, (float) w - 10.f, h * 0.62f);
    g.setColour (s.oledText); g.fillPath (tri);
}
} // namespace Neptune
