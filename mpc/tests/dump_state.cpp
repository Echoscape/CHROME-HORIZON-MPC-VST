// Prints every parameter's value and text, for tools/preview.py:   dump_state <sound 0-18> [Name=value ...] > dump.txt
#include "../src/ChromeHorizon.cpp"
int main(int argc, char** argv)
{
    setenv("CH_LETHAL_PATH", "/none", 0);
    ChromeHorizon c; c.prepare(44100, 128);
    float l[128], r[128]; float* out[2] = { l, r };
    auto run = [&](int blocks) { for (int b = 0; b < blocks; ++b) { mpc::ProcessContext x; x.outputs = out; x.numOutputs = 2; x.numFrames = 128; x.sampleRate = 44100; x.midi = nullptr; x.numMidiEvents = 0; c.process(x); } };
    run(4); std::this_thread::sleep_for(std::chrono::milliseconds(100));
    c.set(c.pageParams().sound, (float)(argc > 1 ? std::atoi(argv[1]) : 1)); std::this_thread::sleep_for(std::chrono::milliseconds(250));
    std::vector<std::pair<int, float>> late;
    for (int a = 2; a < argc; ++a)
    {
        const std::string s = argv[a]; const size_t e = s.find('=');
        for (int i = 0; i < c.numParams(); ++i) if (c.param(i).name == s.substr(0, e)) { c.set(i, (float)std::atof(s.c_str() + e + 1)); late.push_back({ i, (float)std::atof(s.c_str() + e + 1) }); }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    for (auto& v : late) c.set(v.first, v.second);
    for (int i = 0; i < c.numParams(); ++i)
    {
        std::string t; if (!c.formatValue(i, c.get(i), t)) t = c.param(i).display(c.get(i));
        std::printf("P\t%d\t%f\t%s\t%s\t0\t1\n", i, c.getNormalised(i), t.c_str(), c.param(i).name.c_str());
    }
    std::fflush(stdout); _exit(0);
}
