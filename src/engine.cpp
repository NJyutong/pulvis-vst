#include "engine.hpp"
#include "runtime_library.hpp"
#include <csound.h>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <cmath>
#include <string>
#include <algorithm>
#include <atomic>
#include <mutex>

namespace pulvis {
namespace {
// Resampling runs while preparing a restored engine. Cache each fractional
// phase so the inner audio-data loop contains only multiply/add operations.
void restorePcm(const Snapshot& saved, double rate, float* output, int frames) {
    if (rate == saved.rate) {
        std::copy_n(saved.pcm.data(), frames, output);
        return;
    }
    constexpr int phases = 512;
    constexpr double pi = 3.14159265358979323846;
    const double ratio = saved.rate / rate;
    const double bandwidth = std::min(1.0, 1.0 / ratio);
    const int radius = int(std::min(512., std::ceil(20. / bandwidth)));
    const int taps = 2 * radius;
    const double cutoff = bandwidth * .96;
    std::vector<double> kernels(phases * taps);
    for (int phase = 0; phase < phases; ++phase) {
        double* kernel = kernels.data() + phase*taps;
        double sum = 0;
        for (int j = 0; j < taps; ++j) {
            const double x = j - radius + 1 - double(phase)/phases;
            const double angle = pi*x/radius;
            const double window = .42 + .5*std::cos(angle) + .08*std::cos(2*angle);
            kernel[j] = window * (x == 0 ? cutoff : std::sin(pi*cutoff*x)/(pi*x));
            sum += kernel[j];
        }
        for (int j = 0; j < taps; ++j) kernel[j] /= sum;
    }
    const int last = int(saved.pcm.size()) - 1;
    for (int i = 0; i < frames; ++i) {
        const double pos = std::min(i * ratio, double(last));
        const int center = int(pos);
        const int first = center - radius + 1;
        const double* kernel = kernels.data() + int((pos-center)*phases)*taps;
        double value = 0;
        if (first >= 0 && first + taps <= last + 1) {
            for (int j = 0; j < taps; ++j) value += saved.pcm[first+j] * kernel[j];
        } else {
            for (int j = 0; j < taps; ++j) value += saved.pcm[std::clamp(first+j,0,last)] * kernel[j];
        }
        output[i] = float(value);
    }
}
}
struct Engine::Runtime {
    runtime::Handle library{};
    CSOUND* cs{};
    decltype(&csoundDestroy) destroy{};
    decltype(&csoundPerformKsmps) perform{};
    std::array<cs_float*, Count> channels{};
    cs_float* bpm{};
    cs_float* input{};
    const cs_float* output{};
    int cursor{};
    bool hasOutput{}, captureWasHigh{};
    double rate{};
    cs_float *tables[2]{}, *serial{}, *table{}, *head{}, *count{};
    int capacity{}, lastSerial{};
    cs_float* view{};
    OutputMonitor monitor;
    std::array<float,560> overview{};
    int overviewSerial{-1};
    // One writer in process(), one serialized non-audio reader. A reader pins
    // its slot before copying; the writer can always publish into a third slot.
    struct Slot { std::vector<float> data; int used{},serial{}; };
    std::array<Slot, 3> slots;
    std::atomic<int> latest{0}, reading{-1};
    // Serialized on the non-audio side by the processor's state gate.
    struct ReadSlot {
        Runtime& rt;
        int index;
        explicit ReadSlot(Runtime& r):rt(r) {
            do { index=rt.latest.load(); rt.reading.store(index); }
            while (rt.latest.load()!=index);
        }
        const Slot& get() const { return rt.slots[index]; }
        ~ReadSlot() { rt.reading.store(-1); }
    };
    void publishCapture() {
        if (int(*serial) == lastSerial) return;
        lastSerial = int(*serial);
        const int active = latest.load(), pinned = reading.load();
        int dest = 0;
        while (dest == active || dest == pinned) ++dest;
        auto& slot = slots[dest];
        slot.used = int(*count);
        slot.serial=lastSerial;
        const int start = (int(*head) - slot.used + capacity) % capacity;
        const int first = std::min(slot.used, capacity - start);
        const auto* src = tables[int(*table) == 81 ? 0 : 1];
        std::transform(src + start, src + start + first, slot.data.begin(),
                       [](cs_float value) { return static_cast<float>(value); });
        std::transform(src, src + (slot.used - first), slot.data.begin() + first,
                       [](cs_float value) { return static_cast<float>(value); });
        latest.store(dest);
    }
    ~Runtime() {
        if (cs) destroy(cs);
        if (library) runtime::close(library);
    }
    template<typename T> T symbol(const char* name) const {
        auto function = reinterpret_cast<T>(runtime::symbol(library, name));
        if (!function) throw std::runtime_error(name);
        return function;
    }
};
Engine::Engine() = default;
Engine::~Engine() = default;
void Engine::stop() { rt.reset(); }
FreezeDisplay Engine::display(bool fft) const {
    FreezeDisplay result;
    if (!rt) return result;
    static_cast<DisplayFrame&>(result)=rt->monitor.read(fft);
    Runtime::ReadSlot read(*rt);
    const auto& slot=read.get();
    if (slot.used<=0) return result;
    if (rt->overviewSerial!=slot.serial) {
        const auto n=rt->overview.size();
        for(size_t col=0;col<n;++col) {
            const size_t start=col*slot.used/n,end=std::max(start+1,(col+1)*slot.used/n);
            float peak=0;
            for (size_t j=start;j<end;++j) peak=std::max(peak,std::abs(slot.data[j]));
            rt->overview[col]=peak;
        }
        rt->overviewSerial=slot.serial;
    }
    result.seconds=slot.used/rt->rate;
    result.snapshotPeaks=rt->overview;
    return result;
}
Snapshot Engine::snapshot() const {
    if (!rt) return {};
    Runtime::ReadSlot read(*rt);
    const auto& slot=read.get();
    return {rt->rate, {slot.data.begin(), slot.data.begin() + slot.used}};
}
bool Engine::start(double rate, const Snapshot& saved) {
    if (!std::isfinite(rate) || rate < 1 || rate > 2000000) return false;
    try {
        const auto resources = runtime::resources();
        const auto dir = resources / "csound";
        auto next = std::make_unique<Runtime>();
        next->library = runtime::open(dir);
        if (!next->library) return false;
#define CS_FUNCTION(name) next->symbol<decltype(&name)>(#name)
        if (CS_FUNCTION(csoundGetSizeOfMYFLT)() != sizeof(cs_float)) return false;
        CS_FUNCTION(csoundInitialize)(CSOUNDINIT_NO_SIGNAL_HANDLER | CSOUNDINIT_NO_ATEXIT);
        next->destroy = CS_FUNCTION(csoundDestroy);
        next->perform = CS_FUNCTION(csoundPerformKsmps);
        next->cs = CS_FUNCTION(csoundCreate)(nullptr, (dir / "opcodes").u8string().c_str());
        if (!next->cs) return false;
        CS_FUNCTION(csoundSetMessageStringCallback)(next->cs, [](CSOUND*, int32_t, const char* str) {
            runtime::debug(str);
        });
        std::ifstream file(resources / "Freeze.csd", std::ios::binary);
        std::string csd{std::istreambuf_iterator<char>(file), {}};
        auto replace = [&](const std::string& marker,const std::string& value) {
            const auto at=csd.find(marker);
            if(at==std::string::npos) throw std::runtime_error("Missing Csound template marker: "+marker);
            csd.replace(at,marker.size(),value);
        };
        const int restoreFrames=saved.pcm.empty()?0:std::clamp(int(std::lround(saved.pcm.size()*rate/saved.rate)),1,int(8*rate));
        replace("@SAMPLE_RATE@",std::to_string(rate));
        replace("@RESTORE_COUNT@",std::to_string(restoreFrames));
        if (CS_FUNCTION(csoundCompileCSD)(next->cs, csd.c_str(), 1, 0) ||
            CS_FUNCTION(csoundStart)(next->cs)) return false;
        auto getChannel = CS_FUNCTION(csoundGetChannelPtr);
        auto channel = [&](const char* name, int direction) {
            void* ptr{};
            if (getChannel(next->cs, &ptr, name, CSOUND_CONTROL_CHANNEL | direction)) throw std::runtime_error(name);
            return static_cast<cs_float*>(ptr);
        };
        next->rate = rate;
        auto getTable = CS_FUNCTION(csoundGetTable);
        if(getTable(next->cs,&next->view,85)!=736) return false;
        next->capacity = getTable(next->cs, &next->tables[0], 81);
        if (next->capacity != int(8*rate) || next->capacity <= 0 ||
            getTable(next->cs, &next->tables[1], 82) != next->capacity) return false;
        next->serial = channel("saved_serial", CSOUND_OUTPUT_CHANNEL);
        next->table = channel("saved_table", CSOUND_OUTPUT_CHANNEL);
        next->head = channel("saved_head", CSOUND_OUTPUT_CHANNEL);
        next->count = channel("saved_count", CSOUND_OUTPUT_CHANNEL);
        next->bpm = channel("bpm", CSOUND_INPUT_CHANNEL);
        for (auto& slot : next->slots) slot.data.resize(next->capacity);
        if (!saved.pcm.empty()) {
            auto& first = next->slots[0];
            first.used = restoreFrames;
            restorePcm(saved, rate, first.data.data(), first.used);
            std::copy_n(first.data.begin(), first.used, next->tables[0]);
        }
        for (int i = 0; i < Count; ++i) {
            void* ptr{};
            if (getChannel(next->cs, &ptr, controls[i].channel, CSOUND_CONTROL_CHANNEL | CSOUND_INPUT_CHANNEL)) return false;
            next->channels[i] = static_cast<cs_float*>(ptr);
        }
        next->input = CS_FUNCTION(csoundGetSpin)(next->cs);
        next->output = CS_FUNCTION(csoundGetSpout)(next->cs);
        if (!next->input || !next->output) return false;
        // Initialize Csound's score and lookup tables off the render thread.
        // Freeze writing while priming so an empty project has zero recorded frames.
        *next->channels[Freeze] = 1;
        *next->bpm = 120;
        std::fill_n(next->input, block*2, 0);
        if (next->perform(next->cs) != 0) return false;
#undef CS_FUNCTION
        rt = std::move(next);
        return true;
    } catch (const std::exception& e) {
        runtime::debug(e.what());
        return false;
    }
}
void Engine::frame(double left, double right, const Values& v, double tempo, bool& pending,
                   double& outLeft, double& outRight) {
    if (!rt) { outLeft = outRight = 0; return; }
    auto& r = *rt;
    if (r.cursor == 0) {
        for (int i = 0; i < Count; ++i) {
            const auto& c = controls[i];
            *r.channels[i] = (i == Mix || i == Position) ? v[i] : c.low + v[i] * (c.high - c.low);
        }
        *r.bpm=std::clamp(std::isfinite(tempo)?tempo:120.,20.,300.);
        // Guarantee a low control period between two capture commands.
        const bool fire = pending && !r.captureWasHigh;
        *r.channels[Capture] = fire;
        if (fire) pending = false;
        r.captureWasHigh = fire;
    }
    const int offset = 2 * r.cursor;
    outLeft = r.hasOutput ? r.output[offset] : 0;
    outRight = r.hasOutput ? r.output[offset + 1] : 0;
    r.input[offset] = std::isfinite(left) ? left : 0.;
    r.input[offset + 1] = std::isfinite(right) ? right : 0.;
    if (++r.cursor == block) {
        r.hasOutput = r.perform(r.cs) == 0;
        if (r.hasOutput) {
            r.publishCapture();
            r.monitor.update(r.view, r.output, block, r.rate);
        }
        r.cursor = 0;
    }
}
}
