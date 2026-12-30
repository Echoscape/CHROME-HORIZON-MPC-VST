// ch_page.h - the parameters version 1.1 added: taps, what a page shows, the pad corners and the cables.
//
// SPDX-License-Identifier: MIT
//
// They come after every older parameter, so projects saved with 1.0 keep their order. Factory programs leave them alone.

#ifndef CH_PAGE_H
#define CH_PAGE_H

#include "ch_params.h"

namespace ch {

constexpr int kTaps = 14;               // back / forward for: sound, bank, folder, preset, arp, gate, effect
constexpr int kCables = 6;

enum { padNothing, padGrit, padOctUp, padDarker, padWobble, padBrighter, padOctDown, padFifth, padMorph, padShiver };
inline const std::vector<std::string>& padNames()
{ static const std::vector<std::string> v = { "Nothing", "Grit", "Octave up", "Darker", "Wobble", "Brighter", "Octave down", "Fifth up", "Morph", "Shiver" }; return v; }

enum { srcOff, srcWheel, srcVelocity, srcKey, srcPress, srcPadX, srcPadY, srcRandom, srcSlow, srcBeat, srcCount };
inline const std::vector<std::string>& sourceNames()
{ static const std::vector<std::string> v = { "Nothing", "Mod wheel", "Velocity", "Key", "Pressure", "Pad across", "Pad up", "Chance", "Slow wave", "Beat wave" }; return v; }

enum { dstOff, dstBright, dstRes, dstShape, dstPitch, dstVibrato, dstNoise, dstLevel, dstPan, dstDrive, dstReverb, dstCount };
inline const std::vector<std::string>& targetNames()
{ static const std::vector<std::string> v = { "Nothing", "Cutoff", "Resonance", "Shape", "Pitch", "Vibrato", "Noise", "Level", "Pan", "Drive", "Reverb" }; return v; }

struct PageParams { int sound = -1, tap = -1, arpView = -1, arpLane = -1, gateView = -1, fxView = -1, fxType = -1, glow = -1, padOn = -1, padStyle = -1, padCorner = -1, corner = -1, padX = -1, padY = -1, cable = -1; };

inline PageParams registerPageParams(mpc::Plugin& pl, const std::vector<std::string>& sounds)
{
    using namespace mpc;
    PageParams x;
    auto quiet = [&](Param p) { p.automatable = false; return pl.addParam(p); };
    auto many = [](int n) { std::vector<std::string> v; for (int i = 0; i < n; ++i) v.push_back(std::to_string(i)); return v; };
    std::vector<std::string> names = { "Your own sound" }; names.insert(names.end(), sounds.begin(), sounds.end());
    x.sound = quiet(choiceParam("sound", "Sound", names, 0));
    static const char* const what[7][2] = { { "sound", "Sound" }, { "bank", "Bank" }, { "folder", "Folder" }, { "preset", "Preset" }, { "arp", "Arp File" }, { "gate", "Gate File" }, { "fx", "FX File" } };
    x.tap = pl.numParams();
    for (const auto& w : what)
        for (int d = 0; d < 2; ++d)
        { Param p = boolParam("", "", false); p.id = std::string(w[0]) + (d ? "_next" : "_prev"); p.name = std::string(w[1]) + (d ? " Forward" : " Back"); quiet(p); }
    x.arpView = quiet(choiceParam("arp_view", "Arp View", { "1 to 16", "17 to 32" }, 0));
    x.arpLane = quiet(choiceParam("arp_lane", "Arp Lane", { "Velocity", "Octave", "Semitone", "Length" }, 0));
    x.gateView = quiet(choiceParam("gate_view", "Gate View", { "1 to 16", "17 to 32" }, 0));
    x.fxView = quiet(choiceParam("fx_view", "FX View", { "1", "2", "3", "4", "5", "6" }, 0));
    x.fxType = quiet(choiceParam("vis_fx", "Vis FX", fxTypeNames(), 0));
    x.glow = quiet(choiceParam("vis_glow", "Vis Glow", many(8), 0));
    x.padOn = pl.addParam(boolParam("pad_on", "MPCe Pads", false));
    x.padStyle = pl.addParam(choiceParam("pad_style", "Pad Style", { "Hit", "Slide" }, 0));
    static const char* const cid[4] = { "tl", "tr", "ll", "lr" };
    static const char* const cnm[4] = { "Pad Top Left", "Pad Top Right", "Pad Low Left", "Pad Low Right" };
    static const int cdef[4] = { padGrit, padOctUp, padDarker, padWobble };
    x.padCorner = pl.numParams();
    for (int c = 0; c < 4; ++c) { Param p = choiceParam("", "", padNames(), cdef[c]); p.id = std::string("pad_") + cid[c]; p.name = cnm[c]; pl.addParam(p); }
    x.corner = quiet(choiceParam("vis_corner", "Vis Corner", many(6), 0));
    x.padX = quiet(floatParam("vis_pad_x", "Vis Pad X", -100, 100, 0, "", 0));
    x.padY = quiet(floatParam("vis_pad_y", "Vis Pad Y", -100, 100, 0, "", 0));
    x.cable = pl.numParams();
    for (int c = 0; c < kCables; ++c)
    {
        const std::string n = std::to_string(c + 1);
        Param a = choiceParam("", "", sourceNames(), 0); a.id = "cab" + n + "_from"; a.name = "Cable " + n + " From"; pl.addParam(a);
        Param b = choiceParam("", "", targetNames(), 0); b.id = "cab" + n + "_to"; b.name = "Cable " + n + " To"; pl.addParam(b);
        Param d = floatParam("", "", -100, 100, 50, "%", 0); d.id = "cab" + n + "_amt"; d.name = "Cable " + n + " Amount"; pl.addParam(d);
    }
    return x;
}

} // namespace ch

#endif
