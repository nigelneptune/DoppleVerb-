#pragma once
#include "DspCore.h"

// ============================================================================
//  DoppelVerb reverb engine: an original Neptune design *inspired by* the
//  publicly documented behaviour of large-hall digital reverbs of the Lexicon
//  480L era. It contains no Lexicon code, coefficients, presets or names.
//
//  Ideas borrowed from that literature:
//    - input all-pass diffusion before the tank;
//    - "shape": energy injected into the tank over time (our Attack control);
//    - randomly wandering delay lengths instead of plain chorus LFOs;
//    - separate low-frequency decay (bass multiply) with a crossover;
//    - gentle, length-compensated HF damping, so the tail darkens evenly;
//    - left / right outputs built from orthogonal tap signs (decorrelated).
//
//  Signal flow:
//    in -> low/high cut -> pre-delay -+-> early taps -------------> early out
//                                     +-> diffuser -> attack taps
//                                           -> 8-line modulated tank -> tail out
// ============================================================================
namespace Doppel::dsp
{
struct ReverbParams
{
    int   algo = 1;               // 0 Random Hall, 1 Hall, 2 Plate, 3 Chamber, 4 Room
    float sizeM = 34.f;           // metres
    float preSec = 0.02f, attackSec = 0.f, decaySec = 2.2f;
    float dampHz = 6500.f, bassMult = 1.1f, xoverHz = 350.f;
    float diffusion = 0.8f;       // 0..1
    float modDepth = 0.35f, modHz = 0.6f;
    float early = 0.45f;          // 0..1
    float lowCutHz = 80.f, highCutHz = 14000.f;
    float width = 1.f;            // 0..1.5
};

class ReverbEngine
{
public:
    static constexpr int   kLines = 8, kEarlyTaps = 12, kAttackTaps = 32;
    static constexpr float kRefSize = 34.f, kMaxSize = 80.f;
    static constexpr float kMaxPre = 2.f, kMaxAttack = 4.f, kMinDecay = 0.1f, kMaxDecay = 30.f;

    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;
        for (auto& l : tank)      l.prepare ((int) (0.150f * kMaxSize / kRefSize * fs) + 256);
        for (auto& l : earlyLine) l.prepare ((int) (0.110f * kMaxSize / kRefSize * fs) + 16);
        for (auto& l : attackLine) l.prepare ((int) (kMaxAttack * fs) + 16);
        for (auto& ch : diffuser) for (auto& a : ch) a.prepare ((int) (0.030f * fs) + 8);
        for (auto& a : loopAp)    a.prepare ((int) (0.060f * fs) + 8);
        for (auto& ch : earlyAp)  a_prepare (ch);
        pre.prepare ((int) (kMaxPre * fs), fs);
        duckStep = 1.f / (0.020f * fs);
        for (auto* s : { &earlyGain, &widthS, &tailGain }) s->setTime (20.f, fs);
        started = false;
        reset();
    }

    void reset() noexcept
    {
        for (auto& l : tank) l.clear();
        for (auto& l : earlyLine) l.clear();
        for (auto& l : attackLine) l.clear();
        for (auto& ch : diffuser) for (auto& a : ch) a.clear();
        for (auto& a : loopAp) a.clear();
        for (auto& a : earlyAp) a.clear();
        pre.clear();
        for (auto& f : lpBass) f.reset();
        for (auto& f : lpDamp) f.reset();
        for (auto& ch : cut) for (auto& f : ch) f.reset();
    }

    /** Everything whose length depends on the algorithm (small enough for the audio thread). */
    void clearTank() noexcept
    {
        for (auto& l : tank) l.clear();
        for (auto& ch : diffuser) for (auto& a : ch) a.clear();
        for (auto& a : loopAp) a.clear();
        for (auto& f : lpBass) f.reset();
        for (auto& f : lpDamp) f.reset();
    }

    /** Call once per chunk (<= kChunk samples). */
    void setParams (const ReverbParams& q) noexcept
    {
        p = q;
        p.algo = std::clamp (p.algo, 0, kNumAlgos - 1);
        p.sizeM = std::clamp (p.sizeM, 4.f, kMaxSize);
        p.decaySec = std::clamp (p.decaySec, kMinDecay, kMaxDecay);
        p.attackSec = std::clamp (p.attackSec, 0.f, kMaxAttack);
        p.preSec = std::clamp (p.preSec, 0.f, kMaxPre);

        if (! started)
        {
            size = p.sizeM; applyAlgo (p.algo); buildAttack (tapsNew, p.attackSec); attackNow = p.attackSec;
            tapsOld = tapsNew; attackFade = 1.f; duck = 1.f; duckDir = 0.f;
            updateDecay();
            earlyGain.snap (earlyTarget()); widthS.snap (p.width); tailGain.snap (tailNorm);
            started = true;
        }

        for (auto& ch : cut)
        {
            ch[0].setCutoff (p.lowCutHz, fs);  ch[1].setCutoff (p.lowCutHz, fs);
            ch[2].setCutoff (p.highCutHz, fs); ch[3].setCutoff (p.highCutHz, fs);
        }
        pre.setDelay ((int) std::lround (p.preSec * fs));

        if (p.algo != algo && duckDir == 0.f) duckDir = -1.f;

        // Attack: rebuild the injection taps and crossfade to them.
        if (attackFade >= 1.f && std::abs (p.attackSec - attackNow) > std::max (0.0005f, attackNow * 0.01f))
        {
            tapsOld = tapsNew;
            buildAttack (tapsNew, p.attackSec);
            attackNow = p.attackSec;
            attackFade = 0.f;
        }
        updateDecay();
        earlyGain.target = earlyTarget();
        widthS.target = p.width;
        tailGain.target = tailNorm;
    }

    /** Writes the early reflections and the tail separately so the Doppel stage can be routed. n <= kChunk. */
    void process (const float* inL, const float* inR, float* eL, float* eR, float* tL, float* tR, int n) noexcept
    {
        const auto& A = kAlgos[(size_t) algo];
        updateModulation (n, A);

        // Size glides slowly enough that the tail never bends audibly (max ~2 % pitch).
        const float maxStep = 0.02f * (float) n / (0.14f * A.scale * fs / kRefSize);
        const float sizeFrom = size;
        size += std::clamp (p.sizeM - size, -maxStep, maxStep);
        const float invN = 1.f / (float) n;
        const float dg1 = 0.75f * p.diffusion, dg2 = 0.625f * p.diffusion;
        const float loopG = 0.25f + 0.35f * p.diffusion;

        for (int i = 0; i < n; ++i)
        {
            const float frac = (float) (i + 1) * invN;
            const float scale = (sizeFrom + (size - sizeFrom) * frac) / kRefSize * A.scale * fs * 0.001f;   // ms -> samples

            float x[2] = { inL[i], inR[i] };
            for (int c = 0; c < 2; ++c)
            {
                auto& f = cut[(size_t) c];
                x[c] = f[1].hp (f[0].hp (x[c]));
                x[c] = f[3].lp (f[2].lp (x[c]));
            }
            pre.process (x[0], x[1]);

            // ---- early reflections --------------------------------------------------
            earlyLine[0].push (x[0]); earlyLine[1].push (x[1]);
            float e0 = 0.f, e1 = 0.f;
            for (int t = 0; t < kEarlyTaps; ++t)
            {
                const auto& a = earlyTap[0][(size_t) t]; const auto& b = earlyTap[1][(size_t) t];
                e0 += a.g * earlyLine[(size_t) (t & 3) == 3 ? 1 : 0].readLinear (a.ms * scale);
                e1 += b.g * earlyLine[(size_t) (t & 3) == 3 ? 0 : 1].readLinear (b.ms * scale);
            }
            e0 = earlyAp[0].process (e0, 0.5f * p.diffusion);
            e1 = earlyAp[1].process (e1, 0.5f * p.diffusion);

            // ---- diffuser + attack shaping --------------------------------------------
            for (int c = 0; c < 2; ++c)
            {
                auto& d = diffuser[(size_t) c];
                x[c] = d[1].process (d[0].process (x[c], dg1), dg1);
                x[c] = d[3].process (d[2].process (x[c], dg2), dg2);
                attackLine[(size_t) c].push (x[c]);
                float s = readTaps (tapsNew, c);
                if (attackFade < 1.f) s = s * attackFade + readTaps (tapsOld, c) * (1.f - attackFade);
                x[c] = s;
            }
            if (attackFade < 1.f) attackFade = std::min (1.f, attackFade + 1.f / (0.040f * fs));

            // ---- tank -----------------------------------------------------------------
            float v[kLines]; float o0 = 0.f, o1 = 0.f;
            for (int k = 0; k < kLines; ++k)
            {
                const size_t s = (size_t) k;
                const float mod = modFrom[s] + (modTo[s] - modFrom[s]) * frac;
                const float d = lineMs[s] * scale + mod;
                float y = tank[s].read (d);
                y = loopAp[s].process (y, loopG);
                y = gMid[s] * (y + bassLift[s] * lpBass[s].lp (y));
                y = dampLow[s] * y + (1.f - dampLow[s]) * lpDamp[s].lp (y);
                v[k] = y;
                const float tap2 = tank[s].readLinear (d * (0.31f + 0.045f * (float) k));
                o0 += kSignL[k] * y + kTapL[k] * tap2;
                o1 += kSignR[k] * y + kTapR[k] * tap2;
            }

            // fast Walsh-Hadamard: lossless mixing of all eight lines
            for (int h = 1; h < kLines; h <<= 1)
                for (int a = 0; a < kLines; a += h << 1)
                    for (int b = a; b < a + h; ++b)
                    { const float q = v[b], r = v[b + h]; v[b] = q + r; v[b + h] = q - r; }
            for (int k = 0; k < kLines; ++k)
                tank[(size_t) k].push (v[k] * 0.35355339f + 0.5f * x[k & 1] * kSignIn[k]);

            const float tg = tailGain.next() * 0.25f;      // 1/sqrt(8) lines, 1/sqrt(2) taps
            o0 *= tg; o1 *= tg;
            const float eg = earlyGain.next();
            e0 *= eg; e1 *= eg;

            // ---- width + algorithm-change duck ------------------------------------------
            const float w = widthS.next();
            if (duckDir != 0.f)
            {
                duck = std::clamp (duck + duckDir * duckStep, 0.f, 1.f);
                if (duckDir < 0.f && duck <= 0.f)
                {
                    clearTank(); applyAlgo (p.algo); updateDecay();
                    tailGain.snap (tailNorm);
                    duckDir = 1.f;
                    o0 = o1 = e0 = e1 = 0.f;
                }
                else if (duckDir > 0.f && duck >= 1.f) duckDir = 0.f;
            }
            const float em = 0.5f * (e0 + e1), es = 0.5f * (e0 - e1) * w;
            const float tm = 0.5f * (o0 + o1), ts = 0.5f * (o0 - o1) * w;
            eL[i] = (em + es) * duck; eR[i] = (em - es) * duck;
            tL[i] = (tm + ts) * duck; tR[i] = (tm - ts) * duck;
        }
        modFrom = modTo;
    }

private:
    struct Algo { float scale, earlyMs, diffScale, randomMix, modScale, earlyTilt; };
    static constexpr int kNumAlgos = 5;
    // scale: tank length; earlyMs: early window; randomMix: wander vs sine; earlyTilt: decay of the taps
    static constexpr std::array<Algo, 5> kAlgos {{
        { 1.00f, 92.f, 1.00f, 1.00f, 1.30f, 1.0f },    // Random Hall
        { 0.92f, 80.f, 1.00f, 0.55f, 0.80f, 1.3f },    // Hall
        { 0.42f, 24.f, 0.70f, 0.70f, 0.70f, 0.6f },    // Plate
        { 0.62f, 48.f, 0.85f, 0.45f, 0.60f, 1.6f },    // Chamber
        { 0.36f, 38.f, 0.60f, 0.35f, 0.45f, 2.0f },    // Room
    }};
    static constexpr std::array<float, 8> lineMs { 61.3f, 70.9f, 79.7f, 89.1f, 98.3f, 109.7f, 124.1f, 138.7f };
    static constexpr float kSignL[8]  = { 1, -1,  1, -1,  1, -1,  1, -1 };
    static constexpr float kSignR[8]  = { 1,  1, -1, -1,  1,  1, -1, -1 };
    static constexpr float kTapL[8]   = { 1, -1, -1,  1,  1, -1, -1,  1 };   // all four rows are orthogonal, so
    static constexpr float kTapR[8]   = { 1,  1,  1,  1, -1, -1, -1, -1 };   // L and R stay decorrelated (mono-safe)
    static constexpr float kSignIn[8] = { 1,  1, -1,  1,  1, -1, -1, -1 };

    struct Tap { float ms = 0.f, g = 0.f; };
    struct AttackTaps
    {
        std::array<std::array<int, kAttackTaps>, 2> pos {};
        std::array<std::array<float, kAttackTaps>, 2> gain {};
        int count = 1;
    };

    void a_prepare (Allpass& a) { a.prepare ((int) (0.020f * fs) + 8); }

    float earlyTarget() const noexcept { return p.early * 0.9f; }

    void applyAlgo (int index) noexcept
    {
        algo = index;
        const auto& A = kAlgos[(size_t) algo];

        static constexpr float dMs[2][4] = { { 4.77f, 3.60f, 12.73f, 9.31f }, { 4.99f, 3.41f, 12.21f, 9.79f } };
        for (int c = 0; c < 2; ++c)
            for (int k = 0; k < 4; ++k)
                diffuser[(size_t) c][(size_t) k].setLength ((int) (dMs[c][k] * A.diffScale * 0.001f * fs));

        static constexpr float lMs[8] = { 13.1f, 16.7f, 19.9f, 23.3f, 14.9f, 18.1f, 21.7f, 25.3f };
        for (int k = 0; k < kLines; ++k) loopAp[(size_t) k].setLength ((int) (lMs[k] * A.diffScale * 0.001f * fs));
        earlyAp[0].setLength ((int) (0.0061f * fs)); earlyAp[1].setLength ((int) (0.0067f * fs));

        for (int c = 0; c < 2; ++c)
        {
            Rng rng (0x4E707475u + (uint32_t) (algo * 97 + c * 31));
            float energy = 0.f;
            for (int t = 0; t < kEarlyTaps; ++t)
            {
                const float u = ((float) t + 0.15f + 0.7f * rng.next01()) / (float) kEarlyTaps;
                auto& tap = earlyTap[(size_t) c][(size_t) t];
                tap.ms = (3.f + u * A.earlyMs) / A.scale;               // process() multiplies by scale again
                tap.g = std::exp (-A.earlyTilt * u) * ((rng.nextInt() >> 16) & 1u ? 1.f : -1.f);
                energy += tap.g * tap.g;
            }
            for (auto& tap : earlyTap[(size_t) c]) tap.g /= std::sqrt (energy);
        }
    }

    void buildAttack (AttackTaps& t, float sec) const noexcept
    {
        if (sec < 0.001f)
        {
            t.count = 1;
            for (int c = 0; c < 2; ++c) { t.pos[(size_t) c][0] = 0; t.gain[(size_t) c][0] = 1.f; }
            return;
        }
        t.count = kAttackTaps;
        for (int c = 0; c < 2; ++c)
        {
            Rng rng (0x33A7u + (uint32_t) c * 7919u);
            float energy = 0.f;
            for (int k = 0; k < kAttackTaps; ++k)
            {
                const float u = ((float) k + rng.next01()) / (float) kAttackTaps;
                const float g = std::pow (u, 1.4f) * ((rng.nextInt() >> 16) & 1u ? 1.f : -1.f);
                t.pos[(size_t) c][(size_t) k] = (int) (u * sec * fs);
                t.gain[(size_t) c][(size_t) k] = g;
                energy += g * g;
            }
            for (auto& g : t.gain[(size_t) c]) g /= std::sqrt (std::max (1.0e-6f, energy));
        }
    }

    float readTaps (const AttackTaps& t, int c) const noexcept
    {
        float s = 0.f;
        const auto& line = attackLine[(size_t) c];
        for (int k = 0; k < t.count; ++k)
            s += t.gain[(size_t) c][(size_t) k] * line.readInt (t.pos[(size_t) c][(size_t) k]);
        return s;
    }

    /** Per-line gains so every line decays at the same dB/second in each band. */
    void updateDecay() noexcept
    {
        const float scaleMs = size / kRefSize * kAlgos[(size_t) algo].scale;
        const float rt = p.decaySec, rtBass = std::clamp (rt * p.bassMult, 0.05f, 40.f), rtHigh = rt * 0.22f;
        float meanSq = 0.f;
        for (int k = 0; k < kLines; ++k)
        {
            const size_t s = (size_t) k;
            const float len = lineMs[s] * scaleMs * 0.001f + (float) loopAp[s].length() / fs;     // seconds per trip
            const float m = std::pow (10.f, -3.f * len / rt);
            gMid[s] = m;
            bassLift[s] = std::pow (10.f, -3.f * len / rtBass) / m - 1.f;
            dampLow[s]  = std::pow (10.f, -3.f * len / rtHigh) / m;
            lpBass[s].setCutoff (p.xoverHz, fs);
            lpDamp[s].setCutoff (p.dampHz, fs);
            meanSq += m * m / (float) kLines;
        }
        // Keeps the wet level steady as Decay changes (long tails would otherwise build up).
        tailNorm = 2.f * std::pow (std::max (1.0e-4f, 1.f - meanSq), 0.42f);
    }

    void updateModulation (int n, const Algo& A) noexcept
    {
        const float hz = std::clamp (p.modHz, 0.01f, 20.f);
        // Pitch deviation = 2*pi*f*depth: cap it at 0.6 % so fast rates stay lush, not seasick.
        const float depth = std::min (p.modDepth * A.modScale * 0.0006f, 0.006f / (kTwoPi * hz)) * fs;
        const float inc = hz * (float) n / fs;
        for (int k = 0; k < kLines; ++k)
        {
            const size_t s = (size_t) k;
            modPhase[s] += inc * (0.83f + 0.05f * (float) k);
            if (modPhase[s] >= 1.f)
            {
                modPhase[s] -= std::floor (modPhase[s]);
                rndA[s] = rndB[s]; rndB[s] = modRng.nextBi();
            }
            const float t = 0.5f - 0.5f * std::cos (kPi * modPhase[s]);
            const float wander = rndA[s] + (rndB[s] - rndA[s]) * t;
            const float sine = std::sin (kTwoPi * (modPhase[s] + 0.125f * (float) k));
            depthNow[s] += 0.05f * (depth - depthNow[s]);
            modTo[s] = depthNow[s] * (sine + (wander - sine) * A.randomMix) + depthNow[s] + 2.f;
        }
    }

    float fs = 48000.f;
    ReverbParams p;
    int algo = 0; bool started = false;
    float size = kRefSize, duck = 1.f, duckDir = 0.f, duckStep = 0.001f, tailNorm = 1.f;

    FadeDelay pre;
    std::array<std::array<OnePole, 4>, 2> cut;
    std::array<DelayLine, 2> earlyLine, attackLine;
    std::array<std::array<Tap, kEarlyTaps>, 2> earlyTap {};
    std::array<Allpass, 2> earlyAp;
    std::array<std::array<Allpass, 4>, 2> diffuser;
    AttackTaps tapsNew, tapsOld;
    float attackNow = 0.f, attackFade = 1.f;

    std::array<DelayLine, kLines> tank;
    std::array<Allpass, kLines> loopAp;
    std::array<OnePole, kLines> lpBass, lpDamp;
    std::array<float, kLines> gMid {}, bassLift {}, dampLow {};
    std::array<float, kLines> modPhase { 0.f, 0.37f, 0.71f, 0.13f, 0.53f, 0.89f, 0.29f, 0.61f };
    std::array<float, kLines> rndA {}, rndB {}, modFrom {}, modTo {}, depthNow {};
    Rng modRng { 0x480u };
    Smooth earlyGain, widthS, tailGain;
};
} // namespace Doppel::dsp
