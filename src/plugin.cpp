#include <limits>
#include "licensing/sync.hpp"
#include <cstring>
#include "engine.hpp"
#include "freeze_view.hpp"
#include "base/source/fstreamer.h"
#include "public.sdk/source/main/pluginfactory.h"
#include "public.sdk/source/vst/vstaudioeffect.h"
#include "public.sdk/source/vst/vsteditcontroller.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include <algorithm>
#include <cmath>
#include <atomic>
#include <mutex>

namespace pulvis {
using namespace Steinberg;
using namespace Steinberg::Vst;
#define FREEZE_PROCESSOR INLINE_UID(0x9CC87643,0x966B4AE8,0xA8A53A38,0x3E77294B)
#define FREEZE_CONTROLLER INLINE_UID(0x80602935,0x189749AF,0xA64E06AF,0xB09AA349)
static const FUID controllerId(0x80602935,0x189749AF,0xA64E06AF,0xB09AA349);

bool readState(IBStream* stream, Values& values, Snapshot* snapshot = nullptr) {
    if (!stream) return false;
    IBStreamer reader(stream, kLittleEndian);
    int32 version{};
    Values next=defaults();
    if (!reader.readInt32(version) || version < 1 || version > 4) return false;
    const int parameterCount = version < 3 ? 8 : version == 3 ? 19 : Count;
    for (int i=0; i<parameterCount; ++i) {
        double& value=next[i];
        if (!reader.readDouble(value) || !std::isfinite(value) || value < 0 || value > 1) return false;
    }
    next[Capture] = 0;
    if (version >= 2) {
        int32 frames{};
        double rate{};
        if (!reader.readDouble(rate) || !reader.readInt32(frames) || frames < 0 ||
            !std::isfinite(rate) || rate < 0 || rate > 2000000 ||
            (frames > 0 && (rate < 1 || frames > 8*rate))) return false;
        Snapshot temp{rate};
        // The controller must reject the same damaged state as the processor.
        // It can validate the PCM in chunks without retaining a second snapshot.
        if (snapshot) temp.pcm.resize(frames);
        std::array<float,4096> scratch;
        for (int32 pos=0; pos<frames;) {
            const auto count=std::min<int32>(frames-pos,int32(scratch.size()));
            float* dst=snapshot ? temp.pcm.data()+pos : scratch.data();
            const auto bytes=count*int32(sizeof(float));
            if (reader.readRaw(dst,bytes)!=bytes) return false;
            for (int32 i=0;i<count;++i) if (!std::isfinite(dst[i])) return false;
            pos+=count;
        }
        if (snapshot) *snapshot = std::move(temp);
    }
    values = next;
    return true;
}
class Controller final : public FreezeController {
    std::shared_ptr<licensing::Sync> licenseSync=licensing::subscribe();
public:
    IPlugView* PLUGIN_API createView(FIDString name) override {
        return name && std::strcmp(name, ViewType::kEditor)==0 ? createFreezeView(*this) : nullptr;
    }
    static FUnknown* make(void*) { return static_cast<IEditController*>(new Controller); }
    tresult PLUGIN_API initialize(FUnknown* context) override {
        auto result = EditController::initialize(context);
        if (result != kResultOk) return result;
        for (int i = 0; i < Count; ++i) {
            const auto& c = controls[i];
            int flags = ParameterInfo::kCanAutomate;
            if (i == Bypass) flags |= ParameterInfo::kIsBypass;
            int steps=c.toggle?1:i==Window?2:i==Pitch?96:i==PitchJitter?24:i==Seed?65534:
                i==Scale?7:i==Sync?8:i==Quality?3:i==ScaleMode?1:i==KeyRoot?11:0;
            parameters.addParameter(new RangeParameter(c.title, i, c.unit, c.low, c.high, c.initial,
                                                        steps, flags));
        }
        return kResultOk;
    }
    tresult PLUGIN_API setComponentState(IBStream* stream) override {
        Values values{};
        if (!readState(stream, values)) return kResultFalse;
        for (int i = 0; i < Count; ++i) setParamNormalized(i, values[i]);
        return kResultOk;
    }
};
struct Cursor {
    IParamValueQueue* queue{};
    int32 index{}, offset{};
    double value{};
    void advance() {
        if (!queue || index >= queue->getPointCount() ||
            queue->getPoint(index++, offset, value) != kResultTrue) queue = nullptr;
    }
};
class Processor final : public AudioEffect {
    std::mutex stateGate;
    std::unique_ptr<Engine> engine, nextEngine, retired;
    Snapshot inactiveSnapshot;
    Values nextValues{};
    std::array<std::atomic<double>, Count> published;
    Values values{defaults()};
    bool capturePending{};
    MeterTap meter;
    void applyControls(const Values& v) {
        values = v;
        for (int i=0; i<Count; ++i) published[i].store(v[i]);
        capturePending = false;
    }
public:
    Processor() { processContextRequirements.needTempo(); setControllerClass(controllerId); applyControls(defaults()); }
    static FUnknown* make(void*) { return static_cast<IAudioProcessor*>(new Processor); }
    tresult PLUGIN_API initialize(FUnknown* ctx) override {
        auto result = AudioEffect::initialize(ctx);
        if (result != kResultOk) return result;
        addAudioInput(STR16("Input"), SpeakerArr::kStereo);
        addAudioOutput(STR16("Output"), SpeakerArr::kStereo);
        return kResultOk;
    }
    tresult PLUGIN_API setBusArrangements(SpeakerArrangement* in, int32 ni,
                                          SpeakerArrangement* out, int32 no) override {
        if (ni != 1 || no != 1 || !in || !out ||
            (out[0] != SpeakerArr::kMono && out[0] != SpeakerArr::kStereo) ||
            (in[0] != SpeakerArr::kMono && in[0] != SpeakerArr::kStereo)) return kResultFalse;
        return AudioEffect::setBusArrangements(in, ni, out, no);
    }
    tresult PLUGIN_API canProcessSampleSize(int32 size) override {
        return size == kSample32 || size == kSample64 ? kResultTrue : kResultFalse;
    }
    tresult PLUGIN_API setActive(TBool active) override {
        std::lock_guard lock(stateGate);
        capturePending = false;
        if (active && !engine) {
            auto prepared = std::make_unique<Engine>();
            if (!prepared->start(processSetup.sampleRate, inactiveSnapshot)) return kResultFalse;
            engine = std::move(prepared);
            inactiveSnapshot = {};
        }
        if (!active && engine) {
            if (nextEngine) { engine = std::move(nextEngine); applyControls(nextValues); }
            inactiveSnapshot = engine->snapshot();
            engine.reset();
            retired.reset();
        }
        return AudioEffect::setActive(active);
    }
    uint32 PLUGIN_API getLatencySamples() override { return Engine::block; }
    uint32 PLUGIN_API getTailSamples() override { return kInfiniteTail; }
    tresult PLUGIN_API notify(IMessage* message) override {
        if(!message || !message->getMessageID() || std::strcmp(message->getMessageID(),"Pulvis.ReadDisplay"))
            return AudioEffect::notify(message);
        int64 fft{};
        if (auto* attrs=message->getAttributes()) attrs->getInt("FFT",fft);
        FreezeDisplay data;
        {
            std::unique_lock lock(stateGate,std::try_to_lock);
            if (!lock) return kResultFalse;
            if(engine) data=engine->display(fft!=0);
            meter.read(data);
        }
        auto reply=owned(allocateMessage());
        if(!reply) return kOutOfMemory;
        reply->setMessageID("Pulvis.Display");
        if (!reply->getAttributes() || reply->getAttributes()->setBinary("frame",&data,sizeof(data))!=kResultOk) return kResultFalse;
        return sendMessage(reply);
    }
    tresult PLUGIN_API setState(IBStream* stream) override {
        Values restored{};
        Snapshot snapshot;
        try {
            if (!readState(stream, restored, &snapshot)) return kResultFalse;
            std::lock_guard lock(stateGate);
            if (engine) {
                auto prepared = std::make_unique<Engine>();
                if (!prepared->start(processSetup.sampleRate, snapshot)) return kResultFalse;
                retired.reset();
                nextEngine = std::move(prepared);
                nextValues = restored;
            } else {
                inactiveSnapshot = std::move(snapshot);
                applyControls(restored);
            }
        } catch (const std::bad_alloc&) { return kOutOfMemory; }
        return kResultOk;
    }
    tresult PLUGIN_API getState(IBStream* stream) override {
        if (!stream) return kResultFalse;
        Values outgoing{};
        Snapshot saved;
        try {
            std::lock_guard lock(stateGate);
            auto* source = nextEngine ? nextEngine.get() : engine.get();
            saved = source ? source->snapshot() : inactiveSnapshot;
            for (int i=0; i<Count; ++i) outgoing[i] = nextEngine ? nextValues[i] : published[i].load();
        } catch (const std::bad_alloc&) { return kOutOfMemory; }
        IBStreamer writer(stream, kLittleEndian);
        if (!writer.writeInt32(4)) return kResultFalse;
        for (int i=0; i<Count; ++i)
            if (!writer.writeDouble(i == Capture ? 0 : outgoing[i])) return kResultFalse;
        if (!writer.writeDouble(saved.pcm.empty() ? 0 : saved.rate) ||
            !writer.writeInt32(int32(saved.pcm.size()))) return kResultFalse;
        const auto bytes = int32(saved.pcm.size()*sizeof(float));
        if (bytes && writer.writeRaw(saved.pcm.data(), bytes) != bytes) return kResultFalse;
        return kResultOk;
    }
    tresult PLUGIN_API process(ProcessData& data) override {
        {
            std::unique_lock lock(stateGate, std::try_to_lock);
            if (lock && nextEngine) {
                retired = std::move(engine);
                engine = std::move(nextEngine);
                applyControls(nextValues);
            }
        }
        int32 nextChange = std::numeric_limits<int32>::max();
        std::array<Cursor, Count> cursors{};
        if (auto* changes = data.inputParameterChanges) {
            for (int q = 0; q < changes->getParameterCount(); ++q) {
                auto* queue = changes->getParameterData(q);
                if (!queue || queue->getParameterId() >= Count) continue;
                auto& cursor = cursors[queue->getParameterId()];
                cursor.queue = queue;
                cursor.advance();
                if (cursor.queue) nextChange = std::min(nextChange, cursor.offset);
            }
        }
        auto update = [&](int32 frame) {
            if (frame < nextChange) return;
            nextChange = std::numeric_limits<int32>::max();
            for (int id = 0; id < Count; ++id) {
                auto& c = cursors[id];
                while (c.queue && c.offset <= frame) {
                    if (std::isfinite(c.value)) {
                        double value = std::clamp(c.value, 0., 1.);
                        if (controls[id].toggle) value = value >= 0.5;
                        if (id == Capture && value > values[id]) capturePending = true;
                        values[id] = value;
                        published[id].store(value);
                    }
                    c.advance();
                }
                if (c.queue) nextChange = std::min(nextChange, c.offset);
            }
        };
        if (data.numSamples<=0 || data.numOutputs<=0 || !data.outputs ||
            (data.outputs[0].numChannels != 1 && data.outputs[0].numChannels != 2)) {
            update(std::max(0, data.numSamples));
            return kResultOk;
        }
        auto& out = data.outputs[0];
        auto* in = data.numInputs && data.inputs ? &data.inputs[0] : nullptr;
        double tempo=120.;
        if(data.processContext && (data.processContext->state&ProcessContext::kTempoValid) &&
           std::isfinite(data.processContext->tempo) && data.processContext->tempo>0)
            tempo=data.processContext->tempo;
        auto render = [&](auto** output, auto** input) {
            const bool mono=out.numChannels==1;
            uint64 silent = mono ? 1 : 3;
            PeakBlock peaks;
            for (int32 i = 0; i < data.numSamples; ++i) {
                update(i);
                const double l = input && in->numChannels > 0 && input[0] && !(in->silenceFlags & 1) ? input[0][i] : 0;
                double r = l;
                if (in && in->numChannels > 1)
                    r = input && input[1] && !(in->silenceFlags & 2) ? input[1][i] : 0;
                double wetL{}, wetR{};
                if (engine) engine->frame(l, r, values, tempo, capturePending, wetL, wetR);
                if (mono) wetL=wetR=(wetL+wetR)*.5;
                if (output && output[0]) output[0][i] = static_cast<std::remove_reference_t<decltype(output[0][i])>>(wetL);
                if (!mono && output && output[1]) output[1][i] = static_cast<std::remove_reference_t<decltype(output[1][i])>>(wetR);
                peaks.add(wetL,wetR);
                if (wetL != 0) silent &= ~uint64(1);
                if (wetR != 0) silent &= ~uint64(2);
            }
            meter.publish(peaks);
            out.silenceFlags = silent;
        };
        if (data.symbolicSampleSize == kSample64)
            render(out.channelBuffers64, in ? in->channelBuffers64 : nullptr);
        else render(out.channelBuffers32, in ? in->channelBuffers32 : nullptr);
        return kResultOk;
    }
};
}
BEGIN_FACTORY("Pulvis", "https://pulvis.cnquake.xyz", "", Steinberg::PFactoryInfo::kNoFlags)
DEF_VST3_CLASS("Pulvis Freeze FX", "Fx|Delay", Steinberg::Vst::kDistributable, "1.0",
               FREEZE_PROCESSOR, pulvis::Processor::make, FREEZE_CONTROLLER, pulvis::Controller::make)
END_FACTORY
