#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace Neptune
{
/** A skin is colours + a few style switches. It never touches DSP or parameter IDs. */
struct Skin
{
    juce::String name;
    juce::Colour panelTop, panelBottom, brushStreak;
    bool brushed = false;
    juce::Colour legend, legendDim, sectionBar, sectionText;
    juce::Colour knobBody, knobRim, knobCap, knobPointer, knobArc;
    juce::Colour buttonBody, buttonEdge, ledOn, ledOff;
    juce::Colour oledBg, oledText, oledDim, oledFrame;
    juce::Colour gridBg, gridLine, gridOn, gridAccent, gridSlide, gridPlayhead;
    // v0.1.2 hardware-look switches
    bool  machined = false;     // machined silver knobs: knurled skirt, specular highlight
    bool  engraved = false;     // legends drawn as engravings (shadow + highlight)
    bool  screws = false;       // rack screws + bevelled faceplate edge
    int   grainLines = 460;     // brushed-metal streak count
};

enum SkinId { NeptuneBlue = 0, NeptuneGreen = 1, Classic1997 = 2, Reissue2026 = 3, HardwareEdition = 4, NeptuneIce = 5 };
inline constexpr int kNumSkins = 6;

/** Draws a legend; engraved skins get a cut-into-metal look. */
void drawLegend (juce::Graphics&, const Skin&, const juce::String& text, juce::Rectangle<float> area,
                 juce::Justification, juce::Colour colour);
const Skin& getSkin (int index);
juce::StringArray skinNames();
/** Same skin order as Photon 333 v0.1.2. Append only: the index is saved in sessions. */

/** Eurostile-style wide face: picks the best installed match (Eurostile, Microgramma,
    Bahnschrift, ...) once, then falls back to the default sans. */
juce::Font panelFont (float height, bool bold = true);

class SkinLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    void setSkin (const Skin& s);
    const Skin& skin() const { return *current; }

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return panelFont (13.f); }
    juce::Font getPopupMenuFont() override               { return panelFont (14.f, false); }
    juce::Font getLabelFont (juce::Label&) override      { return panelFont (11.f); }

private:
    const Skin* current = &getSkin (0);
};
}
