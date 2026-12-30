// The pages, pads and cables of Chrome Horizon, driven through the VST2 entry point the way an MPC does it.
// Usage: touch_test [state file saved by version 1.0]            (exit code 0 = all passed)
#include "../src/ChromeHorizon.cpp"
#include <cstdlib>
#include <map>

static int fails = 0;
#define CHECK(c, ...) do { const bool ok_ = (c); std::printf (ok_ ? "ok    " : "FAIL  "); std::printf (__VA_ARGS__); std::printf ("\n"); if (! ok_) ++fails; } while (0)

static std::mutex shownMutex;
static std::map<int, float> shown;
static std::thread::id audioThread;
static std::atomic<int> onAudio { 0 };
static VstIntPtr hostCallback (AEffect* e, VstInt32 op, VstInt32 index, VstIntPtr, void*, float v)
{
    if (op == audioMasterVersion) return 2400;
    if (op == audioMasterAutomate)
    {
        if (std::this_thread::get_id() == audioThread) ++onAudio;
        { std::lock_guard<std::mutex> l (shownMutex); shown[index] = v; }
        e->setParameter (e, index, v);  // the MPC echoes a reported value straight back
    }
    return 0;
}

struct Mpc
{
    AEffect* e = VSTPluginMain (hostCallback);
    ChromeHorizon& c = *static_cast<ChromeHorizon*> (e->object);
    float peak = 0;
    Mpc() { e->dispatcher (e, effSetSampleRate, 0, 0, nullptr, 44100); e->dispatcher (e, effSetBlockSize, 0, 128, nullptr, 0); e->dispatcher (e, effMainsChanged, 0, 1, nullptr, 0); run (300); }
    ~Mpc() { e->dispatcher (e, effClose, 0, 0, nullptr, 0); }
    void run (int ms)
    {
        float L[128], R[128]; float* io[2] = { L, R }; peak = 0;
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds (ms);
        do { e->processReplacing (e, io, io, 128); for (float x : L) peak = std::max (peak, std::fabs (x)); std::this_thread::sleep_for (std::chrono::microseconds (2900)); } while (std::chrono::steady_clock::now() < end);
    }
    int index (const std::string& n) { for (int i = 0; i < c.numParams(); ++i) if (c.param (i).name == n) return i; return -1; }
    int P (const std::string& n) { const int i = index (n); if (i < 0) { std::printf ("no parameter %s\n", n.c_str()); std::exit (2); } return i; }
    float get (const std::string& n) { return c.get (P (n)); }
    void put (const std::string& n, float plain) { const int i = P (n); e->setParameter (e, i, c.param (i).toNormalised (plain)); }
    void tap (const std::string& n, int gapMs = 90)
    {
        const int t = P (n); const float to = e->getParameter (e, t) >= 0.5f ? 0.0f : 1.0f;
        e->setParameter (e, t, to); run (gapMs); e->setParameter (e, t, to); run (300);
    }
    float told (const std::string& n) { std::lock_guard<std::mutex> l (shownMutex); const int i = P (n); auto it = shown.find (i); return it == shown.end() ? -999.0f : c.param (i).toPlain (it->second); }
    void midi (int a, int b, int d)
    {
        VstMidiEvent ev {}; ev.type = kVstMidiType; ev.byteSize = sizeof ev; ev.midiData[0] = (char) a; ev.midiData[1] = (char) b; ev.midiData[2] = (char) d;
        VstEvents list {}; list.numEvents = 1; list.events[0] = (VstEvent*) &ev; e->dispatcher (e, effProcessEvents, 0, 0, &list, 0);
        float L[128], R[128]; float* io[2] = { L, R }; e->processReplacing (e, io, io, 128);
    }
    // a finger on a pad: x, y -1..1 from the middle, the way the SDK describes MPE (bend and CC 74 just before the note)
    void place (int ch, float x, float y) { const int b = (int) (8192 + x * 1000); midi (0xE0 | ch, b & 127, b >> 7); midi (0xB0 | ch, 74, (int) std::lround (64 + y * 60)); }
    void pad (int ch, int note, float x, float y) { place (ch, x, y); midi (0x90 | ch, note, 100); }
    void lift (int ch, int note) { midi (0x80 | ch, note, 0); }
    std::vector<uint8_t> state() { void* p = nullptr; const VstIntPtr n = e->dispatcher (e, effGetChunk, 0, 0, &p, 0); return { (uint8_t*) p, (uint8_t*) p + n }; }
    void load (std::vector<uint8_t>& s) { e->dispatcher (e, effSetChunk, 0, (VstIntPtr) s.size(), s.data(), 0); }
};


static double brightness (Mpc& m, int ms)      // how much of the sound is fast movement
{
    float L[128], R[128]; float* io[2] = { L, R }; double d = 0, a = 1e-9; float last = 0;
    for (int b = 0; b < ms * 441 / 1280; ++b) { m.e->processReplacing (m.e, io, io, 128); for (float x : L) { d += std::fabs (x - last); a += std::fabs (x); last = x; } }
    return d / a;
}

int main (int argc, char** argv)
{
    audioThread = std::this_thread::get_id();
    const std::string lib = "/tmp/ch_touch/Lethal"; const int bad = std::system (("rm -rf /tmp/ch_touch; mkdir -p " + lib + "/Core/Presets/One " + lib + "/Core/Presets/Two " + lib + "/Core/Arp " + lib + "/Core/TG " + lib + "/Core/Fx").c_str()); (void) bad;
    for (const char* f : { "/Core/Presets/One/a.fxp", "/Core/Presets/One/b.fxp", "/Core/Presets/One/c.fxp", "/Core/Arp/x.arp", "/Core/Arp/y.arp", "/Core/Arp/z.arp" }) { FILE* o = std::fopen ((lib + f).c_str(), "wb"); std::fputs ("x", o); std::fclose (o); }
    setenv ("CH_LETHAL_PATH", lib.c_str(), 1);
    {
        Mpc m;
        CHECK (m.get ("Sound") == 0, "a new track starts on its own sound");
        m.tap ("Sound Forward"); CHECK (m.get ("Sound") == 1 && m.told ("Sound") == 1 && m.told ("Cutoff") > 8900 && m.told ("Cutoff") < 9100, "arrow: Horizon Supersaw, and the MPC is told its cutoff (%g)", m.told ("Cutoff"));
        m.tap ("Sound Forward", 30); CHECK (m.get ("Sound") == 2 && m.told ("Model") == 3 && m.told ("Arp") == 1, "again: Chip Arp, one step per tap");
        m.tap ("Sound Back"); m.tap ("Sound Back", 140); CHECK (m.get ("Sound") == 18, "back twice wraps to the last (%g)", m.get ("Sound"));
        m.put ("Cutoff", 777); m.run (400); CHECK (std::fabs (m.get ("Cutoff") - 777) < 1, "a knob turned afterwards stays (%g)", m.get ("Cutoff"));
        m.put ("Sound", 8); m.run (300); CHECK (m.get ("Model") == 9, "picked from the list: Future R&B Keys");
        m.tap ("Arp On 5"); CHECK (m.get ("Arp On 5") == 0, "a tapped step goes out once"); m.tap ("Arp On 5", 30); CHECK (m.get ("Arp On 5") == 1, "    and comes back");
        m.put ("FX View", 2); m.run (150); CHECK (m.told ("Vis FX") == m.get ("FX Slot 3") && m.get ("Vis FX") == 7, "the FX page follows the chosen slot");
        m.put ("FX Slot 3", 3); m.run (150); CHECK (m.told ("Vis FX") == 3, "    and its new effect");
        // ---- the library
        m.tap ("Preset Forward"); CHECK (std::fabs (m.get ("Preset") - 0.5f) < 1e-3 && std::fabs (m.told ("Preset") - 0.5f) < 1e-3, "library arrow: 2nd of 3 presets (%g)", m.get ("Preset"));
        m.tap ("Arp File Back"); CHECK (m.get ("Arp Pattern") == 1, "arp arrow back wraps to the last (%g)", m.get ("Arp Pattern"));
        m.tap ("Gate File Forward"); CHECK (m.get ("Gate Pattern") == 0, "an empty list does nothing");
        // ---- the MPC's own program list
        m.e->dispatcher (m.e, effSetProgram, 0, 3, nullptr, 0); m.run (300); CHECK (m.get ("Sound") == 4 && m.told ("Sound") == 4, "the MPC's program list shows on the page too");
    }
    {   // ---- pads
        Mpc m; m.put ("Model", 1); m.put ("Release", 5); m.put ("Cutoff", 20000);
        m.midi (0x90, 60, 100); const double plain = brightness (m, 200); m.midi (0x80, 60, 0); m.run (150);
        m.put ("MPCe Pads", 1); m.run (60);
        m.pad (2, 60, -0.9f, -0.9f); const double dark = brightness (m, 200); m.run (80);
        CHECK (dark < plain * 0.7, "low left corner is darker (%.3f, plain %.3f)", dark, plain); CHECK (m.told ("Vis Corner") == 4, "    and lights up (%g)", m.told ("Vis Corner"));
        m.lift (2, 60); m.run (150); CHECK (m.told ("Vis Corner") == 1, "lifted: no corner lit");
        m.pad (3, 60, 0.9f, 0.9f); const double up = brightness (m, 200); m.lift (3, 60); m.run (150); CHECK (up > plain * 1.15, "top right corner plays higher (%.3f)", up);
        m.pad (4, 60, 0, 0); const double mid = brightness (m, 200); m.lift (4, 60); m.run (150); CHECK (std::fabs (mid / plain - 1) < 0.1, "the middle is the plain sound (%.3f)", mid);
        m.put ("MPCe Pads", 0); m.run (60); m.midi (0x90, 60, 100); const double off = brightness (m, 200); m.midi (0x80, 60, 0); CHECK (std::fabs (off / plain - 1) < 0.1, "switched off: plain again (%.3f)", off); m.run (150);
        // ---- a cable
        m.put ("Cutoff", 300); m.put ("Cable 1 From", 1); m.put ("Cable 1 To", 1); m.put ("Cable 1 Amount", 100); m.midi (0xB0, 1, 0);
        m.midi (0x90, 60, 100); m.run (100); const double low = brightness (m, 200); m.midi (0xB0, 1, 127); m.run (150); const double high = brightness (m, 200);
        CHECK (high > low * 2, "wheel to cutoff opens the sound (%.3f to %.3f)", low, high); CHECK (std::fabs (m.get ("Cutoff") - 300) < 1, "    without moving the knob");
        m.midi (0x80, 60, 0);
        // ---- a project
        m.put ("Sound", 5); m.run (300); m.put ("Cutoff", 1234); auto s = m.state(); m.put ("Sound", 9); m.run (300); m.load (s); m.run (300);
        CHECK (m.get ("Sound") == 5 && std::fabs (m.get ("Cutoff") - 1234) < 2, "a saved project comes back with its own cutoff (%g)", m.get ("Cutoff")); CHECK (std::fabs (m.told ("Cutoff") - 1234) < 2 || m.told ("Sound") == 5, "    and the pages are told");
        Mpc n; n.load (s); n.run (300); CHECK (n.get ("Sound") == 5 && std::fabs (n.get ("Cutoff") - 1234) < 2 && n.get ("Cable 1 From") == 1, "    also in a new track");
    }
    if (argc > 1)
    {
        std::vector<uint8_t> s; FILE* f = std::fopen (argv[1], "rb"); int ch; while (f && (ch = std::fgetc (f)) != EOF) s.push_back ((uint8_t) ch);
        Mpc m; m.put ("Sound", 9); m.put ("MPCe Pads", 1); m.run (300); m.load (s); m.run (300);
        CHECK (std::fabs (m.get ("Cutoff") - 1234) < 2 && m.get ("Model") == 5 && m.get ("Chord") == 3 && m.get ("Sound") == 0 && m.get ("MPCe Pads") == 0, "a project saved with 1.0 opens as it was, with the additions at rest");
    }
    CHECK (onAudio.load() == 0, "the MPC was never told from the audio thread");
    std::printf (fails ? "%d FAILED\n" : "all passed\n", fails); std::fflush (stdout); _exit (fails ? 1 : 0);
}
