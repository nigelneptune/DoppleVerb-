#pragma once
#include "DspCore.h"

// ============================================================================
//  The Doppel stage: a cyclic Doppler mover for the WET signal only.
//
//  A moving read head on a delay line gives true Doppler: pitch ratio = 1 - dD/dt.
//  Depth is the peak downward shift in semitones; the upward peak is a little
//  smaller, as it is for a real source moving past at constant speed.
//
//  Reverse modes:
//    Sweep - the pitch motion runs backwards (low -> high) and the L/R path flips.
//    Audio - as Sweep, and the wet signal itself is played backwards in
//            cycle-long overlapping windows.
// ============================================================================
namespace Doppel::dsp
{
struct DopplerParams
{
    bool  on = true;
    float depthSt = 1.5f;
    double cycleSec = 2.0;
    int   shape = 0;              // 0 Fly-By, 1 Sine, 2 Siren
    int   motion = 1;             // 0 Centre, 1 L>R, 2 R>L, 3 Ping-Pong, 4 Orbit
    float width = 0.8f, distance = 0.4f, mix = 1.f;
    int   reverse = 0;            // 0 Off, 1 Sweep, 2 Audio
};

class DopplerEngine
{
public:
    static constexpr float kMaxSweepSec = 2.0f, kMaxGrainSec = 2.0f, kBufferSec = 5.2f;

    void prepare (double sampleRate)
    {
        fs = (float) sampleRate;
        for (auto& l : line) l.prepare ((int) (kBufferSec * fs));
        glide = 1.f - std::exp (-1.f / (0.003f * fs));
        fadeStep = 1.f / (0.025f * fs);
        for (auto* s : { &wetAmt, &revAmt, &widthS, &distS }) s->setTime (25.f, fs);
        sweep.setTime (150.f, fs); panS.setTime (15.f, fs); nearS.setTime (10.f, fs);
        started = false; phase = 0.0;
        reset();
    }

    void reset() noexcept
    {
        for (auto& l : line) l.clear();
        for (auto& f : air) f.reset();
        head = oldHead = kBase; fade = 1.f; grainPhase = 0.f; grainD[0] = grainD[1] = kBase;
    }

    void setParams (const DopplerParams& q) noexcept
    {
        p = q;
        p.cycleSec = std::clamp (p.cycleSec, 0.02, 120.0);
        wetAmt.target = p.on ? std::clamp (p.mix, 0.f, 1.f) : 0.f;
        revAmt.target = p.reverse == 2 ? 1.f : 0.f;
        widthS.target = p.width; distS.target = p.distance;

        static constexpr float slope[] = { 2.4850f, kPi, 2.0f };        // peak |ds/dphase| of each shape
        const float dev = 1.f - std::pow (2.f, -std::clamp (p.depthSt, 0.f, 12.f) / 12.f);
        sweep.target = std::min (dev * (float) p.cycleSec / slope[std::clamp (p.shape, 0, 2)], kMaxSweepSec) * fs;
        if (! started)
        {
            for (auto* s : { &wetAmt, &revAmt, &widthS, &distS, &sweep }) s->snap (s->target);
            started = true;
        }
    }

    /** In-place. hostCycles >= 0 locks the phase to the host timeline, otherwise it free-runs. */
    void process (float* L, float* R, int n, double hostCycles) noexcept
    {
        const double inc = 1.0 / (p.cycleSec * (double) fs);
        if (hostCycles >= 0.0) phase = hostCycles - std::floor (hostCycles);

        const float grainLen = std::clamp ((float) p.cycleSec, 0.08f, kMaxGrainSec) * fs;
        const bool rev = p.reverse != 0;

        for (int i = 0; i < n; ++i)
        {
            line[0].push (L[i]); line[1].push (R[i]);

            // ---- trajectory ----------------------------------------------------------
            const float ph = (float) phase;
            phase += inc; if (phase >= 1.0) phase -= std::floor (phase);
            const float s = distanceAt (ph);                                // 0 = closest, 1 = furthest
            const double target = kBase + (double) sweep.next() * (double) (rev ? 1.f - s : s);
            nearS.target = s;
            const float sl = nearS.next();                                  // level / air never step on a jump

            const double prev = head;
            bool jumped = false;
            const double err = target - head;
            if (std::abs (err) > 0.020 * fs && fade >= 1.f)                // transport jump, big edit
            { oldHead = head; head = target; fade = 0.f; jumped = true; }
            else
                head += std::clamp ((double) glide * err, -0.75, 0.75);
            ratio = jumped ? ratio : (float) (1.0 - (head - prev));

            // ---- stereo path -----------------------------------------------------------
            panS.target = panAt (rev ? 1.f - ph : ph);
            const float pan = panS.next() * widthS.next();
            const float dist = distS.next();
            const float amt = wetAmt.next();
            if (amt < 1.0e-4f && wetAmt.target <= 0.f) continue;             // stage off: wet passes untouched

            float y0 = line[0].read (head), y1 = line[1].read (head);
            if (fade < 1.f)
            {
                y0 = y0 * fade + line[0].read (oldHead) * (1.f - fade);
                y1 = y1 * fade + line[1].read (oldHead) * (1.f - fade);
                fade = std::min (1.f, fade + fadeStep);
            }

            // ---- backwards playback: two windows, half a grain apart ----------------------
            const float ra = revAmt.next();
            grainPhase += 1.f / grainLen;
            if (grainPhase >= 1.f) { grainPhase -= 1.f; grainD[0] = kBase; }
            float p2 = grainPhase + 0.5f; if (p2 >= 1.f) p2 -= 1.f;
            if (p2 < lastP2) grainD[1] = kBase;
            lastP2 = p2;
            const float adv = 1.f + std::clamp (ratio, 0.5f, 1.5f);
            grainD[0] += adv; grainD[1] += adv;
            if (ra > 1.0e-4f)
            {
                const float w0 = std::sin (kPi * grainPhase), w = w0 * w0;
                const float g0 = line[0].read (grainD[0]) * w + line[0].read (grainD[1]) * (1.f - w);
                const float g1 = line[1].read (grainD[0]) * w + line[1].read (grainD[1]) * (1.f - w);
                y0 += ra * (g0 - y0); y1 += ra * (g1 - y1);
            }

            // ---- distance: level and air absorption ------------------------------------------
            if ((i & 15) == 0)
            {
                const float hz = 19000.f * std::exp (-1.7f * dist * sl);
                air[0].setCutoff (hz, fs); air[1].setCutoff (hz, fs);
            }
            const float f0 = air[0].lp (y0), f1 = air[1].lp (y1);
            const float airMix = std::min (1.f, dist * 4.f);                // exactly transparent at 0 %
            const float att = 1.f / (1.f + 2.5f * dist * sl);
            y0 = (y0 + (f0 - y0) * airMix) * att;
            y1 = (y1 + (f1 - y1) * airMix) * att;

            // equal-power balance: unity in the centre
            const float th = (std::clamp (pan, -1.f, 1.f) + 1.f) * 0.25f * kPi;
            y0 *= 1.41421356f * std::cos (th);
            y1 *= 1.41421356f * std::sin (th);

            const float a = amt * 0.5f * kPi, dryG = std::cos (a), wetG = std::sin (a);
            L[i] = L[i] * dryG + y0 * wetG;
            R[i] = R[i] * dryG + y1 * wetG;
            livePan = pan; liveDist = s;
        }
    }

    float getPan() const noexcept      { return livePan; }
    float getDistance() const noexcept { return liveDist; }
    float getPitchSt() const noexcept  { return 12.f * std::log2 (std::clamp (ratio, 0.1f, 4.f)); }
    float getPhase() const noexcept    { return (float) phase; }

private:
    static constexpr double kBase = 4.0;

    float distanceAt (float ph) const noexcept
    {
        const float u = 2.f * ph - 1.f;
        switch (p.shape)
        {
            case 1:  return 0.5f + 0.5f * std::cos (kTwoPi * ph);
            case 2:  return std::abs (u);
            default: return (std::sqrt (16.f * u * u + 1.f) - 1.f) * (1.f / 3.1231056f);
        }
    }

    float panAt (float ph) const noexcept
    {
        switch (p.motion)
        {
            case 1:  return 2.f * ph - 1.f;
            case 2:  return 1.f - 2.f * ph;
            case 3:  return 1.f - 4.f * std::abs (ph - 0.5f);
            case 4:  return std::sin (kTwoPi * ph);
            default: return 0.f;
        }
    }

    float fs = 48000.f;
    DopplerParams p;
    std::array<DelayLine, 2> line;
    std::array<OnePole, 2> air;
    double phase = 0.0;
    double head = kBase, oldHead = kBase, grainD[2] = { kBase, kBase };
    float fade = 1.f, fadeStep = 0.001f, glide = 0.01f, ratio = 1.f;
    float grainPhase = 0.f, lastP2 = 0.f;
    Smooth wetAmt, revAmt, widthS, distS, sweep, panS, nearS;
    float livePan = 0.f, liveDist = 0.f;
    bool started = false;
};
} // namespace Doppel::dsp
