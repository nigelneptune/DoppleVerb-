#pragma once
#include "Parameters.h"

namespace Doppel
{
struct FactoryPreset
{
    const char* name;
    std::vector<std::pair<const char*, float>> values;     // real values; everything else = default
};

/** Read-only. Index 0 is Init. Append only: hosts store the program number. */
const std::vector<FactoryPreset>& factoryPresets();

/** Resets every parameter except Bypass and Internal Tempo, then applies the preset. */
void applyPreset (const FactoryPreset&, juce::AudioProcessorValueTreeState&);
} // namespace Doppel
