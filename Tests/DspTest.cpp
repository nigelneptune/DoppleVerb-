// Engine tests without JUCE: decay accuracy, stability, stereo, Doppler pitch, clicks, ceiling, sync maths.
#include "dsp/DopplerEngine.h"
#include "dsp/OutputStage.h"
#include "dsp/ReverbEngine.h"
#include "dsp/Timing.h"
#include <cstdio>

using namespace Doppel;
using namespace Doppel::dsp;

static int failures = 0;
static void check (bool ok, const char* name, double value, double expected)
{
    std::printf ("%s %-52s got %10.4f  want %10.4f\n", ok ? "ok  " : "FAIL", name, value, expected);
    if (! ok) ++failures;
}
static double db (double p) { return 10.0 * std::log10 (std::max (1.0e-20, p)); }

struct Stereo { std::vector<float> l, r; };

/** Runs the reverb; `in(i)` supplies the (mono) input. Returns early + tail. */
template <typename F> static Stereo renderReverb (double sr, const ReverbParams& p, double secs, F in)
{
    ReverbEngine e; e.prepare (sr);
    const int total = (int) (sr * secs);
    Stereo out; out.l.reserve ((size_t) total); out.r.reserve ((size_t) total);
    float x[kChunk], a[kChunk], b[kChunk], c[kChunk], d[kChunk];
    for (int s = 0; s < total; s += kChunk)
    {
        const int n = std::min (kChunk, total - s);
        for (int i = 0; i < n; ++i) x[i] = in (s + i);
        e.setParams (p);
        e.process (x, x, a, b, c, d, n);
        for (int i = 0; i < n; ++i) { out.l.push_back (a[i] + c[i]); out.r.push_back (b[i] + d[i]); }
    }
    return out;
}
static double power (const std::vector<float>& v, double sr, double t0, double t1)
{
    double e = 0; const size_t a = (size_t) (t0 * sr), b = std::min (v.size(), (size_t) (t1 * sr));
    for (size_t i = a; i < b; ++i) e += (double) v[i] * v[i];
    return e / (double) std::max<size_t> (1, b - a);
}

static void testTiming()
{
    const auto ms = [] (int den, int feel) { return 1000.0 * timing::seconds (timing::gridForDenominator (den), feel, 4.0, 120.0); };
    check (std::abs (ms (28, 0) - 71.428571) < 1e-4, "1/28 at 120 BPM (ms)", ms (28, 0), 71.428571);
    check (std::abs (ms (16, 0) - 125.0) < 1e-6, "1/16 at 120 BPM (ms)", ms (16, 0), 125.0);
    check (std::abs (ms (8, 1) - 166.666667) < 1e-4, "1/8 T at 120 BPM (ms)", ms (8, 1), 166.6667);
    check (std::abs (ms (8, 2) - 375.0) < 1e-6, "1/8 D at 120 BPM (ms)", ms (8, 2), 375.0);
    const double bar34 = timing::seconds (timing::gridForBars (1), 0, 3.0, 120.0);
    check (std::abs (bar34 - 1.5) < 1e-9, "1 bar of 3/4 at 120 BPM (s)", bar34, 1.5);
}

static void testReverb (double sr)
{
    char name[96];
    for (int algo = 0; algo < 5; ++algo)
        for (float rt : { 0.8f, 3.0f })
        {
            ReverbParams p; p.algo = algo; p.decaySec = rt; p.bassMult = 1.f; p.dampHz = 20000.f; p.highCutHz = 20000.f;
            p.lowCutHz = 10.f; p.early = 0.f; p.preSec = 0.f; p.sizeM = 25.f;
            const auto o = renderReverb (sr, p, rt * 1.1, [] (int i) { return i == 0 ? 1.f : 0.f; });
            const double t0 = rt * 0.25, t1 = rt * 0.75, w = rt * 0.15;
            const double drop = db (power (o.l, sr, t0, t0 + w)) - db (power (o.l, sr, t1, t1 + w));
            const double measured = 60.0 * (t1 - t0) / drop;
            std::snprintf (name, sizeof name, "RT60 algo %d @ %.0f Hz (s)", algo, sr);
            check (std::abs (measured / rt - 1.0) < 0.2, name, measured, rt);
        }

    for (int algo = 0; algo < 5; ++algo)      // steady noise: wet level close to the input level, decorrelated sides
    {
        ReverbParams p; p.algo = algo; p.early = 0.f;
        // Band-limited noise: white noise at 96 kHz lies mostly above the reverb's high cut.
        Rng rng (77); OnePole f1, f2; f1.setCutoff (4000.f, (float) sr); f2.setCutoff (4000.f, (float) sr);
        std::vector<float> input;
        const auto o = renderReverb (sr, p, 4.0, [&] (int) { input.push_back (f2.lp (f1.lp (rng.nextBi() * 0.5f))); return input.back(); });
        const double lvl = db (power (o.l, sr, 2.0, 4.0)) - db (power (input, sr, 2.0, 4.0));
        std::snprintf (name, sizeof name, "wet level vs input, algo %d @ %.0f Hz (dB)", algo, sr);
        check (lvl > -9.0 && lvl < 3.0, name, lvl, 0.0);
        double lr = 0, ll = 0, rr = 0;
        for (size_t i = (size_t) (2 * sr); i < o.l.size(); ++i) { lr += o.l[i] * o.r[i]; ll += o.l[i] * o.l[i]; rr += o.r[i] * o.r[i]; }
        const double corr = lr / std::sqrt (ll * rr);
        std::snprintf (name, sizeof name, "L/R correlation, algo %d @ %.0f Hz", algo, sr);
        check (std::abs (corr) < 0.3, name, corr, 0.0);
    }
}

static void testReverbStress (double sr)
{
    // Extreme settings that also change constantly: must stay finite and bounded, then die away.
    ReverbEngine e; e.prepare (sr);
    Rng rng (5);
    float x[kChunk], a[kChunk], b[kChunk], c[kChunk], d[kChunk];
    double peak = 0; bool finite = true;
    const int blocks = (int) (sr * 6.0 / kChunk);
    ReverbParams p;
    for (int k = 0; k < blocks; ++k)
    {
        if (k % 150 == 0)
        {
            p.algo = (int) (rng.nextInt() % 5); p.sizeM = 4.f + 76.f * rng.next01(); p.decaySec = 30.f; p.bassMult = 3.f;
            p.attackSec = rng.next01() * 2.f; p.preSec = rng.next01(); p.diffusion = 1.f; p.modDepth = 1.f; p.modHz = 14.f; p.early = 1.f; p.width = 1.5f;
        }
        for (float& v : x) v = k < blocks / 2 ? rng.nextBi() : 0.f;
        e.setParams (p); e.process (x, x, a, b, c, d, kChunk);
        for (int i = 0; i < kChunk; ++i) { const double v = std::abs (a[i] + c[i]); finite = finite && std::isfinite (v); peak = std::max (peak, v); }
    }
    check (finite && peak < 16.0, "stress: finite and bounded (peak)", peak, 0.0);
}

static void testDoppler (double sr)
{
    char name[96];
    for (int shape = 0; shape < 3; ++shape)
        for (int rev = 0; rev < 2; ++rev)
        {
            DopplerEngine e; e.prepare (sr);
            DopplerParams p; p.shape = shape; p.reverse = rev; p.depthSt = 2.f; p.cycleSec = 1.0; p.motion = 0; p.distance = 0.f; p.mix = 1.f;
            double last = -1, lo = 1e9, hi = 0, sum[2] = {}, num[2] = {}; float prev = 0;
            for (int s = 0; s < (int) (sr * 3); s += kChunk)
            {
                float l[kChunk], r[kChunk];
                for (int i = 0; i < kChunk; ++i) l[i] = r[i] = (float) std::sin (2.0 * 3.14159265358979 * 1000.0 * (s + i) / sr);
                e.setParams (p); e.process (l, r, kChunk, -1.0);
                for (int i = 0; i < kChunk; ++i)
                {
                    if (prev < 0 && l[i] >= 0)
                    {
                        const double at = s + i - l[i] / (double) (l[i] - prev);
                        if (last > sr)
                        {
                            const double f = sr / (at - last), ph = at / sr - std::floor (at / sr);
                            lo = std::min (lo, f); hi = std::max (hi, f);
                            if (ph > 0.1 && ph < 0.4) { sum[0] += f; num[0] += 1; }
                            if (ph > 0.6 && ph < 0.9) { sum[1] += f; num[1] += 1; }
                        }
                        last = at;
                    }
                    prev = l[i];
                }
            }
            const double down = 12.0 * std::log2 (lo / 1000.0), up = 12.0 * std::log2 (hi / 1000.0);
            std::snprintf (name, sizeof name, "Doppler shape %d rev %d: lowest pitch (st)", shape, rev);
            check (std::abs (down + 2.0) < 0.2, name, down, -2.0);
            std::snprintf (name, sizeof name, "Doppler shape %d rev %d: highest pitch (st)", shape, rev);
            check (std::abs (up - 1.79) < 0.2, name, up, 1.79);
            if (shape == 0)
            {
                // fly-by: pitch falls through the cycle; reversed, it rises
                const double change = 12.0 * std::log2 ((sum[1] / num[1]) / (sum[0] / num[0]));
                std::snprintf (name, sizeof name, "Fly-by rev %d: pitch change over the cycle (st)", rev);
                check (rev ? change > 1.5 : change < -1.5, name, change, rev ? 3.4 : -3.4);
            }
        }

    // Host relocation: no clicks (a 200 Hz sine may not step faster than ~2x its own slope).
    for (int rev : { 0, 2 })
    {
        DopplerEngine e; e.prepare (sr);
        DopplerParams p; p.cycleSec = 2.0; p.depthSt = 4.f; p.reverse = rev; p.motion = 0;
        double maxStep = 0; float prev = 0;
        for (int s = 0, k = 0; s < (int) (sr * 6); s += kChunk, ++k)
        {
            float l[kChunk], r[kChunk];
            for (int i = 0; i < kChunk; ++i) l[i] = r[i] = (float) std::sin (2.0 * 3.14159265358979 * 200.0 * (s + i) / sr);
            const double jump = s > (int) (sr * 3) ? 0.37 : 0.0;
            e.setParams (p); e.process (l, r, kChunk, s / sr / 2.0 + jump);
            for (int i = 0; i < kChunk; ++i) { if (s > (int) (sr * 0.1)) maxStep = std::max (maxStep, (double) std::abs (l[i] - prev)); prev = l[i]; }
        }
        const double slope = 2.0 * 3.14159265358979 * 200.0 / sr;
        std::snprintf (name, sizeof name, "transport jump, reverse %d: step / sine slope", rev);
        check (maxStep < 2.6 * slope, name, maxStep / slope, 1.4);
    }

    // Stage off: the wet signal passes bit-exact.
    DopplerEngine e; e.prepare (sr);
    DopplerParams p; p.on = false;
    float l[kChunk], r[kChunk]; double diff = 0; Rng rng (9);
    for (int k = 0; k < 200; ++k)
    {
        float in[kChunk];
        for (int i = 0; i < kChunk; ++i) in[i] = l[i] = r[i] = rng.nextBi();
        e.setParams (p); e.process (l, r, kChunk, -1.0);
        for (int i = 0; i < kChunk; ++i) diff = std::max (diff, (double) std::abs (l[i] - in[i]));
    }
    check (diff == 0.0, "Doppel off: wet untouched (max error)", diff, 0.0);
}

static void testOutput (double sr)
{
    OutputStage o; o.prepare (sr);
    OutputParams p; p.boostDb = 12.f; p.mix = 0.5f; p.ceilingDb = -1.f;
    Rng rng (3); double peak = 0;
    float a[kChunk], b[kChunk], l[kChunk], r[kChunk];
    for (int k = 0; k < 2000; ++k)
    {
        for (int i = 0; i < kChunk; ++i) { a[i] = rng.nextBi(); b[i] = rng.nextBi(); }
        o.setParams (p); o.process (a, a, b, b, l, r, kChunk);
        for (int i = 0; i < kChunk; ++i) peak = std::max (peak, (double) std::abs (l[i]));
    }
    check (peak <= dbToGain (-1.f) + 1e-5, "limiter holds a -1 dBFS ceiling (peak)", peak, dbToGain (-1.f));

    OutputStage dry; dry.prepare (sr);
    OutputParams q; q.mix = 0.f; q.limiter = false; double err = 0;
    for (int k = 0; k < 100; ++k)
    {
        for (int i = 0; i < kChunk; ++i) { a[i] = rng.nextBi(); b[i] = rng.nextBi(); }
        dry.setParams (q); dry.process (a, a, b, b, l, r, kChunk);
        for (int i = 0; i < kChunk; ++i) err = std::max (err, (double) std::abs (l[i] - a[i]));
    }
    check (err == 0.0, "0 % wet is bit-exact dry (max error)", err, 0.0);
}

int main()
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);
    testTiming();
    for (double sr : { 44100.0, 48000.0, 96000.0 })
    {
        testReverb (sr);
        testReverbStress (sr);
        testDoppler (sr);
        testOutput (sr);
    }
    std::printf ("%s (%d failures)\n", failures == 0 ? "ALL DSP TESTS PASSED" : "DSP TESTS FAILED", failures);
    return failures == 0 ? 0 : 1;
}
