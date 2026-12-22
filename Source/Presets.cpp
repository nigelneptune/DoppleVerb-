#include "Presets.h"

namespace Doppel
{
const std::vector<FactoryPreset>& factoryPresets()
{
    using namespace pid;
    static const auto D = [] (int den) { return (float) timing::gridForDenominator (den); };
    static const auto B = [] (int bars) { return (float) timing::gridForBars (bars); };

    static const std::vector<FactoryPreset> presets {
        { "Init", {} },
        { "01 Neptune Hall", { { revAlgo, 0 }, { revSize, 44 }, { revDec, 3.4f }, { revPre, 28 }, { revDamp, 5200 }, { modDepth, 45 },
                               { dopOn, 0 } } },
        { "02 Fly-By Plate", { { revAlgo, 2 }, { revSize, 30 }, { revDec, 1.9f }, { revDamp, 9000 }, { dopDepth, 2 }, { dopRateGrid, B (1) },
                               { dopMotion, 1 }, { dopDist, 50 } } },
        { "03 Septuplet Swirl", { { revAlgo, 1 }, { revDec, 2.6f }, { revPreSync, 1 }, { revPreGrid, D (28) }, { dopRateGrid, D (7) },
                                  { dopDepth, 0.8f }, { dopShape, 1 }, { dopMotion, 4 }, { dopDist, 25 } } },
        { "04 Reverse Undertow", { { revAlgo, 0 }, { revSize, 52 }, { revDec, 4.5f }, { revAttSync, 1 }, { revAttGrid, D (4) }, { dopReverse, 2 },
                                   { dopRateGrid, B (1) }, { dopDepth, 3 }, { dopMotion, 2 }, { outMix, 40 } } },
        { "05 Four-Bar Orbit", { { revAlgo, 0 }, { revSize, 60 }, { revDec, 6 }, { dopRateGrid, B (4) }, { dopDepth, 1.2f }, { dopShape, 1 },
                                 { dopMotion, 4 }, { dopWidth, 100 }, { dopDist, 60 } } },
        { "06 Siren Chamber", { { revAlgo, 3 }, { revSize, 22 }, { revDec, 1.6f }, { dopShape, 2 }, { dopDepth, 4 }, { dopRateGrid, D (2) },
                                { dopMotion, 3 } } },
        { "07 Anchored Snare Room", { { revAlgo, 4 }, { revSize, 16 }, { revDec, 0.7f }, { revPre, 6 }, { revEarly, 80 }, { revLowCut, 180 },
                                      { dopRoute, 1 }, { dopRateGrid, D (2) }, { dopDepth, 0.6f }, { outMix, 25 } } },
        { "08 Beat-Locked Tail", { { revAlgo, 1 }, { revDecSync, 1 }, { revDecGrid, B (1) }, { revPreSync, 1 }, { revPreGrid, D (32) },
                                   { dopRateGrid, D (4) }, { dopDepth, 0.9f }, { dopMotion, 3 } } },
        { "09 Rising Bloom", { { revAlgo, 0 }, { revSize, 66 }, { revDec, 8 }, { revAtt, 900 }, { revEarly, 10 }, { dopReverse, 1 },
                               { dopRateGrid, B (2) }, { dopDepth, 5 }, { dopMotion, 4 }, { outMix, 45 } } },
        { "10 Deep Space Drift", { { revAlgo, 0 }, { revSize, 80 }, { revDec, 14 }, { revBass, 1.4f }, { revDamp, 3200 }, { modDepth, 70 },
                                   { dopRateGrid, B (8) }, { dopDepth, 2.5f }, { dopShape, 1 }, { dopMotion, 4 }, { outMix, 50 } } },
    };
    return presets;
}

void applyPreset (const FactoryPreset& preset, juce::AudioProcessorValueTreeState& s)
{
    for (auto* param : s.processor.getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
        {
            const auto id = p->getParameterID();
            if (id == pid::bypass || id == pid::intTempo) continue;
            float v = p->getDefaultValue();
            for (auto& [key, real] : preset.values)
                if (id == key) v = p->convertTo0to1 (real);
            if (! juce::approximatelyEqual (p->getValue(), v)) p->setValueNotifyingHost (v);
        }
}
} // namespace Doppel
