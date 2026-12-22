#include "Parameters.h"

namespace Doppel
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using NR  = juce::NormalisableRange<float>;

/** A switch that always reports exactly 0 or 1. juce::AudioParameterBool keeps whatever raw number the host
    sent (0.795 = on), and a recall that doesn't flip the switch leaves it there, so hosts read back a stray value. */
struct SwitchParameter final : juce::AudioParameterBool
{
    using juce::AudioParameterBool::AudioParameterBool;
private:
    float getValue() const override { return get() ? 1.f : 0.f; }
};
using APB = SwitchParameter;

static juce::ParameterID id (const char* s) { return { s, 1 }; }

static NR skewed (float lo, float hi, float centre)
{
    NR r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
}

static juce::AudioParameterFloatAttributes unit (const char* label, int decimals)
{
    return juce::AudioParameterFloatAttributes().withLabel (label)
        .withStringFromValueFunction ([decimals] (float v, int)
        {
            return decimals == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, decimals);
        });
}

juce::StringArray gridNames()
{
    juce::StringArray n;
    for (int b : timing::kBars) n.add (juce::String (b) + (b == 1 ? " bar" : " bars"));
    for (int d : timing::kDens) n.add ("1/" + juce::String (d));
    return n;
}

juce::StringArray feelNames() { return { "STR", "T", "D" }; }

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    auto add = [&p] (auto* param) { p.emplace_back (param); };
    auto timed = [&add] (const char* sync, const char* grid, const char* feel, const juce::String& name, bool syncOn, int gridDefault)
    {
        add (new APB (id (sync), name + " Sync", syncOn));
        add (new APC (id (grid), name + " Division", gridNames(), gridDefault));
        add (new APC (id (feel), name + " Feel", feelNames(), 0));
    };
    const int oneBar = timing::gridForBars (1);

    // ---- Reverb ---------------------------------------------------------------------
    add (new APC (id (pid::revAlgo),  "Algorithm", juce::StringArray { "Random Hall", "Hall", "Plate", "Chamber", "Room" }, 0));
    add (new APF (id (pid::revSize),  "Size",       skewed (4.f, 80.f, 30.f), 34.f, unit ("m", 1)));
    add (new APF (id (pid::revDiff),  "Diffusion",  NR (0.f, 100.f), 80.f, unit ("%", 0)));
    add (new APF (id (pid::revEarly), "Early Level", NR (0.f, 100.f), 45.f, unit ("%", 0)));
    add (new APF (id (pid::revDamp),  "Damping",    skewed (500.f, 20000.f, 5000.f), 6500.f, unit ("Hz", 0)));
    add (new APF (id (pid::revBass),  "Bass Decay", skewed (0.2f, 3.f, 1.f), 1.15f, unit ("x", 2)));
    add (new APF (id (pid::revXover), "Bass Crossover", skewed (80.f, 2000.f, 400.f), 350.f, unit ("Hz", 0)));

    add (new APF (id (pid::revPre),   "Pre-Delay",  skewed (0.f, 500.f, 60.f), 20.f, unit ("ms", 1)));
    timed (pid::revPreSync, pid::revPreGrid, pid::revPreFeel, "Pre-Delay", false, timing::gridForDenominator (64));
    add (new APF (id (pid::revAtt),   "Attack",     skewed (0.f, 2000.f, 200.f), 0.f, unit ("ms", 1)));
    timed (pid::revAttSync, pid::revAttGrid, pid::revAttFeel, "Attack", false, timing::gridForDenominator (16));
    add (new APF (id (pid::revDec),   "Decay",      skewed (0.1f, 30.f, 2.5f), 2.4f, unit ("s", 2)));
    timed (pid::revDecSync, pid::revDecGrid, pid::revDecFeel, "Decay", false, oneBar);
    add (new APF (id (pid::modRate),  "Mod Rate",   skewed (0.02f, 10.f, 0.8f), 0.6f, unit ("Hz", 2)));
    timed (pid::modRateSync, pid::modRateGrid, pid::modRateFeel, "Mod Rate", false, oneBar);
    add (new APF (id (pid::modDepth), "Mod Depth",  NR (0.f, 100.f), 35.f, unit ("%", 0)));

    add (new APF (id (pid::revLowCut),  "Low Cut",  skewed (10.f, 1000.f, 120.f), 80.f, unit ("Hz", 0)));
    add (new APF (id (pid::revHighCut), "High Cut", skewed (1000.f, 20000.f, 7000.f), 14000.f, unit ("Hz", 0)));
    add (new APF (id (pid::revWidth),   "Reverb Width", NR (0.f, 150.f), 100.f, unit ("%", 0)));

    // ---- Doppel stage -----------------------------------------------------------------
    add (new APB (id (pid::dopOn),     "Doppel On", true));
    add (new APF (id (pid::dopDepth),  "Doppler Depth", skewed (0.f, 12.f, 3.f), 1.5f, unit ("st", 2)));
    add (new APF (id (pid::dopRate),   "Doppler Rate",  skewed (0.02f, 10.f, 0.8f), 0.5f, unit ("Hz", 2)));
    timed (pid::dopRateSync, pid::dopRateGrid, pid::dopRateFeel, "Doppler Rate", true, oneBar);
    add (new APC (id (pid::dopShape),  "Doppler Shape",  juce::StringArray { "Fly-By", "Sine", "Siren" }, 0));
    add (new APC (id (pid::dopMotion), "Doppler Motion", juce::StringArray { "Centre", "L > R", "R > L", "Ping-Pong", "Orbit" }, 1));
    add (new APF (id (pid::dopWidth),  "Doppler Width",  NR (0.f, 100.f), 80.f, unit ("%", 0)));
    add (new APF (id (pid::dopDist),   "Doppler Distance", NR (0.f, 100.f), 40.f, unit ("%", 0)));
    add (new APC (id (pid::dopRoute),  "Doppler Route",  juce::StringArray { "Full Wet", "Tail Only", "Early Only" }, 0));
    add (new APC (id (pid::dopReverse),"Reverse Doppler", juce::StringArray { "Off", "Sweep", "Audio" }, 0));
    add (new APF (id (pid::dopMix),    "Doppler Mix",    NR (0.f, 100.f), 100.f, unit ("%", 0)));

    // ---- Output --------------------------------------------------------------------------
    add (new APF (id (pid::outMix),     "Dry/Wet",     NR (0.f, 100.f), 30.f, unit ("%", 0)));
    add (new APF (id (pid::outWet),     "Wet Trim",    NR (-24.f, 12.f), 0.f, unit ("dB", 1)));
    add (new APF (id (pid::outBalance), "Wet Balance", NR (-100.f, 100.f, 1.f), 0.f,
                  juce::AudioParameterFloatAttributes().withLabel ("L/R")
                      .withStringFromValueFunction ([] (float v, int)
                      {
                          const int i = juce::roundToInt (v);
                          return i == 0 ? juce::String ("C") : (i < 0 ? "L " : "R ") + juce::String (std::abs (i));
                      })
                      .withValueFromStringFunction ([] (const juce::String& t)
                      {
                          const auto s = t.trim().toLowerCase();
                          const float n = s.retainCharacters ("0123456789.").getFloatValue();
                          return s.containsChar ('l') || s.startsWithChar ('-') ? -n : n;
                      })));
    add (new APF (id (pid::outGain),    "Output Gain", NR (-24.f, 6.f), 0.f, unit ("dB", 1)));
    add (new APC (id (pid::outBoost),   "Output Boost", juce::StringArray { "0 dB", "+6 dB", "+12 dB" }, 0));
    add (new APB (id (pid::outLimiter), "Safety Limiter", true));
    add (new APF (id (pid::outCeiling), "Ceiling",     NR (-12.f, 0.f), -1.f, unit ("dB", 1)));
    add (new APB (id (pid::bypass),     "Bypass", false));
    add (new APF (id (pid::intTempo),   "Internal Tempo", NR (20.f, 300.f), 120.f, unit ("BPM", 1)));

    return { p.begin(), p.end() };
}

std::optional<Division> parseDivision (const juce::String& raw, bool allowBareNumber)
{
    auto s = raw.trim().toLowerCase().removeCharacters (" \t_-");
    if (s.isEmpty() || ! juce::CharacterFunctions::isDigit (s[0])) return std::nullopt;

    // Bars, e.g. "2 bars", "1bar"
    if (s.contains ("bar"))
    {
        const double want = juce::jmax (0.01, s.getDoubleValue());
        const auto rest = s.fromFirstOccurrenceOf ("bar", false, false).trimCharactersAtStart ("s");
        int best = 0;
        for (int i = 1; i < timing::kNumBars; ++i)
            if (std::abs (std::log (timing::kBars[i] / want)) < std::abs (std::log (timing::kBars[best] / want))) best = i;
        return Division { best, rest.startsWithChar ('t') ? timing::Triplet : rest.startsWithChar ('d') ? timing::Dotted : timing::Straight };
    }

    // Leading "a/b" or bare "b", then an optional feel suffix
    int split = 0;
    while (split < s.length() && (juce::CharacterFunctions::isDigit (s[split]) || s[split] == '/')) ++split;
    const auto number = s.substring (0, split), suffix = s.substring (split);

    int feel = timing::Straight;
    if      (suffix == "t" || suffix.startsWith ("trip"))                   feel = timing::Triplet;
    else if (suffix == "d" || suffix == "." || suffix.startsWith ("dot"))   feel = timing::Dotted;
    else if (suffix.isNotEmpty() && ! suffix.startsWith ("str"))            return std::nullopt;    // "16ms", "2.5hz"...

    double wholeNotes = 0.0;
    if (number.containsChar ('/'))
    {
        const double a = number.upToFirstOccurrenceOf ("/", false, false).getDoubleValue();
        const double b = number.fromFirstOccurrenceOf ("/", false, false).getDoubleValue();
        if (a <= 0.0 || b <= 0.0) return std::nullopt;
        wholeNotes = a / b;
    }
    else
    {
        if (! allowBareNumber || number.getDoubleValue() < 2.0) return std::nullopt;
        wholeNotes = 1.0 / number.getDoubleValue();
    }

    // Nearest entry (exact for everything in the list). Whole notes and longer map to bars.
    int best = 0; double bestErr = 1.0e9;
    for (int i = 0; i < timing::kNumGrid; ++i)
    {
        const double len = i < timing::kNumBars ? (double) timing::kBars[i] : 1.0 / timing::kDens[i - timing::kNumBars];
        const double err = std::abs (std::log (len / wholeNotes));
        if (err < bestErr) { bestErr = err; best = i; }
    }
    return Division { best, feel };
}

juce::String divisionText (int grid, int feel)
{
    static const auto names = gridNames();
    auto t = names[juce::jlimit (0, timing::kNumGrid - 1, grid)];
    if (feel == timing::Triplet) t << " T";
    if (feel == timing::Dotted)  t << " D";
    return t;
}

juce::String lockKey (const juce::String& paramId)
{
    for (auto* suffix : { "_sync", "_grid", "_feel" })
        if (paramId.endsWith (suffix)) return paramId.dropLastCharacters (5);
    return paramId;
}

void setReal (juce::AudioProcessorValueTreeState& s, const juce::String& paramId, float v)
{
    if (auto* p = s.getParameter (paramId))
    {
        const auto r = p->getNormalisableRange();
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (r.snapToLegalValue (v)));
        p->endChangeGesture();
    }
}
} // namespace Doppel
