#pragma once
#include "DspCore.h"

namespace Doppel::dsp
{
struct OutputParams
{
    float mix = 0.3f;             // 0..1, equal power
    float wetDb = 0.f, balance = 0.f /* -1 L .. +1 R, wet only */, gainDb = 0.f, boostDb = 0.f;
    bool  limiter = true; float ceilingDb = -1.f;
    bool  bypass = false;
};

/** Dry/wet mix -> gain + boost -> safety ceiling -> click-free bypass.
    The ceiling is the suite's safety limiter (instant attack, 120 ms release): zero latency. */
class OutputStage
{
public:
    void prepare (double sampleRate)
    {
        const float fs = (float) sampleRate;
        for (auto* s : { &dryG, &wetL, &wetR, &gain, &ceil, &byp }) s->setTime (20.f, fs);
        rel = std::exp (-1.f / (0.120f * fs));
        gr = 1.f; started = false;
    }

    void setParams (const OutputParams& q) noexcept
    {
        limiterOn = q.limiter;
        const float a = std::clamp (q.mix, 0.f, 1.f) * 0.5f * kPi;
        const float w = q.mix <= 0.f ? 0.f : std::sin (a) * dbToGain (q.wetDb);
        dryG.target = q.mix >= 1.f ? 0.f : std::cos (a);
        wetL.target = w * std::min (1.f, 1.f - q.balance);
        wetR.target = w * std::min (1.f, 1.f + q.balance);
        gain.target = dbToGain (q.gainDb + q.boostDb);
        ceil.target = dbToGain (std::min (0.f, q.ceilingDb));
        byp.target  = q.bypass ? 1.f : 0.f;
        if (! started)
        {
            for (auto* s : { &dryG, &wetL, &wetR, &gain, &ceil, &byp }) s->snap (s->target);
            started = true;
        }
    }

    /** dry in, wet in -> out (out may alias dry). */
    void process (const float* dL, const float* dR, const float* wL, const float* wR, float* oL, float* oR, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            const float inL = dL[i], inR = dR[i];
            const float d = dryG.next(), g = gain.next(), c = ceil.next(), b = byp.next();
            float l = (inL * d + wL[i] * wetL.next()) * g;
            float r = (inR * d + wR[i] * wetR.next()) * g;
            if (limiterOn)
            {
                const float peak = std::max (std::abs (l), std::abs (r));
                const float want = peak > c ? c / peak : 1.f;
                gr = want < gr ? want : want + (gr - want) * rel;
                l = std::clamp (l * gr, -c, c); r = std::clamp (r * gr, -c, c);
            }
            else gr = 1.f;
            if (b > 1.0e-5f) { l += b * (inL - l); r += b * (inR - r); }
            oL[i] = l; oR[i] = r;
        }
    }
    float getGainReductionDb() const noexcept { return 20.f * std::log10 (std::max (1.0e-4f, gr)); }

private:
    Smooth dryG, wetL, wetR, gain, ceil, byp;
    float gr = 1.f, rel = 0.999f;
    bool limiterOn = true, started = false;
};
} // namespace Doppel::dsp
