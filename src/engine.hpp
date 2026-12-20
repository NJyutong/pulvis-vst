#pragma once
#include "display.hpp"
#include <array>
#include <memory>
#include <vector>

namespace pulvis {
enum Control { Capture, Source, Mix, Density, Size, Position, Gain, Bypass, Reverse,
    Freeze, Feedback, Pitch, PitchJitter, PosJitter, Window, Pan, Spread, Seed, TimeJitter,
    Scale, Sync, Quality, ScaleMode, KeyRoot, Count };
struct ControlSpec {
    const char* channel;
    const char16_t* title;
    const char16_t* unit;
    double low, high, initial;
    bool toggle;
};
inline constexpr std::array<ControlSpec, Count> controls{{
    {"capture", u"Capture (rising edge)", u"", 0, 1, 0, true},
    {"source", u"Play snapshot", u"", 0, 1, 0, true},
    {"mix", u"Dry / Wet", u"%", 0, 100, 50, false},
    {"density", u"Density", u"gr/s", 0, 24, 18, false},
    {"size", u"Grain length", u"ms", 2, 400, 140, false},
    {"position", u"Lookback", u"%", 0, 100, 0, false},
    {"gain", u"Output", u"dB", -24, 12, -3, false},
    {"bypass", u"Bypass", u"", 0, 1, 0, true},
    {"reverse", u"Reverse", u"", 0, 1, 0, true},
    {"freeze", u"Freeze recording", u"", 0, 1, 0, true},
    {"feedback", u"Feedback", u"", 0, .95, 0, false},
    {"pitch", u"Pitch", u"st", -48, 48, 0, false},
    {"pitch_jitter", u"Pitch jitter", u"st", 0, 24, 0, false},
    {"pos_jitter", u"Position jitter", u"%", 0, 100, 0, false},
    {"window", u"Window", u"", 0, 2, 0, false},
    {"pan", u"Pan", u"%", 0, 100, 50, false},
    {"spread", u"Spread", u"%", 0, 100, 35, false},
    {"seed", u"Seed", u"", 0, 65534, 19, false},
    {"time_jitter", u"Time jitter", u"%", 0, 100, 0, false},
    {"pulvis_85_scale", u"Pitch scale", u"", 0, 7, 0, false},
    {"pulvis_85_sync", u"Tempo sync", u"", 0, 8, 0, false},
    {"pulvis_quality", u"CPU quality", u"", 0, 3, 0, false},
    {"pulvis_85_scalemode", u"Scale mode", u"", 0, 1, 0, false},
    {"pulvis_85_keyroot", u"Key root", u"", 0, 11, 0, false}
}};
using Values = std::array<double, Count>;
inline Values defaults() {
    Values values{};
    for (int i = 0; i < Count; ++i) {
        const auto& c = controls[i];
        values[i] = (c.initial - c.low) / (c.high - c.low);
    }
    return values;
}
struct Snapshot {
    double rate{};
    std::vector<float> pcm; // Mono, oldest frame first.
};
struct FreezeDisplay : DisplayFrame {
    std::array<float,560> snapshotPeaks{};
    double seconds{};
};
class Engine {
public:
    static constexpr int block = 32;
    Engine();
    ~Engine();
    bool start(double rate, const Snapshot& saved);
    Snapshot snapshot() const;
    FreezeDisplay display(bool fft = false) const;
    void stop();
    void frame(double left, double right, const Values& values, double tempo, bool& pendingCapture,
               double& outLeft, double& outRight);
private:
    struct Runtime;
    std::unique_ptr<Runtime> rt;
};
}
