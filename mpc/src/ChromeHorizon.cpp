// ChromeHorizon.cpp - ECHOSCAPE Chrome Horizon: a retro-futuristic synth for the MPC that loads
// Lethal presets, arp patterns, trance-gate patterns and FX presets.
//
// SPDX-License-Identifier: MIT
//
// SIGNAL FLOW
//   MIDI -> [chord mode] -> [32-step ARP] -> voices (31 built-in sound models, unison, 3 envelopes,
//   filter, 3 LFOs, vibrato, noise) -> [32-step stereo GATE] -> Drive -> Shine -> Stereo
//   -> FX slots 1..6 (Bitcrusher / Chorus / Delay / Distortion / Equalizer / Phaser / Reverb) -> Volume
//
// LETHAL LIBRARY
//   Bank -> Folder -> Preset browses <drive>/VST Sound Banks/Lethal (or <drive>/Lethal, Content/Lethal).
//   Picking a preset sets every parameter Lethal stores (envelopes, filter, LFOs, voicing, chord,
//   arp steps, gate steps, FX chain). The sample itself is replaced by a built-in model chosen from
//   the sample's name. Arp Pattern / Gate Pattern / FX Preset load .arp / .tgp / .fxi files.
//   A worker thread does all file reading; the audio thread never touches the disk.

#include "mpc_plugin.h"

#include "ch_dsp.h"
#include "ch_osc.h"
#include "ch_params.h"
#include "ch_synth.h"
#include "ch_fx.h"
#include "ch_lethal.h"
#include "ch_page.h"
#include "dsp/mpe.h"
#include "mpce_pads.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <thread>

using namespace ch;

class ChromeHorizon : public mpc::Plugin
{
public:
    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Chrome Horizon";
        i.vendor = "ECHOSCAPE";
        i.uniqueId = MPC_FOURCC('E', 'z', 't', 'M');   // == "uid" in plugin.json
        i.version = 1100;
        i.isInstrument = true;
        i.numInputs = 0; i.numOutputs = 2;
        return i;
    }

    ChromeHorizon() : mpc::Plugin(makeInfo())
    {
        synth_.reset(new Synth());
        registerParams(*this);
        if (numParams() != kNumParams) mpc::log("Chrome Horizon: parameter count mismatch (%d vs %d)", numParams(), (int)kNumParams);
        X = registerPageParams(*this, factoryNames());              // after every older parameter, so that saved projects keep their order
        enableMpe();
        moved_.reset(new std::atomic<bool>[(size_t)numParams()] {});
        addFactoryPrograms();
        for (int& n : padNote_) n = -1;
        screen_ = std::thread([this] { screenMain(); });
        worker_ = std::thread([this] { workerMain(); });
    }
    ~ChromeHorizon() override { quit_.store(true); if (worker_.joinable()) worker_.join(); if (screen_.joinable()) screen_.join(); }

    void prepare(double sampleRate, int) override { synth_->prepare(sampleRate); master_.prepare(sampleRate); level_ = 0; }
    void reset() override { synth_->reset(); synth_->clearNoteMods(); mpeIn_.reset(); pads_.reset(); for (int& n : padNote_) n = -1; press_ = 0; master_.reset(); }

    void process(mpc::ProcessContext& ctx) override
    {
        for (int i = 0; i < kNumParams; ++i) pv_[i] = get(i);
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        const bool playing = ctx.transport.playing && ctx.transport.ppqValid;
        const double bpm = ctx.transport.tempoValid ? ctx.transport.bpm : 120.0;
        const double bpf = bpm / (60.0 * ctx.sampleRate);
        updatePads((float)(ctx.numFrames / ctx.sampleRate));
        applyCables(ctx.numFrames, bpm, playing ? ctx.transport.ppqPos : -1.0);
        int frame = 0, mi = 0;
        while (frame < ctx.numFrames)
        {
            while (mi < ctx.numMidiEvents && ctx.midi[mi].sampleOffset <= frame) handleMidi(ctx.midi[mi++]);
            int end = ctx.numFrames;
            if (mi < ctx.numMidiEvents) end = std::max(frame + 1, std::min(ctx.numFrames, ctx.midi[mi].sampleOffset));
            synth_->render(outL + frame, outR + frame, end - frame, pv_, bpm, ctx.transport.ppqPos + (double)frame * bpf, playing);
            frame = end;
        }
        while (mi < ctx.numMidiEvents) handleMidi(ctx.midi[mi++]);
        master_.process(outL, outR, ctx.numFrames, pv_, bpm);
        float peak = 0; for (int i = 0; i < ctx.numFrames; ++i) peak = std::max(peak, std::fabs(outL[i]));
        level_ = std::max(peak, level_ * std::exp(-(float)(ctx.numFrames / ctx.sampleRate) / 0.25f));
        glow_.store(level_ < 0.004f ? 0 : 1 + std::min(6, (int)(std::pow(std::min(1.0f, level_), 0.6f) * 7.0f)), std::memory_order_relaxed);
        running_.store(true, std::memory_order_relaxed);
    }

    bool formatValue(int index, float plain, std::string& out) override
    {
        auto trim = [](std::string s) { if (s.size() > 34) s = s.substr(0, 33) + "~"; return s; };
        switch (index)
        {
            case kBank: case kFolder: case kPreset:
            {
                if (!libReady_.load(std::memory_order_acquire)) { out = "Looking..."; return true; }
                const float b = index == kBank ? plain : get(kBank), f = index == kFolder ? plain : get(kFolder), p = index == kPreset ? plain : get(kPreset);
                if (index == kBank) { const lethal::Bank* bk = lib_.bank(b); out = bk ? bk->name : "No library found"; }
                else if (index == kFolder) { const lethal::Folder* fo = lib_.folder(b, f); out = fo ? fo->name : "-"; }
                else { const lethal::Entry* e = lib_.file(b, f, p); out = e ? e->name : "-"; }
                out = trim(out); return true;
            }
            case kArpPat: case kGatePat: case kFxPat:
            {
                if (!libReady_.load(std::memory_order_acquire)) { out = "Looking..."; return true; }
                const auto& v = index == kArpPat ? lib_.arps : (index == kGatePat ? lib_.gates : lib_.fxis);
                const lethal::Entry* e = lethal::Library::entry(v, plain);
                out = e ? trim(e->name) : "None found"; return true;
            }
            case kLoaded: { std::lock_guard<std::mutex> lk(infoMutex_); out = trim(loaded_); return true; }
            case kInfo:   { std::lock_guard<std::mutex> lk(infoMutex_); out = trim(info_); return true; }
            case kArpPos: case kGatePos: out = std::to_string((int)std::lround(plain * (kSteps - 1)) + 1); return true;
            default: break;
        }
        if (index == X.sound) { if (plain >= 0.5f) return false; std::lock_guard<std::mutex> lk(infoMutex_); out = fromLibrary_ ? trim(loaded_) : "Your own sound"; return true; }
        const auto& p = param(index);           // the MPC shows this text as it is, so it carries its unit
        if (p.kind != mpc::Param::Kind::Float || p.unit.empty()) return false;
        const bool ms = p.unit == "ms" && std::fabs(plain) >= 999.5f, khz = p.unit == "Hz" && std::fabs(plain) >= 999.5f;
        if (ms || khz) { char t[32]; std::snprintf(t, sizeof t, std::fabs(plain) >= 9995.0f ? "%.0f %s" : "%.1f %s", plain / 1000.0, ms ? "s" : "kHz"); out = t; }
        else if (p.unit == "ms" || p.unit == "Hz") { char t[32]; std::snprintf(t, sizeof t, "%.*f %s", std::fabs(plain) >= 99.5f ? 0 : p.decimals, plain, p.unit.c_str()); out = t; }
        else out = p.display(plain) + (p.unit == "%" ? "" : " ") + p.unit;
        return true;
    }

    void parameterChanged(int index, float plain) override
    {
        if (X.tap >= 0 && index >= X.tap && index < X.tap + kTaps) tapped(index - X.tap, plain >= 0.5f);
    }

    // The plugin's own changes: the value, and a note that the MPC has to be told. The MPC redraws a control only when the
    // plugin reports its new value; the screen thread does that.
    void set(int i, float plain) { if (i >= 0 && i < numParams()) setNormalised(i, param(i).toNormalised(plain)); }
    void setNormalised(int i, float v)
    {
        if (i < 0 || i >= numParams()) return;
        const float before = getNormalised(i);
        mpc::Plugin::setNormalised(i, v);
        if (getNormalised(i) != before && moved_) moved_[(size_t)i].store(true);
    }

    void saveExtraState(std::vector<uint8_t>& out) override
    {
        std::lock_guard<std::mutex> lk(infoMutex_);
        out.assign({ 'C', 'H', 'Z', (uint8_t)(fromLibrary_ ? '3' : '2') });
        for (const std::string* s : { &loaded_, &info_ }) { out.push_back((uint8_t)std::min<size_t>(s->size(), 200)); out.insert(out.end(), s->begin(), s->begin() + (long)std::min<size_t>(s->size(), 200)); }
    }
    void loadExtraState(const uint8_t* d, size_t n) override
    {
        const bool ours = n >= 5 && std::memcmp(d, "CHZ", 3) == 0;
        if (!ours || d[3] == '1')               // saved by 1.0: everything 1.1 added starts at rest
            for (int i = kNumParams; i < mpeParams().lock; ++i) mpc::Plugin::set(i, param(i).def);
        for (int i = kNumParams; i < numParams(); ++i) moved_[(size_t)i].store(true);
        tapReq_.store(0);                       // a restored switch is not a tap
        resync_.store(true);
        if (!ours) return;
        std::lock_guard<std::mutex> lk(infoMutex_);
        fromLibrary_ = d[3] == '3';
        size_t p = 4;
        for (std::string* s : { &loaded_, &info_ }) { if (p >= n) break; const size_t l = d[p++]; if (p + l > n) break; s->assign((const char*)d + p, l); p += l; }
    }

    const PageParams& pageParams() const { return X; }      // for the offline tests

private:
    void handleMidi(const mpc::MidiEvent& e)
    {
        if (mpeIn_.handle(e)) { fingerMoved(e.channel()); return; }
        if (e.isNoteOn()) { fingerDown(e); synth_->noteOn(e.note(), e.velocity(), pv_); velocity_ = (float)e.velocity() / 127.0f; key_ = clampf((float)(e.note() - 60) / 36.0f, -1.0f, 1.0f); random_ = rng_.white(); }
        else if (e.isNoteOff()) { fingerUp(e); synth_->noteOff(e.note(), pv_); }
        else if (e.status() == 0xD0) press_ = (float)e.data[1] / 127.0f;
        else if (e.isPitchBend()) synth_->setBend(e.pitchBend() + 8192);
        else if (e.isAllNotesOff()) synth_->allNotesOff();
        else if (e.isController())
        {
            if (e.controller() == 64) synth_->setSustain(e.controllerValue() >= 64, pv_);
            else if (e.controller() == 1) { wheel_ = (float)e.controllerValue() / 127.0f; synth_->setModWheel(e.controllerValue()); }
        }
    }

    // ------------------------------------------------------------ MPCe pads: each corner bends the note its own way
    void updatePads(float seconds)
    {
        mpc::MpeSettings m = mpe();
        const bool on = getBool(X.padOn);
        if (on) m.enabled = true;               // one switch: the corners need a channel for every note
        if (on != pads_.on() || m.enabled != mpeIn_.enabled()) { synth_->clearNoteMods(); mpeIn_.reset(); for (int& n : padNote_) n = -1; }
        mpeIn_.setSettings(m);
        pads_.set(on, getInt(X.padStyle) == 1);
        pads_.advance(seconds);
        if (!mpeIn_.enabled()) { corner_.store(0); return; }
        perf_ = mpePerformance();
        for (int c = 0; c < 4; ++c) cornerDoes_[c] = getInt(X.padCorner + c);
        for (int ch = 0; ch < 16; ++ch) if (padNote_[ch] >= 0) shapeNote(ch);
        corner_.store(on ? 2 + pads_.shownCorner() : 0, std::memory_order_relaxed);          // 0 off, 1 no corner, 2-5 a corner
        padX_.store(pads_.shownX() * 100, std::memory_order_relaxed); padY_.store(pads_.shownY() * 100, std::memory_order_relaxed);
    }
    void fingerDown(const mpc::MidiEvent& e)
    {
        press_ = 0;
        if (!mpeIn_.enabled()) return;
        for (int& n : padNote_) if (n == e.note()) n = -1;
        padNote_[e.channel()] = e.note(); lastPad_ = e.channel();
        pads_.noteOn(e.channel()); shapeNote(e.channel());
    }
    void fingerUp(const mpc::MidiEvent& e)
    {
        if (!mpeIn_.enabled()) return;
        pads_.noteOff(e.channel());
        if (padNote_[e.channel()] == e.note()) padNote_[e.channel()] = -1;               // the release keeps its corner
    }
    void fingerMoved(int ch)
    {
        const bool own = mpeIn_.settings().isNoteChannel(ch);
        if (!own) synth_->setBend(8192 + (int)(mpeIn_.masterBend() * 8191.0f));
        pads_.move(ch, own ? mpeIn_.bend(ch) : 0.0f, mpeIn_.slide(ch));
        if (padNote_[ch] >= 0) shapeNote(ch);
    }
    void shapeNote(int ch)
    {
        NoteMod m;
        if (pads_.on())
            for (int c = 0; c < 4; ++c)
            {
                const float w = pads_.weight(ch, c);
                if (w < 0.001f) continue;
                switch (cornerDoes_[c])
                {
                    case padGrit: m.grit += w; break;
                    case padOctUp: m.pitch += 12 * w; break;
                    case padOctDown: m.pitch -= 12 * w; break;
                    case padFifth: m.pitch += 7 * w; break;
                    case padDarker: m.dark += 0.75f * w; break;
                    case padBrighter: m.bright += 3 * w; break;
                    case padWobble: m.wobble += 0.7f * w; break;
                    case padMorph: m.shape += (pv_[kShape] < 50 ? 1.0f : -1.0f) * w; break;
                    case padShiver: m.vibrato += w; break;
                    default: break;
                }
            }
        else
        {   // plain MPE: left-right bends, up-down opens and closes, pressure shivers
            m.pitch = mpeIn_.bendSemitones(ch);
            const float y = perf_.slideOn ? mpeIn_.slide(ch) * 2 - 1 - (2 * mpc::dsp::MpeInput::kSlideNeutral - 1) : 0.0f;
            if (y > 0) m.bright = 3 * y; else m.dark = -0.6f * y;
            if (perf_.pressOn) m.vibrato = mpeIn_.pressure(ch);
        }
        m.grit = std::min(m.grit, 1.0f);
        synth_->noteMod(padNote_[ch]) = m;
        if (ch == lastPad_) synth_->noteMod(-1) = m;                                      // the arpeggiator follows the newest pad
    }
    float pressure() const { return mpeIn_.enabled() ? std::max(mpeIn_.pressure(lastPad_), press_) : press_; }

    // ------------------------------------------------------------ cables: anything that moves -> anything that sounds
    void applyCables(int n, double bpm, double ppq)
    {
        beat_ = ppq >= 0 ? ppq : beat_ + n * bpm / (60.0 * std::max(1.0, sampleRate()));
        auto lfo = [&](double beats) { const double x = beat_ / beats; return fsin((float)(x - std::floor(x))); };
        const float now[srcCount] = { 0, wheel_, velocity_, key_, pressure(), pads_.on() ? pads_.shownX() : mpeIn_.enabled() ? mpeIn_.bend(lastPad_) : 0.0f,
                                      pads_.on() ? pads_.shownY() : 0.0f, random_, lfo(8.0), lfo(1.0) };
        const float k = 1.0f - std::exp(-(float)n / (0.012f * (float)std::max(1.0, sampleRate())));
        float to[dstCount] = {};
        for (int c = 0; c < kCables; ++c)
        {
            const int src = getInt(X.cable + c * 3), dst = getInt(X.cable + c * 3 + 1);
            const float want = src > 0 && src < srcCount && dst > 0 ? now[src] * get(X.cable + c * 3 + 2) * 0.01f : 0.0f;
            if (dst != cableTo_[c]) { cableTo_[c] = dst; cableNow_[c] = 0; }
            cableNow_[c] += k * (want - cableNow_[c]);
            if (std::fabs(cableNow_[c]) < 1e-5f && want == 0.0f) cableNow_[c] = 0;
            to[dst] += cableNow_[c];
        }
        auto put = [&](int i, float v) { pv_[i] = clampf(v, param(i).min, param(i).max); };
        if (const float m = to[dstBright]) put(kCutoff, pv_[kCutoff] * std::exp2(6.0f * m));
        if (const float m = to[dstRes]) put(kRes, pv_[kRes] + m);
        if (const float m = to[dstShape]) put(kShape, pv_[kShape] + 100 * m);
        if (const float m = to[dstPitch]) put(kTune, pv_[kTune] + 12 * m);
        if (const float m = to[dstVibrato]) { if (pv_[kVibOn] < 0.5f) { pv_[kVibOn] = 1; pv_[kVibDepth] = 0; } put(kVibDepth, pv_[kVibDepth] + 100 * m); }
        if (const float m = to[dstNoise]) { if (pv_[kNoiseOn] < 0.5f) { pv_[kNoiseOn] = 1; pv_[kNoiseAmt] = 0; } put(kNoiseAmt, pv_[kNoiseAmt] + 100 * m); }
        if (const float m = to[dstLevel]) put(kAmpLevel, pv_[kAmpLevel] + (m > 0 ? 9 : 40) * m);
        if (const float m = to[dstPan]) put(kPan, pv_[kPan] + m);
        if (const float m = to[dstDrive]) { if (pv_[kDriveOn] < 0.5f) { pv_[kDriveOn] = 1; pv_[kDriveAmt] = 0; } put(kDriveAmt, pv_[kDriveAmt] + m); }
        if (const float m = to[dstReverb])
        {
            int at = -1, free = -1;
            for (int s = 0; s < kFxSlots; ++s) { const int t = (int)pv_[kSlot1 + s]; if (t == FX_REVERB && pv_[kByp1 + s] < 0.5f) at = s; if (t == FX_NONE && free < 0) free = s; }
            if (at < 0 && free >= 0) { pv_[kSlot1 + free] = FX_REVERB; pv_[kByp1 + free] = 0; pv_[kRvWet] = 0; pv_[kRvDry] = 100; }
            put(kRvWet, pv_[kRvWet] + 100 * m);
        }
    }

    // ------------------------------------------------------------ taps
    // The MPC sends one tap on a button as two writes, 30-140 ms apart (finger down, finger up). So a tap switch is a plain
    // toggle and every change of it is one tap; the second write repeats the value and does nothing.
    static int64_t nowMs() { return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
    void tapped(int i, bool on)
    {
        if (tapValue_[i].exchange(on) == on) return;
        const int64_t now = nowMs();
        if (now - tapTime_[i].load() < 200) return;             // in case the finger-up write flips it back
        tapTime_[i].store(now); tapReq_.fetch_or(1u << i);
    }
    void doTaps(uint32_t t)
    {
        const int sounds = numPrograms();
        for (int d = 0; d < 2; ++d)
            if (t & (1u << d)) { const int i = getInt(X.sound); set(X.sound, (float)(i == 0 ? (d ? 1 : sounds) : (i - 1 + (d ? 1 : sounds - 1)) % sounds + 1)); }
        for (int f = 0; f < 6; ++f)
            for (int d = 0; d < 2; ++d)
                if (t & (1u << (2 + f * 2 + d)))
                {
                    const lethal::Bank* b = lib_.bank(get(kBank)); const lethal::Folder* fo = lib_.folder(get(kBank), get(kFolder));
                    const int n = f == 0 ? (int)lib_.banks.size() : f == 1 ? (b ? (int)b->folders.size() : 0) : f == 2 ? (fo ? (int)fo->files.size() : 0)
                                : (int)(f == 3 ? lib_.arps : f == 4 ? lib_.gates : lib_.fxis).size();
                    if (n < 2) continue;
                    const int i = (int)std::lround(getNormalised(kBank + f) * (float)(n - 1));
                    setNormalised(kBank + f, (float)((i + (d ? 1 : n - 1)) % n) / (float)(n - 1));
                }
    }

    // ------------------------------------------------------------ what the pages show
    // Reporting can wait on the MPC's own screen, so it has a thread of its own: never the audio thread, never with a lock held.
    void screenMain()
    {
        while (!quit_.load(std::memory_order_acquire))
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
            if (!running_.load(std::memory_order_relaxed)) continue;                       // the MPC is still loading us
            set(X.fxType, get(kSlot1 + getInt(X.fxView)));
            set(X.glow, (float)glow_.load(std::memory_order_relaxed));
            set(X.corner, (float)corner_.load(std::memory_order_relaxed));
            set(X.padX, std::round(padX_.load(std::memory_order_relaxed))); set(X.padY, std::round(padY_.load(std::memory_order_relaxed)));
            for (int i = 0; i < numParams(); ++i)
                if (moved_[(size_t)i].load(std::memory_order_relaxed) && moved_[(size_t)i].exchange(false)) notifyHostParameterChanged(i);
        }
    }

    // ------------------------------------------------------------ worker: file loading + displays
    void defaultsInto(float* v) { for (int i = 0; i < kNumParams; ++i) v[i] = param(i).def; }
    void currentInto(float* v) { for (int i = 0; i < kNumParams; ++i) v[i] = get(i); }
    void applyAll(const float* v, int from, int to)
    {
        for (int i = from; i < to; ++i)
        {
            if (i == kBank || i == kFolder || i == kPreset || i == kArpPat || i == kGatePat || i == kFxPat) continue;
            if (i >= kLoaded && i <= kGatePos) continue;
            set(i, v[i]);
        }
    }

    void workerMain()
    {
        lib_.build();
        libReady_.store(true, std::memory_order_release);
        mpc::log("Chrome Horizon: Lethal library %s (%d presets, %d arps, %d gates, %d fx)", lib_.root.empty() ? "not found" : lib_.root.c_str(),
                 lib_.count, (int)lib_.arps.size(), (int)lib_.gates.size(), (int)lib_.fxis.size());
        const lethal::Entry *lastP = nullptr, *lastA = nullptr, *lastG = nullptr, *lastF = nullptr;
        bool first = true;
        std::vector<float> v((size_t)kNumParams);
        int lastArp = -1, lastGate = -1, lastSound = getInt(X.sound), lastProgram = currentProgram(), waited = 0;
        float tick = 0;
        while (!quit_.load(std::memory_order_acquire))
        {
            const lethal::Entry* p = lib_.file(get(kBank), get(kFolder), get(kPreset));
            const lethal::Entry* a = lethal::Library::entry(lib_.arps, get(kArpPat));
            const lethal::Entry* g = lethal::Library::entry(lib_.gates, get(kGatePat));
            const lethal::Entry* f = lethal::Library::entry(lib_.fxis, get(kFxPat));
            const int sound = getInt(X.sound);
            if (resync_.exchange(false) || first) { lastP = p; lastA = a; lastG = g; lastF = f; first = false; lastSound = sound; lastProgram = currentProgram(); waited = 0; }
            // A choice counts once it has stood still for a moment: a project being restored writes the same controls, and
            // announces itself only at the end.
            const bool chosen = (p != lastP && p != nullptr) || (a != lastA && a != nullptr) || (g != lastG && g != nullptr) || (f != lastF && f != nullptr)
                             || sound != lastSound || currentProgram() != lastProgram || tapReq_.load() != 0;
            waited = chosen ? waited + 1 : 0;
            if (chosen && waited < 3) { std::this_thread::sleep_for(std::chrono::milliseconds(15)); continue; }
            if (chosen) if (const uint32_t t = tapReq_.exchange(0)) { doTaps(t); continue; }
            if (currentProgram() != lastProgram)
            {   // the MPC's own program list
                lastProgram = currentProgram(); lastSound = lastProgram + 1; set(X.sound, (float)lastSound);
                for (int i = 0; i < kNumParams; ++i) moved_[(size_t)i].store(true);
                std::lock_guard<std::mutex> lk(infoMutex_); fromLibrary_ = false;
            }
            else if (sound != lastSound)
            {
                lastSound = sound;
                if (sound > 0)
                {
                    applyAll(factory_[(size_t)(sound - 1)].data(), 0, kNumParams);
                    std::lock_guard<std::mutex> lk(infoMutex_); fromLibrary_ = false;
                }
            }
            if (p != lastP && p != nullptr)
            {
                lastP = p;
                defaultsInto(v.data());
                const lethal::Folder* fo = lib_.folder(get(kBank), get(kFolder));
                std::string name, info;
                if (lethal::importPreset(p->path, fo ? fo->name : std::string(), v.data(), name, info))
                {
                    applyAll(v.data(), 0, kNumParams);
                    { std::lock_guard<std::mutex> lk(infoMutex_); loaded_ = name.empty() ? p->name : name; info_ = info; fromLibrary_ = true; }
                    lastSound = 0; set(X.sound, 0); moved_[(size_t)X.sound].store(true);
                    tick += 0.0137f; if (tick > 1) tick -= 1; setNormalised(kLoaded, tick); setNormalised(kInfo, tick);
                }
            }
            if (a != lastA && a != nullptr) { lastA = a; currentInto(v.data()); if (lethal::importArp(a->path, v.data())) { applyAll(v.data(), kArpOn, kGateOn); applyAll(v.data(), kArpOnBase, kGate1Base); } }
            if (g != lastG && g != nullptr) { lastG = g; currentInto(v.data()); if (lethal::importGate(g->path, v.data())) { applyAll(v.data(), kGateOn, kFxOn); applyAll(v.data(), kGate1Base, kNumParams); } }
            if (f != lastF && f != nullptr)
            {
                lastF = f; currentInto(v.data());
                const int type = lethal::importFxi(f->path, v.data());
                if (type != FX_NONE)
                {
                    applyAll(v.data(), kBcWet, kLoaded);
                    bool inChain = false; int empty = -1;
                    for (int s = 0; s < kFxSlots; ++s) { const int t = getInt(kSlot1 + s); if (t == type) inChain = true; if (t == FX_NONE && empty < 0) empty = s; }
                    if (!inChain && empty >= 0) set(kSlot1 + empty, (float)type);
                    set(kFxOn, 1.0f);
                }
            }
            // playheads
            const int ap = synth_->arpPosOut.load(std::memory_order_relaxed), gp = synth_->gatePosOut.load(std::memory_order_relaxed);
            if (ap != lastArp) { lastArp = ap; setNormalised(kArpPos, (float)ap / (float)(kSteps - 1)); }
            if (gp != lastGate) { lastGate = gp; setNormalised(kGatePos, (float)gp / (float)(kSteps - 1)); }
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
        }
    }

    // ------------------------------------------------------------ factory programs
    struct Prog
    {
        std::vector<float> v;
        explicit Prog(ChromeHorizon& pl) : v((size_t)kNumParams) { for (int i = 0; i < kNumParams; ++i) v[(size_t)i] = pl.param(i).def; }
        Prog& s(int i, float x) { v[(size_t)i] = x; return *this; }
        Prog& fx(int slot, int type) { v[(size_t)(kSlot1 + slot)] = (float)type; return *this; }
        Prog& arp(std::initializer_list<int> oct, std::initializer_list<int> semi = {}, std::initializer_list<int> on = {})
        {
            int i = 0; for (int o : oct) { if (i < kSteps) v[(size_t)(kArpOctBase + i)] = (float)o; ++i; }
            i = 0; for (int x : semi) { if (i < kSteps) v[(size_t)(kArpSemiBase + i)] = (float)x; ++i; }
            i = 0; for (int x : on) { if (i < kSteps) v[(size_t)(kArpOnBase + i)] = (float)x; ++i; }
            return *this;
        }
        Prog& gate(std::initializer_list<int> l, std::initializer_list<int> r = {})
        {
            int i = 0; for (int x : l) { if (i < kSteps) { v[(size_t)(kGate1Base + i)] = (float)x; v[(size_t)(kGate2Base + i)] = (float)x; } ++i; }
            i = 0; for (int x : r) { if (i < kSteps) v[(size_t)(kGate2Base + i)] = (float)x; ++i; }
            return *this;
        }
        Prog& env(float a, float d, float su, float r) { v[kAAtk] = a; v[kADcy] = d; v[kASus] = su; v[kARel] = r; return *this; }
    };

    static const std::vector<std::string>& factoryNames()
    {
        static const std::vector<std::string> v = { "Horizon Supersaw", "Chip Arp 1-3-5", "Game Over Arp", "Gameboy Octave Arp", "SID Glide Bass", "Hyperpop Bell Arp", "Slushwave Haze Pad", "Future R&B Keys", "Trance Gate Lift", "Reese Underpass", "808 Glide Sub", "K-Pop Glass Pluck", "PlugnB Glide Lead", "Neon Choir", "Chip Tri Bassline", "Drum Kit (C=Kick)", "Chrome Hoover", "Tropical Strum" };
        return v;
    }
    void addFactoryPrograms()
    {
        auto add = [&](const char* n, Prog& p)
        {   // single-line parts (arps, mono basses) get extra level so programs sit at similar loudness
            if ((p.v[kArpOn] >= 0.5f && p.v[kArpMode] < 6.0f) || p.v[kPolyMode] >= 1.0f) p.v[kAmpLevel] += 7.0f;
            else if (p.v[kArpOn] >= 0.5f) p.v[kAmpLevel] += 4.0f;
            addProgram(n, p.v); factory_.push_back(p.v);
        };
        { Prog p(*this); p.s(kModel, M_SUPERSAW).s(kShape, 60).s(kUnison, 2).s(kDetune, 30).s(kCutoff, 9000).s(kRes, 0.15f).env(3, 600, 85, 450)
            .fx(0, FX_CHORUS).fx(1, FX_DELAY).fx(2, FX_REVERB).s(kChWet, 20).s(kDlWet, 18).s(kRvWet, 18); add("Horizon Supersaw", p); }
        { Prog p(*this); p.s(kModel, M_CHIP_PULSE).s(kShape, 30).env(1, 180, 40, 90).s(kChord, 1).s(kArpOn, 1).s(kArpMode, 0).s(kArpRate, 10).s(kArpOct, 1)
            .s(kArpSize, 16).fx(0, FX_DELAY).s(kDlMode, 1).s(kDlWet, 22).s(kDlL, 9).s(kDlR, 8); add("Chip Arp 1-3-5", p); }
        { Prog p(*this); p.s(kModel, M_CHIP_PULSE).s(kShape, 95).env(1, 120, 60, 60).s(kChord, 2).s(kArpOn, 1).s(kArpMode, 2).s(kArpRate, 13).s(kArpOct, 2)
            .s(kArpSize, 32).fx(0, FX_BITCRUSHER).s(kBcBits, 6).s(kBcRate, 0.5f).s(kBcWet, 60).s(kBcDry, 40).fx(1, FX_REVERB).s(kRvWet, 10); add("Game Over Arp", p); }
        { Prog p(*this); p.s(kModel, M_CHIP_PULSE).s(kShape, 25).env(1, 220, 0, 120).s(kChord, 1).s(kArpOn, 1).s(kArpRate, 10).s(kArpSize, 16)
            .arp({ 0, 1, 0, -1, 1, 0, -1, 1, 0, -1, 1, 0, -1, 1, 0, -1 }).fx(0, FX_DELAY).s(kDlWet, 20).fx(1, FX_REVERB).s(kRvWet, 12); add("Gameboy Octave Arp", p); }
        { Prog p(*this); p.s(kModel, M_SID).s(kShape, 70).s(kPolyMode, 2).s(kGlide, 60).env(2, 400, 70, 80).s(kCutoff, 3500).s(kFEnvAmt, 4000).s(kFDcy, 250).s(kFSus, 0)
            .s(kOscOct, -1); add("SID Glide Bass", p); }
        { Prog p(*this); p.s(kModel, M_FM_BELL).s(kShape, 45).env(1, 1500, 0, 900).s(kChord, 8).s(kArpOn, 1).s(kArpRate, 10).s(kArpOct, 1).s(kArpSize, 16)
            .arp({}, { 0, 0, 0, 0, 0, 0, 0, 0, 12, 12, 0, 0, 7, 7, 0, 0 }).fx(0, FX_DELAY).s(kDlMode, 1).s(kDlWet, 28).fx(1, FX_REVERB).s(kRvWet, 30).s(kRvSize, 90); add("Hyperpop Bell Arp", p); }
        { Prog p(*this); p.s(kModel, M_STRINGS).s(kShape, 70).s(kUnison, 2).s(kDetune, 40).env(900, 2000, 80, 2500).s(kCutoff, 3200).s(kStereoOn, 1).s(kWidth, 150)
            .fx(0, FX_CHORUS).s(kChWet, 40).s(kChRate, 0.3f).fx(1, FX_REVERB).s(kRvWet, 45).s(kRvSize, 100).s(kRvDecay, 85).s(kPlay, 0); add("Slushwave Haze Pad", p); }
        { Prog p(*this); p.s(kModel, M_FM_KEYS).s(kShape, 45).env(2, 2500, 0, 500).s(kDriveOn, 1).s(kDriveAmt, 0.15f).fx(0, FX_CHORUS).s(kChWet, 30).fx(1, FX_PHASER).s(kPhWet, 15)
            .fx(2, FX_REVERB).s(kRvWet, 18).s(kChord, 9); add("Future R&B Keys", p); }
        { Prog p(*this); p.s(kModel, M_SUPERSAW).s(kShape, 70).s(kUnison, 2).s(kDetune, 25).env(5, 800, 90, 300).s(kGateOn, 1).s(kGateRate, 10).s(kGateCont, 0.25f).s(kGateSize, 16)
            .gate({ 1, 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 1, 0, 1, 1 }).fx(0, FX_DELAY).s(kDlWet, 15).fx(1, FX_REVERB).s(kRvWet, 25); add("Trance Gate Lift", p); }
        { Prog p(*this); p.s(kModel, M_REESE).s(kShape, 55).s(kPolyMode, 1).s(kOscOct, -1).s(kCutoff, 900).s(kRes, 0.25f).s(kL3Depth, 600).s(kL3Rate, 0.4f).env(2, 500, 100, 120)
            .s(kDriveOn, 1).s(kDriveAmt, 0.35f); add("Reese Underpass", p); }
        { Prog p(*this); p.s(kModel, M_SUB).s(kShape, 40).s(kPolyMode, 2).s(kGlide, 80).s(kOscOct, -1).env(1, 1800, 0, 300).s(kPEnvAmt, 1200).s(kPDcy, 40).s(kPSus, 0); add("808 Glide Sub", p); }
        { Prog p(*this); p.s(kModel, M_PLUCK).s(kShape, 65).env(1, 2000, 100, 400).fx(0, FX_DELAY).s(kDlMode, 1).s(kDlWet, 30).s(kDlFb, 0.45f).fx(1, FX_REVERB).s(kRvWet, 20); add("K-Pop Glass Pluck", p); }
        { Prog p(*this); p.s(kModel, M_SAW).s(kShape, 35).s(kPolyMode, 2).s(kGlide, 90).s(kVibOn, 1).s(kVibDepth, 18).s(kVibRate, 5.5f).s(kCutoff, 5000).env(4, 600, 80, 250)
            .fx(0, FX_CHORUS).s(kChWet, 20).fx(1, FX_DELAY).s(kDlWet, 25).fx(2, FX_REVERB).s(kRvWet, 20); add("PlugnB Glide Lead", p); }
        { Prog p(*this); p.s(kModel, M_CHOIR).s(kShape, 35).s(kUnison, 2).s(kDetune, 20).env(400, 1500, 90, 1800).s(kNoiseOn, 1).s(kNoiseAmt, 6).s(kNoiseType, 1)
            .fx(0, FX_CHORUS).s(kChWet, 35).fx(1, FX_REVERB).s(kRvWet, 40).s(kRvSize, 95); add("Neon Choir", p); }
        { Prog p(*this); p.s(kModel, M_CHIP_TRI).s(kShape, 0).s(kPolyMode, 1).s(kOscOct, -1).env(1, 300, 80, 60).s(kArpOn, 1).s(kArpRate, 10).s(kArpSize, 8)
            .arp({ 0, 0, 1, 0, 0, 0, 1, 0 }, {}, { 1, 1, 1, 0, 1, 1, 1, 1 }); add("Chip Tri Bassline", p); }
        { Prog p(*this); p.s(kModel, M_DRUMKIT).s(kShape, 50).env(0.5f, 500, 100, 400).s(kKeyScale, 1).s(kVelo, 1); add("Drum Kit (C=Kick)", p); }
        { Prog p(*this); p.s(kModel, M_HOOVER).s(kShape, 50).s(kUnison, 2).s(kDetune, 35).env(2, 700, 85, 300).s(kCutoff, 7000).s(kStereoOn, 1).s(kWidth, 160)
            .fx(0, FX_REVERB).s(kRvWet, 20); add("Chrome Hoover", p); }
        { Prog p(*this); p.s(kModel, M_MALLET).s(kShape, 40).env(1, 900, 0, 500).s(kChord, 1).s(kArpOn, 1).s(kArpMode, 6).s(kArpStrum, 0.4f).s(kArpRate, 7).s(kArpSize, 4)
            .fx(0, FX_DELAY).s(kDlWet, 22).fx(1, FX_REVERB).s(kRvWet, 28); add("Tropical Strum", p); }
    }

    std::unique_ptr<Synth> synth_;
    Master master_;
    float pv_[kNumParams] = {};

    lethal::Library lib_;
    std::atomic<bool> libReady_{false}, quit_{false}, resync_{true};
    std::mutex infoMutex_;
    std::string loaded_ = "Nothing yet", info_ = "Built-in sound";
    bool fromLibrary_ = false;

    PageParams X;
    std::vector<std::vector<float>> factory_;
    std::unique_ptr<std::atomic<bool>[]> moved_;
    std::atomic<uint32_t> tapReq_{0};
    std::atomic<bool> tapValue_[kTaps] = {}, running_{false};
    std::atomic<int64_t> tapTime_[kTaps] = {};
    std::atomic<int> glow_{0}, corner_{0};
    std::atomic<float> padX_{0}, padY_{0};

    mpc::dsp::MpeInput mpeIn_;
    mpc::MpePerformance perf_;
    MpcePads pads_;
    int padNote_[16] = {}, cornerDoes_[4] = {}, lastPad_ = 0;
    float press_ = 0, wheel_ = 0, velocity_ = 0, key_ = 0, random_ = 0, level_ = 0;
    int cableTo_[kCables] = {}; float cableNow_[kCables] = {};
    double beat_ = 0;
    Rng rng_;

    std::thread screen_;
    std::thread worker_;
};

MPC_PLUGIN_ENTRY(ChromeHorizon)
