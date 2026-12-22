#include "Randomizer.h"

namespace Doppel
{
ChangeSet makeRandomChanges (RandomTarget target, juce::AudioProcessorValueTreeState& s,
                             const std::set<juce::String>& locks, juce::Random& rng)
{
    ChangeSet out;
    auto now = [&s] (const char* id) { return s.getRawParameterValue (id)->load(); };

    auto set = [&] (const char* id, float v)
    {
        if (locks.count (lockKey (id)) != 0) return;
        auto* p = s.getParameter (id);
        if (p == nullptr) return;
        const auto r = p->getNormalisableRange();
        v = r.snapToLegalValue (juce::jlimit (r.start, r.end, v));
        const float before = now (id);
        if (! juce::approximatelyEqual (before, v)) out.push_back ({ id, before, v });
    };
    auto uni  = [&rng] (float lo, float hi) { return lo + (hi - lo) * rng.nextFloat(); };
    auto expo = [&rng] (float lo, float hi) { return lo * std::pow (hi / lo, rng.nextFloat()); };
    auto pick = [&rng] (std::initializer_list<int> pool) { return *(pool.begin() + rng.nextInt ((int) pool.size())); };
    auto D = [] (int den) { return timing::gridForDenominator (den); };
    auto B = [] (int bars) { return timing::gridForBars (bars); };

    /** New division when synced, new absolute value when free. */
    auto timed = [&] (const char* time, const char* sync, const char* grid, const char* feel, float freeValue, int gridValue, int feelValue)
    {
        if (now (sync) > 0.5f) { set (grid, (float) gridValue); set (feel, (float) feelValue); }
        else set (time, freeValue);
    };
    auto rollFeel = [&] { const float f = rng.nextFloat(); return f < 0.68f ? 0 : f < 0.86f ? 1 : 2; };

    // The combined roll shares one "character" between both engines, so they fit each
    // other: bigger space -> longer tail, darker, slower and deeper motion.
    const bool both = target == RandomTarget::DoppelVerb;
    const float space = rng.nextFloat();
    auto lean = [&] (float x) { return both ? juce::jlimit (0.f, 1.f, 0.7f * space + 0.3f * x) : x; };

    if (target != RandomTarget::Doppler)
    {
        const float big = lean (rng.nextFloat());
        set (pid::revAlgo, (float) (big > 0.66f ? pick ({ 0, 0, 1 }) : big > 0.33f ? pick ({ 1, 2, 3 }) : pick ({ 2, 3, 4 })));
        set (pid::revSize, 8.f * std::pow (9.f, big));                              // 8 .. 72 m
        set (pid::revDiff, uni (55.f, 95.f));
        set (pid::revEarly, uni (15.f, 75.f));
        set (pid::revDamp, 14000.f * std::pow (0.2f, 0.6f * big + 0.4f * rng.nextFloat()));
        set (pid::revBass, uni (0.7f, 1.6f));
        set (pid::revXover, expo (180.f, 800.f));

        timed (pid::revPre, pid::revPreSync, pid::revPreGrid, pid::revPreFeel, uni (0.f, 25.f + 70.f * big),
               pick ({ D (128), D (96), D (64), D (48), D (32), D (28) }), rollFeel());
        // most rolls keep the attack short; about one in four blooms
        const bool bloom = rng.nextFloat() < 0.25f;
        timed (pid::revAtt, pid::revAttSync, pid::revAttGrid, pid::revAttFeel, bloom ? expo (120.f, 700.f) : uni (0.f, 40.f),
               bloom ? pick ({ D (4), D (8), D (6) }) : pick ({ D (128), D (64), D (32) }), 0);
        timed (pid::revDec, pid::revDecSync, pid::revDecGrid, pid::revDecFeel, 0.6f * std::pow (14.f, 0.75f * big + 0.25f * rng.nextFloat()),
               big > 0.6f ? pick ({ B (4), B (2), B (1) }) : pick ({ B (1), D (2), D (3) }), rollFeel());
        timed (pid::modRate, pid::modRateSync, pid::modRateGrid, pid::modRateFeel, expo (0.15f, 2.f),
               pick ({ B (4), B (2), B (1), D (2) }), 0);
        set (pid::modDepth, uni (15.f, 65.f));
        set (pid::revLowCut, expo (40.f, 260.f));
        set (pid::revHighCut, expo (6000.f, 18000.f));
        set (pid::revWidth, uni (80.f, 125.f));
    }

    if (target != RandomTarget::Reverb)
    {
        const float slow = lean (rng.nextFloat());
        set (pid::dopOn, 1.f);
        set (pid::dopDepth, 0.3f * std::pow (20.f, 0.5f * slow + 0.5f * rng.nextFloat()));     // 0.3 .. 6 st
        timed (pid::dopRate, pid::dopRateSync, pid::dopRateGrid, pid::dopRateFeel, 2.5f * std::pow (0.04f, slow),
               slow > 0.66f ? pick ({ B (4), B (2), B (1) }) : slow > 0.33f ? pick ({ B (1), D (2), D (3), D (4) })
                                                                           : pick ({ D (4), D (5), D (7), D (8), D (12), D (28) }), rollFeel());
        set (pid::dopShape, (float) pick ({ 0, 0, 1, 1, 2 }));
        set (pid::dopMotion, (float) pick ({ 1, 2, 3, 3, 4, 4 }));
        set (pid::dopWidth, uni (45.f, 100.f));
        set (pid::dopDist, uni (10.f, 75.f));
        set (pid::dopReverse, (float) pick ({ 0, 0, 0, 1, 1, 2 }));
        set (pid::dopMix, uni (55.f, 100.f));
    }
    return out;
}
} // namespace Doppel
