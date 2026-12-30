// ch_dsp.h - small DSP building blocks for Chrome Horizon.
//
// SPDX-License-Identifier: MIT
//
// Everything here is realtime-safe (no allocation) and header-only.

#ifndef CH_DSP_H
#define CH_DSP_H

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ch {

constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf(float x, float a, float b) { return x < a ? a : (x > b ? b : x); }
inline float dbToGain(float db) { return std::pow(10.0f, db * 0.05f); }
inline float noteHz(float note) { return 440.0f * std::exp2((note - 69.0f) / 12.0f); }
inline float centsRatio(float c) { return std::exp2(c / 1200.0f); }

// Fast tanh-like soft clipper (Pade), accurate enough for saturation.
inline float softclip(float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// ---------------------------------------------------------------- sine table
struct SineTable
{
    static constexpr int N = 2048;
    float t[N + 1];
    SineTable() { for (int i = 0; i <= N; ++i) t[i] = std::sin(kTwoPi * (float)i / (float)N); }
    // phase in cycles, any value (wrapped)
    inline float operator()(float ph) const
    {
        ph -= std::floor(ph);
        const float x = ph * (float)N;
        const int i = (int)x;
        const float f = x - (float)i;
        return t[i] + (t[i + 1] - t[i]) * f;
    }
};
inline const SineTable& sineTable() { static const SineTable s; return s; }
inline float fsin(float cycles) { return sineTable()(cycles); }

// ---------------------------------------------------------------- polyBLEP
inline float blep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
inline float sawBlep(float ph, float dt) { return 2.0f * ph - 1.0f - blep(ph, dt); }
inline float pulseBlep(float ph, float dt, float pw)
{
    float v = ph < pw ? 1.0f : -1.0f;
    v += blep(ph, dt);
    float p2 = ph + 1.0f - pw; p2 -= std::floor(p2);
    v -= blep(p2, dt);
    return v;
}
inline float wrap1(float p) { return p - std::floor(p); }

// ---------------------------------------------------------------- noise
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float white() { return (float)(int32_t)next() * (1.0f / 2147483648.0f); }
    inline float uni() { return (float)(next() >> 8) * (1.0f / 16777216.0f); }
};

// Coloured noise: 0 White, 1 Pink, 2 Brown, 3 Blue, 4 Violet
struct ColourNoise
{
    Rng r;
    float b0 = 0, b1 = 0, b2 = 0, brown = 0, prevW = 0, prevB = 0;
    inline float next(int type)
    {
        const float w = r.white();
        switch (type)
        {
            case 1: { b0 = 0.99765f * b0 + w * 0.0990460f; b1 = 0.96300f * b1 + w * 0.2965164f; b2 = 0.57000f * b2 + w * 1.0526913f;
                      return (b0 + b1 + b2 + w * 0.1848f) * 0.25f; }
            case 2: { brown = (brown + 0.02f * w) * 0.998f; return brown * 3.5f; }
            case 3: { const float v = (w - prevW) * 0.7f; prevW = w; return v; }
            case 4: { const float bl = w - prevW; prevW = w; const float v = (bl - prevB) * 0.45f; prevB = bl; return v; }
            default: return w;
        }
    }
};

// ---------------------------------------------------------------- one-pole
struct OnePole
{
    float a = 1.0f, z = 0.0f;
    void setHz(float hz, float sr) { a = 1.0f - std::exp(-kTwoPi * clampf(hz, 1.0f, sr * 0.49f) / sr); }
    inline float lp(float x) { z += a * (x - z); return z; }
    inline float hp(float x) { z += a * (x - z); return x - z; }
    void reset() { z = 0.0f; }
};

// ---------------------------------------------------------------- TPT state variable filter
struct SVF
{
    float g = 0.1f, k = 1.4f, a1 = 0, a2 = 0, a3 = 0;
    float ic1 = 0, ic2 = 0;
    float lp = 0, bp = 0, hp = 0;
    void set(float hz, float q, float sr)
    {
        hz = clampf(hz, 10.0f, sr * 0.45f);
        g = std::tan(kPi * hz / sr);
        k = 1.0f / std::max(0.05f, q);
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    inline void tick(float x)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1; hp = x - k * v1 - v2;
        if (!(std::fabs(ic1) < 1e6f)) { ic1 = ic2 = 0; }
    }
    void reset() { ic1 = ic2 = lp = bp = hp = 0; }
};

// ---------------------------------------------------------------- RBJ biquad (for EQ / shelves)
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    inline float tick(float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    void reset() { z1 = z2 = 0; }
    void lowpass(float hz, float q, float sr)  { calc(0, hz, q, 0, sr); }
    void highpass(float hz, float q, float sr) { calc(1, hz, q, 0, sr); }
    void calc(int type, float hz, float q, float gainDb, float sr)
    {
        hz = clampf(hz, 10.0f, sr * 0.45f);
        const float w = kTwoPi * hz / sr, cw = std::cos(w), sw = std::sin(w), al = sw / (2.0f * q);
        const float A = std::pow(10.0f, gainDb / 40.0f);
        float B0, B1, B2, A0, A1, A2;
        switch (type)
        {
            case 0: B0 = (1 - cw) / 2; B1 = 1 - cw; B2 = (1 - cw) / 2; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; break;
            case 1: B0 = (1 + cw) / 2; B1 = -(1 + cw); B2 = (1 + cw) / 2; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; break;
            case 2: { const float s = 2 * std::sqrt(A) * al;   // high shelf
                B0 = A * ((A + 1) + (A - 1) * cw + s); B1 = -2 * A * ((A - 1) + (A + 1) * cw); B2 = A * ((A + 1) + (A - 1) * cw - s);
                A0 = (A + 1) - (A - 1) * cw + s; A1 = 2 * ((A - 1) - (A + 1) * cw); A2 = (A + 1) - (A - 1) * cw - s; } break;
            default: { const float s = 2 * std::sqrt(A) * al;  // low shelf
                B0 = A * ((A + 1) - (A - 1) * cw + s); B1 = 2 * A * ((A - 1) - (A + 1) * cw); B2 = A * ((A + 1) - (A - 1) * cw - s);
                A0 = (A + 1) + (A - 1) * cw + s; A1 = -2 * ((A - 1) + (A + 1) * cw); A2 = (A + 1) + (A - 1) * cw - s; } break;
        }
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
};

// ---------------------------------------------------------------- ADSR with Lethal-style curve shapes
// Shapes run -1..+1: negative = fast start (exponential-like), positive = slow start, 0 = linear.
struct Env
{
    enum Stage { Idle, Attack, Decay, Sustain, Release };
    Stage stage = Idle;
    float level = 0, x = 0, start = 0;
    float aInc = 1, dInc = 1, rInc = 1, sus = 1, aSh = 0, dSh = 0, rSh = 0;

    static float curve(float x, float s)
    {
        if (s > 0.01f) { const float k = 1.0f + s * 4.0f; return std::pow(x, k); }
        if (s < -0.01f) { const float k = 1.0f - s * 4.0f; return 1.0f - std::pow(1.0f - x, k); }
        return x;
    }
    // times in seconds; rate = control-rate ticks per second
    void set(float a, float d, float s, float r, float as, float ds, float rs, float rate)
    {
        aInc = 1.0f / std::max(1.0f, a * rate); dInc = 1.0f / std::max(1.0f, d * rate); rInc = 1.0f / std::max(1.0f, r * rate);
        sus = clampf(s, 0.0f, 1.0f); aSh = as; dSh = ds; rSh = rs;
    }
    void gate(bool on)
    {
        if (on) { stage = Attack; x = 0; start = level; }
        else if (stage != Idle) { stage = Release; x = 0; start = level; }
    }
    void kill() { stage = Idle; level = 0; }
    bool active() const { return stage != Idle; }
    inline float tick(int n = 1)
    {
        const float fn = (float)n;
        switch (stage)
        {
            case Attack:  x += aInc * fn; if (x >= 1) { x = 0; level = 1; stage = Decay; start = 1; break; }
                          level = start + (1.0f - start) * curve(x, aSh); break;
            case Decay:   x += dInc * fn; if (x >= 1) { level = sus; stage = Sustain; break; }
                          level = 1.0f - (1.0f - sus) * curve(x, dSh); break;
            case Sustain: level = sus; break;
            case Release: x += rInc * fn; if (x >= 1) { level = 0; stage = Idle; break; }
                          level = start * (1.0f - curve(x, rSh)); break;
            default: level = 0; break;
        }
        return level;
    }
};

// ---------------------------------------------------------------- tempo divisions
// Shared list for arp / gate / LFO sync / delay. Values in beats (quarter notes).
inline const char* const* divisionNames()
{
    static const char* n[] = { "1/1", "1/2", "1/2.", "1/2T", "1/4", "1/4.", "1/4T", "1/8", "1/8.", "1/8T",
                               "1/16", "1/16.", "1/16T", "1/32", "1/32.", "1/32T", "1/64", "2/1", "4/1" };
    return n;
}
constexpr int kNumDivisions = 19;
inline double divisionBeats(int i)
{
    static const double b[] = { 4.0, 2.0, 3.0, 4.0 / 3.0, 1.0, 1.5, 2.0 / 3.0, 0.5, 0.75, 1.0 / 3.0,
                                0.25, 0.375, 1.0 / 6.0, 0.125, 0.1875, 1.0 / 12.0, 0.0625, 8.0, 16.0 };
    return b[std::max(0, std::min(kNumDivisions - 1, i))];
}

} // namespace ch

#endif
