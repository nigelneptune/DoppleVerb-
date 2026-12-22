#include "About.h"
#include "Widgets.h"
#include "../PluginProcessor.h"

namespace Neptune
{
void drawNeptuneEmblem (juce::Graphics& g, juce::Rectangle<float> area, const Skin& s)
{
    const float d = juce::jmin (area.getWidth(), area.getHeight());
    auto planet = area.withSizeKeepingCentre (d * 0.62f, d * 0.62f);
    const auto c = planet.getCentre();
    const auto tint = s.knobArc;

    // back half of the ring
    juce::Path ring;
    ring.addEllipse (juce::Rectangle<float> (d * 0.98f, d * 0.26f).withCentre (c));
    const auto ringTf = juce::AffineTransform::rotation (-0.35f, c.x, c.y);
    g.setColour (tint.withAlpha (0.45f));
    g.strokePath (ring, juce::PathStrokeType (d * 0.035f), ringTf);

    // planet body: deep-to-bright radial gradient + atmospheric bands
    juce::ColourGradient body (tint.brighter (0.6f), c.x - d * 0.12f, c.y - d * 0.14f,
                               tint.darker (1.4f), c.x + d * 0.3f, c.y + d * 0.3f, true);
    g.setGradientFill (body);
    g.fillEllipse (planet);

    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addEllipse (planet);
        g.reduceClipRegion (clip);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        for (int i = 0; i < 5; ++i)
        {
            const float y = planet.getY() + planet.getHeight() * (0.2f + 0.15f * (float) i);
            g.fillRect (juce::Rectangle<float> (planet.getX(), y, planet.getWidth(), d * 0.022f * (1.f + (float) (i % 2))));
        }
        // the Great Dark Spot
        g.setColour (tint.darker (2.0f).withAlpha (0.55f));
        g.fillEllipse (juce::Rectangle<float> (d * 0.14f, d * 0.08f).withCentre ({ c.x + d * 0.08f, c.y + d * 0.05f }));
    }

    // front half of the ring (lower arc) over the planet
    juce::Path front;
    front.addCentredArc (c.x, c.y, d * 0.49f, d * 0.13f, 0.f,
                         juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi + juce::MathConstants<float>::pi, true);
    g.setColour (tint.withAlpha (0.9f));
    g.strokePath (front, juce::PathStrokeType (d * 0.04f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), ringTf);
}

void EmblemButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    const auto& s = skinOf (*this);
    auto r = getLocalBounds().toFloat();
    if (over || down) { g.setColour (s.legend.withAlpha (down ? 0.25f : 0.12f)); g.fillEllipse (r); }
    drawNeptuneEmblem (g, r.reduced (1.f), s);
}

AboutOverlay::AboutOverlay (DoppelVerbProcessor& p)
    : proc (p),
      site ("splitstems.com", juce::URL ("https://www.splitstems.com")),
      scribesim ("scribesim.co.uk", juce::URL ("https://scribesim.co.uk")),
      soundcloud ("Nigel Neptune on SoundCloud", juce::URL ("https://soundcloud.com/nigelneptune"))
{
    for (auto* l : { &site, &scribesim, &soundcloud })
    {
        l->setFont (panelFont (15.f), false, juce::Justification::centred);
        addAndMakeVisible (*l);
    }
    close.onClick = [this] { setVisible (false); };
    addAndMakeVisible (close);
    startTimerHz (4);
}

void AboutOverlay::mouseDown (const juce::MouseEvent& e)
{
    if (! card().contains (e.getPosition())) setVisible (false);
}

void AboutOverlay::resized()
{
    const auto c = card();
    site.setBounds (c.getX() + 40, c.getY() + 330, c.getWidth() - 80, 24);
    scribesim.setBounds (c.getX() + 40, c.getY() + 390, c.getWidth() - 80, 24);
    soundcloud.setBounds (c.getX() + 40, c.getY() + 418, c.getWidth() - 80, 24);
    close.setBounds (c.getCentreX() - 60, c.getBottom() - 52, 120, 38);
}

void AboutOverlay::paint (juce::Graphics& g)
{
    const auto& s = skinOf (*this);
    const auto link = s.panelTop.getPerceivedBrightness() > 0.5f ? s.legend : s.oledText;
    for (auto* l : { &site, &scribesim, &soundcloud }) l->setColour (juce::HyperlinkButton::textColourId, link);

    g.fillAll (juce::Colours::black.withAlpha (0.6f));
    auto c = card().toFloat();
    g.setGradientFill (juce::ColourGradient (s.panelTop, c.getX(), c.getY(), s.panelBottom, c.getX(), c.getBottom(), false));
    g.fillRoundedRectangle (c, 12.f);
    g.setColour (s.sectionBar.withAlpha (0.6f));
    g.drawRoundedRectangle (c, 12.f, 2.f);

    drawNeptuneEmblem (g, juce::Rectangle<float> (c.getCentreX() - 72.f, c.getY() + 16.f, 144.f, 144.f), s);

    auto text = c.reduced (36.f, 0.f).withTrimmedTop (168.f);
    g.setColour (s.legend);
    g.setFont (panelFont (30.f));
    g.drawText ("NEPTUNE DOPPELVERB", text.removeFromTop (36.f), juce::Justification::centred);
    g.setFont (panelFont (14.f, false));
    g.setColour (s.legendDim);
    g.drawText ("Neptune Precision AudioWare  -  Planet Neptune Enterprises", text.removeFromTop (22.f), juce::Justification::centred);
    g.setColour (s.legend);
    g.setFont (panelFont (14.f));
    g.drawText ("Main Developer: Nigel Neptune (Neptune Precision AudioWare)", text.removeFromTop (22.f), juce::Justification::centred);

    auto badge = text.removeFromTop (28.f).withSizeKeepingCentre (86.f, 20.f);
    g.setColour (s.knobArc);
    g.fillRoundedRectangle (badge, 10.f);
    g.setColour (s.knobArc.getPerceivedBrightness() > 0.55f ? juce::Colours::black : juce::Colours::white);
    g.setFont (panelFont (12.f));
    g.drawText (juce::String ("v") + Doppel::kVersion, badge, juce::Justification::centred);

    g.setColour (s.legendDim);
    g.setFont (panelFont (12.5f, false));
    g.drawFittedText ("An original Neptune reverb engine, inspired by the character of the Lexicon 480L,\n"
                      "with a Doppler and reverse stage on the wet signal. Not affiliated with Lexicon or Harman.",
                      text.removeFromTop (40.f).toNearestInt(), juce::Justification::centred, 2);

    g.setFont (panelFont (12.f, false));
    g.drawFittedText ("Professional-grade browser-based stem splitting and audio editing studio powered by AI audio separation.",
                      juce::Rectangle<int> ((int) c.getX() + 30, (int) c.getY() + 354, (int) c.getWidth() - 60, 20),
                      juce::Justification::centred, 1, 0.8f);

    auto diag = c.reduced (24.f, 0.f).withTrimmedTop (464.f).removeFromTop (60.f);
    g.setColour (s.oledBg);
    g.fillRoundedRectangle (diag, 6.f);
    g.setColour (s.oledText);
    g.setFont (monoFont (12.5f));
    juce::String l1, l2;
    l1 << "SR " << juce::String (proc.preparedRate.load() / 1000.0, 1) << " kHz   BUFFER " << proc.preparedBlock.load()
       << " (last " << proc.lastBlock.load() << ")   LATENCY " << proc.getLatencySamples() << " smp   STATE v" << Doppel::kStateVersion;
    l2 << "SKIN " << s.name.toUpperCase() << "   BUILD v" << Doppel::kVersion << " (" << __DATE__ << ")   MIDI CC MAPS " << proc.numMidiMappings()
       << "   " << juce::PluginHostType().getHostDescription();
    auto d2 = diag.reduced (12.f, 6.f);
    g.drawText (l1, d2.removeFromTop (d2.getHeight() / 2), juce::Justification::centredLeft);
    g.drawText (l2, d2, juce::Justification::centredLeft);
}
} // namespace Neptune
