#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <optional>
#include "dsp/Timing.h"

// ============================================================================
//  Neptune DoppelVerb - parameter IDs.
//  These strings are the contract between VST3, AU and saved sessions.
//  NEVER rename, reorder or re-range an ID once released; append new ones only,
//  with a higher version hint.
//
//  Timed controls come in fours: <id> (absolute time or Hz), <id>_sync (off/on),
//  <id>_grid (division) and <id>_feel (STR / T / D).
// ============================================================================
namespace pid
{
    // --- Reverb -------------------------------------------------------------
    inline constexpr const char* revAlgo     = "rev_algo";
    inline constexpr const char* revSize     = "rev_size";       // metres
    inline constexpr const char* revDiff     = "rev_diffusion";  // %
    inline constexpr const char* revEarly    = "rev_early";      // %
    inline constexpr const char* revDamp     = "rev_damp";       // Hz
    inline constexpr const char* revBass     = "rev_bass";       // x mid decay
    inline constexpr const char* revXover    = "rev_xover";      // Hz

    inline constexpr const char* revPre      = "rev_pre";        // ms
    inline constexpr const char* revPreSync  = "rev_pre_sync";
    inline constexpr const char* revPreGrid  = "rev_pre_grid";
    inline constexpr const char* revPreFeel  = "rev_pre_feel";
    inline constexpr const char* revAtt      = "rev_attack";     // ms
    inline constexpr const char* revAttSync  = "rev_attack_sync";
    inline constexpr const char* revAttGrid  = "rev_attack_grid";
    inline constexpr const char* revAttFeel  = "rev_attack_feel";
    inline constexpr const char* revDec      = "rev_decay";      // s (RT60)
    inline constexpr const char* revDecSync  = "rev_decay_sync";
    inline constexpr const char* revDecGrid  = "rev_decay_grid";
    inline constexpr const char* revDecFeel  = "rev_decay_feel";
    inline constexpr const char* modRate     = "mod_rate";       // Hz
    inline constexpr const char* modRateSync = "mod_rate_sync";
    inline constexpr const char* modRateGrid = "mod_rate_grid";
    inline constexpr const char* modRateFeel = "mod_rate_feel";
    inline constexpr const char* modDepth    = "mod_depth";      // %

    inline constexpr const char* revLowCut   = "rev_lowcut";     // Hz
    inline constexpr const char* revHighCut  = "rev_highcut";    // Hz
    inline constexpr const char* revWidth    = "rev_width";      // %

    // --- Doppel stage (wet only) ----------------------------------------------
    inline constexpr const char* dopOn       = "dop_on";
    inline constexpr const char* dopDepth    = "dop_depth";      // semitones
    inline constexpr const char* dopRate     = "dop_rate";       // Hz
    inline constexpr const char* dopRateSync = "dop_rate_sync";
    inline constexpr const char* dopRateGrid = "dop_rate_grid";
    inline constexpr const char* dopRateFeel = "dop_rate_feel";
    inline constexpr const char* dopShape    = "dop_shape";
    inline constexpr const char* dopMotion   = "dop_motion";
    inline constexpr const char* dopWidth    = "dop_width";      // %
    inline constexpr const char* dopDist     = "dop_distance";   // %
    inline constexpr const char* dopRoute    = "dop_route";
    inline constexpr const char* dopReverse  = "dop_reverse";
    inline constexpr const char* dopMix      = "dop_mix";        // %

    // --- Output ------------------------------------------------------------------
    inline constexpr const char* outMix      = "out_mix";        // %
    inline constexpr const char* outWet      = "out_wet";        // dB
    inline constexpr const char* outBalance  = "out_balance";    // L/R, wet only
    inline constexpr const char* outGain     = "out_gain";       // dB
    inline constexpr const char* outBoost    = "out_boost";      // 0 / +6 / +12 dB
    inline constexpr const char* outLimiter  = "out_limiter";
    inline constexpr const char* outCeiling  = "out_ceiling";    // dBFS
    inline constexpr const char* bypass      = "bypass";
    inline constexpr const char* intTempo    = "int_tempo";      // BPM, when the host gives none
}

namespace Doppel
{
inline constexpr const char* kVersion = "0.1.0";
inline constexpr int kStateVersion = 1;

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

juce::StringArray gridNames();      // "8 bars" ... "1/128"
juce::StringArray feelNames();      // "STR", "T", "D"

struct Division { int grid; int feel; };

/** "1/28", "1/16T", "1/8 dotted", "2 bars", "3/16" (nearest entry). A bare "16" is
    only taken as 1/16 when allowBareNumber is set. Text without a feel means straight. */
std::optional<Division> parseDivision (const juce::String& text, bool allowBareNumber);
juce::String divisionText (int grid, int feel);     // "1/28", "1/16 T"

/** Lock key of a parameter: the four parts of a timed control share one lock. */
juce::String lockKey (const juce::String& paramId);

/** One complete, undo-friendly host gesture. */
void setReal (juce::AudioProcessorValueTreeState&, const juce::String& id, float realValue);
} // namespace Doppel
