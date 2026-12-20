#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <mutex>

namespace pulvis {
struct DisplayFrame {
    std::array<float,736> frame{};
    std::array<float,2048> audio{};
    std::array<float,2> peaks{};
    int note{-1},velocity{};
};

// Accumulate the final stereo output across host blocks, including the
// sample replacement crossfade. The editor consumes both peaks at UI rate.
struct PeakBlock {
    double left{},right{};
    void add(double l,double r) {
        left=std::max(left,std::abs(l));
        right=std::max(right,std::abs(r));
    }
};
class MeterTap {
    std::atomic<float> left{},right{};
    std::atomic<int> midi{};
    static void raise(std::atomic<float>& peak,float value) {
        if (value>peak.load(std::memory_order_relaxed)) peak.store(value,std::memory_order_relaxed);
    }
public:
    void publish(const PeakBlock& block,int note=-1,double velocity=0) {
        raise(left,float(block.left));
        raise(right,float(block.right));
        midi.store(note<0?0:((note+1)<<8)|int(velocity*127+.5),std::memory_order_relaxed);
    }
    void read(DisplayFrame& data) {
        data.peaks={left.exchange(0,std::memory_order_relaxed),right.exchange(0,std::memory_order_relaxed)};
        const auto packed=midi.load(std::memory_order_relaxed);
        data.note=(packed>>8)-1;
        data.velocity=packed&255;
    }
};

// The editor asks for the next block's state. Closed views cost one relaxed
// load per control block. Only FFT mode needs recent output samples.
class OutputMonitor {
    enum Request { idle, field, spectrum };
    std::atomic<Request> requested{idle};
    std::mutex gate;
    DisplayFrame published{};
    std::array<float,2048> history{};
    int cursor{}, remaining{};
public:
    bool wantsFrame() const { return requested.load(std::memory_order_relaxed)!=idle; }
    DisplayFrame read(bool fft) {
        std::lock_guard lock(gate);
        requested.store(fft ? spectrum : field, std::memory_order_relaxed);
        return published;
    }

    template<typename Sample>
    void update(const Sample* view, const Sample* output, int frames, double rate, bool fresh=true) {
        // A request that arrives during rendering stays pending for the next period.
        auto mode = fresh ? requested.load(std::memory_order_relaxed) : idle;
        if (mode == idle && remaining <= 0) return;
        if (mode == spectrum) remaining = int(rate / 5);
        if (remaining > 0) {
            for (int i=0; i<frames; ++i) {
                history[cursor] = float((output[2*i] + output[2*i+1]) * .5);
                cursor = (cursor+1) % int(history.size());
            }
            remaining -= frames;
        }
        if (mode == idle) return;
        std::unique_lock lock(gate, std::try_to_lock);
        if (!lock) return;
        mode = requested.exchange(idle, std::memory_order_relaxed);
        std::transform(view, view + published.frame.size(), published.frame.begin(),
                       [](Sample v) { return std::isfinite(v) ? float(v) : 0.f; });
        if (mode == spectrum) {
            auto next = std::copy(history.begin()+cursor, history.end(), published.audio.begin());
            std::copy(history.begin(), history.begin()+cursor, next);
        }
    }
};
}
