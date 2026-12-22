#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Presets.h"
#include "gui/Skins.h"

using namespace Doppel;

// Cached raw parameter pointers: the audio thread reads atomics only.
struct DoppelVerbProcessor::RawParams
{
    using P = std::atomic<float>*;
    struct Timed { P value, sync, grid, feel; };

    explicit RawParams (juce::AudioProcessorValueTreeState& s)
    {
        auto g = [&s] (const char* id) { auto* p = s.getRawParameterValue (id); jassert (p != nullptr); return p; };
        algo = g (pid::revAlgo); size = g (pid::revSize); diff = g (pid::revDiff); early = g (pid::revEarly);
        damp = g (pid::revDamp); bass = g (pid::revBass); xover = g (pid::revXover);
        pre = { g (pid::revPre), g (pid::revPreSync), g (pid::revPreGrid), g (pid::revPreFeel) };
        att = { g (pid::revAtt), g (pid::revAttSync), g (pid::revAttGrid), g (pid::revAttFeel) };
        dec = { g (pid::revDec), g (pid::revDecSync), g (pid::revDecGrid), g (pid::revDecFeel) };
        mod = { g (pid::modRate), g (pid::modRateSync), g (pid::modRateGrid), g (pid::modRateFeel) };
        modDepth = g (pid::modDepth); lowCut = g (pid::revLowCut); highCut = g (pid::revHighCut); width = g (pid::revWidth);
        dopOn = g (pid::dopOn); dopDepth = g (pid::dopDepth);
        dop = { g (pid::dopRate), g (pid::dopRateSync), g (pid::dopRateGrid), g (pid::dopRateFeel) };
        dopShape = g (pid::dopShape); dopMotion = g (pid::dopMotion); dopWidth = g (pid::dopWidth); dopDist = g (pid::dopDist);
        dopRoute = g (pid::dopRoute); dopReverse = g (pid::dopReverse); dopMix = g (pid::dopMix);
        mix = g (pid::outMix); wet = g (pid::outWet); balance = g (pid::outBalance); gain = g (pid::outGain);
        boost = g (pid::outBoost); limiter = g (pid::outLimiter); ceiling = g (pid::outCeiling);
        bypass = g (pid::bypass); tempo = g (pid::intTempo);
    }
    P algo, size, diff, early, damp, bass, xover, modDepth, lowCut, highCut, width,
      dopOn, dopDepth, dopShape, dopMotion, dopWidth, dopDist, dopRoute, dopReverse, dopMix,
      mix, wet, balance, gain, boost, limiter, ceiling, bypass, tempo;
    Timed pre, att, dec, mod, dop;
};

static float val (const std::atomic<float>* a) noexcept { return a->load (std::memory_order_relaxed); }
static int   idx (const std::atomic<float>* a) noexcept { return (int) std::lround (val (a)); }

DoppelVerbProcessor::DoppelVerbProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "DOPPELVERB", createParameterLayout())
{
    for (auto& c : ccMap) c.store (-1);
    paramList = getParameters();
    raw = std::make_unique<RawParams> (apvts);
    startTimerHz (60);
}

DoppelVerbProcessor::~DoppelVerbProcessor() { stopTimer(); }

bool DoppelVerbProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    return (out == stereo && (in == stereo || in == mono)) || (out == mono && in == mono);
}

void DoppelVerbProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    reverb.prepare (sampleRate);
    doppler.prepare (sampleRate);
    output.prepare (sampleRate);
    routeEarly.setTime (20.f, (float) sampleRate);
    routeTail.setTime (20.f, (float) sampleRate);
    routeStarted = false;
    resetRequest.store (false);
    setLatencySamples (0);
    preparedRate.store (sampleRate);
    preparedBlock.store (samplesPerBlock);
}

void DoppelVerbProcessor::handleMidi (const juce::MidiMessage& m) noexcept
{
    if (! m.isController()) return;
    const int cc = m.getControllerNumber();
    if (cc < 0 || cc > 127) return;

    int learning = learnParam.load (std::memory_order_relaxed);
    if (learning >= 0 && learnParam.compare_exchange_strong (learning, -1))
    {
        for (auto& c : ccMap) { int expected = learning; c.compare_exchange_strong (expected, -1); }   // one CC per param
        ccMap[(size_t) cc].store (learning);
    }
    const int target = ccMap[(size_t) cc].load (std::memory_order_relaxed);
    if (target >= 0)
    {
        int s1, n1, s2, n2;
        ccFifo.prepareToWrite (1, s1, n1, s2, n2);
        if (n1 > 0)      ccQueue[(size_t) s1] = { target, (float) m.getControllerValue() / 127.f };
        else if (n2 > 0) ccQueue[(size_t) s2] = { target, (float) m.getControllerValue() / 127.f };
        ccFifo.finishedWrite (n1 + n2);
    }
}

void DoppelVerbProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples(), numOut = getTotalNumOutputChannels(), numIn = getTotalNumInputChannels();
    for (const auto meta : midi) handleMidi (meta.getMessage());
    midi.clear();
    if (total <= 0 || preparedRate.load() <= 0.0 || buffer.getNumChannels() < 1) return;
    lastBlock.store (total, std::memory_order_relaxed);
    if (resetRequest.exchange (false)) { reverb.reset(); doppler.reset(); }

    // ---- host timing --------------------------------------------------------------
    const auto& r = *raw;
    double bpm = val (r.tempo), ppq = 0.0, quartersPerBar = 4.0;
    bool locked = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm(); b.hasValue() && std::isfinite (*b) && *b > 1.0) bpm = juce::jlimit (20.0, 999.0, *b);
            if (auto ts = pos->getTimeSignature())
                quartersPerBar = juce::jmax (0.25, ts->numerator * 4.0 / juce::jmax (1, ts->denominator));
            if (auto q = pos->getPpqPosition(); q.hasValue() && std::isfinite (*q) && pos->getIsPlaying()) { ppq = *q; locked = true; }
        }
    liveBpm.store ((float) bpm, std::memory_order_relaxed);

    auto syncOn  = [] (const RawParams::Timed& t) { return val (t.sync) > 0.5f; };
    auto divSecs = [&] (const RawParams::Timed& t) { return timing::seconds (idx (t.grid), idx (t.feel), quartersPerBar, bpm); };

    // ---- parameters -----------------------------------------------------------------
    dsp::ReverbParams rp;
    rp.algo = idx (r.algo); rp.sizeM = val (r.size); rp.diffusion = val (r.diff) * 0.01f; rp.early = val (r.early) * 0.01f;
    rp.dampHz = val (r.damp); rp.bassMult = val (r.bass); rp.xoverHz = val (r.xover);
    rp.preSec    = syncOn (r.pre) ? (float) divSecs (r.pre) : val (r.pre.value) * 0.001f;
    rp.attackSec = syncOn (r.att) ? (float) divSecs (r.att) : val (r.att.value) * 0.001f;
    rp.decaySec  = syncOn (r.dec) ? (float) divSecs (r.dec) : val (r.dec.value);
    rp.modHz     = syncOn (r.mod) ? (float) (1.0 / divSecs (r.mod)) : val (r.mod.value);
    rp.modDepth = val (r.modDepth) * 0.01f; rp.lowCutHz = val (r.lowCut); rp.highCutHz = val (r.highCut);
    rp.width = val (r.width) * 0.01f;
    tailSec.store (juce::jmin (36.f, rp.preSec + rp.attackSec + rp.decaySec * juce::jmax (1.f, rp.bassMult)), std::memory_order_relaxed);

    dsp::DopplerParams dp;
    dp.on = val (r.dopOn) > 0.5f; dp.depthSt = val (r.dopDepth);
    const bool dopSync = syncOn (r.dop);
    dp.cycleSec = dopSync ? divSecs (r.dop) : 1.0 / juce::jmax (0.01, (double) val (r.dop.value));
    dp.shape = idx (r.dopShape); dp.motion = idx (r.dopMotion); dp.width = val (r.dopWidth) * 0.01f;
    dp.distance = val (r.dopDist) * 0.01f; dp.mix = val (r.dopMix) * 0.01f; dp.reverse = idx (r.dopReverse);
    const double cycleQn = timing::quarterNotes (idx (r.dop.grid), idx (r.dop.feel), quartersPerBar);
    const double ppqPerSample = bpm / 60.0 / getSampleRate();

    const int route = idx (r.dopRoute);                       // 0 full wet, 1 tail only, 2 early only
    routeEarly.target = route == 1 ? 0.f : 1.f;
    routeTail.target  = route == 2 ? 0.f : 1.f;
    if (! routeStarted) { routeEarly.snap (routeEarly.target); routeTail.snap (routeTail.target); routeStarted = true; }

    static constexpr float boostDb[] = { 0.f, 6.f, 12.f };
    dsp::OutputParams op;
    op.mix = val (r.mix) * 0.01f; op.wetDb = val (r.wet); op.balance = val (r.balance) * 0.01f; op.gainDb = val (r.gain);
    op.boostDb = boostDb[juce::jlimit (0, 2, idx (r.boost))];
    op.limiter = val (r.limiter) > 0.5f; op.ceilingDb = val (r.ceiling); op.bypass = val (r.bypass) > 0.5f;
    output.setParams (op);
    doppler.setParams (dp);

    // ---- audio, in fixed-size chunks (works for any host block size) ---------------------
    float* outL = buffer.getWritePointer (0);
    float* outR = numOut > 1 && buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : nullptr;
    float pkIn = 0.f, pkWet = 0.f, pkL = 0.f, pkR = 0.f;
    bool bad = false;

    float dL[dsp::kChunk], dR[dsp::kChunk], eL[dsp::kChunk], eR[dsp::kChunk], tL[dsp::kChunk], tR[dsp::kChunk],
          wL[dsp::kChunk], wR[dsp::kChunk];

    for (int start = 0; start < total; start += dsp::kChunk)
    {
        const int n = juce::jmin (dsp::kChunk, total - start);
        for (int i = 0; i < n; ++i)
        {
            float a = outL[start + i], b = numIn > 1 && outR != nullptr ? outR[start + i] : a;
            if (! std::isfinite (a)) a = 0.f;
            if (! std::isfinite (b)) b = 0.f;
            dL[i] = a; dR[i] = b;
            pkIn = juce::jmax (pkIn, std::abs (a), std::abs (b));
        }

        reverb.setParams (rp);
        reverb.process (dL, dR, eL, eR, tL, tR, n);

        for (int i = 0; i < n; ++i)
        {
            const float re = routeEarly.next(), rt = routeTail.next();
            wL[i] = eL[i] * re + tL[i] * rt;       wR[i] = eR[i] * re + tR[i] * rt;
            eL[i] = eL[i] * (1.f - re) + tL[i] * (1.f - rt);
            eR[i] = eR[i] * (1.f - re) + tR[i] * (1.f - rt);           // the part that skips the Doppler
        }
        doppler.process (wL, wR, n, dopSync && locked ? (ppq + start * ppqPerSample) / cycleQn : -1.0);

        for (int i = 0; i < n; ++i)
        {
            wL[i] += eL[i]; wR[i] += eR[i];
            if (! dsp::isSane (wL[i]) || ! dsp::isSane (wR[i])) { wL[i] = wR[i] = 0.f; bad = true; }
            pkWet = juce::jmax (pkWet, std::abs (wL[i]), std::abs (wR[i]));
        }

        float oL[dsp::kChunk], oR[dsp::kChunk];
        output.process (dL, dR, wL, wR, oL, oR, n);
        for (int i = 0; i < n; ++i)
        {
            if (outR != nullptr) { outL[start + i] = oL[i]; outR[start + i] = oR[i]; }
            else                 { oL[i] = oR[i] = 0.5f * (oL[i] + oR[i]); outL[start + i] = oL[i]; }
            pkL = juce::jmax (pkL, std::abs (oL[i])); pkR = juce::jmax (pkR, std::abs (oR[i]));
        }
        if (bad) { reverb.reset(); doppler.reset(); bad = false; }
    }
    for (int ch = 2; ch < buffer.getNumChannels(); ++ch) buffer.clear (ch, 0, total);

    auto hold = [] (std::atomic<float>& m, float v) { if (v > m.load (std::memory_order_relaxed)) m.store (v, std::memory_order_relaxed); };
    hold (meters.in, pkIn); hold (meters.wet, pkWet); hold (meters.outL, pkL); hold (meters.outR, pkR);
    meters.grDb.store (output.getGainReductionDb(), std::memory_order_relaxed);
    livePan.store (doppler.getPan(), std::memory_order_relaxed);
    liveDist.store (doppler.getDistance(), std::memory_order_relaxed);
    livePitch.store (doppler.getPitchSt(), std::memory_order_relaxed);
}

// ---- message-thread services ------------------------------------------------------------
void DoppelVerbProcessor::timerCallback()
{
    int s1, n1, s2, n2;
    ccFifo.prepareToRead (ccFifo.getNumReady(), s1, n1, s2, n2);
    auto apply = [this] (int start, int num)
    {
        for (int k = 0; k < num; ++k)
        {
            const auto [index, value] = ccQueue[(size_t) (start + k)];
            if (auto* p = paramList[index]) p->setValueNotifyingHost (value);
        }
    };
    apply (s1, n1); apply (s2, n2);
    ccFifo.finishedRead (n1 + n2);
}

void DoppelVerbProcessor::nonParamChanged()
{
    updateHostDisplay (juce::AudioProcessor::ChangeDetails().withNonParameterStateChanged (true));
}

void DoppelVerbProcessor::setSkin (int s) noexcept { skin = juce::jlimit (0, Neptune::kNumSkins - 1, s); }

// ---- randomization ----------------------------------------------------------------------
int DoppelVerbProcessor::randomize (RandomTarget target)
{
    auto changes = makeRandomChanges (target, apvts, locks, random);
    for (auto& c : changes) setReal (apvts, c.id, c.after);
    const int n = (int) changes.size();
    if (n > 0) history.push (std::move (changes));
    return n;
}

void DoppelVerbProcessor::setLocked (const juce::String& paramId, bool shouldLock)
{
    if (shouldLock) locks.insert (lockKey (paramId)); else locks.erase (lockKey (paramId));
    nonParamChanged();
}

void DoppelVerbProcessor::clearLocks() { locks.clear(); nonParamChanged(); }

// ---- MIDI learn --------------------------------------------------------------------------
int DoppelVerbProcessor::paramIndex (const juce::String& id) const
{
    for (int i = 0; i < paramList.size(); ++i)
        if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*> (paramList[i]))
            if (p->getParameterID() == id) return i;
    return -1;
}

void DoppelVerbProcessor::beginMidiLearn (const juce::String& id) { learnParam.store (paramIndex (id)); }

juce::String DoppelVerbProcessor::learningParamId() const
{
    if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*> (paramList[learnParam.load()])) return p->getParameterID();
    return {};
}

int DoppelVerbProcessor::ccForParam (const juce::String& id) const
{
    const int index = paramIndex (id);
    if (index >= 0)
        for (int cc = 0; cc < 128; ++cc)
            if (ccMap[(size_t) cc].load() == index) return cc;
    return -1;
}

void DoppelVerbProcessor::clearMidiMapping (const juce::String& id)
{
    const int index = paramIndex (id);
    for (auto& c : ccMap) { int expected = index; c.compare_exchange_strong (expected, -1); }
    nonParamChanged();
}

void DoppelVerbProcessor::clearAllMidiMappings()
{
    for (auto& c : ccMap) c.store (-1);
    learnParam.store (-1);
    nonParamChanged();
}

int DoppelVerbProcessor::numMidiMappings() const
{
    int n = 0;
    for (auto& c : ccMap) if (c.load() >= 0) ++n;
    return n;
}

// ---- A/B ------------------------------------------------------------------------------------
void DoppelVerbProcessor::selectAB (int slot)
{
    slot = juce::jlimit (0, 1, slot);
    if (slot == abSlot) return;
    abState[(size_t) abSlot] = apvts.copyState();
    if (abState[(size_t) slot].isValid())
    {
        const float byp = raw->bypass->load();                 // bypass is not part of a snapshot
        restoreParams (abState[(size_t) slot].createCopy());
        setReal (apvts, pid::bypass, byp);
    }
    else abState[(size_t) slot] = apvts.copyState();           // first visit: start as a copy
    abSlot = slot;
}

void DoppelVerbProcessor::copyABToOther() { abState[(size_t) (1 - abSlot)] = apvts.copyState(); nonParamChanged(); }

// ---- programs --------------------------------------------------------------------------------
int DoppelVerbProcessor::getNumPrograms() { return (int) factoryPresets().size(); }

const juce::String DoppelVerbProcessor::getProgramName (int index)
{
    auto& p = factoryPresets();
    return juce::isPositiveAndBelow (index, (int) p.size()) ? juce::String (p[(size_t) index].name) : juce::String();
}

void DoppelVerbProcessor::setCurrentProgram (int index)
{
    auto& p = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) p.size())) return;
    currentProgram = index;
    applyPreset (p[(size_t) index], apvts);
}

// ---- state --------------------------------------------------------------------------------------
//  <DOPPELVERB stateVersion="1" version="0.1.0" skin= program= editorScale=>
//    <PARAM id= value=/> ...   real (unnormalised) values, keyed by parameter ID
//    <MIDIMAP><MAP cc= param=/></MIDIMAP>  <LOCKS><LOCK param=/></LOCKS>  <AB slot=><A/><B/></AB>
//  Reading rules: unknown parameters are ignored, missing ones load at their default.
static constexpr const char* kExtraNodes[] = { "MIDIMAP", "LOCKS", "AB" };

void DoppelVerbProcessor::restoreParams (juce::ValueTree tree)
{
    for (auto* param : getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (param))
            if (! tree.getChildWithProperty ("id", p->getParameterID()).isValid())
            {
                juce::ValueTree v ("PARAM");
                v.setProperty ("id", p->getParameterID(), nullptr);
                v.setProperty ("value", p->convertFrom0to1 (p->getDefaultValue()), nullptr);
                tree.appendChild (v, nullptr);
            }
    apvts.replaceState (tree);
}

void DoppelVerbProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    for (auto* name : kExtraNodes)
        if (auto old = state.getChildWithName (name); old.isValid()) state.removeChild (old, nullptr);

    juce::ValueTree map ("MIDIMAP");
    for (int cc = 0; cc < 128; ++cc)
        if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*> (paramList[ccMap[(size_t) cc].load()]))
        {
            juce::ValueTree e ("MAP");
            e.setProperty ("cc", cc, nullptr);
            e.setProperty ("param", p->getParameterID(), nullptr);
            map.appendChild (e, nullptr);
        }
    state.appendChild (map, nullptr);

    juce::ValueTree lockTree ("LOCKS");
    for (auto& id : locks)
    {
        juce::ValueTree e ("LOCK");
        e.setProperty ("param", id, nullptr);
        lockTree.appendChild (e, nullptr);
    }
    state.appendChild (lockTree, nullptr);

    juce::ValueTree ab ("AB");
    ab.setProperty ("slot", abSlot, nullptr);
    for (int i = 0; i < 2; ++i)
        if (abState[(size_t) i].isValid())
        {
            juce::ValueTree s (i == 0 ? "A" : "B");
            s.appendChild (abState[(size_t) i].createCopy(), nullptr);
            ab.appendChild (s, nullptr);
        }
    state.appendChild (ab, nullptr);

    state.setProperty ("stateVersion", kStateVersion, nullptr);
    state.setProperty ("version", kVersion, nullptr);
    state.setProperty ("skin", skin, nullptr);
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("editorScale", editorScale, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void DoppelVerbProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;
    auto tree = juce::ValueTree::fromXml (*xml);
    // const int stateVersion = tree.getProperty ("stateVersion", 1);  <- migrations for v2+ branch here

    setSkin ((int) tree.getProperty ("skin", (int) Neptune::HardwareEdition));
    currentProgram = juce::jlimit (-1, getNumPrograms() - 1, (int) tree.getProperty ("program", 0));
    setEditorScale ((float) tree.getProperty ("editorScale", 0.9f));

    learnParam.store (-1);
    for (auto& c : ccMap) c.store (-1);
    for (auto e : tree.getChildWithName ("MIDIMAP"))
    {
        const int cc = (int) e.getProperty ("cc", -1), index = paramIndex (e.getProperty ("param").toString());
        if (cc >= 0 && cc < 128 && index >= 0) ccMap[(size_t) cc].store (index);
    }

    locks.clear();
    for (auto e : tree.getChildWithName ("LOCKS"))
        if (paramIndex (e.getProperty ("param").toString()) >= 0) locks.insert (e.getProperty ("param").toString());

    auto ab = tree.getChildWithName ("AB");
    abSlot = juce::jlimit (0, 1, (int) ab.getProperty ("slot", 0));
    abState[0] = ab.getChildWithName ("A").getChild (0).createCopy();
    abState[1] = ab.getChildWithName ("B").getChild (0).createCopy();

    for (auto* name : kExtraNodes)
        if (auto c = tree.getChildWithName (name); c.isValid()) tree.removeChild (c, nullptr);
    history.clear();
    restoreParams (tree);
}

juce::AudioProcessorEditor* DoppelVerbProcessor::createEditor() { return new DoppelVerbEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DoppelVerbProcessor(); }
