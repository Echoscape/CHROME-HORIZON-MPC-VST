// render.cpp - desktop test harness: renders factory programs or Lethal presets to WAV and prints levels.
//   render prog <index> out.wav [notes] [seconds] [bpm] [playing]
//   render fxp <path.fxp> out.wav [notes] [seconds]
#include "../src/ChromeHorizon.cpp"
#include <cstdio>
#include <cstdlib>
#include <sstream>

static void writeWav(const char* path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{
    FILE* f = std::fopen(path, "wb"); if (!f) return;
    const uint32_t n = (uint32_t)L.size(), data = n * 4, riff = 36 + data;
    auto w32 = [&](uint32_t v) { std::fwrite(&v, 4, 1, f); }; auto w16 = [&](uint16_t v) { std::fwrite(&v, 2, 1, f); };
    std::fwrite("RIFF", 1, 4, f); w32(riff); std::fwrite("WAVEfmt ", 1, 8, f); w32(16); w16(1); w16(2); w32((uint32_t)sr); w32((uint32_t)sr * 4); w16(4); w16(16);
    std::fwrite("data", 1, 4, f); w32(data);
    for (uint32_t i = 0; i < n; ++i) { int16_t a = (int16_t)std::max(-32767.f, std::min(32767.f, L[i] * 32767.f)), b = (int16_t)std::max(-32767.f, std::min(32767.f, R[i] * 32767.f)); std::fwrite(&a, 2, 1, f); std::fwrite(&b, 2, 1, f); }
    std::fclose(f);
}

int main(int argc, char** argv)
{
    if (argc < 4) { std::printf("usage\n"); return 1; }
    const std::string mode = argv[1];
    std::vector<int> notes = { 60 };
    if (argc > 4) { notes.clear(); std::stringstream ss(argv[4]); std::string t; while (std::getline(ss, t, ',')) notes.push_back(std::atoi(t.c_str())); }
    const double secs = argc > 5 ? std::atof(argv[5]) : 3.0;
    const double bpm = argc > 6 ? std::atof(argv[6]) : 120.0;
    const bool playing = argc > 7 && std::atoi(argv[7]) != 0;
    const int sr = 44100, B = 128;
    ChromeHorizon* pl = new ChromeHorizon();
    std::string name;
    if (mode == "model") { pl->set(kModel, (float)std::atoi(argv[2])); name = ch::modelNames()[std::atoi(argv[2])]; }
    else if (mode == "prog") { pl->setProgram(std::atoi(argv[2])); name = pl->programName(std::atoi(argv[2])); }
    else
    {
        std::vector<float> v((size_t)kNumParams);
        for (int i = 0; i < kNumParams; ++i) v[(size_t)i] = pl->param(i).def;
        std::string nm, info;
        if (!ch::lethal::importPreset(argv[2], "", v.data(), nm, info)) { std::printf("import failed\n"); return 2; }
        for (int i = 0; i < kNumParams; ++i) pl->set(i, v[(size_t)i]);
        name = nm + "  [" + info + "]";
    }
    if (const char* mo = std::getenv("CH_MODEL")) pl->set(kModel, (float)std::atoi(mo));
    if (std::getenv("CH_STRESS")) { pl->set(kUnison, 4); pl->set(kSlope, 2); pl->set(kFxOn, 1); for (int s2 = 0; s2 < 6; ++s2) pl->set(kSlot1 + s2, (float)(s2 + 2)); pl->set(kStereoOn, 1); pl->set(kDriveOn, 1); pl->set(kDriveAmt, 0.3f); pl->set(kShineOn, 1); pl->set(kShineAmt, 0.5f); pl->set(kGateOn, 1); }
    pl->prepare(sr, B); pl->reset();
    const int total = (int)(secs * sr), offAt = (int)(secs * 0.7 * sr);
    std::vector<float> L((size_t)total), R((size_t)total);
    float bl[B], br[B]; float* outs[2] = { bl, br };
    double ppq = 0; double peak = 0, sum = 0;
    for (int pos = 0; pos < total; pos += B)
    {
        const int n = std::min(B, total - pos);
        std::vector<mpc::MidiEvent> ev;
        if (pos == 0) for (int nn : notes) ev.push_back(mpc::MidiEvent::noteOn(0, nn, 110, 0));
        if (pos <= offAt && offAt < pos + n) for (int nn : notes) ev.push_back(mpc::MidiEvent::noteOff(0, nn, offAt - pos));
        std::fill(bl, bl + B, 0.f); std::fill(br, br + B, 0.f);
        mpc::ProcessContext ctx; ctx.outputs = outs; ctx.numOutputs = 2; ctx.numFrames = n; ctx.sampleRate = sr;
        ctx.midi = ev.data(); ctx.numMidiEvents = (int)ev.size();
        ctx.transport.valid = true; ctx.transport.tempoValid = true; ctx.transport.bpm = bpm; ctx.transport.playing = playing; ctx.transport.ppqValid = true; ctx.transport.ppqPos = ppq;
        pl->process(ctx);
        ppq += n * bpm / 60.0 / sr;
        for (int i = 0; i < n; ++i) { L[(size_t)(pos + i)] = bl[i]; R[(size_t)(pos + i)] = br[i]; peak = std::max(peak, (double)std::max(std::fabs(bl[i]), std::fabs(br[i]))); sum += bl[i] * bl[i] + br[i] * br[i]; }
    }
    writeWav(argv[3], L, R, sr);
    std::printf("%-60s peak %6.1f dBFS  rms %6.1f dBFS\n", name.c_str(), 20 * std::log10(peak + 1e-9), 10 * std::log10(sum / (2.0 * total) + 1e-12));
    delete pl;
    return 0;
}
