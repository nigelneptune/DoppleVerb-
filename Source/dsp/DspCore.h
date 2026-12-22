#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

// Small building blocks shared by the DoppelVerb engines. No JUCE dependency, no
// allocation outside prepare().
namespace Doppel::dsp
{
inline constexpr float  kPi    = 3.14159265358979f;
inline constexpr float  kTwoPi = 6.28318530717959f;
inline constexpr int    kChunk = 32;              // control-rate granularity (samples)

inline float dbToGain (float db) noexcept { return std::pow (10.f, db * 0.05f); }
inline bool  isSane (float x) noexcept    { return std::isfinite (x) && std::abs (x) < 1.0e4f; }

/** One-pole parameter smoother. */
struct Smooth
{
    float cur = 0.f, target = 0.f, coef = 1.f;
    void setTime (float ms, float fs) noexcept { coef = 1.f - std::exp (-1.f / std::max (1.f, ms * 0.001f * fs)); }
    void snap (float v) noexcept               { cur = target = v; }
    float next() noexcept                      { cur += coef * (target - cur); return cur; }
};

/** Deterministic PRNG, so every instance sounds the same and renders are repeatable. */
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    explicit Rng (uint32_t seed = 0x9E3779B9u) : s (seed ? seed : 1u) {}
    uint32_t nextInt() noexcept { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float next01() noexcept     { return (float) (nextInt() >> 8) / 16777216.f; }
    float nextBi() noexcept     { return next01() * 2.f - 1.f; }
};

struct OnePole
{
    float z = 0.f, a = 1.f;
    void setCutoff (float hz, float fs) noexcept { a = 1.f - std::exp (-kTwoPi * std::clamp (hz, 1.f, fs * 0.49f) / fs); }
    float lp (float x) noexcept { z += a * (x - z); return z; }
    float hp (float x) noexcept { return x - lp (x); }
    void reset() noexcept { z = 0.f; }
};

/** Power-of-two circular buffer. "delay" counts back from the most recently pushed sample. */
class DelayLine
{
public:
    void prepare (int maxDelaySamples)
    {
        int size = 16;
        while (size < maxDelaySamples + 8) size <<= 1;
        buf.assign ((size_t) size, 0.f);
        mask = size - 1; w = 0; maxDelay = (float) maxDelaySamples;
    }
    void clear() noexcept { std::fill (buf.begin(), buf.end(), 0.f); }
    void push (float x) noexcept { w = (w + 1) & mask; buf[(size_t) w] = x; }
    float readInt (int d) const noexcept { return buf[(size_t) ((w - d) & mask)]; }

    float readLinear (float d) const noexcept
    {
        d = std::clamp (d, 0.f, maxDelay);
        const int i = (int) d; const float f = d - (float) i;
        const float a = readInt (i), b = readInt (i + 1);
        return a + f * (b - a);
    }

    /** 4-point Lagrange (same interpolator as SynchroDoppler 5050). Needs d >= 1.
        Takes a double: a float can't resolve fractions of a sample at multi-second delays. */
    float read (double d) const noexcept
    {
        d = std::clamp (d, 1.0, (double) maxDelay);
        const int i = (int) d; const float t = (float) (d - (double) i);
        const float ym = readInt (i - 1), y0 = readInt (i), y1 = readInt (i + 1), y2 = readInt (i + 2);
        const float tm1 = t - 1.f, tm2 = t - 2.f, tp1 = t + 1.f;
        return -t * tm1 * tm2 * (1.f / 6.f) * ym + tp1 * tm1 * tm2 * 0.5f * y0
               - tp1 * t * tm2 * 0.5f * y1 + tp1 * t * tm1 * (1.f / 6.f) * y2;
    }
    float getMaxDelay() const noexcept { return maxDelay; }

private:
    std::vector<float> buf;
    int mask = 0, w = 0;
    float maxDelay = 1.f;
};

/** Schroeder all-pass, integer length. */
class Allpass
{
public:
    void prepare (int maxLen) { line.prepare (maxLen + 1); maxLength = maxLen; }
    void clear() noexcept     { line.clear(); }
    void setLength (int n) noexcept { len = std::clamp (n, 1, maxLength); }
    int  length() const noexcept    { return len; }
    float process (float x, float g) noexcept
    {
        const float d = line.readInt (len - 1);
        const float v = x - g * d;
        line.push (v);
        return d + g * v;
    }
private:
    DelayLine line;
    int len = 1, maxLength = 1;
};

/** Stereo delay whose time changes by crossfading, so it never clicks or pitch-bends. */
class FadeDelay
{
public:
    void prepare (int maxSamples, float fs)
    {
        for (auto& l : lines) l.prepare (maxSamples + 1);
        limit = maxSamples; step = 1.f / (0.030f * fs); fade = 1.f; cur = old = 0;
        first = true;
    }
    void clear() noexcept { for (auto& l : lines) l.clear(); fade = 1.f; }
    void setDelay (int samples) noexcept
    {
        samples = std::clamp (samples, 0, limit);
        if (first) { cur = old = samples; first = false; return; }
        if (fade >= 1.f && samples != cur) { old = cur; cur = samples; fade = 0.f; }
    }
    void process (float& l, float& r) noexcept
    {
        lines[0].push (l); lines[1].push (r);
        l = lines[0].readInt (cur); r = lines[1].readInt (cur);
        if (fade < 1.f)
        {
            const float f = fade;
            l = l * f + lines[0].readInt (old) * (1.f - f);
            r = r * f + lines[1].readInt (old) * (1.f - f);
            fade = std::min (1.f, fade + step);
        }
    }
private:
    std::array<DelayLine, 2> lines;
    int cur = 0, old = 0, limit = 0;
    float fade = 1.f, step = 0.001f;
    bool first = true;
};
} // namespace Doppel::dsp
