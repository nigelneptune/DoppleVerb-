// Whole-plugin tests on the real processor and editor.
// Usage: DoppelPluginTest [snapshot-folder]   (writes one PNG per skin plus About)
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "Presets.h"
#include <cstdio>
#include <map>

using namespace Doppel;

static int failures = 0;
static void check (bool ok, const juce::String& name)
{
    std::printf ("%s %s\n", ok ? "ok  " : "FAIL", name.toRawUTF8());
    if (! ok) ++failures;
}
static float real (DoppelVerbProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); }
static bool closeTo (float a, float b, float tol = 0.02f) { return std::abs (a - b) <= tol; }

static void testParsing (DoppelVerbProcessor& p)
{
    auto num = [&p] (const char* id, const char* text, float want)
    {
        auto& param = *p.apvts.getParameter (id);
        const auto v = Neptune::parseValueText (param, text);
        const float got = v ? param.convertFrom0to1 (*v) : -9999.f;
        check (closeTo (got, want, juce::jmax (0.02f, std::abs (want) * 0.001f)), juce::String (id) + " <- \"" + text + "\" = " + juce::String (got, 3));
    };
    num (pid::outGain, "3", 3.f);          num (pid::outGain, "3 dB", 3.f);      num (pid::outGain, "99", 6.f);
    num (pid::outGain, "-4.5db", -4.5f);   num (pid::revDamp, "2.5k", 2500.f);   num (pid::revDamp, "8 kHz", 8000.f);
    num (pid::revDec, "800ms", 0.8f);      num (pid::revPre, "0.1s", 100.f);     num (pid::outMix, "45%", 45.f);
    num (pid::outBalance, "l", -100.f);    num (pid::outBalance, "R", 100.f);    num (pid::outBalance, "L 30", -30.f);
    num (pid::outBalance, "30r", 30.f);    num (pid::outBalance, "c", 0.f);      num (pid::outBalance, "-15", -15.f);
    num (pid::dopMotion, "l", 1.f);        num (pid::dopMotion, "R", 2.f);       num (pid::dopMotion, "orbit", 4.f);
    num (pid::dopReverse, "SWEEP", 1.f);   num (pid::revPreGrid, "1/28", (float) timing::gridForDenominator (28));
    check (! Neptune::parseValueText (*p.apvts.getParameter (pid::outGain), "abc").has_value(), "nonsense is rejected");

    auto div = [] (const char* text, bool bare, int grid, int feel)
    {
        const auto d = parseDivision (text, bare);
        check (grid < 0 ? ! d.has_value() : d && d->grid == grid && d->feel == feel, juce::String ("division \"") + text + "\"");
    };
    const auto D = [] (int n) { return timing::gridForDenominator (n); };
    div ("1/16", false, D (16), 0);  div ("1/28", false, D (28), 0);  div ("1/16T", false, D (16), 1); div ("1/8 dotted", false, D (8), 2);
    div ("1/8.", false, D (8), 2);   div ("1/28 t", false, D (28), 1); div ("2 bars", false, timing::gridForBars (2), 0);
    div ("1/1", false, timing::gridForBars (1), 0); div ("16", true, D (16), 0); div ("16", false, -1, 0);
    div ("16 ms", true, -1, 0);      div ("2.5 Hz", true, -1, 0);      div ("1/0", true, -1, 0);        div ("1/29", false, D (28), 0);
    for (int g = 0; g < timing::kNumGrid; ++g)
        for (int f = 0; f < 3; ++f)
        {
            const auto d = parseDivision (divisionText (g, f), false);
            if (! d || d->grid != g || d->feel != f) check (false, "round trip " + divisionText (g, f));
        }
    check (true, "every division round-trips through its own text");
}

static void testTimedKnob (DoppelVerbProcessor& p)
{
    p.initPatch();
    Neptune::PanelHooks hooks;
    Neptune::TimedKnob k (p.apvts, { pid::revPre, pid::revPreSync, pid::revPreGrid, pid::revPreFeel }, "Pre-Delay", hooks);
    check (k.commitText ("1/28T") && real (p, pid::revPreSync) > 0.5f && (int) real (p, pid::revPreGrid) == timing::gridForDenominator (28)
           && (int) real (p, pid::revPreFeel) == 1, "typing 1/28T into a ms readout switches to sync");
    check (k.commitText ("75 ms") && real (p, pid::revPreSync) < 0.5f && closeTo (real (p, pid::revPre), 75.f), "typing 75 ms switches back to free time");
    check (! k.commitText ("hello") && closeTo (real (p, pid::revPre), 75.f), "nonsense leaves the value alone");
    Neptune::TimedKnob r (p.apvts, { pid::dopRate, pid::dopRateSync, pid::dopRateGrid, pid::dopRateFeel }, "Rate", hooks);
    check (r.commitText ("500 ms") && real (p, pid::dopRateSync) < 0.5f && closeTo (real (p, pid::dopRate), 2.f), "500 ms on a rate = 2 Hz");
    p.initPatch();
}

static void testState()
{
    juce::MemoryBlock saved;
    juce::Random rng (11);
    std::vector<float> values;
    // Compare settings, not raw host values: JUCE reports an off switch as whatever 0..0.5 number it was sent.
    auto setting = [] (juce::AudioProcessorParameter* x)
    {
        auto& r = *dynamic_cast<juce::RangedAudioParameter*> (x);
        return r.convertTo0to1 (r.convertFrom0to1 (r.getValue()));
    };
    {
        DoppelVerbProcessor a;
        for (auto* param : a.getParameters()) param->setValueNotifyingHost (rng.nextFloat());
        for (auto* param : a.getParameters()) values.push_back (setting (param));
        a.setLocked (pid::revPreGrid, true);
        a.setSkin (Neptune::NeptuneGreen);
        a.copyABToOther();
        a.getStateInformation (saved);
    }
    DoppelVerbProcessor b;
    b.setStateInformation (saved.getData(), (int) saved.getSize());
    bool same = true;
    for (int i = 0; i < (int) values.size(); ++i)
        if (std::abs (setting (b.getParameters()[i]) - values[(size_t) i]) > 1.0e-4f)
        { same = false; std::printf ("     differs: %s\n", b.getParameters()[i]->getName (40).toRawUTF8()); }
    check (same, "every parameter survives save and recall");
    check (b.isLocked (pid::revPre) && b.isLocked (pid::revPreSync), "locks survive (one lock per timed control)");
    check (b.getSkin() == Neptune::NeptuneGreen, "skin survives");

    // A session from another version: one parameter missing, one unknown.
    auto xml = juce::AudioProcessor::getXmlFromBinary (saved.getData(), (int) saved.getSize());
    for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
        if (e->getStringAttribute ("id") == pid::revSize) { e->setAttribute ("id", "from_the_future"); break; }
    juce::MemoryBlock edited;
    juce::AudioProcessor::copyXmlToBinary (*xml, edited);
    b.setStateInformation (edited.getData(), (int) edited.getSize());
    check (closeTo (real (b, pid::revSize), 34.f), "a missing parameter loads at its default, unknown ones are ignored");
    b.setStateInformation ("garbage", 7);
    check (closeTo (real (b, pid::revSize), 34.f), "corrupt data is ignored");
}

static void testRandomizer()
{
    DoppelVerbProcessor p;
    auto snap = [&p] { std::map<juce::String, float> m; for (auto* x : p.getParameters())
                         if (auto* q = dynamic_cast<juce::RangedAudioParameter*> (x)) m[q->getParameterID()] = q->getValue(); return m; };
    auto changed = [] (const auto& a, const auto& b, const juce::String& prefix) { int n = 0; for (auto& [k, v] : a) if (k.startsWith (prefix) && std::abs (v - b.at (k)) > 1e-6f) ++n; return n; };

    p.setLocked (pid::revDec, true);
    const auto before = snap();
    bool scoped = true, locked = true;
    for (int i = 0; i < 40; ++i)
    {
        p.randomize (RandomTarget::Reverb);
        const auto s = snap();
        scoped = scoped && changed (before, s, "dop_") == 0 && changed (before, s, "out_") == 0;
        locked = locked && changed (before, s, "rev_decay") == 0;
    }
    check (scoped, "Randomize Reverb never touches Doppler or output");
    check (locked, "a locked control never moves");
    for (int i = 0; i < 40; ++i) p.undoRandom();
    auto after = snap();
    check (changed (before, after, "") == 0, "undoing every roll restores the starting sound");

    p.randomize (RandomTarget::Doppler);
    check (changed (before, snap(), "rev_") + changed (before, snap(), "mod_") + changed (before, snap(), "out_") == 0, "Randomize Doppler only touches the Doppel stage");
    const auto rolled = snap();
    p.undoRandom(); p.redoRandom();
    check (changed (rolled, snap(), "") == 0, "redo brings the roll back");
    p.randomize (RandomTarget::DoppelVerb);
    check (changed (before, snap(), "rev_") > 3 && changed (before, snap(), "dop_") > 3 && changed (before, snap(), "out_") == 0,
           "Randomize DoppelVerb changes both engines, never the output");
}

/** Hits + noise at -10 dBFS peak through every preset, limiter off. */
static void testPresets()
{
    DoppelVerbProcessor p;
    p.setPlayConfigDetails (2, 2, 48000.0, 512);
    for (int prog = 0; prog < p.getNumPrograms(); ++prog)
    {
        p.setCurrentProgram (prog);
        setReal (p.apvts, pid::outLimiter, 0.f);
        p.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buf (2, 512); juce::MidiBuffer midi; juce::Random rng (1);
        float peak = 0.f, tail = 0.f; bool finite = true;
        const int blocks = 48000 * 6 / 512;
        for (int b = 0; b < blocks; ++b)
        {
            for (int i = 0; i < 512; ++i)
            {
                const int t = (b * 512 + i) % 24000;
                const float env = b < blocks / 2 ? std::exp (-(float) t / 2500.f) : 0.f;
                const float x = 0.316f * env * (0.6f * std::sin ((float) t * 0.012f) + 0.4f * (rng.nextFloat() * 2.f - 1.f));
                buf.setSample (0, i, x); buf.setSample (1, i, x);
            }
            p.processBlock (buf, midi);
            const float m = buf.getMagnitude (0, 512);
            finite = finite && std::isfinite (m);
            peak = juce::jmax (peak, m);
            if (b > blocks / 2 && b < blocks / 2 + 40) tail = juce::jmax (tail, m);
        }
        check (finite && peak < 0.5f && tail > 1.0e-4f, p.getProgramName (prog).paddedRight (' ', 26) + " peak "
               + juce::String (juce::Decibels::gainToDecibels (peak), 1) + " dBFS, tail " + juce::String (juce::Decibels::gainToDecibels (tail), 1) + " dBFS");
    }
}

static void testLayoutsAndBlocks()
{
    DoppelVerbProcessor p;
    using S = juce::AudioChannelSet;
    auto ok = [&p] (S in, S out) { juce::AudioProcessor::BusesLayout l; l.inputBuses.add (in); l.outputBuses.add (out); return p.checkBusesLayoutSupported (l); };
    check (ok (S::stereo(), S::stereo()) && ok (S::mono(), S::stereo()) && ok (S::mono(), S::mono()) && ! ok (S::stereo(), S::mono()), "bus layouts");
    p.setPlayConfigDetails (2, 2, 44100.0, 64);
    p.prepareToPlay (44100.0, 64);
    bool finite = true; juce::MidiBuffer midi;
    for (int n : { 1, 7, 64, 333, 4096, 0 })
    {
        juce::AudioBuffer<float> b (2, juce::jmax (1, n)); b.clear();
        if (n > 0) { b.setSample (0, 0, std::numeric_limits<float>::quiet_NaN()); b.setSample (1, 0, 0.5f); }
        juce::AudioBuffer<float> view (b.getArrayOfWritePointers(), 2, n);
        p.processBlock (view, midi);
        for (int i = 0; i < n; ++i) finite = finite && std::isfinite (b.getSample (0, i)) && std::isfinite (b.getSample (1, i));
    }
    check (finite, "odd block sizes and NaN input stay clean");
}

static void snapshots (const juce::File& dir)
{
    dir.createDirectory();
    DoppelVerbProcessor p;
    p.setCurrentProgram (3);
    p.setLocked (pid::revDec, true);
    p.setEditorScale (1.f);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto& panel = dynamic_cast<DoppelVerbEditor*> (ed.get())->getPanel();
    auto save = [&] (const juce::String& name)
    {
        auto img = ed->createComponentSnapshot (ed->getLocalBounds());
        auto f = dir.getChildFile (name + ".png"); f.deleteFile();
        juce::FileOutputStream os (f);
        check (img.isValid() && os.openedOk() && juce::PNGImageFormat().writeImageToStream (img, os), "snapshot " + name);
    };
    const auto names = Neptune::skinNames();
    for (int i = 0; i < names.size(); ++i) { panel.applySkin (i, false); save ("skin-" + juce::String (i) + "-" + names[i].replaceCharacter (' ', '-')); }
    panel.applySkin (Neptune::HardwareEdition, false);
    panel.showAbout (true);
    save ("about");
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::setvbuf (stdout, nullptr, _IONBF, 0);
    {
        DoppelVerbProcessor p;
        testParsing (p);
        testTimedKnob (p);
    }
    testState();
    testRandomizer();
    testLayoutsAndBlocks();
    testPresets();
    if (argc > 1) snapshots (juce::File::getCurrentWorkingDirectory().getChildFile (juce::String (argv[1])));
    std::printf ("%s (%d failures)\n", failures == 0 ? "ALL PLUGIN TESTS PASSED" : "PLUGIN TESTS FAILED", failures);
    return failures == 0 ? 0 : 1;
}
