#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "Randomizer.h"
#include "dsp/ReverbEngine.h"
#include "dsp/DopplerEngine.h"
#include "dsp/OutputStage.h"

class DoppelVerbProcessor final : public juce::AudioProcessor, private juce::Timer
{
public:
    DoppelVerbProcessor();
    ~DoppelVerbProcessor() override;

    // ---- AudioProcessor -------------------------------------------------------
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override { resetRequest.store (true); }
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter (pid::bypass); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "DoppelVerb"; }
    bool acceptsMidi() const override  { return true; }      // MIDI Learn only
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return (double) tailSec.load(); }

    int getNumPrograms() override;
    int getCurrentProgram() override { return juce::jmax (0, currentProgram); }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- Shared with the editor (message thread) -----------------------------------
    juce::AudioProcessorValueTreeState apvts;

    int   getSkin() const noexcept { return skin; }
    void  setSkin (int s) noexcept;
    float getEditorScale() const noexcept { return editorScale; }
    void  setEditorScale (float s) noexcept { editorScale = juce::jlimit (0.5f, 1.5f, s); }
    void  initPatch() { setCurrentProgram (0); }
    /** -1 when the current sound is a loaded user preset rather than a factory one. */
    int   getDisplayedProgram() const noexcept { return currentProgram; }
    void  markUserPreset() noexcept { currentProgram = -1; }

    // randomization
    int  randomize (Doppel::RandomTarget);                 // returns the number of controls changed
    bool undoRandom() { return history.undo (apvts); }
    bool redoRandom() { return history.redo (apvts); }
    bool canUndoRandom() const noexcept { return history.canUndo(); }
    bool canRedoRandom() const noexcept { return history.canRedo(); }
    bool isLocked (const juce::String& paramId) const { return locks.count (Doppel::lockKey (paramId)) != 0; }
    void setLocked (const juce::String& paramId, bool);
    void clearLocks();
    int  numLocks() const noexcept { return (int) locks.size(); }

    // A/B comparator
    int  getABSlot() const noexcept { return abSlot; }
    void selectAB (int slot);
    void copyABToOther();

    // MIDI learn (mappings saved in plugin state)
    void beginMidiLearn (const juce::String& paramId);
    void cancelMidiLearn() noexcept { learnParam.store (-1); }
    bool isLearning() const noexcept { return learnParam.load() >= 0; }
    juce::String learningParamId() const;
    int  ccForParam (const juce::String& paramId) const;
    void clearMidiMapping (const juce::String& paramId);
    void clearAllMidiMappings();
    int  numMidiMappings() const;

    // live readouts
    struct Meters { std::atomic<float> in { 0.f }, wet { 0.f }, outL { 0.f }, outR { 0.f }, grDb { 0.f }; } meters;
    std::atomic<float> liveBpm { 120.f }, livePan { 0.f }, liveDist { 0.f }, livePitch { 0.f };
    std::atomic<double> preparedRate { 0.0 };
    std::atomic<int> preparedBlock { 0 }, lastBlock { 0 };

private:
    struct RawParams;                                      // cached std::atomic<float>* pointers
    void timerCallback() override;                         // applies queued MIDI-CC values
    int  paramIndex (const juce::String& id) const;
    void handleMidi (const juce::MidiMessage&) noexcept;
    void restoreParams (juce::ValueTree);
    void nonParamChanged();

    std::unique_ptr<RawParams> raw;
    Doppel::dsp::ReverbEngine reverb;
    Doppel::dsp::DopplerEngine doppler;
    Doppel::dsp::OutputStage output;
    Doppel::dsp::Smooth routeEarly, routeTail;
    bool routeStarted = false;
    std::atomic<bool> resetRequest { false };
    std::atomic<float> tailSec { 4.f };

    // MIDI learn: CC -> parameter index; values travel to the message thread via a FIFO
    juce::Array<juce::AudioProcessorParameter*> paramList;
    std::array<std::atomic<int>, 128> ccMap;
    std::atomic<int> learnParam { -1 };
    juce::AbstractFifo ccFifo { 512 };
    std::array<std::pair<int, float>, 512> ccQueue {};

    Doppel::RandomHistory history;
    std::set<juce::String> locks;
    juce::Random random;

    std::array<juce::ValueTree, 2> abState;
    int abSlot = 0, currentProgram = 0;
    int skin = 4;                                          // Hardware Edition
    float editorScale = 0.9f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DoppelVerbProcessor)
};
