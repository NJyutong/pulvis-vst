#pragma once
#include "display.hpp"
#include <array>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace pulvis {
// Both fixed-source plugins share one internal enum but expose only controls
// relevant to their own oscillator or sample algorithm.
enum InstrumentControl {
    ISource, IWaveform, IDensity, IGrainSize, IPosition, ISampleSlot, IOutputGain, IPan,
    IWindow, IPitch, IWarp, IPositionJitter, IPitchJitter, ISpread, IHold,
    IDirection, ISeed, ITimeJitter, IScan, IScale, ISync, IQuality, IScaleMode, IKeyRoot,
    InstrumentControlCount
};
struct InstrumentControlSpec {
    const char* channel;
    const char16_t* title;
    const char16_t* unit;
    double low, high, initial;
    bool toggle;
};
inline constexpr std::array<InstrumentControlSpec, InstrumentControlCount> instrumentControls{{
    {"source", u"Source", u"", 0, 1, 0, true},
    {"wave", u"Waveform", u"", 0, 3, 0, false},
#if defined(PULVIS_GRAIN_SAMPLE_PLUGIN)
    {"density", u"Density", u"gr/s", 0, 24, 12, false},
#else
    {"density", u"Density", u"gr/s", 0, 48, 24, false},
#endif
    {"size", u"Grain length", u"ms", 2, 400, 80, false},
    {"position", u"Position", u"%", 0, 127, 32, false},
    {"slot", u"Sample slot", u"", 1, 8, 1, false},
    {"gain", u"Output", u"dB", -24, 12, -12, false},
    {"pan", u"Pan", u"%", 0, 127, 64, false},
    {"window", u"Window", u"", 0, 2, 0, false},
    {"pitch", u"Pitch", u"st", -48, 48, 0, false},
    {"warp", u"Phase warp", u"%", 0, 127, 0, false},
    {"pos_jitter", u"Position scatter", u"%", 0, 127, 8, false},
    {"pitch_jitter", u"Pitch scatter", u"st", 0, 24, 0, false},
    {"spread", u"Spread", u"%", 0, 127, 64, false},
    {"hold", u"Hold", u"", 0, 1, 0, true},
    {"reverse", u"Direction", u"", 0, 1, 0, true},
    {"seed", u"Seed", u"", 0, 65534, 1, false},
    {"time_jitter", u"Time scatter", u"%", 0, 100, 0, false},
    {"scan", u"Scan", u"%", -100, 100, 0, false},
    {"pulvis_90_scale", u"Pitch quantize", u"", 0, 7, 0, false},
    {"pulvis_90_sync", u"Tempo sync", u"", 0, 8, 0, false},
    {"pulvis_quality", u"CPU mode", u"", 0, 3, 0, false},
    {"pulvis_90_scalemode", u"Scale mode", u"", 0, 1, 1, false},
    {"pulvis_90_keyroot", u"Key root", u"", 0, 11, 0, false}
}};
inline double instrumentInitial(int id) {
    switch(id) {
    case ISource:
#if defined(PULVIS_GRAIN_SAMPLE_PLUGIN)
        return 1;
#else
        return 0;
#endif
    case IDensity:
#if defined(PULVIS_GRAIN_SAMPLE_PLUGIN)
        return 12;
#else
        return 24;
#endif
    case IGrainSize: return 80;
    case IPosition: return 32;
    case IOutputGain: return -12;
    case IPan: return 64;
    case IPositionJitter:
#if defined(PULVIS_GRAIN_SAMPLE_PLUGIN)
        return 8;
#else
        return 0;
#endif
    case IScaleMode: return 1;
    default: return instrumentControls[id].initial;
    }
}
inline bool instrumentControlVisible(int id) {
    switch(id) {
    case ISource: case IScaleMode: return false;
#if defined(PULVIS_GRAIN_SAMPLE_PLUGIN)
    case IWaveform: case IWarp: return false;
    case IPosition: case ISampleSlot: case IScan: case IDirection: return true;
#else
    case IWaveform: case IWarp: return true;
    case IPosition: case ISampleSlot: case IScan: case IDirection: return false;
#endif
    default: return true;
    }
}
using InstrumentValues = std::array<double, InstrumentControlCount>;
inline InstrumentValues instrumentDefaults() {
    InstrumentValues v{};
    for(int i=0;i<InstrumentControlCount;++i) {
        const auto& c=instrumentControls[i]; const double initial=instrumentInitial(i);
        v[i]=(initial-c.low)/(c.high-c.low);
    }
    return v;
}
struct SamplePreview {
    std::array<float,480> peaks{};
    bool available{};
    void build(const std::vector<float>& pcm);
};
struct WaveData { std::vector<float> pcm; double rate{}; SamplePreview preview; };
struct SampleSlot {
    std::wstring path;
    std::string hash;
    int rootNote{60};
    double duration{},sampleRate{};
    std::shared_ptr<const WaveData> wave;
    bool missing{};
};
using SampleSlots = std::array<SampleSlot,8>;
using InstrumentDisplay = DisplayFrame;
bool loadWaveFile(const std::wstring& path, SampleSlot& out, std::string& error);
std::string hashWaveFile(const std::wstring& path, std::string& error);

class InstrumentEngine {
public:
    static constexpr int block=32;
    InstrumentEngine(); ~InstrumentEngine();
    bool start(double rate,const SampleSlots& samples,bool cacheSinc=true);
    void stop();
    void resetGate();
    void setRoot(int slot,int root);
    InstrumentDisplay display(bool fft = false) const;
    void frame(int note,double velocity,bool gate,const InstrumentValues& values,double tempo,
               double& left,double& right);
private:
    struct Runtime;
    std::unique_ptr<Runtime> rt;
};
}
