#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <optional>

// ============================================================================
//  Neptune shared UI: double-click a value readout to type an exact value.
//  Plugin-agnostic (only needs a RangedAudioParameter), so every Neptune
//  product can reuse it.
//
//  Parsing rules (parseValueText):
//    * numbers ignore unit suffixes and case: "3", "3db", "3 dB" -> 3 dB;
//      "2.5k" / "2.5 kHz" -> 2500 Hz; "1.2s" on a ms parameter -> 1200 ms;
//      "85%" (or "85") on a 0..1 parameter -> 0.85; results are clamped.
//    * choices match case-insensitively, ignoring spaces: "l" -> "L",
//      "saw" -> "Saw", "1/16" -> "1/16", "16t" -> "1/16T"; a unique prefix or a
//      1-based index also works.
//    * balance (label "L/R", -100..100): "L", "R", "C", "L 30", "30R", "-30".
//    * switches: on/off, yes/no, true/false, 1/0.
//  Keys: Enter commits, Esc cancels; keyboard focus is released afterwards so
//  the host gets its shortcuts back immediately.
// ============================================================================
namespace Neptune
{
/** Returns the normalised (0..1) value for `text`, or nothing if it can't be understood. */
std::optional<float> parseValueText (const juce::RangedAudioParameter&, const juce::String& text);

/** Display text for a parameter: "500 Hz", "1/16", "-6.0 dB". */
juce::String valueText (const juce::RangedAudioParameter&);

class InlineValueEditor : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit InlineValueEditor (juce::RangedAudioParameter&);
    ~InlineValueEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

    void beginEdit();
    bool isEditing() const noexcept { return editor != nullptr; }

    std::function<void()> onCommitted;          // e.g. flash the OLED

    // Optional hooks (DoppelVerb 0.1.0). Leave them empty for the standard behaviour.
    std::function<juce::String()> displayText;                 // custom readout, e.g. "1/28 T"
    std::function<bool (const juce::String&)> interceptText;   // return true if the text was handled
    std::function<void()> onRightClick;
    void refresh();                                            // re-reads displayText
    void commitText (const juce::String&);                     // what Enter does

    juce::Colour textColour { 0xffe8eef6 }, backColour { 0x33000000 }, editBack { 0xff0b1018 }, accent { 0xff4fc3ff };

private:
    void finish (bool commit);
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment att;
    std::unique_ptr<juce::TextEditor> editor;
    juce::String shown;
    bool finishing = false;
};
} // namespace Neptune
