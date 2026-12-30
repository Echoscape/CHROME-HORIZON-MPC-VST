// ch_synth.h - Chrome Horizon voice engine: voices, chord mode, 32-step arpeggiator, trance gate.
//
// SPDX-License-Identifier: MIT
//
// The engine reads a snapshot of plain parameter values (pv[], indexed by ch::P) taken once per
// process() call. Rendering runs at a 16-sample control rate.

#ifndef CH_SYNTH_H
#define CH_SYNTH_H

#include "ch_dsp.h"
#include "ch_osc.h"
#include "ch_params.h"

#include <atomic>
#include <cstring>

namespace ch {

constexpr int kVoices = 10;
constexpr int kMaxUnison = 4;

struct Voice
{
    bool active = false, gateOn = false;
    int srcKey = -1;           // key that started it (-1: arp)
    uint32_t serial = 0, age = 0;
    float note = 60, target = 60, vel = 1;
    float t = 0;               // seconds since start
    Osc osc[kMaxUnison];
    Env amp, fenv, penv;
    SVF flt[2][2];
    OnePole one[2];
    ColourNoise noise;
    OnePole dusk[2][2];        // the pad corner "Darker"
    float lfoPh[3] = {}, lfoHold[3] = {}, lfoPrev[3] = {};
    bool revDone = false;
};

// What the finger on one pad adds to the notes that pad started. All zero: the sound is untouched.
struct NoteMod { float pitch = 0, bright = 0, dark = 0, shape = 0, wobble = 0, grit = 0, vibrato = 0; };

struct LfoCfg { float depth, hz, phase, fade; int wave; bool key; };

class Synth
{
public:
    std::atomic<int> arpPosOut{0}, gatePosOut{0};

    Synth()
    {
        for (int v = 0; v < kVoices; ++v)
            for (int u = 0; u < kMaxUnison; ++u) voices_[v].osc[u].ks = ksMem_[v][u];
    }

    void prepare(double sr) { sr_ = (float)sr; reset(); }
    void reset()
    {
        for (auto& v : voices_) { v.active = false; v.gateOn = false; v.amp.kill(); v.fenv.kill(); v.penv.kill(); }
        nHeld_ = 0; nPool_ = 0; nPend_ = 0; nArpNotes_ = 0; arpRunning_ = false; sustain_ = false;
        for (bool& b : sustained_) b = false;
        gateL_ = gateR_ = 1.0f; freePpq_ = 0; lastNote_ = -1;
    }

    // ------------------------------------------------------------------ MIDI
    void noteOn(int key, int vel, const float* pv)
    {
        const float v = (float)vel / 127.0f;
        sustained_[key & 127] = false;
        const bool wasEmpty = (nHeld_ == 0);
        if (nHeld_ < 16) { held_[nHeld_] = key; heldVel_[nHeld_] = v; ++nHeld_; }
        if (pv[kArpOn] >= 0.5f)
        {
            if (wasEmpty && (pv[kArpHold] >= 0.5f || nPool_ == 0)) { nPool_ = 0; }
            addToPool(key, v, pv);
            if (!arpRunning_) startArp();
            if (wasEmpty && pv[kGateHold] < 0.5f) gateOrigin_ = freePpq_;
            return;
        }
        if (wasEmpty && pv[kGateHold] < 0.5f) gateOrigin_ = freePpq_;
        playKey(key, v, pv, wasEmpty);
    }

    void noteOff(int key, const float* pv)
    {
        int idx = -1;
        for (int i = 0; i < nHeld_; ++i) if (held_[i] == key) { idx = i; break; }
        if (idx >= 0) { for (int i = idx; i < nHeld_ - 1; ++i) { held_[i] = held_[i + 1]; heldVel_[i] = heldVel_[i + 1]; } --nHeld_; }
        if (pv[kArpOn] >= 0.5f)
        {
            if (pv[kArpHold] < 0.5f && !sustain_) removeFromPool(key);
            return;
        }
        if (sustain_) { sustained_[key & 127] = true; return; }
        releaseKey(key, pv);
    }

    void setSustain(bool on, const float* pv)
    {
        sustain_ = on;
        if (!on)
        {
            for (int k = 0; k < 128; ++k) if (sustained_[k]) { sustained_[k] = false; releaseKey(k, pv); }
            if (pv[kArpOn] >= 0.5f && pv[kArpHold] < 0.5f) { rebuildPoolFromHeld(pv); }
        }
    }
    void setBend(int v14) { bend_ = (float)(v14 - 8192) / 8192.0f; }
    NoteMod& noteMod(int key) { return mods_[key < 0 ? 128 : key & 127]; }   // -1: every note of the arpeggiator
    void clearNoteMods() { for (NoteMod& m : mods_) m = NoteMod(); }
    void setModWheel(int v) { mod_ = (float)v / 127.0f; }
    void allNotesOff()
    {
        nHeld_ = 0; nPool_ = 0; nPend_ = 0; nArpNotes_ = 0; arpRunning_ = false;
        for (auto& v : voices_) if (v.active) { v.gateOn = false; v.amp.gate(false); v.fenv.gate(false); v.penv.gate(false); }
    }

    // ------------------------------------------------------------------ render
    // out: stereo, n frames (any size). ppq / playing describe the host transport at frame 0.
    void render(float* outL, float* outR, int n, const float* pv, double bpm, double ppq, bool playing)
    {
        bpm = bpm > 1.0 ? bpm : 120.0;
        const double beatsPerFrame = bpm / (60.0 * sr_);
        int done = 0;
        while (done < n)
        {
            const int m = std::min(kBlock, n - done);
            const double p0 = playing ? ppq + (double)done * beatsPerFrame : freePpq_;
            // sequencers at block resolution for scheduling; per-sample gate below
            if (pv[kArpOn] >= 0.5f) runArp(pv, p0, playing, m, bpm);
            else if (arpRunning_ || nArpNotes_ > 0 || nPend_ > 0) stopArp();
            runPending(m, pv);
            float bl[kBlock], br[kBlock];
            std::memset(bl, 0, sizeof(bl)); std::memset(br, 0, sizeof(br));
            renderVoices(bl, br, m, pv, bpm);
            if (pv[kGateOn] >= 0.5f) applyGate(bl, br, m, pv, p0, playing, beatsPerFrame);
            else { gateL_ = gateR_ = 1.0f; }
            for (int i = 0; i < m; ++i) { outL[done + i] = bl[i]; outR[done + i] = br[i]; }
            freePpq_ += (double)m * beatsPerFrame;
            for (int l = 0; l < 3; ++l) { freeLfo_[l] += lfoHzCache_[l] * (float)m / sr_; freeLfo_[l] -= std::floor(freeLfo_[l]); }
            done += m;
        }
    }

    int activeVoices() const { int c = 0; for (auto& v : voices_) c += v.active ? 1 : 0; return c; }

private:
    // ================================================================== voices
    void playKey(int key, float vel, const float* pv, bool firstKey)
    {
        int iv[6]; const int nc = chordIntervals((int)pv[kChord], iv);
        const int mode = (int)pv[kPolyMode];
        if (mode != 0 && !firstKey)
        {   // mono / legato: move the sounding group to the new key
            int k = 0;
            for (auto& v : voices_)
            {
                if (!v.active || !v.gateOn) continue;
                v.target = (float)(key + iv[k % nc]); v.srcKey = key;
                if (pv[kGlide] < 0.5f) v.note = v.target;
                if (mode == 1) { v.amp.gate(true); v.fenv.gate(true); v.penv.gate(true); }
                ++k;
            }
            if (k > 0) { lastNote_ = key; return; }
        }
        if (mode != 0)
            for (auto& v : voices_) if (v.active) { v.gateOn = false; v.amp.gate(false); v.fenv.gate(false); v.penv.gate(false); }
        for (int c = 0; c < nc; ++c) startVoice(key + iv[c], vel, key, pv);
        lastNote_ = key;
    }

    void releaseKey(int key, const float* pv)
    {
        const int mode = (int)pv[kPolyMode];
        if (mode != 0 && nHeld_ > 0)
        {   // fall back to the most recent key still held
            const int prev = held_[nHeld_ - 1];
            bool any = false;
            for (auto& v : voices_) if (v.active && v.gateOn && v.srcKey == key) any = true;
            if (any) { playKey(prev, heldVel_[nHeld_ - 1], pv, false); return; }
        }
        for (auto& v : voices_)
            if (v.active && v.gateOn && v.srcKey == key) { v.gateOn = false; v.amp.gate(false); v.fenv.gate(false); v.penv.gate(false); }
    }

    int allocVoice()
    {
        int best = -1; uint32_t bestAge = 0xffffffffu;
        for (int i = 0; i < kVoices; ++i) if (!voices_[i].active) return i;
        for (int i = 0; i < kVoices; ++i) if (!voices_[i].gateOn && voices_[i].age < bestAge) { bestAge = voices_[i].age; best = i; }
        if (best >= 0) return best;
        for (int i = 0; i < kVoices; ++i) if (voices_[i].age < bestAge) { bestAge = voices_[i].age; best = i; }
        return best < 0 ? 0 : best;
    }

    // returns voice index
    int startVoice(int note, float vel, int srcKey, const float* pv)
    {
        note = std::max(0, std::min(127, note));
        const int vi = allocVoice();
        Voice& v = voices_[vi];
        v.active = true; v.gateOn = true; v.srcKey = srcKey; v.serial = ++serial_; v.age = ++ageCounter_;
        v.vel = vel; v.target = (float)note;
        v.note = (pv[kGlide] > 0.5f && glideFrom_ >= 0) ? glideFrom_ : (float)note;
        glideFrom_ = (float)note;
        v.t = 0; v.revDone = false;
        const float rate = sr_ / (float)kBlock;
        setEnvs(v, pv, rate, note);
        v.amp.level = 0; v.fenv.level = 0; v.penv.level = 0;
        v.amp.gate(true); v.fenv.gate(true); v.penv.gate(true);
        for (auto& f : v.flt) { f[0].reset(); f[1].reset(); }
        v.one[0].reset(); v.one[1].reset();
        for (auto& f : v.dusk) { f[0].reset(); f[1].reset(); }
        OscParams op = oscParams(pv, note, vel);
        const float hz = noteHz((float)note);
        const int U = unisonFor(pv);
        for (int u = 0; u < U && u < kMaxUnison; ++u)
            v.osc[u].start(op, hz, U > 1 ? (float)u * 0.37f : 0.0f, v.serial * 7u + (uint32_t)u);
        for (int l = 0; l < 3; ++l) { v.lfoPh[l] = pv[kL1Phase + l * 8]; v.lfoHold[l] = 0; v.lfoPrev[l] = 0; }
        return vi;
    }

    void setEnvs(Voice& v, const float* pv, float rate, int note)
    {
        auto s = [&](int i) { return pv[i] * 0.001f; };
        v.amp.set(s(kAAtk), s(kADcy), pv[kASus] * 0.01f, s(kARel), pv[kAAtkSh], pv[kADcySh], pv[kARelSh], rate);
        float kf = std::exp2(-pv[kFKf2D] * (float)(note - 60) / 24.0f);
        v.fenv.set(s(kFAtk), s(kFDcy) * kf, pv[kFSus] * 0.01f, s(kFRel), pv[kFAtkSh], pv[kFDcySh], pv[kFRelSh], rate);
        v.penv.set(s(kPAtk), s(kPDcy), pv[kPSus] * 0.01f, s(kPRel), -1, -1, -1, rate);
    }

    OscParams oscParams(const float* pv, int note, float vel) const
    {
        OscParams op;
        op.model = (int)pv[kModel]; op.shape = pv[kShape] * 0.01f; op.ring = pv[kRing] * 0.01f;
        op.sr = sr_; op.note = note; op.vel = vel;
        const int U = (int)pv[kUnison];
        op.ssVoices = U <= 1 ? 7 : (U == 2 ? 4 : 3);
        return op;
    }

    // heavy additive models are limited to 2 unison voices to keep the MPC's CPU happy
    static int unisonFor(const float* pv)
    {
        const int m = (int)pv[kModel];
        const int cap = (m == M_PIANO || m == M_ORGAN || m == M_CHOIR) ? 2 : kMaxUnison;
        return std::max(1, std::min(cap, (int)pv[kUnison]));
    }

    static float lfoWave(int w, float ph, float hold, float prev)
    {
        switch (w)
        {
            case 0: return fsin(ph);
            case 1: return 1.0f - 4.0f * std::fabs(ph - 0.5f);
            case 2: return ph < 0.5f ? 1.0f : -1.0f;
            case 3: return 2.0f * ph - 1.0f;
            case 4: return 1.0f - 2.0f * ph;
            case 5: return hold;
            default: { const float x = ph * ph * (3.0f - 2.0f * ph); return prev + (hold - prev) * x; }
        }
    }

    void renderVoices(float* bl, float* br, int n, const float* pv, double bpm)
    {
        const float dtBlock = (float)n / sr_;
        const float rate = sr_ / (float)kBlock;
        // LFO configs
        LfoCfg lc[3];
        for (int l = 0; l < 3; ++l)
        {
            const int b = kL1Depth + l * 8;
            lc[l].depth = pv[b]; lc[l].wave = (int)pv[b + 2];
            lc[l].hz = pv[b + 3] >= 0.5f ? (float)(bpm / 60.0 / divisionBeats((int)pv[b + 4])) : pv[b + 1];
            lc[l].key = pv[b + 5] < 0.5f; lc[l].phase = pv[b + 6]; lc[l].fade = pv[b + 7] * 0.001f;
            lfoHzCache_[l] = lc[l].hz;
        }
        const int model = (int)pv[kModel];
        const int U = unisonFor(pv);
        const float detune = pv[kDetune] * 0.5f;     // +- cents at the outer voices
        const float width = pv[kStereoOn] >= 0.5f ? pv[kWidth] * 0.01f : 1.0f;
        const float pitchOff = pv[kOscOct] * 12.0f + pv[kTune] + pv[kFine] * 0.01f + bend_ * pv[kBend];
        const float glideCoef = pv[kGlide] > 0.5f ? 1.0f - std::exp(-dtBlock / (pv[kGlide] * 0.001f * 0.35f)) : 1.0f;
        const float vibDepth = (pv[kVibOn] >= 0.5f ? pv[kVibDepth] : 0.0f) + mod_ * 50.0f;
        vibPh_ += pv[kVibRate] * dtBlock; vibPh_ -= std::floor(vibPh_);
        const float vib = vibDepth * fsin(vibPh_);
        const int ftype = (int)pv[kFType], slope = (int)pv[kSlope];
        const float q = 0.5f + pv[kRes] * pv[kRes] * 14.0f;
        const float fdrive = pv[kFDrive];
        const float noiseAmt = pv[kNoiseOn] >= 0.5f ? pv[kNoiseAmt] * 0.01f : 0.0f;
        const int noiseType = (int)pv[kNoiseType];
        const float lvl = dbToGain(pv[kAmpLevel]) * 0.25f;
        const float pan = pv[kPan];
        const float velSens = pv[kVelo];
        const bool reverse = pv[kPlay] >= 0.5f;
        const bool decaying = model == M_FM_BELL || model == M_FM_KEYS || model == M_PIANO || model == M_MALLET || modelUsesKS(model) || modelIsDrum(model);
        const int ksc = (int)pv[kKeyScale];
        const float wave = 0.5f - 0.5f * fsin((float)(freePpq_ * 2.0 - std::floor(freePpq_ * 2.0)));   // "Wobble": eighth notes

        float tmp[kBlock];
        for (int vi = 0; vi < kVoices; ++vi)
        {
            Voice& v = voices_[vi];
            if (!v.active) continue;
            setEnvs(v, pv, rate, (int)v.target);
            const NoteMod& nm = mods_[v.srcKey < 0 ? 128 : v.srcKey & 127];
            const float a = v.amp.tick(n), fe = v.fenv.tick(n), pe = v.penv.tick(n);
            if (!v.amp.active()) { v.active = false; continue; }
            v.note += (v.target - v.note) * glideCoef;

            // LFOs
            float lv[3], fades[3];
            for (int l = 0; l < 3; ++l)
            {
                float ph;
                if (lc[l].key) { v.lfoPh[l] += lc[l].hz * dtBlock; if (v.lfoPh[l] >= 1.0f) { v.lfoPh[l] -= std::floor(v.lfoPh[l]); v.lfoPrev[l] = v.lfoHold[l]; v.lfoHold[l] = rng_.white(); } ph = v.lfoPh[l]; }
                else { ph = wrap1(freeLfo_[l] + lc[l].phase); if (ph < lastFreePh_[l]) { freeHold_[l][1] = freeHold_[l][0]; freeHold_[l][0] = rng_.white(); } lastFreePh_[l] = ph; v.lfoHold[l] = freeHold_[l][0]; v.lfoPrev[l] = freeHold_[l][1]; }
                const float fade = lc[l].fade > 0.001f ? std::min(1.0f, v.t / lc[l].fade) : 1.0f;
                fades[l] = fade;
                lv[l] = lfoWave(lc[l].wave, ph, v.lfoHold[l], v.lfoPrev[l]) * lc[l].depth * fade;
            }

            float base = v.note;
            if (ksc == 1) base = 60.0f + (v.target - (float)(int)v.target);
            else if (ksc == 2) base = 60.0f + (v.note - 60.0f) * 0.5f;
            const float pitch = base + pitchOff + (pv[kPEnvAmt] * pe + vib + lv[1]) * 0.01f + nm.pitch + nm.vibrato * 0.6f * fsin(vibPh_);
            OscParams op = oscParams(pv, (int)v.target, v.vel);
            if (nm.shape != 0.0f) op.shape = clampf(op.shape + nm.shape, 0.0f, 1.0f);

            float sumL[kBlock], sumR[kBlock];
            std::memset(sumL, 0, sizeof(float) * (size_t)n); std::memset(sumR, 0, sizeof(float) * (size_t)n);
            const float ug = 1.0f / std::sqrt((float)U);
            for (int u = 0; u < U; ++u)
            {
                const float off = U > 1 ? ((float)u / (float)(U - 1) * 2.0f - 1.0f) : 0.0f;
                const float hz = noteHz(pitch + off * detune * 0.01f);
                v.osc[u].render(op, hz, tmp, n);
                const float pp = clampf(off * 0.8f * width, -1.0f, 1.0f);
                const float gl = std::sqrt(0.5f * (1.0f - pp)) * 1.4142f * ug, gr = std::sqrt(0.5f * (1.0f + pp)) * 1.4142f * ug;
                for (int i = 0; i < n; ++i) { sumL[i] += tmp[i] * gl; sumR[i] += tmp[i] * gr; }
            }
            if (noiseAmt > 0.0f)
                for (int i = 0; i < n; ++i) { const float w = v.noise.next(noiseType) * noiseAmt * 0.7f; sumL[i] += w; sumR[i] += w; }

            // filter
            if (ftype != 4)
            {
                const float envDepth = pv[kFEnvAmt] * (1.0f - pv[kFV2D] + pv[kFV2D] * v.vel);
                float fc = pv[kCutoff] + envDepth * fe + pv[kFVel] * v.vel + lv[2];
                if (nm.bright != 0.0f) fc = std::max(fc, 20.0f) * std::exp2(nm.bright);
                fc = clampf(fc, 20.0f, 20000.0f);
                const bool stereoPath = U > 1 || pv[kStereoOn] >= 0.5f;
                for (int c = 0; c < (stereoPath ? 2 : 1); ++c)
                {
                    float* x = c == 0 ? sumL : sumR;
                    if (fdrive > 0.001f) { const float g = 1.0f + fdrive * 8.0f; for (int i = 0; i < n; ++i) x[i] = softclip(x[i] * g) / std::sqrt(g); }
                    if (slope == 0)
                    {
                        v.one[c].setHz(fc, sr_);
                        for (int i = 0; i < n; ++i) x[i] = ftype == 1 ? v.one[c].hp(x[i]) : v.one[c].lp(x[i]);
                    }
                    else
                    {
                        const int stages = slope == 2 ? 2 : 1;
                        for (int st = 0; st < stages; ++st)
                        {
                            SVF& f = v.flt[c][st];
                            f.set(fc, stages == 2 && st == 0 ? 0.54f + (q - 0.5f) * 0.3f : q, sr_);
                            for (int i = 0; i < n; ++i)
                            {
                                f.tick(x[i]);
                                switch (ftype) { case 1: x[i] = f.hp; break; case 2: x[i] = f.bp; break; case 3: x[i] = f.lp + f.hp; break; default: x[i] = f.lp; }
                            }
                        }
                    }
                }
                if (!stereoPath) std::memcpy(sumR, sumL, sizeof(float) * (size_t)n);
            }

            if (nm.grit > 0.001f)
            {
                const float d = 1.0f + nm.grit * 11.0f, lv2 = 1.0f / std::pow(d, 0.62f);
                for (int i = 0; i < n; ++i) { sumL[i] = softclip(sumL[i] * d) * lv2; sumR[i] = softclip(sumR[i] * d) * lv2; }
            }
            const float dusk = clampf(nm.dark + nm.wobble * wave, 0.0f, 1.0f);
            if (dusk > 0.001f || nm.wobble > 0.001f)
            {
                const float hz = 18000.0f * std::exp2(-6.2f * dusk);
                for (int c = 0; c < 2; ++c) for (int st = 0; st < 2; ++st)
                {
                    OnePole& f = v.dusk[c][st]; float* x = c == 0 ? sumL : sumR;
                    f.setHz(hz, sr_); for (int i = 0; i < n; ++i) x[i] = f.lp(x[i]);
                }
            }

            // amplitude
            float g = a * lvl * (1.0f - velSens + velSens * v.vel);
            g *= 1.0f - 0.005f * (lc[0].depth * fades[0] - lv[0]);
            if (reverse)
            {
                const float T = decaying ? std::max(0.15f, 1.6f * op.ring) : std::max(0.15f, pv[kADcy] * 0.001f);
                float rg;
                if (v.t < T) { const float x = v.t / T; rg = x * x; }
                else { rg = std::max(0.0f, 1.0f - (v.t - T) / 0.006f); if (rg <= 0.0f) { v.active = false; continue; } }
                g *= rg;
            }
            const float pl = pan <= 0 ? 1.0f : 1.0f - pan, pr = pan >= 0 ? 1.0f : 1.0f + pan;
            for (int i = 0; i < n; ++i) { bl[i] += sumL[i] * g * pl; br[i] += sumR[i] * g * pr; }
            v.t += dtBlock;
        }
    }

    // ================================================================== arpeggiator
    struct Pend { int note; float vel; int delay; int len; };
    struct ArpNote { int voice; uint32_t serial; int framesLeft; };

    void addToPool(int key, float vel, const float* pv)
    {
        int iv[6]; const int nc = chordIntervals((int)pv[kChord], iv);
        for (int c = 0; c < nc && nPool_ < 32; ++c)
        {
            const int nn = key + iv[c];
            bool dup = false; for (int i = 0; i < nPool_; ++i) if (pool_[i] == nn) dup = true;
            if (dup) continue;
            pool_[nPool_] = nn; poolVel_[nPool_] = vel; poolKey_[nPool_] = key; ++nPool_;
        }
    }
    void removeFromPool(int key)
    {
        int w = 0;
        for (int i = 0; i < nPool_; ++i) if (poolKey_[i] != key) { pool_[w] = pool_[i]; poolVel_[w] = poolVel_[i]; poolKey_[w] = poolKey_[i]; ++w; }
        nPool_ = w;
    }
    void rebuildPoolFromHeld(const float* pv) { nPool_ = 0; for (int i = 0; i < nHeld_; ++i) addToPool(held_[i], heldVel_[i], pv); }

    void startArp() { arpRunning_ = true; arpPendingStart_ = true; arpCounter_ = 0; noteCounter_ = 0; arpOrigin_ = freePpq_; }
    void stopArp()
    {
        arpRunning_ = false; nPend_ = 0;
        for (int i = 0; i < nArpNotes_; ++i) releaseArpVoice(arpNotes_[i]);
        nArpNotes_ = 0;
    }
    void releaseArpVoice(const ArpNote& a)
    {
        Voice& v = voices_[a.voice];
        if (v.active && v.serial == a.serial && v.gateOn) { v.gateOn = false; v.amp.gate(false); v.fenv.gate(false); v.penv.gate(false); }
    }

    static int logicalStep(double pos, float swing)
    {
        const double pair = std::floor(pos * 0.5);
        const double within = pos - pair * 2.0;
        return (int)pair * 2 + (within >= 1.0 + swing * 0.5 ? 1 : 0);
    }
    static int patternPos(int c, int size, int loop)
    {
        size = std::max(1, size); loop = std::max(0, std::min(size - 1, loop));
        if (c < size) return c;
        return loop + (c - size) % (size - loop);
    }

    void runArp(const float* pv, double ppq, bool playing, int n, double bpm)
    {
        if (nPool_ == 0)
        {
            if (arpRunning_) { arpRunning_ = false; for (int i = 0; i < nArpNotes_; ++i) releaseArpVoice(arpNotes_[i]); nArpNotes_ = 0; nPend_ = 0; }
            return;
        }
        if (!arpRunning_) startArp();
        const double stepBeats = divisionBeats((int)pv[kArpRate]);
        const float swing = pv[kArpSwing];
        const double pos = (playing ? ppq : (ppq - arpOrigin_)) / stepBeats;
        const double posEnd = pos + (double)n * bpm / (60.0 * sr_) / stepBeats;
        const int s0 = logicalStep(pos, swing), s1 = logicalStep(posEnd, swing);
        if (arpPendingStart_)
        {
            arpPendingStart_ = false;
            const double frac = pos - std::floor(pos);
            if (playing && frac > 0.3) { arpLastStep_ = s0; }       // wait for the next grid step
            else { arpLastStep_ = s0; fireStep(pv, 0, stepBeats, bpm); }
        }
        if (s1 != arpLastStep_ && s1 > arpLastStep_)
        {
            // fire at the frame where the boundary falls
            const double bpos = (double)s1 + ((s1 & 1) ? swing * 0.5 : 0.0);
            int delay = (int)((bpos - pos) * stepBeats * 60.0 / bpm * sr_);
            delay = std::max(0, std::min(n - 1, delay));
            arpLastStep_ = s1;
            fireStep(pv, delay, stepBeats, bpm);
        }
        else if (s1 < arpLastStep_) arpLastStep_ = s1;   // transport jumped back
    }

    void fireStep(const float* pv, int delay, double stepBeats, double bpm)
    {
        const int size = (int)pv[kArpSize];
        const int p = patternPos(arpCounter_++, size, (int)pv[kArpLoop]);
        arpPosOut.store(p, std::memory_order_relaxed);
        if (pv[kArpOnBase + p] < 0.5f) return;
        const int oct = (int)pv[kArpOctBase + p], semi = (int)pv[kArpSemiBase + p];
        const float svel = pv[kArpVelBase + p] / 127.0f;
        const double lenSteps = pv[kArpLenBase + p] / 4.0 * pv[kArpLen];
        const int len = std::max(32, (int)(lenSteps * stepBeats * 60.0 / bpm * sr_));
        // expanded pool (octave range)
        int sorted[32]; float sv[32]; const int np = nPool_;
        for (int i = 0; i < np; ++i) { sorted[i] = pool_[i]; sv[i] = poolVel_[i]; }
        const int mode = (int)pv[kArpMode];
        if (mode != 5)   // sort ascending unless "Order"
            for (int i = 1; i < np; ++i) for (int j = i; j > 0 && sorted[j - 1] > sorted[j]; --j) { std::swap(sorted[j - 1], sorted[j]); std::swap(sv[j - 1], sv[j]); }
        const int octs = (int)pv[kArpOct] + 1;
        int ex[128]; float exv[128]; int ne = 0;
        for (int o = 0; o < octs; ++o) for (int i = 0; i < np && ne < 128; ++i) { ex[ne] = sorted[i] + 12 * o; exv[ne] = sv[i]; ++ne; }
        const int shift = oct * 12 + semi;
        if (mode == 6)
        {   // Poly: whole chord, optional strum
            const int strum = (int)(pv[kArpStrum] * 0.06f * sr_);
            for (int i = 0; i < ne; ++i) queue(ex[i] + shift, exv[i] * svel, delay + i * strum, len);
            return;
        }
        int idx = 0;
        const int c = noteCounter_++;
        switch (mode)
        {
            case 0: case 5: idx = c % ne; break;
            case 1: idx = ne - 1 - (c % ne); break;
            case 2: { const int L = ne > 1 ? 2 * ne - 2 : 1; const int k = c % L; idx = k < ne ? k : L - k; break; }
            case 3: { const int L = ne > 1 ? 2 * ne - 2 : 1; const int k = c % L; idx = k < ne ? ne - 1 - k : k - ne + 1; break; }
            default: idx = (int)(rng_.uni() * (float)ne) % ne; break;
        }
        queue(ex[idx] + shift, exv[idx] * svel, delay, len);
    }

    void queue(int note, float vel, int delay, int len)
    {
        if (nPend_ < 64) pend_[nPend_++] = { note, vel, delay, len };
    }

    void runPending(int n, const float* pv)
    {
        // note-offs for running arp notes
        int w = 0;
        for (int i = 0; i < nArpNotes_; ++i)
        {
            arpNotes_[i].framesLeft -= n;
            if (arpNotes_[i].framesLeft <= 0) releaseArpVoice(arpNotes_[i]);
            else arpNotes_[w++] = arpNotes_[i];
        }
        nArpNotes_ = w;
        // note-ons whose time has come (block resolution, at most 16 samples late)
        w = 0;
        for (int i = 0; i < nPend_; ++i)
        {
            if (pend_[i].delay < n)
            {
                // mono / legato arps: cut the previous note
                if ((int)pv[kPolyMode] != 0) { for (int k = 0; k < nArpNotes_; ++k) releaseArpVoice(arpNotes_[k]); nArpNotes_ = 0; }
                const int vi = startVoice(pend_[i].note, std::max(0.05f, pend_[i].vel), -1, pv);
                if (nArpNotes_ < 64) arpNotes_[nArpNotes_++] = { vi, voices_[vi].serial, pend_[i].len + pend_[i].delay };
            }
            else { pend_[i].delay -= n; pend_[w++] = pend_[i]; }
        }
        nPend_ = w;
    }

    // ================================================================== trance gate
    void applyGate(float* bl, float* br, int n, const float* pv, double ppq, bool playing, double beatsPerFrame)
    {
        const double stepBeats = divisionBeats((int)pv[kGateRate]);
        const float swing = pv[kGateSwing], width = pv[kGateWidth], mix = pv[kGateMix];
        const int size = (int)pv[kGateSize], loop = (int)pv[kGateLoop];
        const bool st = pv[kGateStereo] >= 0.5f;
        const double stepSec = stepBeats * 60.0 / (beatsPerFrame * sr_ * 60.0);
        const float smooth = std::max(0.0004f, (float)(pv[kGateCont] * stepSec * 0.5));
        const float k = 1.0f - std::exp(-1.0f / (smooth * sr_));
        const double base = playing ? ppq : (ppq - gateOrigin_);
        int lastP = -1;
        for (int i = 0; i < n; ++i)
        {
            const double pos = (base + (double)i * beatsPerFrame) / stepBeats;
            const int ls = logicalStep(std::max(0.0, pos), swing);
            const double bpos = (double)ls + ((ls & 1) ? swing * 0.5 : 0.0);
            const double stepLen = (ls & 1) ? 1.0 - swing * 0.5 : 1.0 + swing * 0.5;
            const float frac = (float)((pos - bpos) / stepLen);
            const int p = patternPos(std::max(0, ls), size, loop);
            lastP = p;
            const bool open = frac < width;
            const float tl = (pv[kGate1Base + p] >= 0.5f && open) ? 1.0f : 0.0f;
            const float tr = st ? ((pv[kGate2Base + p] >= 0.5f && open) ? 1.0f : 0.0f) : tl;
            gateL_ += k * (tl - gateL_); gateR_ += k * (tr - gateR_);
            bl[i] *= 1.0f - mix * (1.0f - gateL_);
            br[i] *= 1.0f - mix * (1.0f - gateR_);
        }
        if (lastP >= 0) gatePosOut.store(lastP, std::memory_order_relaxed);
    }

    // ================================================================== state
    float sr_ = 44100.0f;
    Voice voices_[kVoices];
    float ksMem_[kVoices][kMaxUnison][kKSLen] = {};
    uint32_t serial_ = 0, ageCounter_ = 0;
    float glideFrom_ = -1;
    int lastNote_ = -1;

    int held_[16] = {}; float heldVel_[16] = {}; int nHeld_ = 0;
    bool sustain_ = false, sustained_[128] = {};
    float bend_ = 0, mod_ = 0, vibPh_ = 0;
    float freeLfo_[3] = {}, lastFreePh_[3] = {}, freeHold_[3][2] = {}, lfoHzCache_[3] = { 1, 1, 1 };
    Rng rng_;
    NoteMod mods_[129];

    int pool_[32] = {}, poolKey_[32] = {}; float poolVel_[32] = {}; int nPool_ = 0;
    bool arpRunning_ = false, arpPendingStart_ = false;
    int arpCounter_ = 0, noteCounter_ = 0, arpLastStep_ = 0;
    double arpOrigin_ = 0, gateOrigin_ = 0, freePpq_ = 0;
    Pend pend_[64]; int nPend_ = 0;
    ArpNote arpNotes_[64]; int nArpNotes_ = 0;
    float gateL_ = 1, gateR_ = 1;
};

} // namespace ch

#endif
