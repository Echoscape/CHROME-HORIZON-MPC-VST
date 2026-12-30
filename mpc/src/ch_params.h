// ch_params.h - Chrome Horizon parameter indices and registration.
//
// SPDX-License-Identifier: MIT
//
// The skin generator (tools/make_skin.py) reads parameter indices from `host_sim dump`
// by id, so ids must stay stable. Never reorder without regenerating the skin.

#ifndef CH_PARAMS_H
#define CH_PARAMS_H

#include "mpc_plugin.h"
#include "ch_dsp.h"
#include "ch_osc.h"

#include <string>
#include <vector>

namespace ch {

constexpr int kSteps = 32;
constexpr int kFxSlots = 6;

enum FxType { FX_NONE, FX_BITCRUSHER, FX_CHORUS, FX_DELAY, FX_DISTORTION, FX_EQ, FX_PHASER, FX_REVERB, FX_COUNT };
inline const std::vector<std::string>& fxTypeNames()
{ static const std::vector<std::string> v = { "None", "Bitcrusher", "Chorus", "Delay", "Distortion", "Equalizer", "Phaser", "Reverb" }; return v; }

inline const std::vector<std::string>& chordNames()
{
    static const std::vector<std::string> v = { "Note", "Major", "Minor", "Fifth", "Octave", "Sus2", "Sus4", "Seventh",
        "Major7", "Minor7", "Diminished", "Augmented", "Add9", "Major9", "Minor9", "Sixth" };
    return v;
}
inline int chordIntervals(int c, int* out)
{
    static const int tab[16][6] = { {0,-1}, {0,4,7,-1}, {0,3,7,-1}, {0,7,-1}, {0,12,-1}, {0,2,7,-1}, {0,5,7,-1}, {0,4,7,10,-1},
        {0,4,7,11,-1}, {0,3,7,10,-1}, {0,3,6,-1}, {0,4,8,-1}, {0,4,7,14,-1}, {0,4,7,11,14,-1}, {0,3,7,10,14,-1}, {0,4,7,9,-1} };
    c = std::max(0, std::min(15, c));
    int n = 0; while (n < 6 && tab[c][n] >= 0) { out[n] = tab[c][n]; ++n; }
    return n;
}

enum P {
    kVolume = 0,
    // browser
    kBank, kFolder, kPreset, kArpPat, kGatePat, kFxPat,
    // oscillator
    kModel, kShape, kRing, kOscOct, kTune, kFine, kKeyScale,
    kPEnvAmt, kPAtk, kPDcy, kPSus, kPRel,
    // amp
    kAmpLevel, kPan, kVelo, kAAtk, kADcy, kASus, kARel, kAAtkSh, kADcySh, kARelSh,
    // filter
    kFType, kSlope, kCutoff, kRes, kFDrive, kFVel, kFEnvAmt, kFV2D, kFKf2D,
    kFAtk, kFDcy, kFSus, kFRel, kFAtkSh, kFDcySh, kFRelSh,
    // voicing
    kPolyMode, kUnison, kDetune, kGlide, kBend,
    kVibOn, kVibRate, kVibDepth,
    kNoiseOn, kNoiseType, kNoiseAmt,
    // LFOs: amp, pitch, filter (8 each)
    kL1Depth, kL1Rate, kL1Wave, kL1Tempo, kL1Div, kL1Retrig, kL1Phase, kL1Fade,
    kL2Depth, kL2Rate, kL2Wave, kL2Tempo, kL2Div, kL2Retrig, kL2Phase, kL2Fade,
    kL3Depth, kL3Rate, kL3Wave, kL3Tempo, kL3Div, kL3Retrig, kL3Phase, kL3Fade,
    // character
    kStereoOn, kWidth, kHaas, kDriveOn, kDriveAmt, kShineOn, kShineAmt,
    kChord, kPlay,
    // arp
    kArpOn, kArpHold, kArpMode, kArpRate, kArpSize, kArpLen, kArpOct, kArpStrum, kArpSwing, kArpLoop,
    // gate
    kGateOn, kGateHold, kGateStereo, kGateSize, kGateRate, kGateMix, kGateCont, kGateWidth, kGateSwing, kGateLoop,
    // fx
    kFxOn, kSlot1, kSlot2, kSlot3, kSlot4, kSlot5, kSlot6,
    kByp1, kByp2, kByp3, kByp4, kByp5, kByp6,
    kBcWet, kBcDry, kBcBits, kBcRate,
    kChWet, kChDry, kChDelay, kChWidth, kChRate,
    kDlWet, kDlDry, kDlMode, kDlL, kDlR, kDlFb, kDlLow, kDlHigh,
    kDsWet, kDsDry, kDsThresh, kDsFb,
    kEqWet, kEqDry, kEqHiF, kEqHiG, kEqMidG, kEqLoF, kEqLoG,
    kPhWet, kPhDry, kPhRate, kPhFb, kPhSpread,
    kRvWet, kRvDry, kRvSize, kRvPre, kRvDecay, kRvDensity, kRvDamp, kRvLow, kRvBand, kRvEarly,
    // read-only displays
    kLoaded, kInfo, kArpPos, kGatePos,
    // step lanes
    kArpOnBase, kArpOctBase = kArpOnBase + kSteps, kArpSemiBase = kArpOctBase + kSteps,
    kArpLenBase = kArpSemiBase + kSteps, kArpVelBase = kArpLenBase + kSteps,
    kGate1Base = kArpVelBase + kSteps, kGate2Base = kGate1Base + kSteps,
    kNumParams = kGate2Base + kSteps
};

inline std::vector<std::string> divisionList() { std::vector<std::string> v; for (int i = 0; i < kNumDivisions; ++i) v.push_back(divisionNames()[i]); return v; }
inline const std::vector<std::string>& lfoWaves() { static const std::vector<std::string> v = { "Sinus", "Triangle", "Square", "Sawtooth", "Ramp Down", "Random", "Smooth Rnd" }; return v; }
inline const std::vector<std::string>& arpModes() { static const std::vector<std::string> v = { "Up", "Down", "Up-Down", "Down-Up", "Random", "Order", "Poly" }; return v; }

inline void registerParams(mpc::Plugin& pl)
{
    using namespace mpc;
    auto add = [&](Param p) { pl.addParam(p); };
    auto ro = [&](const char* id, const char* name) { Param p = floatParam(id, name, 0.0f, 1.0f, 0.0f); p.automatable = false; add(p); };
    auto ms = [&](const char* id, const char* name, float def) { add(logParam(id, name, 0.1f, 40000.0f, def, "ms", 1)); };
    std::vector<std::string> models(modelNames(), modelNames() + M_COUNT);

    add(floatParam("volume", "Volume", -48.0f, 12.0f, 0.0f, "dB", 1));
    add(floatParam("bank", "Bank", 0, 1, 0)); add(floatParam("folder", "Folder", 0, 1, 0)); add(floatParam("preset", "Preset", 0, 1, 0));
    add(floatParam("arppat", "Arp Pattern", 0, 1, 0)); add(floatParam("gatepat", "Gate Pattern", 0, 1, 0)); add(floatParam("fxpat", "FX Preset", 0, 1, 0));

    add(choiceParam("model", "Model", models, M_SUPERSAW));
    add(floatParam("shape", "Shape", 0, 100, 50, "%", 0));
    add(floatParam("ring", "Ring", 10, 400, 100, "%", 0));
    add(intParam("oct", "Octave", -3, 3, 0));
    add(intParam("tune", "Tune", -24, 24, 0, "st"));
    add(floatParam("fine", "Fine", -100, 100, 0, "ct", 0));
    add(choiceParam("kscl", "Key Scale", { "Normal", "Fixed", "Half" }, 0));
    add(floatParam("penv", "P.Env Amt", -4800, 4800, 0, "ct", 0));
    ms("patk", "P.Attack", 5); ms("pdcy", "P.Decay", 100); add(floatParam("psus", "P.Sustain", 0, 100, 100, "%", 0)); ms("prel", "P.Release", 100);

    add(floatParam("level", "Level", -48, 12, -3, "dB", 1));
    add(floatParam("pan", "Pan", -1, 1, 0, "", 2));
    add(floatParam("velo", "Vel Sens", 0, 1, 1, "", 2));
    ms("aatk", "Attack", 1.8f); ms("adcy", "Decay", 500); add(floatParam("asus", "Sustain", 0, 100, 100, "%", 0)); ms("arel", "Release", 200);
    add(floatParam("aatksh", "Atk Shape", -1, 1, -1, "", 2)); add(floatParam("adcysh", "Dcy Shape", -1, 1, -1, "", 2)); add(floatParam("arelsh", "Rel Shape", -1, 1, -1, "", 2));

    add(choiceParam("ftype", "Filter", { "LowPass", "HighPass", "BandPass", "Notch", "Off" }, 0));
    add(choiceParam("slope", "Slope", { "6dB", "12dB", "24dB" }, 2));
    add(logParam("cutoff", "Cutoff", 10, 20000, 20000, "Hz", 0));
    add(floatParam("res", "Resonance", 0, 1, 0, "", 2));
    add(floatParam("fdrive", "Flt Drive", 0, 1, 0, "", 2));
    add(floatParam("fvel", "Flt Vel", -20000, 20000, 0, "Hz", 0));
    add(floatParam("fenv", "Env Amount", -20000, 20000, 0, "Hz", 0));
    add(floatParam("fv2d", "Env Vel", 0, 1, 0, "", 2));
    add(floatParam("fkf2d", "Key>Decay", -1, 1, 0, "", 2));
    ms("fatk", "F.Attack", 0.1f); ms("fdcy", "F.Decay", 500); add(floatParam("fsus", "F.Sustain", 0, 100, 100, "%", 0)); ms("frel", "F.Release", 200);
    add(floatParam("fatksh", "F.Atk Shp", -1, 1, 0, "", 2)); add(floatParam("fdcysh", "F.Dcy Shp", -1, 1, -1, "", 2)); add(floatParam("frelsh", "F.Rel Shp", -1, 1, -1, "", 2));

    add(choiceParam("poly", "Voicing", { "Poly", "Mono", "Legato" }, 0));
    add(intParam("unison", "Unison", 1, 4, 1));
    add(floatParam("detune", "Detune", 0, 100, 0, "", 0));
    add(floatParam("glide", "Glide", 0, 3000, 0, "ms", 0, 0.4f));
    add(intParam("bend", "Bend Range", 0, 24, 2, "st"));
    add(boolParam("vibon", "Vibrato", false)); add(floatParam("vibrate", "Vib Rate", 0.1f, 15, 3, "Hz", 2)); add(floatParam("vibdep", "Vib Depth", 0, 200, 0, "ct", 0));
    add(boolParam("noiseon", "Noise", false)); add(choiceParam("noisetype", "Noise Type", { "White", "Pink", "Brown", "Blue", "Violet" }, 0)); add(floatParam("noiseamt", "Noise Amt", 0, 100, 0, "%", 0));

    const char* lid[3] = { "lamp", "lpit", "lflt" }; const char* lnm[3] = { "Amp LFO", "Pitch LFO", "Filter LFO" };
    for (int l = 0; l < 3; ++l)
    {
        auto id = [&](const char* s) { static std::string b; b = std::string(lid[l]) + s; return b; };
        std::string base = lnm[l];
        Param d = l == 0 ? floatParam("", "", 0, 100, 0, "%", 1) : l == 1 ? floatParam("", "", -2400, 2400, 0, "ct", 0) : floatParam("", "", -20000, 20000, 0, "Hz", 0);
        d.id = id("dep"); d.name = base + " Dep"; add(d);
        Param r = logParam("", "", 0.02f, 40.0f, l == 0 ? 7.5f : (l == 1 ? 3.0f : 0.5f), "Hz", 2); r.id = id("rate"); r.name = base + " Rate"; add(r);
        Param w = choiceParam("", "", lfoWaves(), l == 0 ? 3 : 0); w.id = id("wave"); w.name = base + " Wave"; add(w);
        Param t = boolParam("", "", l == 0); t.id = id("tempo"); t.name = base + " Sync"; add(t);
        Param dv = choiceParam("", "", divisionList(), 10); dv.id = id("div"); dv.name = base + " Div"; add(dv);
        Param k = choiceParam("", "", { "Key", "Free" }, 0); k.id = id("retrig"); k.name = base + " Trig"; add(k);
        Param ph = floatParam("", "", 0, 1, 0, "", 2); ph.id = id("phase"); ph.name = base + " Phase"; add(ph);
        Param f = floatParam("", "", 0, 5000, 0, "ms", 0, 0.4f); f.id = id("fade"); f.name = base + " Fade"; add(f);
    }

    add(boolParam("steron", "Stereo", false)); add(floatParam("width", "Width", 0, 200, 100, "%", 0)); add(floatParam("haas", "Stereo Dly", 0, 100, 0, "%", 0));
    add(boolParam("drvon", "Drive", false)); add(floatParam("drvamt", "Drive Amt", 0, 1, 0, "", 2));
    add(boolParam("shnon", "Shine", false)); add(floatParam("shnamt", "Shine Amt", -1, 1, 0, "", 2));
    add(choiceParam("chord", "Chord", chordNames(), 0));
    add(choiceParam("play", "Play", { "Forward", "Reverse" }, 0));

    add(boolParam("arpon", "Arp", false)); add(boolParam("arphold", "Arp Hold", false));
    add(choiceParam("arpmode", "Arp Mode", arpModes(), 0)); add(choiceParam("arprate", "Arp Rate", divisionList(), 10));
    add(intParam("arpsize", "Arp Steps", 1, kSteps, 16)); add(floatParam("arplen", "Arp Length", 0.05f, 2.0f, 1.0f, "", 2));
    add(intParam("arpoct", "Arp Octaves", 0, 3, 0)); add(floatParam("arpstrum", "Arp Strum", 0, 1, 0, "", 2));
    add(floatParam("arpswing", "Arp Swing", 0, 1, 0, "", 2)); add(intParam("arploop", "Arp Loop", 0, kSteps - 1, 0));

    add(boolParam("gateon", "Gate", false)); add(boolParam("gatehold", "Gate Hold", false)); add(boolParam("gatester", "Gate Stereo", false));
    add(intParam("gatesize", "Gate Steps", 1, kSteps, 16)); add(choiceParam("gaterate", "Gate Rate", divisionList(), 10));
    add(floatParam("gatemix", "Gate Mix", 0, 1, 1, "", 2)); add(floatParam("gatecont", "Gate Smooth", 0, 1, 0.3f, "", 2));
    add(floatParam("gatewidt", "Gate Width", 0.05f, 1, 1, "", 2)); add(floatParam("gateswing", "Gate Swing", 0, 1, 0, "", 2)); add(intParam("gateloop", "Gate Loop", 0, kSteps - 1, 0));

    add(boolParam("fxon", "FX", true));
    for (int s = 0; s < kFxSlots; ++s) { Param p = choiceParam("", "", fxTypeNames(), 0); p.id = "slot" + std::to_string(s + 1); p.name = "FX Slot " + std::to_string(s + 1); add(p); }
    for (int s = 0; s < kFxSlots; ++s) { Param p = boolParam("", "", false); p.id = "byp" + std::to_string(s + 1); p.name = "Bypass " + std::to_string(s + 1); add(p); }
    auto pct = [&](const char* id, const char* nm, float def) { add(floatParam(id, nm, 0, 100, def, "%", 0)); };
    pct("bcwet", "Crush Wet", 100); pct("bcdry", "Crush Dry", 0); add(intParam("bcbits", "Bits", 1, 32, 8)); add(floatParam("bcrate", "Crush Rate", 0.02f, 1, 0.5f, "", 2));
    pct("chwet", "Chorus Wet", 30); pct("chdry", "Chorus Dry", 100); add(floatParam("chdelay", "Chorus Delay", 0, 1, 0.5f, "", 2)); pct("chwidth", "Chorus Width", 20); add(logParam("chrate", "Chorus Rate", 0.05f, 20, 0.7f, "Hz", 2));
    pct("dlwet", "Delay Wet", 25); pct("dldry", "Delay Dry", 100); add(choiceParam("dlmode", "Delay Mode", { "Stereo", "PingPong", "Mono" }, 0));
    add(choiceParam("dll", "Delay L", divisionList(), 7)); add(choiceParam("dlr", "Delay R", divisionList(), 8)); add(floatParam("dlfb", "Feedback", 0, 0.95f, 0.36f, "", 2));
    add(logParam("dllow", "Delay LoCut", 20, 10000, 200, "Hz", 0)); add(logParam("dlhigh", "Delay HiCut", 500, 20000, 12000, "Hz", 0));
    pct("dswet", "Dist Wet", 100); pct("dsdry", "Dist Dry", 0); add(floatParam("dsthr", "Threshold", 0.01f, 1, 0.5f, "", 2)); add(floatParam("dsfb", "Dist Feedback", 0, 1, 0, "", 2));
    pct("eqwet", "EQ Wet", 100); pct("eqdry", "EQ Dry", 0); add(logParam("eqhif", "High Freq", 500, 20000, 5000, "Hz", 0));
    add(floatParam("eqhig", "High Gain", -60, 18, 0, "dB", 1)); add(floatParam("eqmidg", "Mid Gain", -60, 18, 0, "dB", 1));
    add(logParam("eqlof", "Low Freq", 10, 5000, 880, "Hz", 0)); add(floatParam("eqlog", "Low Gain", -60, 18, 0, "dB", 1));
    pct("phwet", "Phaser Wet", 30); pct("phdry", "Phaser Dry", 100); add(logParam("phrate", "Phaser Rate", 0.02f, 10, 0.5f, "Hz", 2)); pct("phfb", "Phaser Fb", 50); pct("phspread", "Phaser Spread", 50);
    pct("rvwet", "Reverb Wet", 20); pct("rvdry", "Reverb Dry", 100); pct("rvsize", "Rev Size", 80); add(floatParam("rvpre", "Predelay", 0, 250, 0, "ms", 1));
    pct("rvdecay", "Rev Decay", 50); pct("rvdens", "Density", 100); pct("rvdamp", "Damping", 30); add(logParam("rvlow", "Rev LoCut", 10, 2000, 85, "Hz", 1));
    pct("rvband", "Bandwidth", 5); pct("rvearly", "Early Mix", 80);

    ro("loaded", "Loaded"); ro("info", "Source"); ro("arppos", "Arp Step"); ro("gatepos", "Gate Step");

    for (int i = 0; i < kSteps; ++i) { Param p = boolParam("", "", true); p.id = "aon" + std::to_string(i); p.name = "Arp On " + std::to_string(i + 1); add(p); }
    for (int i = 0; i < kSteps; ++i) { Param p = intParam("", "", -3, 3, 0); p.id = "aoct" + std::to_string(i); p.name = "Arp Oct " + std::to_string(i + 1); add(p); }
    for (int i = 0; i < kSteps; ++i) { Param p = intParam("", "", -12, 12, 0, "st"); p.id = "asemi" + std::to_string(i); p.name = "Arp Semi " + std::to_string(i + 1); add(p); }
    for (int i = 0; i < kSteps; ++i) { Param p = intParam("", "", 1, 16, 4); p.id = "alen" + std::to_string(i); p.name = "Arp Len " + std::to_string(i + 1); add(p); }
    for (int i = 0; i < kSteps; ++i) { Param p = intParam("", "", 0, 127, 100); p.id = "avel" + std::to_string(i); p.name = "Arp Vel " + std::to_string(i + 1); add(p); }
    for (int i = 0; i < kSteps; ++i) { Param p = boolParam("", "", (i % 2) == 0); p.id = "g1_" + std::to_string(i); p.name = "Gate L " + std::to_string(i + 1); add(p); }
    for (int i = 0; i < kSteps; ++i) { Param p = boolParam("", "", (i % 2) == 0); p.id = "g2_" + std::to_string(i); p.name = "Gate R " + std::to_string(i + 1); add(p); }
}

} // namespace ch

#endif
