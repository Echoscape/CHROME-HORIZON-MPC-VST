// ch_fx.h - Chrome Horizon master section: Drive, Shine, Stereo, and the six-slot FX chain
// (Bitcrusher, Chorus, Delay, Distortion, Equalizer, Phaser, Reverb) mirroring Lethal's FX page.
//
// SPDX-License-Identifier: MIT
//
// Buffers are allocated in prepare(); process() never allocates.

#ifndef CH_FX_H
#define CH_FX_H

#include "ch_dsp.h"
#include "ch_params.h"

#include <vector>

namespace ch {

struct DelayBuf
{
    std::vector<float> b; int w = 0, mask = 0;
    void alloc(int minLen) { int n = 1; while (n < minLen) n <<= 1; b.assign((size_t)n, 0.0f); mask = n - 1; w = 0; }
    void clear() { std::fill(b.begin(), b.end(), 0.0f); w = 0; }
    inline void push(float x) { b[(size_t)w] = x; w = (w + 1) & mask; }
    inline float tap(float d) const   // d samples ago (>= 1)
    {
        float rp = (float)w - d; while (rp < 0) rp += (float)(mask + 1);
        const int i = (int)rp; const float f = rp - (float)i;
        const float a = b[(size_t)(i & mask)], c = b[(size_t)((i + 1) & mask)];
        return a + (c - a) * f;
    }
    inline float tapInt(int d) const { return b[(size_t)((w - d) & mask)]; }
};

class Master
{
public:
    void prepare(double srd)
    {
        sr_ = (float)srd;
        const int s = (int)(sr_ / 44100.0f + 0.999f);
        haas_.alloc((int)(sr_ * 0.04f));
        chL_.alloc((int)(sr_ * 0.06f)); chR_.alloc((int)(sr_ * 0.06f));
        dlL_.alloc((int)(sr_ * 8.5f)); dlR_.alloc((int)(sr_ * 8.5f));
        pre_.alloc((int)(sr_ * 0.3f));
        static const int base[8] = { 1557, 1617, 1491, 1422, 1277, 1356, 1188, 1116 };
        for (int i = 0; i < 8; ++i) fdn_[i].alloc(base[i] * 3 * s + 64);
        static const int ap[4] = { 142, 107, 379, 277 };
        for (int i = 0; i < 4; ++i) { apL_[i].alloc(ap[i] * 2 * s + 8); apR_[i].alloc(ap[i] * 2 * s + 8); }
        reset();
    }
    void reset()
    {
        haas_.clear(); chL_.clear(); chR_.clear(); dlL_.clear(); dlR_.clear(); pre_.clear();
        for (auto& d : fdn_) d.clear();
        for (int i = 0; i < 4; ++i) { apL_[i].clear(); apR_[i].clear(); }
        for (auto& z : fdnLp_) z = 0;
        for (int c = 0; c < 2; ++c) { for (auto& a : phz_[c]) a = 0; phFb_[c] = 0; dsPrev_[c] = 0; bcHold_[c] = 0; shHp_[c].reset(); shLp_[c].reset();
                                      dlLo_[c].reset(); dlHi_[c].reset(); eqLo_[c][0].reset(); eqLo_[c][1].reset(); eqHi_[c][0].reset(); eqHi_[c][1].reset(); rvHp_[c].reset(); rvBw_[c].reset(); dsDc_[c].reset(); }
        bcAcc_ = 0; chPh_ = 0; phPh_ = 0; rvMod_ = 0;
    }

    void process(float* L, float* R, int n, const float* pv, double bpm)
    {
        bpm = bpm > 1.0 ? bpm : 120.0;
        drive(L, R, n, pv);
        shine(L, R, n, pv);
        stereo(L, R, n, pv);
        if (pv[kFxOn] >= 0.5f)
        {
            for (int s = 0; s < kFxSlots; ++s)
            {
                if (pv[kByp1 + s] >= 0.5f) continue;
                switch ((int)pv[kSlot1 + s])
                {
                    case FX_BITCRUSHER: bitcrusher(L, R, n, pv); break;
                    case FX_CHORUS:     chorus(L, R, n, pv); break;
                    case FX_DELAY:      delay(L, R, n, pv, bpm); break;
                    case FX_DISTORTION: distortion(L, R, n, pv); break;
                    case FX_EQ:         eq(L, R, n, pv); break;
                    case FX_PHASER:     phaser(L, R, n, pv); break;
                    case FX_REVERB:     reverb(L, R, n, pv); break;
                    default: break;
                }
            }
        }
        const float vol = dbToGain(pv[kVolume]);
        for (int i = 0; i < n; ++i)
        {
            float l = L[i] * vol, r = R[i] * vol;
            if (!(std::fabs(l) < 100.0f)) l = 0; if (!(std::fabs(r) < 100.0f)) r = 0;
            L[i] = std::fabs(l) > 0.95f ? (l > 0 ? 1.0f : -1.0f) * (0.95f + 0.05f * softclip((std::fabs(l) - 0.95f) * 20.0f)) : l;
            R[i] = std::fabs(r) > 0.95f ? (r > 0 ? 1.0f : -1.0f) * (0.95f + 0.05f * softclip((std::fabs(r) - 0.95f) * 20.0f)) : r;
        }
    }

private:
    // ------------------------------------------------------------------ character
    void drive(float* L, float* R, int n, const float* pv)
    {
        if (pv[kDriveOn] < 0.5f || pv[kDriveAmt] <= 0.001f) return;
        const float g = 1.0f + pv[kDriveAmt] * 9.0f, comp = 1.0f / softclip(g * 0.5f) * 0.5f;
        for (int i = 0; i < n; ++i) { L[i] = softclip(L[i] * g) * comp; R[i] = softclip(R[i] * g) * comp; }
    }
    void shine(float* L, float* R, int n, const float* pv)
    {
        const float a = pv[kShineAmt];
        if (pv[kShineOn] < 0.5f || std::fabs(a) < 0.005f) return;
        float* ch[2] = { L, R };
        for (int c = 0; c < 2; ++c)
        {
            if (a > 0)
            {   // exciter: saturated highs added back
                shHp_[c].setHz(3500.0f, sr_);
                for (int i = 0; i < n; ++i) { const float h = shHp_[c].hp(ch[c][i]); ch[c][i] += softclip(h * 4.0f) * a * 0.35f; }
            }
            else
            {   // negative shine: soften the top end
                shLp_[c].setHz(18000.0f * std::exp2(a * 4.0f), sr_);
                for (int i = 0; i < n; ++i) ch[c][i] = shLp_[c].lp(ch[c][i]);
            }
        }
    }
    void stereo(float* L, float* R, int n, const float* pv)
    {
        if (pv[kStereoOn] < 0.5f) return;
        const float w = pv[kWidth] * 0.01f;
        const float d = pv[kHaas] * 0.01f * 0.025f * sr_;
        for (int i = 0; i < n; ++i)
        {
            const float m = (L[i] + R[i]) * 0.5f, s = (L[i] - R[i]) * 0.5f * w;
            float l = m + s, r = m - s;
            haas_.push(r);
            if (d >= 1.0f) r = haas_.tap(d);
            L[i] = l; R[i] = r;
        }
    }

    // ------------------------------------------------------------------ FX
    static inline float wd(const float* pv, int i) { return pv[i] * 0.01f; }

    void bitcrusher(float* L, float* R, int n, const float* pv)
    {
        const float wet = wd(pv, kBcWet), dry = wd(pv, kBcDry);
        const int bits = (int)pv[kBcBits];
        const float q = bits >= 24 ? 0.0f : std::exp2((float)(bits - 1));
        const float rate = clampf(pv[kBcRate], 0.02f, 1.0f);
        for (int i = 0; i < n; ++i)
        {
            bcAcc_ += rate;
            if (bcAcc_ >= 1.0f) { bcAcc_ -= 1.0f; bcHold_[0] = L[i]; bcHold_[1] = R[i]; }
            float l = bcHold_[0], r = bcHold_[1];
            if (q > 0) { l = std::round(l * q) / q; r = std::round(r * q) / q; }
            L[i] = L[i] * dry + l * wet; R[i] = R[i] * dry + r * wet;
        }
    }

    void chorus(float* L, float* R, int n, const float* pv)
    {
        const float wet = wd(pv, kChWet), dry = wd(pv, kChDry);
        const float base = (1.5f + pv[kChDelay] * 22.0f) * 0.001f * sr_;
        const float depth = std::min(base - 1.0f, wd(pv, kChWidth) * 12.0f * 0.001f * sr_ + 1.0f);
        const float inc = pv[kChRate] / sr_;
        for (int i = 0; i < n; ++i)
        {
            chL_.push(L[i]); chR_.push(R[i]);
            chPh_ += inc; if (chPh_ >= 1) chPh_ -= 1;
            const float ml = chL_.tap(base + depth * fsin(chPh_)), mr = chR_.tap(base + depth * fsin(chPh_ + 0.25f));
            L[i] = L[i] * dry + ml * wet; R[i] = R[i] * dry + mr * wet;
        }
    }

    void delay(float* L, float* R, int n, const float* pv, double bpm)
    {
        const float wet = wd(pv, kDlWet), dry = wd(pv, kDlDry), fb = pv[kDlFb];
        const int mode = (int)pv[kDlMode];
        const float spb = (float)(60.0 / bpm) * sr_;
        const float maxD = (float)(dlL_.mask - 4);
        const float dL = clampf((float)divisionBeats((int)pv[kDlL]) * spb, 1.0f, maxD);
        const float dR = clampf((float)divisionBeats((int)pv[kDlR]) * spb, 1.0f, maxD);
        for (int c = 0; c < 2; ++c) { dlLo_[c].setHz(pv[kDlLow], sr_); dlHi_[c].setHz(pv[kDlHigh], sr_); }
        for (int i = 0; i < n; ++i)
        {
            float yl = dlL_.tap(dL), yr = dlR_.tap(mode == 2 ? dL : dR);
            yl = dlHi_[0].lp(dlLo_[0].hp(yl)); yr = dlHi_[1].lp(dlLo_[1].hp(yr));
            float il, ir;
            if (mode == 1) { il = (L[i] + R[i]) * 0.5f + yr * fb; ir = yl * fb; }                 // ping-pong
            else if (mode == 2) { const float m = (L[i] + R[i]) * 0.5f; il = m + yl * fb; ir = il; }
            else { il = L[i] + yl * fb; ir = R[i] + yr * fb; }
            dlL_.push(softclip(il)); dlR_.push(softclip(ir));
            L[i] = L[i] * dry + yl * wet; R[i] = R[i] * dry + yr * wet;
        }
    }

    void distortion(float* L, float* R, int n, const float* pv)
    {
        const float wet = wd(pv, kDsWet), dry = wd(pv, kDsDry);
        const float thr = clampf(pv[kDsThresh], 0.01f, 1.0f), fb = pv[kDsFb];
        const float g = 1.0f / thr;
        float* ch[2] = { L, R };
        for (int c = 0; c < 2; ++c)
        {
            dsDc_[c].setHz(15.0f, sr_);
            for (int i = 0; i < n; ++i)
            {
                const float x = ch[c][i] * g + dsPrev_[c] * fb * 0.7f;
                const float y = clampf(x, -1.0f, 1.0f) * 0.6f + softclip(x) * 0.4f;
                dsPrev_[c] = y;
                const float out = dsDc_[c].hp(y) * std::sqrt(thr) * 0.9f;
                ch[c][i] = ch[c][i] * dry + out * wet;
            }
        }
    }

    void eq(float* L, float* R, int n, const float* pv)
    {
        const float wet = wd(pv, kEqWet), dry = wd(pv, kEqDry);
        auto gain = [](float db) { return db <= -59.0f ? 0.0f : dbToGain(db); };
        const float gh = gain(pv[kEqHiG]), gm = gain(pv[kEqMidG]), gl = gain(pv[kEqLoG]);
        const float fl = pv[kEqLoF], fh = pv[kEqHiF];
        float* ch[2] = { L, R };
        for (int c = 0; c < 2; ++c)
        {
            eqLo_[c][0].lowpass(std::max(10.0f, fl), 0.7071f, sr_); eqLo_[c][1].lowpass(std::max(10.0f, fl), 0.7071f, sr_);
            eqHi_[c][0].highpass(fh, 0.7071f, sr_); eqHi_[c][1].highpass(fh, 0.7071f, sr_);
            for (int i = 0; i < n; ++i)
            {
                const float x = ch[c][i];
                const float lo = fl <= 11.0f ? 0.0f : eqLo_[c][1].tick(eqLo_[c][0].tick(x));
                const float hi = eqHi_[c][1].tick(eqHi_[c][0].tick(x));
                const float mid = x - lo - hi;
                ch[c][i] = x * dry + (lo * gl + mid * gm + hi * gh) * wet;
            }
        }
    }

    void phaser(float* L, float* R, int n, const float* pv)
    {
        const float wet = wd(pv, kPhWet), dry = wd(pv, kPhDry), fb = wd(pv, kPhFb) * 0.9f, spread = wd(pv, kPhSpread) * 0.5f;
        const float inc = pv[kPhRate] / sr_ * (float)n;
        phPh_ += inc; phPh_ -= std::floor(phPh_);
        float* ch[2] = { L, R };
        for (int c = 0; c < 2; ++c)
        {
            const float lfo = 0.5f + 0.5f * fsin(phPh_ + (c ? spread : 0.0f));
            const float fc = 200.0f * std::exp2(lfo * 4.5f);
            const float t = std::tan(kPi * std::min(fc, sr_ * 0.45f) / sr_);
            const float a = (t - 1.0f) / (t + 1.0f);
            for (int i = 0; i < n; ++i)
            {
                float x = ch[c][i] + phFb_[c] * fb;
                for (int k = 0; k < 6; ++k) { const float y = a * x + phz_[c][k]; phz_[c][k] = x - a * y; x = y; }
                phFb_[c] = x;
                ch[c][i] = ch[c][i] * dry + (ch[c][i] + x) * 0.5f * wet * 1.4f;
            }
        }
    }

    void reverb(float* L, float* R, int n, const float* pv)
    {
        const float wet = wd(pv, kRvWet), dry = wd(pv, kRvDry);
        const float size = 0.25f + wd(pv, kRvSize) * 0.75f;
        const float dec = wd(pv, kRvDecay);
        const float t60 = 0.3f + dec * dec * 9.0f * size;
        const float dens = 0.3f + wd(pv, kRvDensity) * 0.45f;
        const float damp = wd(pv, kRvDamp);
        const float early = wd(pv, kRvEarly);
        const float pre = pv[kRvPre] * 0.001f * sr_;
        const float scale = sr_ / 44100.0f;
        static const int base[8] = { 1557, 1617, 1491, 1422, 1277, 1356, 1188, 1116 };
        static const int ap[4] = { 142, 107, 379, 277 };
        float len[8], g[8];
        for (int k = 0; k < 8; ++k) { len[k] = (float)base[k] * size * 2.2f * scale; g[k] = std::pow(0.001f, len[k] / (t60 * sr_)); }
        const float dampA = 0.05f + (1.0f - damp) * 0.9f;
        for (int c = 0; c < 2; ++c) { rvHp_[c].setHz(pv[kRvLow], sr_); rvBw_[c].setHz(20000.0f * (1.0f - 0.85f * wd(pv, kRvBand)) + 400.0f, sr_); }
        static const int etap[6] = { 190, 471, 803, 1117, 1499, 2203 };
        for (int i = 0; i < n; ++i)
        {
            const float inL = rvBw_[0].lp(rvHp_[0].hp(L[i])), inR = rvBw_[1].lp(rvHp_[1].hp(R[i]));
            pre_.push((inL + inR) * 0.5f);
            float x = pre >= 1.0f ? pre_.tap(pre) : (inL + inR) * 0.5f;
            // early reflections
            float el = 0, er = 0;
            for (int k = 0; k < 6; ++k) { const float tp = pre_.tap(std::max(1.0f, pre + (float)etap[k] * size * scale)); if (k & 1) er += tp; else el += tp; }
            el *= 0.22f; er *= 0.22f;
            // input diffusion
            float dl = x, dr = x;
            for (int k = 0; k < 4; ++k)
            {
                const float dlen = (float)ap[k] * scale * (0.6f + size * 0.4f);
                const float vl = apL_[k].tap(dlen), vr = apR_[k].tap(dlen * 1.07f);
                const float wl = dl + vl * dens, wr = dr + vr * dens;
                apL_[k].push(wl); apR_[k].push(wr);
                dl = vl - wl * dens; dr = vr - wr * dens;
            }
            // 8-line FDN with a Hadamard mix
            rvMod_ += 0.7f / sr_; if (rvMod_ >= 1) rvMod_ -= 1;
            float y[8];
            for (int k = 0; k < 8; ++k)
            {
                const float m = (k & 1) ? fsin(rvMod_ + (float)k * 0.13f) * 6.0f * scale : 0.0f;
                y[k] = fdn_[k].tap(len[k] + m);
                fdnLp_[k] += dampA * (y[k] - fdnLp_[k]); y[k] = fdnLp_[k] * g[k];
            }
            float h[8];
            for (int k = 0; k < 8; ++k) h[k] = y[k];
            for (int st = 1; st < 8; st <<= 1)
                for (int k = 0; k < 8; k += st * 2)
                    for (int j = k; j < k + st; ++j) { const float a = h[j], b = h[j + st]; h[j] = a + b; h[j + st] = a - b; }
            for (int k = 0; k < 8; ++k) fdn_[k].push(h[k] * 0.35355f + ((k & 1) ? dr : dl) * 0.5f);
            const float lateL = (y[0] + y[2] + y[4] + y[6]) * 0.5f, lateR = (y[1] + y[3] + y[5] + y[7]) * 0.5f;
            const float ol = lateL + el * early, orr = lateR + er * early;
            L[i] = L[i] * dry + ol * wet; R[i] = R[i] * dry + orr * wet;
        }
    }

    float sr_ = 44100.0f;
    DelayBuf haas_, chL_, chR_, dlL_, dlR_, pre_, fdn_[8], apL_[4], apR_[4];
    float fdnLp_[8] = {};
    OnePole shHp_[2], shLp_[2], dlLo_[2], dlHi_[2], rvHp_[2], rvBw_[2], dsDc_[2];
    Biquad eqLo_[2][2], eqHi_[2][2];
    float phz_[2][6] = {}, phFb_[2] = {}, dsPrev_[2] = {}, bcHold_[2] = {};
    float bcAcc_ = 0, chPh_ = 0, phPh_ = 0, rvMod_ = 0;
};

} // namespace ch

#endif
