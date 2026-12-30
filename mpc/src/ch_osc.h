// ch_osc.h - Chrome Horizon's built-in sound models.
//
// SPDX-License-Identifier: MIT
//
// Lethal plays recorded samples; Chrome Horizon plays these synthesised models instead.
// Every model has one SHAPE control (0..1) that morphs its timbre, and the decaying models
// (bells, keys, piano, mallets, plucks, drums) carry their own natural decay, scaled by RING,
// because Lethal presets often hold sustain at 100% and let the sample itself die away.
//
// An Osc renders blocks of up to kBlock samples with constant pitch (control rate).

#ifndef CH_OSC_H
#define CH_OSC_H

#include "ch_dsp.h"

namespace ch {

enum Model {
    M_SUPERSAW, M_SAW, M_SQUARE, M_CHIP_PULSE, M_CHIP_TRI, M_SID, M_SINE, M_TRIANGLE,
    M_FM_BELL, M_FM_KEYS, M_FM_BASS, M_PLUCK, M_ORGAN, M_STRINGS, M_CHOIR, M_BRASS,
    M_REESE, M_SUB, M_PIANO, M_MALLET, M_HOOVER, M_DIGITAL, M_NOISE, M_GUITAR, M_FLUTE,
    M_KICK, M_SNARE, M_CLAP, M_HAT, M_CYMBAL, M_DRUMKIT, M_COUNT };

inline const char* const* modelNames()
{
    static const char* n[M_COUNT] = { "Supersaw", "Saw", "Square", "Chip Pulse", "Chip Tri", "SID", "Sine", "Triangle",
        "FM Bell", "FM Keys", "FM Bass", "Pluck", "Organ", "Strings", "Choir", "Brass",
        "Reese", "Sub", "Piano", "Mallet", "Hoover", "Digital", "Noise", "Guitar", "Flute",
        "Kick", "Snare", "Clap", "Hi-Hat", "Cymbal", "Drum Kit" };
    return n;
}
inline bool modelIsDrum(int m) { return m >= M_KICK; }
inline bool modelUsesKS(int m) { return m == M_PLUCK || m == M_GUITAR; }

constexpr int kBlock = 16;
constexpr int kKSLen = 4096;

struct OscParams
{
    int model = M_SAW;
    float shape = 0.5f;   // 0..1
    float ring = 1.0f;    // natural decay multiplier
    float sr = 44100.0f;
    int note = 60;
    float vel = 1.0f;
    int ssVoices = 7;     // supersaw voices
};

struct Osc
{
    float ph = 0, ph2 = 0, ph3 = 0, sub[7] = {};
    float fb = 0, t = 0, z = 0, z2 = 0, dc = 0;
    int frames = 0, drum = 0;
    float drumVar = 1.0f;
    SVF f1, f2, f3;
    Rng rng;
    float* ks = nullptr;
    int ksW = 0;
    float ksPrev = 0;

    void start(const OscParams& p, float hz, float startPhase, uint32_t seed)
    {
        rng.s = seed * 2654435761u + 12345u;
        ph = startPhase; ph2 = wrap1(startPhase * 1.7f); ph3 = wrap1(startPhase * 2.3f);
        for (int i = 0; i < 7; ++i) sub[i] = rng.uni();
        fb = 0; t = 0; z = z2 = dc = 0; frames = 0;
        f1.reset(); f2.reset(); f3.reset();
        if (modelUsesKS(p.model) && ks != nullptr) ksExcite(p, hz);
        // drum kit: which drum the key plays
        const int nc = ((p.note % 12) + 12) % 12;
        static const int kit[12] = { M_KICK, 100, M_SNARE, M_CLAP, M_SNARE, 101, M_HAT, 101, M_HAT, 101, M_HAT, 101 };
        drum = p.model == M_DRUMKIT ? kit[nc] : p.model;
        // per-key variation (tuning / colour) for the drum models
        drumVar = std::exp2((float)(p.note - 60) / 24.0f);
        if (p.model == M_DRUMKIT)
        {
            const int oct = (p.note / 12) - 5;
            drumVar = std::exp2((float)oct * 0.25f);
            if (nc == 5) drumVar *= 0.8f; else if (nc == 7) drumVar *= 1.0f; else if (nc == 9) drumVar *= 1.25f; else if (nc == 11) drumVar *= 1.55f;
            if (nc == 4) drumVar *= 1.2f;
            hatOpen = (nc == 10) ? 1 : (nc == 8 ? -1 : 0);
        }
        else hatOpen = 0;
    }
    int hatOpen = 0;

    void ksExcite(const OscParams& p, float hz)
    {
        const int len = std::max(2, std::min(kKSLen - 2, (int)(p.sr / std::max(hz, 12.0f))));
        OnePole lp; lp.setHz(800.0f + p.shape * p.shape * 14000.0f + p.vel * 3000.0f, p.sr);
        for (int i = 0; i < kKSLen; ++i) ks[i] = 0.0f;
        float mean = 0;
        const int pick = p.model == M_GUITAR ? std::max(1, (int)((float)len * (0.08f + 0.25f * (1.0f - p.shape)))) : 0;
        for (int i = 0; i < len; ++i) { const float v = lp.lp(rng.white()); ks[i] = v; mean += v; }
        mean /= (float)len;
        for (int i = 0; i < len; ++i) ks[i] -= mean;
        if (pick > 0) for (int i = len - 1; i >= pick; --i) ks[i] -= ks[i - pick];   // pick-position comb
        ksW = len; ksPrev = 0;
    }

    // Exponential decay helpers evaluated at block start/end, linearly interpolated in between.
    static inline float ex(float t, float tau) { return std::exp(-t / std::max(1e-4f, tau)); }

    void render(const OscParams& p, float hz, float* out, int n)
    {
        const float sr = p.sr;
        const float dt = clampf(hz / sr, 0.0f, 0.45f);
        const float s = clampf(p.shape, 0.0f, 1.0f);
        const float isr = 1.0f / sr;
        const float t0 = t, t1 = t + (float)n * isr;
        const float fn = 1.0f / (float)n;
        // pitch-dependent decay scaling: higher notes die faster
        const float keyDecay = std::exp2(-(float)(p.note - 60) / 30.0f);
        const SineTable& S = sineTable();
        switch (p.model)
        {
            case M_SUPERSAW:
            {
                const int nv = std::max(2, std::min(7, p.ssVoices));
                static const float off[7] = { 0.0f, -0.11f, 0.11f, -0.06f, 0.06f, -0.02f, 0.02f };
                const float spread = 0.08f + s * 0.92f;
                float inc[7];
                for (int v = 0; v < nv; ++v) inc[v] = dt * (1.0f + off[v] * spread * 0.5f);
                const float g = 1.0f / std::sqrt((float)nv);
                for (int i = 0; i < n; ++i)
                {
                    float acc = 0;
                    for (int v = 0; v < nv; ++v) { acc += sawBlep(sub[v], inc[v]); sub[v] += inc[v]; if (sub[v] >= 1) sub[v] -= 1; }
                    out[i] = acc * g;
                }
                break;
            }
            case M_SAW:
            {
                const float dt2 = std::min(0.45f, dt * 2.003f);
                for (int i = 0; i < n; ++i)
                {
                    out[i] = sawBlep(ph, dt) * (1.0f - s * 0.45f) + s * 0.45f * sawBlep(ph2, dt2);
                    ph += dt; if (ph >= 1) ph -= 1; ph2 += dt2; if (ph2 >= 1) ph2 -= 1;
                }
                break;
            }
            case M_SQUARE:
            {
                const float pw = 0.5f - s * 0.44f;
                for (int i = 0; i < n; ++i) { out[i] = pulseBlep(ph, dt, pw) * 0.8f; ph += dt; if (ph >= 1) ph -= 1; }
                break;
            }
            case M_CHIP_PULSE:
            {
                static const float duty[4] = { 0.5f, 0.25f, 0.125f, 0.75f };
                const int frame = (int)(t * 60.0f);
                int d = s < 0.8f ? std::min(2, (int)(s * 3.75f)) : (frame % 3);
                const float pw = duty[d];
                for (int i = 0; i < n; ++i) { out[i] = pulseBlep(ph, dt, pw) * 0.7f; ph += dt; if (ph >= 1) ph -= 1; }
                break;
            }
            case M_CHIP_TRI:
            {
                const float levels = 16.0f - s * 12.0f;
                for (int i = 0; i < n; ++i)
                {
                    const float tri = 1.0f - 4.0f * std::fabs(ph - 0.5f);           // -1..1
                    out[i] = (std::floor((tri * 0.5f + 0.5f) * levels) / (levels - 1.0f) * 2.0f - 1.0f) * 0.85f;
                    ph += dt; if (ph >= 1) ph -= 1;
                }
                break;
            }
            case M_SID:
            {
                const float pw = 0.5f + 0.42f * s * S(t * 0.9f);
                for (int i = 0; i < n; ++i)
                {
                    const float pu = pulseBlep(ph, dt, pw), sw = sawBlep(ph, dt);
                    float v = 0.55f * pu + 0.45f * sw * (pu > 0 ? 1.0f : 0.2f);
                    v = std::floor(v * 128.0f) / 128.0f;
                    out[i] = v * 1.2f; ph += dt; if (ph >= 1) ph -= 1;
                }
                break;
            }
            case M_SINE:
                for (int i = 0; i < n; ++i) { out[i] = S(ph + s * 0.25f * S(ph)); ph += dt; if (ph >= 1) ph -= 1; }
                break;
            case M_TRIANGLE:
            {
                const float k = 0.5f + s * 0.48f;    // peak position: 0.5 = triangle, ~1 = saw
                for (int i = 0; i < n; ++i)
                {
                    out[i] = ph < k ? (ph / k) * 2.0f - 1.0f : 1.0f - 2.0f * (ph - k) / (1.0f - k);
                    ph += dt; if (ph >= 1) ph -= 1;
                }
                break;
            }
            case M_FM_BELL:
            {
                const float d0 = ex(t0, 0.7f * p.ring), d1 = ex(t1, 0.7f * p.ring);
                const float a0 = ex(t0, 2.6f * p.ring * keyDecay), a1 = ex(t1, 2.6f * p.ring * keyDecay);
                const float I = (0.8f + s * 4.5f) * (0.4f + 0.6f * p.vel);
                const float dm = dt * 3.5f, dm2 = dt * 7.11f;
                for (int i = 0; i < n; ++i)
                {
                    const float f = (float)i * fn, d = d0 + (d1 - d0) * f, a = a0 + (a1 - a0) * f;
                    const float idx = I * d + 0.25f;
                    out[i] = (S(ph + idx * S(ph2) * 0.16f) + 0.25f * S(ph3) * d) * a * 0.8f;
                    ph += dt; ph2 += dm; ph3 += dm2; ph -= std::floor(ph); ph2 -= std::floor(ph2); ph3 -= std::floor(ph3);
                }
                break;
            }
            case M_FM_KEYS:
            case M_MALLET:
            {
                const bool mal = p.model == M_MALLET;
                const float tauI = mal ? 0.05f : 0.4f, tauA = (mal ? 0.7f : 2.4f) * p.ring * keyDecay;
                const float d0 = ex(t0, tauI), d1 = ex(t1, tauI), a0 = ex(t0, tauA), a1 = ex(t1, tauA);
                const float k0 = ex(t0, 0.012f), k1 = ex(t1, 0.012f);
                const float I = (mal ? 1.0f + s * 4.0f : 0.3f + s * 2.2f) * (0.5f + 0.5f * p.vel);
                const float dm = dt * (mal ? 4.0f : 1.0f), dt2 = std::min(0.45f, dt * 14.0f);
                for (int i = 0; i < n; ++i)
                {
                    const float f = (float)i * fn, d = d0 + (d1 - d0) * f, a = a0 + (a1 - a0) * f, k = k0 + (k1 - k0) * f;
                    const float idx = I * d + (mal ? 0.0f : 0.12f);
                    out[i] = (S(ph + idx * S(ph2) * 0.16f) + (mal ? 0.0f : 0.35f * k * S(ph3))) * a * 0.85f;
                    ph += dt; ph2 += dm; ph3 += dt2; ph -= std::floor(ph); ph2 -= std::floor(ph2); ph3 -= std::floor(ph3);
                }
                break;
            }
            case M_FM_BASS:
            {
                const float d0 = 0.45f + 0.55f * ex(t0, 0.25f), d1 = 0.45f + 0.55f * ex(t1, 0.25f);
                const float I = 0.4f + s * 2.6f;
                for (int i = 0; i < n; ++i)
                {
                    const float d = d0 + (d1 - d0) * (float)i * fn;
                    const float m = S(ph2 + fb * 0.12f * s);
                    fb = m;
                    out[i] = S(ph + I * d * m * 0.16f) * 0.9f;
                    ph += dt; ph2 += dt; ph -= std::floor(ph); ph2 -= std::floor(ph2);
                }
                break;
            }
            case M_PLUCK:
            case M_GUITAR:
            {
                if (ks == nullptr) { for (int i = 0; i < n; ++i) out[i] = 0; break; }
                const float D = clampf(sr / std::max(hz, 12.0f) - 0.5f, 2.0f, (float)kKSLen - 4.0f);
                const float T60 = (p.model == M_GUITAR ? 4.0f : 2.4f) * p.ring * keyDecay * (0.4f + 0.6f * (1.0f - 0.5f * s) + 0.3f * s);
                const float g = std::pow(0.001f, 1.0f / std::max(0.05f, T60 * std::max(hz, 12.0f)));
                const float a = p.model == M_GUITAR ? 0.5f + 0.42f * s : 0.5f + 0.3f * s;
                for (int i = 0; i < n; ++i)
                {
                    float rp = (float)ksW - D;
                    while (rp < 0) rp += (float)kKSLen;
                    const int r0 = (int)rp; const float fr = rp - (float)r0;
                    const float y = ks[r0 & (kKSLen - 1)] + (ks[(r0 + 1) & (kKSLen - 1)] - ks[r0 & (kKSLen - 1)]) * fr;
                    const float v = g * (a * y + (1.0f - a) * ksPrev);
                    ksPrev = y;
                    ks[ksW & (kKSLen - 1)] = v;
                    ksW = (ksW + 1) & (kKSLen - 1);
                    out[i] = y * 2.4f;
                }
                if (p.model == M_GUITAR)
                {
                    f1.set(110.0f, 1.2f, sr); f2.set(240.0f, 1.5f, sr);
                    for (int i = 0; i < n; ++i) { f1.tick(out[i]); f2.tick(out[i]); out[i] = out[i] * 0.85f + f1.bp * 0.5f + f2.bp * 0.35f; }
                }
                break;
            }
            case M_ORGAN:
            {
                static const float ratio[7] = { 0.5f, 1.0f, 2.0f, 3.0f, 4.0f, 6.0f, 8.0f };
                static const float reg[4][7] = { { 0.0f, 1.0f, 0.6f, 0.0f, 0.25f, 0.0f, 0.0f },
                                                 { 0.8f, 0.8f, 0.8f, 0.0f, 0.0f, 0.0f, 0.0f },
                                                 { 0.8f, 0.8f, 0.8f, 0.5f, 0.6f, 0.4f, 0.6f },
                                                 { 0.3f, 0.6f, 0.4f, 0.7f, 0.6f, 0.8f, 0.9f } };
                const float x = s * 3.0f; const int r = std::min(2, (int)x); const float fr = x - (float)r;
                float amp[7], inc[7];
                for (int k = 0; k < 7; ++k)
                {
                    amp[k] = (reg[r][k] + (reg[r + 1][k] - reg[r][k]) * fr) * 0.32f;
                    inc[k] = dt * ratio[k];
                    if (inc[k] > 0.45f) amp[k] = 0;
                }
                const float c0 = ex(t0, 0.004f), c1 = ex(t1, 0.004f);
                for (int i = 0; i < n; ++i)
                {
                    float acc = 0;
                    for (int k = 0; k < 7; ++k) { acc += amp[k] * S(sub[k]); sub[k] += inc[k]; sub[k] -= std::floor(sub[k]); }
                    out[i] = acc + 0.15f * (c0 + (c1 - c0) * (float)i * fn) * rng.white();
                }
                break;
            }
            case M_STRINGS:
            {
                const float det = 0.002f + s * 0.006f;
                const float i0 = dt, i1 = dt * (1.0f + det), i2 = dt * (1.0f - det * 1.13f);
                f1.set(std::min(sr * 0.4f, 900.0f + s * 7000.0f + hz * 2.0f), 0.6f, sr);
                const float pwm = 0.5f + 0.3f * S(t * 0.35f);
                for (int i = 0; i < n; ++i)
                {
                    const float v = sawBlep(ph, i0) + sawBlep(ph2, i1) + 0.6f * pulseBlep(ph3, i2, pwm);
                    f1.tick(v * 0.4f); out[i] = f1.lp;
                    ph += i0; ph2 += i1; ph3 += i2; ph -= std::floor(ph); ph2 -= std::floor(ph2); ph3 -= std::floor(ph3);
                }
                break;
            }
            case M_CHOIR:
            {
                static const float F[5][3] = { { 730, 1090, 2440 }, { 530, 1840, 2480 }, { 270, 2290, 3010 }, { 570, 840, 2410 }, { 300, 870, 2240 } };
                const float x = s * 4.0f; const int r = std::min(3, (int)x); const float fr = x - (float)r;
                float fq[3];
                for (int k = 0; k < 3; ++k) fq[k] = F[r][k] + (F[r + 1][k] - F[r][k]) * fr;
                f1.set(fq[0], 6.0f, sr); f2.set(fq[1], 8.0f, sr); f3.set(fq[2], 10.0f, sr);
                const float vib = 1.0f + 0.003f * S(t * 5.2f);
                const float d = dt * vib;
                for (int i = 0; i < n; ++i)
                {
                    const float src = 0.6f * sawBlep(ph, d) + 0.4f * pulseBlep(ph2, d * 1.002f, 0.3f) + 0.05f * rng.white();
                    f1.tick(src); f2.tick(src); f3.tick(src);
                    out[i] = (f1.bp * (1.0f / 6.0f) + f2.bp * (0.6f / 8.0f) + f3.bp * (0.35f / 10.0f)) * 1.7f;
                    ph += d; ph2 += d * 1.002f; ph -= std::floor(ph); ph2 -= std::floor(ph2);
                }
                break;
            }
            case M_BRASS:
            {
                const float b = std::min(1.0f, t / 0.05f) * (0.55f + 0.45f * ex(t, 0.35f));
                const float scoop = 1.0f - 0.017f * ex(t, 0.04f);
                const float d = dt * scoop;
                f1.set(std::min(sr * 0.42f, hz * (1.5f + (3.0f + s * 14.0f) * b)), 0.9f, sr);
                for (int i = 0; i < n; ++i)
                {
                    f1.tick(sawBlep(ph, d) + 0.3f * sawBlep(ph2, d * 1.003f));
                    out[i] = f1.lp * 0.9f;
                    ph += d; ph2 += d * 1.003f; ph -= std::floor(ph); ph2 -= std::floor(ph2);
                }
                break;
            }
            case M_REESE:
            {
                const float det = 0.003f + s * 0.016f;
                const float a = dt * (1.0f + det), b = dt * (1.0f - det);
                for (int i = 0; i < n; ++i)
                {
                    out[i] = 0.45f * (sawBlep(ph, a) + sawBlep(ph2, b)) + 0.35f * S(ph3);
                    ph += a; ph2 += b; ph3 += dt; ph -= std::floor(ph); ph2 -= std::floor(ph2); ph3 -= std::floor(ph3);
                }
                break;
            }
            case M_SUB:
                for (int i = 0; i < n; ++i)
                {
                    const float v = S(ph) + s * 0.3f * S(ph * 2.0f);
                    out[i] = softclip(v * (1.0f + s * 2.0f)) / softclip(1.0f + s * 2.0f);
                    ph += dt; if (ph >= 1) ph -= 1;
                }
                break;
            case M_PIANO:
            {
                const float B = 0.0004f;
                float inc[6], a0[6], a1[6];
                const float bright = 0.5f + s * 1.2f + p.vel * 0.5f;
                for (int k = 0; k < 6; ++k)
                {
                    const float nn = (float)(k + 1);
                    inc[k] = dt * nn * std::sqrt(1.0f + B * nn * nn);
                    const float tau = 3.5f * p.ring * keyDecay / (1.0f + nn * 0.9f);
                    const float amp = std::pow(nn, -1.3f) * (k == 0 ? 1.0f : std::min(1.5f, bright));
                    a0[k] = inc[k] < 0.45f ? amp * ex(t0, tau) : 0.0f; a1[k] = inc[k] < 0.45f ? amp * ex(t1, tau) : 0.0f;
                }
                const float h0 = ex(t0, 0.008f), h1 = ex(t1, 0.008f);
                f1.set(2200.0f, 1.0f, sr);
                for (int i = 0; i < n; ++i)
                {
                    const float f = (float)i * fn;
                    float acc = 0;
                    for (int k = 0; k < 6; ++k) { acc += (a0[k] + (a1[k] - a0[k]) * f) * S(sub[k]); sub[k] += inc[k]; sub[k] -= std::floor(sub[k]); }
                    f1.tick(rng.white());
                    out[i] = acc * 0.55f + 0.25f * p.vel * (h0 + (h1 - h0) * f) * f1.bp;
                }
                break;
            }
            case M_HOOVER:
            {
                const float dive = std::exp2(-(0.4f + s * 0.8f) * 7.0f / 12.0f * ex(t, 0.12f));
                const float d = dt * dive;
                const float pw = 0.5f + 0.35f * S(t * 0.8f);
                for (int i = 0; i < n; ++i)
                {
                    const float a = d * 1.009f, b = d * 0.991f;
                    out[i] = 0.32f * (sawBlep(ph, d) + sawBlep(ph2, a) + sawBlep(ph3, b)) + 0.25f * pulseBlep(sub[0], d * 0.5f, pw);
                    ph += d; ph2 += a; ph3 += b; sub[0] += d * 0.5f;
                    ph -= std::floor(ph); ph2 -= std::floor(ph2); ph3 -= std::floor(ph3); sub[0] -= std::floor(sub[0]);
                }
                break;
            }
            case M_DIGITAL:
            {
                const float drive = 1.0f + s * 7.0f;
                for (int i = 0; i < n; ++i) { out[i] = S(S(ph) * drive * 0.25f); ph += dt; if (ph >= 1) ph -= 1; }
                break;
            }
            case M_NOISE:
            {
                f1.set(std::min(hz, sr * 0.4f), 0.5f + s * 30.0f, sr);
                const float g = 6.0f / (0.5f + s * 30.0f) * std::sqrt(0.5f + s * 30.0f);
                for (int i = 0; i < n; ++i) { const float w = rng.white(); f1.tick(w); out[i] = w * (1.0f - s) * 0.6f + f1.bp * s * g; }
                break;
            }
            case M_FLUTE:
            {
                const float vib = 1.0f + 0.004f * std::min(1.0f, t / 0.4f) * S(t * 5.0f);
                const float d = dt * vib;
                f1.set(std::min(sr * 0.4f, hz * 2.0f), 2.0f, sr);
                for (int i = 0; i < n; ++i)
                {
                    f1.tick(rng.white());
                    out[i] = S(ph) * 0.8f + 0.12f * S(ph * 2.0f) + f1.bp * (0.05f + s * 0.45f);
                    ph += d; if (ph >= 1) ph -= 1;
                }
                break;
            }
            default:
                renderDrum(p, out, n, t0, t1);
                break;
        }
        // decaying models finished? (lets the voice end early) - not needed for correctness
        t = t1;
        // DC guard for asymmetric models
        for (int i = 0; i < n; ++i) { dc += 0.0005f * (out[i] - dc); out[i] -= dc; }
    }

    void renderDrum(const OscParams& p, float* out, int n, float t0, float t1)
    {
        const float sr = p.sr, isr = 1.0f / sr, s = p.shape, R = p.ring;
        const float fn = 1.0f / (float)n;
        const SineTable& S = sineTable();
        const int d = drum;
        if (d == M_KICK || d == 101)
        {
            const bool tom = d == 101;
            const float f0 = (tom ? 95.0f : 46.0f) * drumVar;
            const float sweep = tom ? 1.5f : 5.0f;
            const float tau = (tom ? 0.32f : 0.42f) * R;
            float tt = t0;
            for (int i = 0; i < n; ++i)
            {
                const float f = f0 * (1.0f + sweep * ex(tt, tom ? 0.04f : 0.028f));
                ph += f * isr; ph -= std::floor(ph);
                const float body = S(ph) * ex(tt, tau);
                const float click = ex(tt, 0.002f) * rng.white() * (0.2f + s * 0.8f);
                out[i] = softclip((body + click * 0.4f) * (1.0f + s * 2.5f)) * 0.95f;
                tt += isr;
            }
        }
        else if (d == M_SNARE)
        {
            f1.set(3200.0f * drumVar, 0.9f, sr);
            const float f0 = 185.0f * drumVar;
            float tt = t0;
            for (int i = 0; i < n; ++i)
            {
                ph += f0 * (1.0f + 0.6f * ex(tt, 0.01f)) * isr; ph -= std::floor(ph);
                f1.tick(rng.white());
                const float tone = S(ph) * ex(tt, 0.07f) * (1.0f - s * 0.7f);
                const float nz = (f1.bp * 1.6f + rng.white() * 0.25f) * ex(tt, 0.17f * R) * (0.4f + s * 0.8f);
                out[i] = softclip(tone + nz);
                tt += isr;
            }
        }
        else if (d == M_CLAP)
        {
            f1.set(1150.0f * drumVar, 1.4f, sr);
            float tt = t0;
            for (int i = 0; i < n; ++i)
            {
                f1.tick(rng.white());
                float e = 0;
                for (int k = 0; k < 3; ++k) { const float tk = tt - 0.011f * (float)k; if (tk >= 0) e = std::max(e, ex(tk, 0.006f)); }
                e = std::max(e, tt > 0.022f ? 0.6f * ex(tt - 0.022f, (0.12f + s * 0.25f) * R) : 0.0f);
                out[i] = f1.bp * e * 2.4f;
                tt += isr;
            }
        }
        else if (d == 100)   // rim / stick
        {
            float tt = t0;
            for (int i = 0; i < n; ++i)
            {
                ph += 1700.0f * drumVar * isr; ph -= std::floor(ph);
                out[i] = (S(ph) * 0.8f + rng.white() * 0.3f) * ex(tt, 0.018f * R);
                tt += isr;
            }
        }
        else   // hats / cymbals: six detuned square partials through a high-pass
        {
            static const float fr[6] = { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
            const bool cym = d == M_CYMBAL;
            float tau;
            if (cym) tau = (0.9f + s * 1.6f) * R;
            else if (hatOpen > 0) tau = 0.45f * R;
            else if (hatOpen < 0) tau = 0.08f * R;
            else tau = (0.035f + s * 0.4f) * R;
            f1.set(cym ? 5200.0f : 7200.0f, 0.7f, sr);
            f2.set(cym ? 9000.0f : 10500.0f, 0.6f, sr);
            const float k = drumVar * 1.7f;
            const float a0 = ex(t0, tau), a1 = ex(t1, tau);
            for (int i = 0; i < n; ++i)
            {
                float m = 0;
                for (int q = 0; q < 6; ++q) { sub[q] += fr[q] * k * isr; sub[q] -= std::floor(sub[q]); m += sub[q] < 0.5f ? 1.0f : -1.0f; }
                m = m * 0.16f + rng.white() * (cym ? 0.5f : 0.25f);
                f1.tick(m); f2.tick(f1.hp);
                out[i] = (f1.hp * 0.6f + f2.bp * 0.6f) * (a0 + (a1 - a0) * (float)i * fn) * 3.5f;
            }
        }
    }
};

} // namespace ch

#endif
