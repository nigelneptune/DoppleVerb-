#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Skins.h"

class DoppelVerbProcessor;

namespace Neptune
{
/** Vector Neptune planet emblem, tinted from the active skin (shared by the suite). */
void drawNeptuneEmblem (juce::Graphics&, juce::Rectangle<float> area, const Skin&);

/** Clickable emblem for the header (opens About). */
class EmblemButton final : public juce::Button
{
public:
    EmblemButton() : juce::Button ("About") { setTooltip ("About Neptune DoppelVerb"); }
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

/** Skin-aware About overlay with links and a diagnostics strip. */
class AboutOverlay final : public juce::Component, private juce::Timer
{
public:
    explicit AboutOverlay (DoppelVerbProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    void timerCallback() override { if (isShowing()) repaint(); }
    juce::Rectangle<int> card() const { return getLocalBounds().withSizeKeepingCentre (700, 610); }
    DoppelVerbProcessor& proc;
    juce::HyperlinkButton site, scribesim, soundcloud;
    juce::TextButton close { "CLOSE" };
};
} // namespace Neptune
