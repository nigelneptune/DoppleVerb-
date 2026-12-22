#include "InlineValueEditor.h"

namespace Neptune
{
static juce::String squash (juce::String s)
{
    return s.toLowerCase().removeCharacters (" \t_-");
}

/** First number in `t` (allows a leading sign / dot); also understands "a/b" fractions. */
static std::optional<double> firstNumber (const juce::String& t, bool& wasFraction)
{
    wasFraction = false;
    int start = -1;
    for (int i = 0; i < t.length(); ++i)
    {
        const auto c = t[i];
        if (juce::CharacterFunctions::isDigit (c) || ((c == '-' || c == '+' || c == '.') && i + 1 < t.length()
                                                     && (juce::CharacterFunctions::isDigit (t[i + 1]) || t[i + 1] == '.')))
        { start = i; break; }
    }
    if (start < 0) return std::nullopt;

    auto rest = t.substring (start);
    const double v = rest.getDoubleValue();
    const int slash = rest.indexOfChar ('/');
    if (slash > 0 && rest.substring (0, slash).trim().containsOnly ("+-.0123456789"))
    {
        const double den = rest.substring (slash + 1).getDoubleValue();
        if (den != 0.0) { wasFraction = true; return v / den; }
    }
    return v;
}

juce::String valueText (const juce::RangedAudioParameter& p)
{
    auto text = p.getCurrentValueAsText();
    const auto label = p.getLabel();
    if (label == "L/R") return text;
    if (label.isNotEmpty() && ! text.endsWith (label)) text << " " << label;
    return text;
}

std::optional<float> parseValueText (const juce::RangedAudioParameter& p, const juce::String& raw)
{
    const auto text = raw.trim();
    if (text.isEmpty()) return std::nullopt;

    // ---- switches -------------------------------------------------------------
    if (dynamic_cast<const juce::AudioParameterBool*> (&p) != nullptr)
    {
        const auto s = squash (text);
        if (s == "on" || s == "1" || s == "yes" || s == "true" || s == "y" || s == "enabled")  return 1.f;
        if (s == "off" || s == "0" || s == "no" || s == "false" || s == "n" || s == "disabled") return 0.f;
        return std::nullopt;
    }

    // ---- choices / enums (incl. tempo divisions such as "1/16") ---------------------
    if (auto* c = dynamic_cast<const juce::AudioParameterChoice*> (&p))
    {
        const auto& names = c->choices;
        const auto want = squash (text);
        auto pick = [&] (int idx) -> std::optional<float> { return p.convertTo0to1 ((float) idx); };

        for (int i = 0; i < names.size(); ++i)                       // exact, case-insensitive
            if (squash (names[i]) == want) return pick (i);

        int prefixHit = -1, hits = 0;                                // unique prefix ("saw", "7p")
        for (int i = 0; i < names.size(); ++i)
            if (squash (names[i]).startsWith (want)) { prefixHit = i; ++hits; }
        if (hits == 1) return pick (prefixHit);

        for (int i = 0; i < names.size(); ++i)                       // "16" -> "1/16", "16t" -> "1/16T"
            if (squash (names[i]) == "1/" + want) return pick (i);

        if (want.containsOnly ("0123456789"))                        // 1-based index
        {
            const int idx = want.getIntValue() - 1;
            if (juce::isPositiveAndBelow (idx, names.size())) return pick (idx);
        }
        return std::nullopt;
    }

    // ---- balance: L / C / R -------------------------------------------------------------
    if (p.getLabel() == "L/R")
    {
        const auto s = squash (text);
        const auto r = p.getNormalisableRange();
        const bool left = s.startsWith ("l") || s.endsWith ("l") || s == "left";
        const bool right = s.startsWith ("r") || s.endsWith ("r") || s == "right";
        if (s == "c" || s == "centre" || s == "center") return p.convertTo0to1 (0.f);
        if (left || right)
        {
            const auto digits = s.retainCharacters ("0123456789.");
            const float amount = digits.isEmpty() ? r.end : juce::jlimit (0.f, r.end, digits.getFloatValue());
            return p.convertTo0to1 (r.snapToLegalValue (left ? -amount : amount));
        }
    }

    // ---- numbers ---------------------------------------------------------------------
    bool fraction = false;
    auto num = firstNumber (text, fraction);
    if (! num) return std::nullopt;
    double v = *num;

    const auto lower = text.toLowerCase().removeCharacters (" ");
    const auto label = p.getLabel().toLowerCase();
    const auto range = p.getNormalisableRange();

    if (label == "hz" && (lower.endsWith ("khz") || lower.endsWith ("k"))) v *= 1000.0;
    else if (label == "ms" && lower.endsWith ("s") && ! lower.endsWith ("ms")) v *= 1000.0;
    else if (label == "s" && lower.endsWith ("ms")) v *= 0.001;

    // 0..1 controls shown without a unit: "85%" or "85" mean 85 %.
    if (label.isEmpty() && range.end <= 1.0f && range.start >= 0.0f && ! fraction
        && (lower.endsWith ("%") || (v > range.end && v <= 100.0)))
        v *= 0.01;

    const float clamped = juce::jlimit (range.start, range.end, (float) v);
    return p.convertTo0to1 (range.snapToLegalValue (clamped));
}

// =========================================================================== editor
InlineValueEditor::InlineValueEditor (juce::RangedAudioParameter& p)
    : param (p),
      att (p, [this] (float) { refresh(); }, nullptr)
{
    shown = valueText (param);
    setTooltip ("Double-click to type a value (Enter = set, Esc = cancel)");
    setMouseCursor (juce::MouseCursor::IBeamCursor);
    att.sendInitialUpdate();
}

InlineValueEditor::~InlineValueEditor() { editor.reset(); }

void InlineValueEditor::paint (juce::Graphics& g)
{
    if (editor != nullptr) return;
    auto r = getLocalBounds().toFloat();
    g.setColour (backColour);
    g.fillRoundedRectangle (r, 3.f);
    g.setColour (textColour);
    g.setFont (juce::Font (juce::FontOptions (juce::jmin (12.5f, r.getHeight() * 0.8f), juce::Font::bold)));
    g.drawFittedText (shown, getLocalBounds().reduced (2, 0), juce::Justification::centred, 1, 0.7f);
}

void InlineValueEditor::resized()
{
    if (editor != nullptr) editor->setBounds (getLocalBounds());
}

void InlineValueEditor::refresh()
{
    shown = displayText ? displayText() : valueText (param);
    repaint();
}

void InlineValueEditor::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() && onRightClick) onRightClick();
}

void InlineValueEditor::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) beginEdit();
}

void InlineValueEditor::commitText (const juce::String& text)
{
    if (interceptText && interceptText (text)) { if (onCommitted) onCommitted(); return; }
    if (auto v = parseValueText (param, text))
    {
        att.setValueAsCompleteGesture (param.convertFrom0to1 (*v));
        if (onCommitted) onCommitted();
    }
}

void InlineValueEditor::beginEdit()
{
    if (editor != nullptr || finishing) return;
    editor = std::make_unique<juce::TextEditor>();
    auto& e = *editor;
    e.setJustification (juce::Justification::centred);
    e.setFont (juce::Font (juce::FontOptions (juce::jmin (13.f, (float) getHeight() * 0.85f), juce::Font::bold)));
    e.setColour (juce::TextEditor::backgroundColourId, editBack);
    e.setColour (juce::TextEditor::textColourId, textColour);
    e.setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.45f));
    e.setColour (juce::TextEditor::outlineColourId, accent);
    e.setColour (juce::TextEditor::focusedOutlineColourId, accent);
    e.setIndents (2, 0);
    e.setSelectAllWhenFocused (true);
    e.setText (displayText ? displayText() : param.getCurrentValueAsText(), false);
    e.onReturnKey = [this] { finish (true); };
    e.onEscapeKey = [this] { finish (false); };
    e.onFocusLost = [this] { finish (false); };
    addAndMakeVisible (e);
    resized();
    e.grabKeyboardFocus();
    e.selectAll();                                   // current value pre-highlighted
    repaint();
}

void InlineValueEditor::finish (bool commit)
{
    if (editor == nullptr || finishing) return;
    finishing = true;                                // Return + focus-loss must not both fire
    const auto text = editor->getText();

    // Delete the editor *after* this callback returns (we are inside its key handler).
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<InlineValueEditor> (this)]
    {
        if (safe != nullptr) { safe->editor.reset(); safe->finishing = false; safe->repaint(); }
    });
    editor->setVisible (false);

    if (commit) commitText (text);

    // Hand the keyboard straight back to the DAW.
    juce::Component::unfocusAllComponents();
}
} // namespace Neptune
