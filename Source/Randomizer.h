#pragma once
#include "Parameters.h"
#include <set>

namespace Doppel
{
enum class RandomTarget { Reverb, Doppler, DoppelVerb };

struct ParamChange { juce::String id; float before = 0.f, after = 0.f; };     // real values
using ChangeSet = std::vector<ParamChange>;

/** Picks new values inside musical bounds. Pure: nothing is applied.
    - Locked controls are never touched (see lockKey()).
    - Sync/free switches are never flipped: a synced control gets a new division, a
      free one gets a new time.
    - Output, mix, tempo and bypass are never randomized. */
ChangeSet makeRandomChanges (RandomTarget, juce::AudioProcessorValueTreeState&,
                             const std::set<juce::String>& locks, juce::Random&);

/** Bounded undo/redo of randomizations. Only the parameters a roll changed are
    reverted, so anything edited by hand elsewhere survives an undo. Message thread. */
class RandomHistory
{
public:
    void push (ChangeSet c)
    {
        done.push_back (std::move (c));
        if (done.size() > 64) done.erase (done.begin());
        undone.clear();
    }
    bool canUndo() const noexcept { return ! done.empty(); }
    bool canRedo() const noexcept { return ! undone.empty(); }
    void clear() { done.clear(); undone.clear(); }

    bool undo (juce::AudioProcessorValueTreeState& s)
    {
        if (done.empty()) return false;
        for (auto& c : done.back()) setReal (s, c.id, c.before);
        undone.push_back (std::move (done.back())); done.pop_back();
        return true;
    }
    bool redo (juce::AudioProcessorValueTreeState& s)
    {
        if (undone.empty()) return false;
        for (auto& c : undone.back()) setReal (s, c.id, c.after);
        done.push_back (std::move (undone.back())); undone.pop_back();
        return true;
    }
private:
    std::vector<ChangeSet> done, undone;
};
} // namespace Doppel
