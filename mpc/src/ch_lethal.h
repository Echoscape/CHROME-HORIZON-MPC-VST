// ch_lethal.h - reads Lethal preset files and maps them onto Chrome Horizon.
//
// SPDX-License-Identifier: MIT
//
// File formats (all read-only; nothing is written back):
//   .fxp  VST program: "CcnK"/"FPCh" header, then a chunk tree starting at "TMFD".
//         A chunk is a 4-byte reversed tag (short tags are NUL-padded), a little-endian u32 length
//         and the payload. A single 0 pad byte may precede a chunk. List chunks (Step, Chan, Fx)
//         start with an 8-byte header followed by ELEM chunks. Values are NUL-terminated ASCII
//         strings such as "502.6ms", "-3.0 dB", "+20000 Hz", "1/16", "true".
//   .arp  arpeggiator pattern (same chunk tree, ARPB root)
//   .tgp  trance-gate pattern (same chunk tree, GATE root)
//   .fxi  effect preset, UTF-16 INI text: [Global] type=Reverb  [Parameters] size=83% ...
//
// The sample audio (.lms) is never read: Chrome Horizon picks one of its own sound models from
// the sample's NAME (plus the preset and folder names).
//
// Where the library is looked for (first hit wins):
//   $CH_LETHAL_PATH (desktop testing), <plugin folder>/Content/Lethal,
//   <drive>/Lethal, <drive>/VST Sound Banks/Lethal, <drive>/Expansions/Lethal,
//   and the same three on every other drive mounted next to the plugin's drive.
//
// Not realtime-safe: used from the worker thread and the UI thread only.

#ifndef CH_LETHAL_H
#define CH_LETHAL_H

#include "mpc_resources.h"
#include "ch_params.h"
#include "ch_osc.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#if !defined(_WIN32)
  #include <dirent.h>
  #include <sys/stat.h>
#endif

namespace ch {
namespace lethal {

inline std::string lower(std::string s) { for (char& c : s) c = (char)std::tolower((unsigned char)c); return s; }
inline bool lessNC(const std::string& a, const std::string& b) { return lower(a) < lower(b); }
inline bool endsWithNC(const std::string& s, const char* suf) { const size_t n = std::strlen(suf); return s.size() >= n && lower(s.substr(s.size() - n)) == suf; }

// =============================================================== chunk tree
struct Node
{
    std::string tag, value;
    std::vector<Node> kids;
    bool branch = false;
    const Node* child(const char* t) const { for (const Node& k : kids) if (k.tag == t) return &k; return nullptr; }
    std::string str(const char* t, const char* def = "") const { const Node* c = child(t); return (c && !c->branch) ? c->value : std::string(def); }
    bool has(const char* t) const { return child(t) != nullptr; }
};

namespace detail {
struct Chunk { std::string tag; size_t off, len; };

inline bool isTag(const uint8_t* b)
{
    int s = 0, e = 4;
    while (s < 4 && b[s] == 0) ++s;
    while (e > s && b[e - 1] == 0) --e;
    if (e - s < 2) return false;
    for (int i = s; i < e; ++i)
    {
        const uint8_t c = b[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == ' ')) return false;
    }
    return true;
}
inline uint32_t u32(const uint8_t* p) { return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }

// Backtracking chunk-sequence parser (mirrors the reference Python tool).
inline bool parseSeq(const uint8_t* b, size_t off, size_t end, std::vector<Chunk>& out, int depth = 0)
{
    if (depth > 4000) return false;
    if (off + 1 >= end) return true;
    size_t cands[2]; int nc = 0;
    if (b[off] == 0) cands[nc++] = off + 1;
    cands[nc++] = off;
    for (int c = 0; c < nc; ++c)
    {
        const size_t o = cands[c];
        if (o + 8 > end || !isTag(b + o)) continue;
        const size_t n = u32(b + o + 4);
        if (o + 8 + n > end) continue;
        const size_t keep = out.size();
        std::string tag;
        for (int i = 3; i >= 0; --i) if (b[o + (size_t)i] != 0) tag.push_back((char)b[o + (size_t)i]);
        out.push_back({ tag, o + 8, n });
        if (parseSeq(b, o + 8 + n, end, out, depth + 1)) return true;
        out.resize(keep);
    }
    return false;
}

inline void build(const uint8_t* b, size_t len, std::vector<Node>& out, int depth = 0)
{
    std::vector<Chunk> cs;
    if (!parseSeq(b, 0, len, cs) || depth > 16) return;
    for (const Chunk& c : cs)
    {
        Node nd; nd.tag = c.tag;
        const uint8_t* body = b + c.off;
        std::vector<Chunk> probe;
        if (c.len >= 8 && parseSeq(body, 0, c.len, probe) && !probe.empty())
        { nd.branch = true; build(body, c.len, nd.kids, depth + 1); }
        else if (c.len >= 16 && (probe.clear(), parseSeq(body, 8, c.len, probe)) && !probe.empty())
        { nd.branch = true; build(body + 8, c.len - 8, nd.kids, depth + 1); }
        else
        {
            if (c.len > 2 && body[1] == 0 && body[0] != 0)
            { for (size_t i = 0; i + 1 < c.len; i += 2) { if (body[i] == 0 && body[i + 1] == 0) break; nd.value.push_back((char)body[i]); } }
            else { for (size_t i = 0; i < c.len && body[i] != 0; ++i) nd.value.push_back((char)body[i]); }
        }
        out.push_back(std::move(nd));
    }
}
} // namespace detail

// Loads a TMFD file (.fxp/.arp/.tgp); root holds the top-level chunks (PROG, ARPB, GATE ...).
inline bool loadTree(const std::string& path, Node& root)
{
    std::vector<uint8_t> b;
    if (!mpc::readFile(path, b) || b.size() < 16) return false;
    size_t i = 0;
    for (; i + 8 <= b.size(); ++i) if (std::memcmp(&b[i], "TMFD", 4) == 0) break;
    if (i + 8 > b.size()) return false;
    const size_t n = std::min<size_t>(detail::u32(&b[i + 4]), b.size() - (i + 8));
    if (n < 8) return false;
    root = Node(); root.branch = true;
    detail::build(&b[i + 12], n - 4, root.kids);
    return !root.kids.empty();
}

// =============================================================== value helpers
inline float num(const std::string& s, float def = 0.0f)
{
    const char* p = s.c_str();
    while (*p == ' ' || *p == '+') ++p;
    char* e = nullptr;
    const double v = std::strtod(p, &e);
    return e == p ? def : (float)v;
}
inline float ms(const std::string& s, float def)
{
    if (s.empty()) return def;
    const float v = num(s, def);
    const std::string l = lower(s);
    if (endsWithNC(l, "ms")) return v;
    if (!l.empty() && l.back() == 's') return v * 1000.0f;
    return v;
}
inline bool truth(const std::string& s) { return lower(s) == "true" || s == "1" || lower(s) == "on"; }
inline int division(const std::string& s, int def)
{
    std::string t = s; t.erase(std::remove(t.begin(), t.end(), ' '), t.end());
    for (int i = 0; i < kNumDivisions; ++i) if (t == divisionNames()[i]) return i;
    if (t.size() > 1 && (t.back() == 'D' || t.back() == 'd')) { t.back() = '.'; for (int i = 0; i < kNumDivisions; ++i) if (t == divisionNames()[i]) return i; }
    return def;
}
inline int nearestDivisionForHz(float hz, double bpm = 120.0)
{
    int best = 10; double bd = 1e9;
    for (int i = 0; i < kNumDivisions; ++i) { const double h = bpm / 60.0 / divisionBeats(i); const double d = std::fabs(std::log(h / std::max(0.001f, hz))); if (d < bd) { bd = d; best = i; } }
    return best;
}

// =============================================================== sample name -> model
struct ModelGuess { int model; float shape; };
inline ModelGuess guessModel(const std::string& sample, const std::string& preset, const std::string& folder)
{
    struct K { const char* w; int m; float shape; };
    static const K keys[] = {
        { "kick", M_KICK, 0.4f }, { "bassdrum", M_KICK, 0.4f }, { "impact", M_KICK, 0.9f }, { "snare", M_SNARE, 0.5f }, { "clap", M_CLAP, 0.4f },
        { "hihat", M_HAT, 0.1f }, { "hi hat", M_HAT, 0.1f }, { "hat", M_HAT, 0.1f }, { "crash", M_CYMBAL, 0.6f }, { "ride", M_CYMBAL, 0.3f },
        { "cymbal", M_CYMBAL, 0.5f },
        { "sid", M_SID, 0.6f }, { "c64", M_SID, 0.6f }, { "64 ", M_SID, 0.6f }, { "gameboy", M_CHIP_PULSE, 0.3f }, { "game boy", M_CHIP_PULSE, 0.3f },
        { "nes ", M_CHIP_PULSE, 0.1f }, { "8bit", M_CHIP_PULSE, 0.3f }, { "8-bit", M_CHIP_PULSE, 0.3f }, { "8 bit", M_CHIP_PULSE, 0.3f },
        { "chiptri", M_CHIP_TRI, 0.2f }, { "chip", M_CHIP_PULSE, 0.25f }, { "arcade", M_CHIP_PULSE, 0.9f }, { "retro", M_CHIP_PULSE, 0.3f },
        { "reese", M_REESE, 0.5f }, { "hoover", M_HOOVER, 0.5f }, { "808", M_SUB, 0.45f }, { "sub", M_SUB, 0.15f },
        { "bell", M_FM_BELL, 0.5f }, { "chime", M_FM_BELL, 0.3f }, { "glock", M_MALLET, 0.3f }, { "marimb", M_MALLET, 0.4f }, { "mallet", M_MALLET, 0.5f },
        { "vibra", M_MALLET, 0.2f }, { "xylo", M_MALLET, 0.6f }, { "kalimba", M_MALLET, 0.3f }, { "steel", M_MALLET, 0.7f }, { "tropical", M_MALLET, 0.5f },
        { "music box", M_FM_BELL, 0.2f }, { "celest", M_FM_BELL, 0.2f },
        { "piano", M_PIANO, 0.5f }, { "rhodes", M_FM_KEYS, 0.4f }, { "e-piano", M_FM_KEYS, 0.5f }, { "epiano", M_FM_KEYS, 0.5f }, { "wurli", M_FM_KEYS, 0.7f },
        { "keys", M_FM_KEYS, 0.5f }, { "organ", M_ORGAN, 0.5f }, { "m1 ", M_ORGAN, 0.6f },
        { "guitar", M_GUITAR, 0.5f }, { "fretless", M_FM_BASS, 0.3f }, { "harp", M_PLUCK, 0.6f }, { "pizz", M_PLUCK, 0.4f }, { "koto", M_PLUCK, 0.7f },
        { "sitar", M_PLUCK, 0.8f }, { "pluck", M_PLUCK, 0.55f }, { "perc", M_DRUMKIT, 0.5f }, { "drum", M_DRUMKIT, 0.5f }, { " tom", M_DRUMKIT, 0.5f },
        { "choir", M_CHOIR, 0.3f }, { "vox", M_CHOIR, 0.2f }, { "vocal", M_CHOIR, 0.2f }, { "voice", M_CHOIR, 0.3f }, { "aah", M_CHOIR, 0.0f },
        { "ooh", M_CHOIR, 0.9f }, { "alto", M_CHOIR, 0.4f }, { "atmos", M_CHOIR, 0.6f },
        { "string", M_STRINGS, 0.5f }, { "violin", M_STRINGS, 0.6f }, { "cello", M_STRINGS, 0.3f }, { "orch", M_STRINGS, 0.6f },
        { "brass", M_BRASS, 0.5f }, { "horn", M_BRASS, 0.4f }, { "trumpet", M_BRASS, 0.7f }, { "sax", M_BRASS, 0.6f },
        { "flute", M_FLUTE, 0.3f }, { "whistle", M_FLUTE, 0.1f }, { "pan flute", M_FLUTE, 0.5f },
        { "uplift", M_NOISE, 0.2f }, { "downlift", M_NOISE, 0.2f }, { "riser", M_NOISE, 0.2f }, { "sweep", M_NOISE, 0.3f }, { "noise", M_NOISE, 0.0f },
        { "wind", M_NOISE, 0.4f }, { "laser", M_DIGITAL, 0.8f }, { "zap", M_DIGITAL, 0.8f }, { "digital", M_DIGITAL, 0.5f }, { "wave", M_DIGITAL, 0.3f },
        { "supersaw", M_SUPERSAW, 0.55f }, { "super saw", M_SUPERSAW, 0.55f }, { "hardstyle", M_SUPERSAW, 0.8f }, { "trance", M_SUPERSAW, 0.6f },
        { "square", M_SQUARE, 0.0f }, { "sq ", M_SQUARE, 0.1f }, { "pulse", M_SQUARE, 0.5f }, { "sine", M_SINE, 0.0f }, { "triangle", M_TRIANGLE, 0.0f },
        { "saw", M_SAW, 0.3f }, { "fm", M_FM_BASS, 0.5f },
        { "pad", M_STRINGS, 0.7f }, { "drone", M_SUPERSAW, 0.4f }, { "future bass", M_SUPERSAW, 0.6f }, { "bass stab", M_SAW, 0.3f }, { "stab", M_SUPERSAW, 0.5f }, { "bass", M_SAW, 0.2f },
        { "lead", M_SAW, 0.35f }, { "synth", M_SUPERSAW, 0.45f } };
    const std::string srcs[3] = { " " + lower(sample) + " ", " " + lower(preset) + " ", " " + lower(folder) + " " };
    for (const std::string& s : srcs)
        for (const K& k : keys)
            if (s.find(k.w) != std::string::npos) return { k.m, k.shape };
    return { M_SUPERSAW, 0.5f };
}

// =============================================================== FX keys
// key names are the .fxi names; preset Par0..ParN map onto them in this order
inline const char* const* fxParOrder(int type, int& n)
{
    static const char* bc[] = { "wet", "dry", "bits", "rate" };
    static const char* chx[] = { "wet", "dry", "delay", "width", "rate" };
    static const char* dl[] = { "wet", "dry", "mode", "delayl", "delayr", "feedback", "low cut", "high cut" };
    static const char* ds[] = { "wet", "dry", "threshold", "feedback" };
    static const char* eq[] = { "wet", "dry", "high cut", "high gain", "mid gain", "low cut", "low gain" };
    static const char* ph[] = { "wet", "dry", "rate", "feedback", "spread" };
    static const char* rv[] = { "wet", "dry", "size", "predelay", "decay", "density", "damping", "lowcut", "bandwidth", "early mix" };
    switch (type)
    {
        case FX_BITCRUSHER: n = 4; return bc;  case FX_CHORUS: n = 5; return chx; case FX_DELAY: n = 8; return dl;
        case FX_DISTORTION: n = 4; return ds;  case FX_EQ: n = 7; return eq;      case FX_PHASER: n = 5; return ph;
        case FX_REVERB: n = 10; return rv;     default: n = 0; return nullptr;
    }
}
inline int fxTypeFromName(const std::string& s)
{
    const std::string l = lower(s);
    if (l.find("crush") != std::string::npos) return FX_BITCRUSHER;
    if (l.find("chorus") != std::string::npos) return FX_CHORUS;
    if (l.find("delay") != std::string::npos || l.find("echo") != std::string::npos) return FX_DELAY;
    if (l.find("dist") != std::string::npos) return FX_DISTORTION;
    if (l.find("eq") != std::string::npos) return FX_EQ;
    if (l.find("phas") != std::string::npos) return FX_PHASER;
    if (l.find("reverb") != std::string::npos || l.find("verb") != std::string::npos) return FX_REVERB;
    return FX_NONE;
}
inline void setFxKey(int type, std::string key, const std::string& v, float* pv)
{
    key = lower(key);
    const float x = num(v);
    auto gain = [&](float db) { return std::max(-60.0f, std::min(18.0f, db)); };
    switch (type)
    {
        case FX_BITCRUSHER:
            if (key == "wet") pv[kBcWet] = x; else if (key == "dry") pv[kBcDry] = x;
            else if (key == "bits") pv[kBcBits] = std::max(1.0f, std::min(32.0f, x)); else if (key == "rate") pv[kBcRate] = std::max(0.02f, std::min(1.0f, x));
            break;
        case FX_CHORUS:
            if (key == "wet") pv[kChWet] = x; else if (key == "dry") pv[kChDry] = x; else if (key == "delay") pv[kChDelay] = std::min(1.0f, x);
            else if (key == "width") pv[kChWidth] = x; else if (key == "rate") pv[kChRate] = std::max(0.05f, std::min(20.0f, x));
            break;
        case FX_DELAY:
            if (key == "wet") pv[kDlWet] = x; else if (key == "dry") pv[kDlDry] = x;
            else if (key == "mode") { const std::string l = lower(v); pv[kDlMode] = l.find("ping") != std::string::npos ? 1.0f : (l.find("mono") != std::string::npos ? 2.0f : 0.0f); }
            else if (key == "delayl") pv[kDlL] = (float)division(v, 7); else if (key == "delayr") pv[kDlR] = (float)division(v, 8);
            else if (key == "feedback") pv[kDlFb] = std::min(0.95f, x);
            else if (key == "low cut") pv[kDlLow] = std::max(20.0f, std::min(10000.0f, x)); else if (key == "high cut") pv[kDlHigh] = std::max(500.0f, std::min(20000.0f, x));
            break;
        case FX_DISTORTION:
            if (key == "wet") pv[kDsWet] = x; else if (key == "dry") pv[kDsDry] = x;
            else if (key == "threshold") pv[kDsThresh] = std::max(0.01f, std::min(1.0f, x)); else if (key == "feedback") pv[kDsFb] = std::min(1.0f, x);
            break;
        case FX_EQ:
            if (key == "wet") pv[kEqWet] = x; else if (key == "dry") pv[kEqDry] = x;
            else if (key == "high cut") pv[kEqHiF] = std::max(500.0f, std::min(20000.0f, x)); else if (key == "high gain") pv[kEqHiG] = gain(x);
            else if (key == "mid gain") pv[kEqMidG] = gain(x); else if (key == "low cut") pv[kEqLoF] = std::max(10.0f, std::min(5000.0f, x));
            else if (key == "low gain") pv[kEqLoG] = gain(x);
            break;
        case FX_PHASER:
            if (key == "wet") pv[kPhWet] = x; else if (key == "dry") pv[kPhDry] = x; else if (key == "rate") pv[kPhRate] = std::max(0.02f, std::min(10.0f, x));
            else if (key == "feedback") pv[kPhFb] = x <= 1.0f && v.find('%') == std::string::npos ? x * 100.0f : x; else if (key == "spread") pv[kPhSpread] = x;
            break;
        case FX_REVERB:
            if (key == "wet") pv[kRvWet] = x; else if (key == "dry") pv[kRvDry] = x; else if (key == "size") pv[kRvSize] = x;
            else if (key == "predelay") pv[kRvPre] = std::min(250.0f, ms(v, 0)); else if (key == "decay") pv[kRvDecay] = x;
            else if (key == "density") pv[kRvDensity] = x; else if (key == "damping") pv[kRvDamp] = x;
            else if (key == "lowcut") pv[kRvLow] = std::max(10.0f, std::min(2000.0f, x)); else if (key == "bandwidth") pv[kRvBand] = x;
            else if (key == "early mix") pv[kRvEarly] = x;
            break;
        default: break;
    }
}

// =============================================================== importers
inline int chordFromName(const std::string& s)
{
    const std::string l = lower(s);
    const auto& names = chordNames();
    for (size_t i = 0; i < names.size(); ++i) if (l == lower(names[i])) return (int)i;
    struct A { const char* w; int c; };
    static const A al[] = { { "maj9", 13 }, { "min9", 14 }, { "m9", 14 }, { "maj7", 8 }, { "min7", 9 }, { "m7", 9 }, { "7th", 7 }, { "dom", 7 },
                            { "sus2", 5 }, { "sus4", 6 }, { "sus", 6 }, { "dim", 10 }, { "aug", 11 }, { "add9", 12 }, { "6", 15 },
                            { "fifth", 3 }, { "power", 3 }, { "5th", 3 }, { "oct", 4 }, { "minor", 2 }, { "min", 2 }, { "major", 1 }, { "maj", 1 } };
    for (const A& a : al) if (l.find(a.w) != std::string::npos) return a.c;
    return 0;
}
inline int arpModeFromName(const std::string& s)
{
    const std::string l = lower(s);
    if (l.find("poly") != std::string::npos || l.find("chord") != std::string::npos) return 6;
    if (l.find("rand") != std::string::npos || l.find("rnd") != std::string::npos) return 4;
    if (l.find("order") != std::string::npos || l.find("play") != std::string::npos || l.find("as ") != std::string::npos) return 5;
    const size_t u = l.find("up"), d = l.find("down");
    if (u != std::string::npos && d != std::string::npos) return u < d ? 2 : 3;
    if (d != std::string::npos) return 1;
    return 0;
}
inline int lfoWaveFromName(const std::string& s)
{
    const std::string l = lower(s);
    if (l.find("sin") != std::string::npos) return 0;
    if (l.find("tri") != std::string::npos) return 1;
    if (l.find("squ") != std::string::npos || l.find("puls") != std::string::npos) return 2;
    if (l.find("rev") != std::string::npos || l.find("down") != std::string::npos || l.find("ramp") != std::string::npos) return 4;
    if (l.find("saw") != std::string::npos) return 3;
    if (l.find("smooth") != std::string::npos) return 6;
    if (l.find("rand") != std::string::npos || l.find("s&h") != std::string::npos || l.find("sample") != std::string::npos) return 5;
    return 0;
}

inline void applyArp(const Node& a, float* pv, bool withEnable)
{
    if (withEnable && a.has("enab")) pv[kArpOn] = truth(a.str("enab")) ? 1.0f : 0.0f;
    if (a.has("Hold")) pv[kArpHold] = truth(a.str("Hold")) ? 1.0f : 0.0f;
    if (a.has("Mode")) pv[kArpMode] = (float)arpModeFromName(a.str("Mode"));
    if (a.has("Size")) pv[kArpSize] = std::max(1.0f, std::min((float)kSteps, num(a.str("Size"), 16)));
    if (a.has("Rate")) pv[kArpRate] = (float)division(a.str("Rate"), 10);
    if (a.has("Leng")) pv[kArpLen] = std::max(0.05f, std::min(2.0f, num(a.str("Leng"), 1)));
    if (a.has("Octa")) pv[kArpOct] = std::max(0.0f, std::min(3.0f, num(a.str("Octa"), 0)));
    if (a.has("Stru")) pv[kArpStrum] = std::max(0.0f, std::min(1.0f, num(a.str("Stru"), 0)));
    if (a.has("Shuf")) pv[kArpSwing] = std::max(0.0f, std::min(1.0f, std::fabs(num(a.str("Shuf"), 0))));
    if (a.has("Loop")) pv[kArpLoop] = std::max(0.0f, std::min((float)kSteps - 1, num(a.str("Loop"), 0)));
    const Node* st = a.child("Step");
    if (st)
    {
        int i = 0;
        for (const Node& e : st->kids)
        {
            if (i >= kSteps) break;
            if (e.has("On")) pv[kArpOnBase + i] = truth(e.str("On")) ? 1.0f : 0.0f;
            if (e.has("Octa")) pv[kArpOctBase + i] = std::max(-3.0f, std::min(3.0f, num(e.str("Octa"))));
            if (e.has("Semi")) pv[kArpSemiBase + i] = std::max(-12.0f, std::min(12.0f, num(e.str("Semi"))));
            if (e.has("Leng")) pv[kArpLenBase + i] = std::max(1.0f, std::min(16.0f, num(e.str("Leng"), 4)));
            if (e.has("Vel")) pv[kArpVelBase + i] = std::max(0.0f, std::min(127.0f, num(e.str("Vel"), 100)));
            ++i;
        }
    }
}
inline void applyGate(const Node& g, float* pv, bool withEnable)
{
    if (withEnable && g.has("enab")) pv[kGateOn] = truth(g.str("enab")) ? 1.0f : 0.0f;
    if (g.has("Hold")) pv[kGateHold] = truth(g.str("Hold")) ? 1.0f : 0.0f;
    if (g.has("Ster")) pv[kGateStereo] = truth(g.str("Ster")) ? 1.0f : 0.0f;
    if (g.has("Size")) pv[kGateSize] = std::max(1.0f, std::min((float)kSteps, num(g.str("Size"), 16)));
    if (g.has("Rate")) pv[kGateRate] = (float)division(g.str("Rate"), 10);
    if (g.has("Mix")) pv[kGateMix] = std::max(0.0f, std::min(1.0f, num(g.str("Mix"), 1)));
    if (g.has("Cont")) pv[kGateCont] = std::max(0.0f, std::min(1.0f, num(g.str("Cont"), 0.3f)));
    if (g.has("Widt")) pv[kGateWidth] = std::max(0.05f, std::min(1.0f, num(g.str("Widt"), 1)));
    if (g.has("Shuf")) pv[kGateSwing] = std::max(0.0f, std::min(1.0f, std::fabs(num(g.str("Shuf"), 0))));
    if (g.has("Loop")) pv[kGateLoop] = std::max(0.0f, std::min((float)kSteps - 1, num(g.str("Loop"), 0)));
    const Node* ch = g.child("Chan");
    if (ch)
    {
        int c = 0;
        for (const Node& e : ch->kids)
        {
            if (c >= 2) break;
            const Node* st = e.child("Step");
            if (st) { int i = 0; for (const Node& s : st->kids) { if (i >= kSteps) break; if (s.has("On")) pv[(c ? kGate2Base : kGate1Base) + i] = truth(s.str("On")) ? 1.0f : 0.0f; ++i; } }
            ++c;
        }
    }
}

inline void applyEnv(const Node* e, float* pv, int atk, int dcy, int sus, int rel, int atkSh, int dcySh, int relSh)
{
    if (!e) return;
    pv[atk] = std::max(0.1f, ms(e->str("Atck"), pv[atk])); pv[dcy] = std::max(0.1f, ms(e->str("Dcy"), pv[dcy]));
    pv[sus] = num(e->str("Sust"), pv[sus]); pv[rel] = std::max(0.1f, ms(e->str("Rel"), pv[rel]));
    if (atkSh >= 0) { pv[atkSh] = num(e->str("Atsh"), pv[atkSh]); pv[dcySh] = num(e->str("DcSh"), pv[dcySh]); pv[relSh] = num(e->str("ReSh"), pv[relSh]); }
    for (int i : { atk, dcy, rel }) pv[i] = std::min(40000.0f, pv[i]);
}

inline void applyLfo(const Node* l, float* pv, int base)
{
    if (!l) return;
    float d = num(l->str("Dpth"), 0);
    if (base == kL1Depth) d = std::max(0.0f, std::min(100.0f, d));
    else if (base == kL2Depth) d = std::max(-2400.0f, std::min(2400.0f, d));
    else d = std::max(-20000.0f, std::min(20000.0f, d));
    pv[base] = d;
    const float hz = std::max(0.02f, std::min(40.0f, num(l->str("Rate"), pv[base + 1])));
    pv[base + 1] = hz;
    pv[base + 2] = (float)lfoWaveFromName(l->str("Type"));
    const bool tempo = lower(l->str("Mode")) == "tempo";
    pv[base + 3] = tempo ? 1.0f : 0.0f;
    pv[base + 4] = (float)nearestDivisionForHz(hz);
    pv[base + 5] = lower(l->str("Sync", "Key")) == "key" ? 0.0f : 1.0f;
    pv[base + 6] = std::max(0.0f, std::min(1.0f, num(l->str("Pos"), 0)));
    pv[base + 7] = std::min(5000.0f, ms(l->str("FdIn"), 0));
}

// Fills pv (plain values, pre-filled with defaults) from a Lethal .fxp. info gets a short
// "sample -> model" description.
inline bool importPreset(const std::string& path, const std::string& folderName, float* pv, std::string& name, std::string& info)
{
    Node root;
    if (!loadTree(path, root)) return false;
    const Node* p = root.child("PROG");
    if (!p) return false;
    name = p->str("NAME");
    if (p->has("Volu")) pv[kVolume] = std::max(-48.0f, std::min(12.0f, num(p->str("Volu"))));
    pv[kChord] = (float)chordFromName(p->str("Chor", "Note"));
    pv[kPlay] = lower(p->str("Play")).find("rev") != std::string::npos ? 1.0f : 0.0f;
    if (const Node* s = p->child("Ster")) { pv[kStereoOn] = truth(s->str("enab")); pv[kWidth] = std::min(200.0f, num(s->str("widt"), 100)); pv[kHaas] = num(s->str("dela"), 0); }
    if (const Node* s = p->child("Driv")) { pv[kDriveOn] = truth(s->str("enab")); pv[kDriveAmt] = std::max(0.0f, std::min(1.0f, num(s->str("amou")))); }
    if (const Node* s = p->child("Shin")) { pv[kShineOn] = truth(s->str("enab")); pv[kShineAmt] = std::max(-1.0f, std::min(1.0f, num(s->str("amou")))); }

    std::string sample;
    if (const Node* t = p->child("Tone"))
    {
        sample = t->str("OSC");
        const size_t sl = sample.find_last_of("\\/"); if (sl != std::string::npos) sample = sample.substr(sl + 1);
        if (endsWithNC(sample, ".lms")) sample = sample.substr(0, sample.size() - 4);
        if (const Node* a = t->child("Amp"))
        {
            pv[kAmpLevel] = std::max(-48.0f, std::min(12.0f, num(a->str("Lvl"), -3)));
            pv[kPan] = std::max(-1.0f, std::min(1.0f, num(a->str("Pan"))));
            pv[kVelo] = std::max(0.0f, std::min(1.0f, num(a->str("Velo"), 1)));
            applyEnv(a->child("Aeg"), pv, kAAtk, kADcy, kASus, kARel, kAAtkSh, kADcySh, kARelSh);
        }
        if (const Node* pt = t->child("PTCH"))
        {
            const std::string k = lower(pt->str("KScl"));
            pv[kKeyScale] = k.find("fix") != std::string::npos || k.find("off") != std::string::npos ? 1.0f : (k.find("half") != std::string::npos ? 2.0f : 0.0f);
            int tune = (int)std::lround(num(pt->str("Tune")));
            int oct = 0; while (tune > 24) { tune -= 12; ++oct; } while (tune < -24) { tune += 12; --oct; }
            pv[kTune] = (float)tune; pv[kOscOct] = (float)std::max(-3, std::min(3, oct));
            if (const Node* e = pt->child("Env"))
            {
                applyEnv(e, pv, kPAtk, kPDcy, kPSus, kPRel, -1, -1, -1);
                pv[kPEnvAmt] = std::max(-4800.0f, std::min(4800.0f, num(e->str("Lvl"))));
            }
        }
        if (const Node* f = t->child("Filt"))
        {
            pv[kCutoff] = std::max(10.0f, std::min(20000.0f, num(f->str("Ctof"), 20000)));
            pv[kRes] = std::max(0.0f, std::min(1.0f, num(f->str("Res"))));
            const std::string ty = lower(f->str("Type", "LowPass"));
            pv[kFType] = ty.find("high") != std::string::npos ? 1.0f : ty.find("band") != std::string::npos ? 2.0f : ty.find("notch") != std::string::npos ? 3.0f : ty.find("off") != std::string::npos || ty.find("none") != std::string::npos ? 4.0f : 0.0f;
            pv[kFDrive] = std::max(0.0f, std::min(1.0f, num(f->str("Drv"))));
            const int sl2 = (int)num(f->str("Slpe"), 24);
            pv[kSlope] = sl2 <= 6 ? 0.0f : (sl2 <= 12 ? 1.0f : 2.0f);
            pv[kFVel] = std::max(-20000.0f, std::min(20000.0f, num(f->str("Velo"))));
            if (const Node* e = f->child("Env"))
            {
                applyEnv(e, pv, kFAtk, kFDcy, kFSus, kFRel, kFAtkSh, kFDcySh, kFRelSh);
                pv[kFEnvAmt] = std::max(-20000.0f, std::min(20000.0f, num(e->str("Lvl"))));
                pv[kFV2D] = std::max(0.0f, std::min(1.0f, num(e->str("V2D"))));
                pv[kFKf2D] = std::max(-1.0f, std::min(1.0f, num(e->str("Kf2D"))));
            }
        }
        if (const Node* po = t->child("Poly"))
        {
            const std::string m = lower(po->str("poly", "Poly"));
            pv[kPolyMode] = m.find("legato") != std::string::npos ? 2.0f : (m.find("mono") != std::string::npos ? 1.0f : 0.0f);
            pv[kGlide] = std::min(3000.0f, ms(po->str("glid"), 0));
            pv[kUnison] = std::max(1.0f, std::min(4.0f, num(po->str("unis"), 1)));
            pv[kDetune] = std::max(0.0f, std::min(100.0f, num(po->str("detu"), 0)));
        }
        if (const Node* v = t->child("Vibr")) { pv[kVibOn] = truth(v->str("enab")); pv[kVibRate] = std::max(0.1f, std::min(15.0f, num(v->str("rate"), 3))); pv[kVibDepth] = std::min(200.0f, std::fabs(num(v->str("dept")))); }
        if (const Node* nz = t->child("Nois"))
        {
            pv[kNoiseOn] = truth(nz->str("enab")); pv[kNoiseAmt] = std::min(100.0f, num(nz->str("amou")));
            const std::string ty = lower(nz->str("type"));
            pv[kNoiseType] = ty.find("pink") != std::string::npos ? 1.0f : ty.find("brown") != std::string::npos || ty.find("red") != std::string::npos ? 2.0f :
                             ty.find("blue") != std::string::npos ? 3.0f : ty.find("violet") != std::string::npos || ty.find("purple") != std::string::npos ? 4.0f : 0.0f;
        }
    }
    applyLfo(p->child("AmpL"), pv, kL1Depth);
    applyLfo(p->child("Pitc"), pv, kL2Depth);
    // note: the filter LFO and the tone's filter share the tag "Filt"; the LFO is the PROG-level one
    for (const Node& k : p->kids) if (k.tag == "Filt" && k.has("Dpth")) applyLfo(&k, pv, kL3Depth);
    if (const Node* a = p->child("Arp")) applyArp(*a, pv, true);
    if (const Node* g = p->child("Gate")) applyGate(*g, pv, true);
    // FX chain
    for (int s = 0; s < kFxSlots; ++s) { pv[kSlot1 + s] = 0; pv[kByp1 + s] = 0; }
    if (const Node* fx = p->child("Effe"))
    {
        pv[kFxOn] = fx->has("enab") ? (float)truth(fx->str("enab")) : 1.0f;
        if (const Node* list = fx->child("Fx"))
        {
            int s = 0;
            for (const Node& e : list->kids)
            {
                if (s >= kFxSlots) break;
                const Node* f = e.child("Fx"); if (!f) f = &e;
                const int type = fxTypeFromName(f->str("Type"));
                pv[kSlot1 + s] = (float)type;
                const std::string byp = f->has("Bypa") ? f->str("Bypa") : f->str("bypa");
                pv[kByp1 + s] = truth(byp) ? 1.0f : 0.0f;
                int n = 0; const char* const* order = fxParOrder(type, n);
                for (int i = 0; i < n; ++i)
                {
                    char tag[8]; std::snprintf(tag, sizeof(tag), "Par%d", i);
                    if (f->has(tag)) setFxKey(type, order[i], f->str(tag), pv);
                }
                ++s;
            }
        }
    }
    const ModelGuess g = guessModel(sample, name, folderName);
    pv[kModel] = (float)g.model; pv[kShape] = g.shape * 100.0f; pv[kRing] = 100.0f;
    info = std::string(modelNames()[g.model]) + "  <  " + (sample.empty() ? std::string("?") : sample);
    return true;
}

inline bool importArp(const std::string& path, float* pv)
{
    Node root; if (!loadTree(path, root)) return false;
    for (const Node& k : root.kids) if (k.tag == "ARPB" || k.tag == "Arp") { applyArp(k, pv, false); return true; }
    return false;
}
inline bool importGate(const std::string& path, float* pv)
{
    Node root; if (!loadTree(path, root)) return false;
    for (const Node& k : root.kids) if (k.tag == "GATE" || k.tag == "Gate") { applyGate(k, pv, false); return true; }
    return false;
}
// returns the effect type (FX_NONE on failure)
inline int importFxi(const std::string& path, float* pv)
{
    std::vector<uint8_t> b;
    if (!mpc::readFile(path, b)) return FX_NONE;
    std::string text;
    // UTF-16 LE or BE (with or without BOM), or plain ASCII
    size_t i = 0; bool u16 = false;
    if (b.size() >= 2 && b[0] == 0xFF && b[1] == 0xFE) { i = 2; u16 = true; }
    else if (b.size() >= 2 && b[0] == 0xFE && b[1] == 0xFF) { i = 3; u16 = true; }
    else if (b.size() >= 2 && b[0] == 0) { i = 1; u16 = true; }
    else if (b.size() >= 2 && b[1] == 0) { i = 0; u16 = true; }
    for (; i < b.size(); i += u16 ? 2 : 1) text.push_back((char)b[i]);
    int type = FX_NONE;
    size_t pos = 0;
    while (pos < text.size())
    {
        size_t e = text.find('\n', pos); if (e == std::string::npos) e = text.size();
        std::string line = text.substr(pos, e - pos);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        const size_t eq = line.find('=');
        if (eq != std::string::npos)
        {
            const std::string k = line.substr(0, eq), v = line.substr(eq + 1);
            if (lower(k) == "type") type = fxTypeFromName(v);
            else if (type != FX_NONE) setFxKey(type, k, v, pv);
        }
        pos = e + 1;
    }
    return type;
}

// =============================================================== library
struct Entry { std::string name, path; };
struct Folder { std::string name; std::vector<Entry> files; };
struct Bank { std::string name; std::vector<Folder> folders; };

class Library
{
public:
    std::string root;
    std::vector<Bank> banks;
    std::vector<Entry> arps, gates, fxis;
    int count = 0;

    void build()
    {
        banks.clear(); arps.clear(); gates.clear(); fxis.clear(); count = 0;
        root = findRoot();
        if (root.empty()) return;
        std::vector<std::string> dirs, files;
        list(root, dirs, files, nullptr);
        for (const std::string& d : dirs)
        {
            const std::string base = root + "/" + d;
            const std::string tag = shortTag(d);
            std::vector<std::string> sd, sf;
            list(base, sd, sf, nullptr);
            Bank bk; bk.name = d;
            for (const std::string& s : sd)
            {
                const std::string l = lower(s), sp = base + "/" + s;
                if (l == "presets") scanPresets(sp, bk);
                else if (l == "arp" || l == "arps") collect(sp, ".arp", tag, arps, 0);
                else if (l == "tg" || l == "gate" || l == "gates") collect(sp, ".tgp", tag, gates, 0);
                else if (l == "fx") collect(sp, ".fxi", tag, fxis, 0);
            }
            if (!bk.folders.empty()) banks.push_back(std::move(bk));
        }
    }

    static int pick(float norm, int n) { if (n <= 1) return 0; const int k = (int)std::lround(norm * (float)(n - 1)); return std::max(0, std::min(n - 1, k)); }
    const Bank* bank(float b) const { return banks.empty() ? nullptr : &banks[(size_t)pick(b, (int)banks.size())]; }
    const Folder* folder(float b, float f) const { const Bank* bk = bank(b); return (!bk || bk->folders.empty()) ? nullptr : &bk->folders[(size_t)pick(f, (int)bk->folders.size())]; }
    const Entry* file(float b, float f, float p) const { const Folder* fo = folder(b, f); return (!fo || fo->files.empty()) ? nullptr : &fo->files[(size_t)pick(p, (int)fo->files.size())]; }
    static const Entry* entry(const std::vector<Entry>& v, float n) { return v.empty() ? nullptr : &v[(size_t)pick(n, (int)v.size())]; }

    static std::string shortTag(const std::string& bankName)
    {
        if (lower(bankName).find("core") != std::string::npos) return "CORE";
        const size_t d = bankName.find('-');
        return d != std::string::npos && d <= 4 ? bankName.substr(0, d) : bankName.substr(0, std::min<size_t>(6, bankName.size()));
    }

private:
    static bool isDir(const std::string& p)
    {
#if defined(_WIN32)
        (void)p; return false;
#else
        struct stat st; return stat(p.c_str(), &st) == 0 && S_ISDIR(st.st_mode);
#endif
    }
    static void list(const std::string& path, std::vector<std::string>& dirs, std::vector<std::string>& files, const char* ext)
    {
        dirs.clear(); files.clear();
#if !defined(_WIN32)
        DIR* d = opendir(path.c_str());
        if (d == nullptr) return;
        while (dirent* e = readdir(d))
        {
            const std::string n = e->d_name;
            if (n.empty() || n[0] == '.' || n == "__MACOSX" || lower(n) == "samples") continue;
            bool dir = false;
  #if defined(DT_DIR)
            if (e->d_type == DT_DIR) dir = true;
            else if (e->d_type == DT_UNKNOWN || e->d_type == DT_LNK) dir = isDir(path + "/" + n);
  #else
            dir = isDir(path + "/" + n);
  #endif
            if (dir) dirs.push_back(n);
            else if (ext != nullptr && endsWithNC(n, ext)) files.push_back(n);
        }
        closedir(d);
        std::sort(dirs.begin(), dirs.end(), lessNC);
        std::sort(files.begin(), files.end(), lessNC);
#else
        (void)path; (void)ext;
#endif
    }
    static std::string stem(const std::string& f) { const size_t d = f.find_last_of('.'); return d == std::string::npos ? f : f.substr(0, d); }

    void scanPresets(const std::string& base, Bank& bk)
    {
        std::vector<std::string> dirs, files;
        list(base, dirs, files, ".fxp");
        if (!files.empty())
        {
            Folder f; f.name = "(all)";
            for (const std::string& x : files) { f.files.push_back({ stem(x), base + "/" + x }); ++count; }
            bk.folders.push_back(std::move(f));
        }
        for (const std::string& d : dirs)
        {
            Folder f; f.name = d;
            gather(base + "/" + d, "", f, 0);
            if (!f.files.empty()) { count += (int)f.files.size(); bk.folders.push_back(std::move(f)); }
        }
    }
    void gather(const std::string& dir, const std::string& prefix, Folder& f, int depth)
    {
        std::vector<std::string> dirs, files;
        list(dir, dirs, files, ".fxp");
        for (const std::string& x : files) f.files.push_back({ prefix + stem(x), dir + "/" + x });
        if (depth < 2) for (const std::string& d : dirs) gather(dir + "/" + d, prefix + d + " / ", f, depth + 1);
    }
    void collect(const std::string& dir, const char* ext, const std::string& prefix, std::vector<Entry>& out, int depth)
    {
        std::vector<std::string> dirs, files;
        list(dir, dirs, files, ext);
        for (const std::string& x : files) out.push_back({ prefix + " / " + stem(x), dir + "/" + x });
        if (depth < 2) for (const std::string& d : dirs) collect(dir + "/" + d, ext, prefix + " / " + d, out, depth + 1);
    }

    static std::string findRoot()
    {
        std::vector<std::string> c;
        if (const char* env = std::getenv("CH_LETHAL_PATH")) c.push_back(env);
        c.push_back(mpc::contentPath("Lethal"));
        const std::string pf = mpc::pluginFolder();
        auto addDrive = [&](const std::string& drive) {
            c.push_back(drive + "/Lethal"); c.push_back(drive + "/VST Sound Banks/Lethal"); c.push_back(drive + "/Expansions/Lethal");
        };
        if (!pf.empty())
        {
            std::string drive = pf;
            for (int i = 0; i < 2; ++i) { const size_t k = drive.find_last_of('/'); if (k == std::string::npos || k == 0) break; drive = drive.substr(0, k); }
            addDrive(drive);
            const size_t k = drive.find_last_of('/');
            if (k != std::string::npos && k > 0)
            {
                const std::string parent = drive.substr(0, k);
                std::vector<std::string> ds, fs; list(parent, ds, fs, nullptr);
                for (const std::string& d : ds) if (parent + "/" + d != drive) addDrive(parent + "/" + d);
            }
        }
        for (const std::string& x : c) if (!x.empty() && isDir(x)) return x;
        return std::string();
    }
};

} // namespace lethal
} // namespace ch

#endif
