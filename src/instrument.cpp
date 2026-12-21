#include <map>
#include <condition_variable>
#include <thread>
#include <future>
#include <chrono>
#include <limits>
#include "licensing/sync.hpp"
#include "instrument_engine.hpp"
#include "base/source/fstreamer.h"
#include <string_view>
#include <atomic>
#include "editor_controls.hpp"
#include "spectrum.hpp"
#include "editor_view.hpp"
#ifndef _WIN32
#include <codecvt>
#include <locale>
#endif
#include "public.sdk/source/main/pluginfactory.h"
#include "public.sdk/source/vst/vstaudioeffect.h"
#include "public.sdk/source/vst/vsteditcontroller.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#ifdef _WIN32
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <shellapi.h>
#endif
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

namespace pulvis {
using namespace Steinberg;
using namespace Steinberg::Vst;
#if defined(PULVIS_GRAIN_OSC_PLUGIN)
#define INSTRUMENT_PROCESSOR INLINE_UID(0xA4C30D71,0x819B4F20,0x9C1B3A55,0xDCA7E812)
#define INSTRUMENT_CONTROLLER INLINE_UID(0xB0C5E642,0x5F7342D9,0xA2C71D8E,0xF63B1049)
static const FUID instrumentControllerId(0xB0C5E642,0x5F7342D9,0xA2C71D8E,0xF63B1049);
#else
#define INSTRUMENT_PROCESSOR INLINE_UID(0xC72E1A56,0x39D147B4,0x87F0326A,0xD5E91803)
#define INSTRUMENT_CONTROLLER INLINE_UID(0xD18B7C42,0x6A954F03,0xB2E8136D,0x94C70A5F)
static const FUID instrumentControllerId(0xD18B7C42,0x6A954F03,0xB2E8136D,0x94C70A5F);
#endif
constexpr int32 stateMagic = 0x33564950; // PIV3

#ifdef _WIN32
std::string toUtf8(const std::wstring& value) {
    if (value.empty()) return {};
    const int size=WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value.data(),int(value.size()),nullptr,0,nullptr,nullptr);
    if(size<=0) return {};
    std::string result(size,'\0');
    WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,value.data(),int(value.size()),result.data(),size,nullptr,nullptr);
    return result;
}
std::wstring fromUtf8(const std::string& value) {
    if(value.empty()) return {};
    const int size=MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),int(value.size()),nullptr,0);
    if(size<=0) return {};
    std::wstring result(size,L'\0');
    MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,value.data(),int(value.size()),result.data(),size);
    return result;
}
#else
std::string toUtf8(const std::wstring& value) {
    try { return std::wstring_convert<std::codecvt_utf8<wchar_t>>{}.to_bytes(value); }
    catch (const std::range_error&) { return {}; }
}
std::wstring fromUtf8(const std::string& value) {
    try {
        std::wstring_convert<std::codecvt_utf8<wchar_t>> converter;
        auto decoded=converter.from_bytes(value);
        return converter.converted()==value.size() ? decoded : std::wstring{};
    } catch (const std::range_error&) { return {}; }
}
#endif
bool readInstrumentState(IBStream* stream, InstrumentValues& values, SampleSlots& slots) {
    if(!stream) return false;
    IBStreamer reader(stream,kLittleEndian);
    int32 magic{},version{};
    const auto initial=instrumentDefaults();
    InstrumentValues nextValues=initial;
    SampleSlots nextSlots{};
    if(!reader.readInt32(magic)||!reader.readInt32(version)||magic!=stateMagic||version!=2) return false;
    constexpr int count=InstrumentControlCount;
    for(int i=0;i<count;++i) if(!reader.readDouble(nextValues[i])||!std::isfinite(nextValues[i])||nextValues[i]<0||nextValues[i]>1) return false;
    for(auto& slot:nextSlots) {
        int32 pathBytes{},hashBytes{},root{};
        if(!reader.readInt32(pathBytes)||pathBytes<0||pathBytes>131072) return false;
        std::string path(pathBytes,'\0');
        if(pathBytes&&reader.readRaw(path.data(),pathBytes)!=pathBytes) return false;
        if(!reader.readInt32(hashBytes)||hashBytes<0||hashBytes>128) return false;
        slot.hash.resize(hashBytes);
        if(hashBytes&&reader.readRaw(slot.hash.data(),hashBytes)!=hashBytes) return false;
        if(!reader.readInt32(root)||root<0||root>127) return false;
        slot.path=fromUtf8(path);
        if ((!path.empty() && slot.path.empty()) || path.find('\0')!=std::string::npos) return false;
        if (!slot.hash.empty() && (slot.hash.size()!=64 ||
            slot.hash.find_first_not_of("0123456789abcdefABCDEF")!=std::string::npos)) return false;
        for (auto& c:slot.hash) if (c>='A' && c<='F') c = char(c-'A'+'a');
        slot.rootNote=root;
        slot.missing=!slot.path.empty();
    }
    for (int i=0; i<InstrumentControlCount; ++i)
        if (!instrumentControlVisible(i)) nextValues[i]=initial[i];
#if defined(PULVIS_GRAIN_OSC_PLUGIN)
    nextSlots = {};
#endif
    values=nextValues; slots=std::move(nextSlots);
    return true;
}
bool writeInstrumentState(IBStream* stream, const InstrumentValues& values, const SampleSlots& slots) {
    if(!stream) return false;
    IBStreamer writer(stream,kLittleEndian);
    if(!writer.writeInt32(stateMagic)||!writer.writeInt32(2)) return false;
    for(double value:values) if(!writer.writeDouble(value)) return false;
    for(const auto& slot:slots) {
        const auto path=toUtf8(slot.path);
        if(path.size()>131072||slot.hash.size()>128) return false;
        if(!writer.writeInt32(int32(path.size()))) return false;
        if(!path.empty()&&writer.writeRaw(path.data(),int32(path.size()))!=int32(path.size())) return false;
        if(!writer.writeInt32(int32(slot.hash.size()))) return false;
        if(!slot.hash.empty()&&writer.writeRaw(slot.hash.data(),int32(slot.hash.size()))!=int32(slot.hash.size())) return false;
        if(!writer.writeInt32(slot.rootNote)) return false;
    }
    return true;
}
// Read each path once per state, including repeated slots with different roots.
void resolveBank(SampleSlots& slots) {
    std::map<std::wstring,SampleSlot> files;
    for (auto& slot : slots) {
        if (slot.path.empty()) continue;
        auto [it,first] = files.try_emplace(slot.path);
        auto& decoded=it->second;
        if (first) {
            std::string error;
            loadWaveFile(slot.path,decoded,error);
        }
        slot.missing=!decoded.wave || (!slot.hash.empty() && slot.hash!=decoded.hash);
        if (!slot.missing) {
            slot.wave=decoded.wave;
            slot.hash=decoded.hash;
            slot.duration=decoded.duration;
            slot.sampleRate=decoded.sampleRate;
        }
    }
}

class Controller final : public EditController {
    std::shared_ptr<licensing::Sync> licenseSync=licensing::subscribe();
public:
    static FUnknown* make(void*) { return static_cast<IEditController*>(new Controller); }
    tresult PLUGIN_API initialize(FUnknown* context) override {
        auto result=EditController::initialize(context);
        if(result!=kResultOk) return result;
        for(int i=0;i<InstrumentControlCount;++i) {
            if(!instrumentControlVisible(i)) continue;
            const auto& c=instrumentControls[i];
            int steps=c.toggle?1:0;
            if(i==IWaveform) steps=3;
            else if(i==ISampleSlot) steps=7;
            else if(i==IWindow) steps=2;
            else if(i==IScale) steps=7;
            else if(i==ISync) steps=8;
            else if(i==IQuality) steps=3;
            else if(i==IKeyRoot) steps=11;
            else if(i==IPitch) steps=96;
            else if(i==IPitchJitter) steps=24;
            else if(i==ISeed) steps=65534;
            parameters.addParameter(new RangeParameter(c.title,i,c.unit,c.low,c.high,instrumentInitial(i),
                steps,ParameterInfo::kCanAutomate));
        }
        return result;
    }
    tresult PLUGIN_API setComponentState(IBStream* stream) override {
        InstrumentValues values{}; SampleSlots slots;
        if(!readInstrumentState(stream,values,slots)) return kResultFalse;
        for(int i=0;i<InstrumentControlCount;++i) if(instrumentControlVisible(i)) setParamNormalized(i,values[i]);
        pendingSlot = failedSlot = -1;
        ++sampleRevision;
        for (int i = 0; i < 8; ++i) {
            samples[i] = std::move(slots[i]);
            previews[i] = {};
            previewPending[i] = !samples[i].path.empty();
            samples[i].missing = false;
        }
        return kResultOk;
    }
    tresult PLUGIN_API getState(IBStream* stream) override {
        InstrumentValues values=instrumentDefaults();
        for(int i=0;i<InstrumentControlCount;++i) if(instrumentControlVisible(i)) values[i]=getParamNormalized(i);
        return writeInstrumentState(stream,values,samples)?kResultOk:kResultFalse;
    }
    IPlugView* PLUGIN_API createView(FIDString name) override;
    tresult PLUGIN_API notify(IMessage* message) override {
        if(message && message->getMessageID() && !std::strcmp(message->getMessageID(),"Pulvis.InstrumentDisplay")) {
            const void* data{}; uint32 bytes{};
            if(!message->getAttributes() || message->getAttributes()->getBinary("frame",data,bytes)!=kResultTrue ||
               !data || bytes!=sizeof(receivedDisplay)) return kResultFalse;
            std::lock_guard lock(displayGate); std::memcpy(&receivedDisplay,data,bytes); return kResultOk;
        }
        if (message && message->getMessageID() && !std::strcmp(message->getMessageID(),"Pulvis.BankPreview")) {
            int64 i{},missing{};
            auto* attrs=message->getAttributes();
            const void *path{}, *hash{}, *peaks{}, *meta{};
            uint32 pathSize{},hashSize{},peakSize{},metaSize{};
            if (!attrs || attrs->getInt("Slot",i)!=kResultOk || i<0 || i>=8 || !previewPending[i] ||
                attrs->getInt("Missing",missing)!=kResultOk ||
                attrs->getBinary("Path",path,pathSize)!=kResultOk || !path ||
                std::string_view(static_cast<const char*>(path),pathSize)!=toUtf8(samples[i].path))
                return kResultFalse;
            const bool hasHash=attrs->getBinary("Hash",hash,hashSize)==kResultOk && hash && hashSize==64;
            if (!samples[i].hash.empty() && (!hasHash || samples[i].hash!=std::string_view(static_cast<const char*>(hash),hashSize)))
                return kResultFalse;
            auto& view=previews[i];
            if (!missing) {
                if (!hasHash || attrs->getBinary("Peaks",peaks,peakSize)!=kResultOk || !peaks || peakSize!=sizeof(view.peaks)) return kResultFalse;
                std::memcpy(view.peaks.data(),peaks,peakSize);
                view.available=true;
                samples[i].hash.assign(static_cast<const char*>(hash),hashSize);
            }
            if(attrs->getBinary("Meta",meta,metaSize)==kResultOk&&meta&&metaSize==2*sizeof(double)) {
                double values[2]{}; std::memcpy(values,meta,sizeof(values));
                if(std::isfinite(values[0])&&std::isfinite(values[1])&&values[0]>=0&&values[1]>=0) {
                    samples[i].duration=values[0]; samples[i].sampleRate=values[1];
                }
            }
            samples[i].missing=missing!=0;
            previewPending[i]=false;
            ++sampleRevision;
            return kResultOk;
        }
        if (message && message->getMessageID() && !std::strcmp(message->getMessageID(),"Pulvis.LoadResult")) {
            int64 id{};
            auto* attrs = message->getAttributes();
            if (!attrs || attrs->getInt("Ticket",id)!=kResultOk || id!=ticket || pendingSlot<0)
                return kResultFalse;
            const int slot = pendingSlot;
            pendingSlot = -1;
            ++sampleRevision;
            uint32 n{}, hashSize{},metaSize{};
            const void *bytes{}, *hash{},*meta{};
            if (attrs->getBinary("Preview",bytes,n)!=kResultOk || !bytes || n!=sizeof(SamplePreview::peaks) ||
                attrs->getBinary("Hash",hash,hashSize)!=kResultOk || !hash || hashSize!=64) {
                failedSlot = slot;
                return kResultOk;
            }
            auto& preview = previews[slot];
            std::memcpy(preview.peaks.data(),bytes,sizeof(preview.peaks));
            preview.available = true;
            previewPending[slot]=false;
            auto& sample = samples[slot];
            sample.path = pendingPath;
            sample.hash.assign(static_cast<const char*>(hash),hashSize);
            if(attrs->getBinary("Meta",meta,metaSize)==kResultOk&&meta&&metaSize==2*sizeof(double)) {
                double values[2]{}; std::memcpy(values,meta,sizeof(values));
                if(std::isfinite(values[0])&&std::isfinite(values[1])&&values[0]>=0&&values[1]>=0) {
                    sample.duration=values[0]; sample.sampleRate=values[1];
                }
            }
            sample.missing = false;
            setDirty(true);
            return kResultOk;
        }
        if(message && message->getMessageID() && !std::strcmp(message->getMessageID(),"Pulvis.SampleLoaded")) {
            auto* attrs=message->getAttributes(); int64 slot{};
            if(attrs&&attrs->getInt("Slot",slot)==kResultTrue&&slot>=0&&slot<8) {
                uint32 n=0; const void* data{};
                if(attrs->getBinary("Path",data,n)==kResultTrue&&data&&n>0&&n<131072) {
                    std::string utf8(static_cast<const char*>(data),static_cast<size_t>(n));
                    auto path=fromUtf8(utf8);
                    SampleSlot sample; std::string error;
                    if(loadWaveFile(path,sample,error)) {
                        int64 root{};
                        if(attrs->getInt("Root",root)==kResultTrue) sample.rootNote=std::clamp(int(root),0,127);
                        else sample.rootNote=samples[size_t(slot)].rootNote;
                        uint32 hashLength{}; const void* hash{};
                        if(attrs->getBinary("Hash",hash,hashLength)==kResultTrue && hash && hashLength>0 &&
                           hashLength<=128 && sample.hash!=std::string(static_cast<const char*>(hash),hashLength))
                            return kResultFalse;
                        storeSample(int(slot), std::move(sample)); ++sampleRevision;
                        return kResultOk;
                    }
                }
            }
        }
        return EditController::notify(message);
    }
    SampleSlots samples;
    InstrumentDisplay latestDisplay() {
        if(auto request=owned(allocateMessage())) { request->setMessageID("Pulvis.ReadInstrumentDisplay");
            if (auto* attrs=request->getAttributes()) attrs->setInt("FFT",displayMode==2);
            sendMessage(request); }
        std::lock_guard lock(displayGate); return receivedDisplay;
    }
    std::array<SamplePreview,8> previews;
    std::array<bool,8> previewPending{};
    void pollPreview() {
        for (int i=0;i<8;++i) {
            if (!previewPending[i]) continue;
            auto msg=owned(allocateMessage());
            if (!msg) return;
            msg->setMessageID("Pulvis.ReadPreview");
            auto* attrs=msg->getAttributes();
            if (!attrs) return;
            attrs->setInt("Slot",i);
            sendMessage(msg);
        }
    }
    void storeSample(int slot, SampleSlot sample) {
        previews[slot] = sample.wave ? sample.wave->preview : SamplePreview{};
        sample.wave.reset();
        previewPending[slot]=false;
        samples[slot] = std::move(sample);
    }
    int pendingSlot{-1}, failedSlot{-1};
    int64 ticket{};
    std::wstring pendingPath;
    int language{};
    int displayMode{};
    int overlay{};
    uint64_t sampleRevision{};
    std::mutex displayGate;
    InstrumentDisplay receivedDisplay{};
    double logicalEditorWidth{800.};
    int selectedSlot() { return std::clamp(int(std::lround(getParamNormalized(ISampleSlot)*7)),0,7); }
    void chooseSample(int slot,bool locate=false) {
        if(slot<0||slot>=8 || pendingSlot>=0) return;
#ifdef _WIN32
        wchar_t path[32768]{};
        OPENFILENAMEW dialog{}; dialog.lStructSize=sizeof(dialog); dialog.hwndOwner=GetActiveWindow();
        dialog.lpstrFilter=L"WAV audio (*.wav)\0*.wav\0All files (*.*)\0*.*\0\0";
        dialog.lpstrFile=path; dialog.nMaxFile=32768; dialog.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR;
        dialog.lpstrTitle=panel::localized(language,L"Load or relink sample",L"载入或重新定位采样",L"Загрузить или найти сэмпл");
        if(!GetOpenFileNameW(&dialog)) return;
#else
        const auto path=chooseMacWave(language);
        if(path.empty()) return;
#endif
        beginLoad(slot,path,locate);
    }
    void beginLoad(int slot, const std::wstring& path, bool locate=false) {
        if (slot < 0 || slot >= 8 || pendingSlot >= 0) return;
        failedSlot = -1;
        pendingSlot = slot;
        pendingPath = path;
        ++ticket;
        ++sampleRevision;
        const auto utf8 = toUtf8(path);
        auto msg = owned(allocateMessage());
        if (msg) {
            msg->setMessageID("Pulvis.LoadRequest");
            auto* attrs = msg->getAttributes();
            if (attrs && attrs->setInt("Slot",slot)==kResultOk && attrs->setInt("Ticket",ticket)==kResultOk &&
                attrs->setInt("Locate",locate)==kResultOk &&
                attrs->setBinary("Path",utf8.data(),uint32(utf8.size()))==kResultOk &&
                sendMessage(msg)==kResultOk) {
                setDirty(true);
                return;
            }
        }
        pendingSlot = -1;
        failedSlot = slot;
    }
    void pollLoad() {
        if (pendingSlot < 0) return;
        if (auto msg = owned(allocateMessage())) {
            msg->setMessageID("Pulvis.PollLoad");
            if (auto* attrs = msg->getAttributes()) {
                attrs->setInt("Ticket",ticket);
                sendMessage(msg);
            }
        }
    }
    void setRoot(int slot,int delta) {
        if (slot < 0 || slot >= 8) return;
        auto& sample = samples[size_t(slot)];
        const int root = std::clamp(sample.rootNote + delta, 0, 127);
        if (root == sample.rootNote) return;
        auto msg = owned(allocateMessage());
        if (!msg) return;
        msg->setMessageID("Pulvis.SampleRoot");
        auto* attrs = msg->getAttributes();
        if (!attrs || attrs->setInt("Slot", slot) != kResultOk ||
            attrs->setInt("Root", root) != kResultOk || sendMessage(msg) != kResultOk) return;
        sample.rootNote = root;
        ++sampleRevision;
        setDirty(true);
    }

};

#include "grain_view.inc"
IPlugView* PLUGIN_API Controller::createView(FIDString name) { return name&&std::strcmp(name,"editor")==0?new GrainView(this):nullptr; }

struct ParamCursor { IParamValueQueue* queue{}; int32 index{},offset{}; double value{}; void next(){ if(!queue||index>=queue->getPointCount()||queue->getPoint(index++,offset,value)!=kResultTrue) queue=nullptr; } };
// Only asynchronous file requests participate. Project restoration always
// opens the file again, and a finished load cannot satisfy a later request.
static SampleSlot readForWorker(const std::wstring& path) {
    struct Pending {
        std::once_flag once;
        SampleSlot decoded;
    };
    static std::mutex pendingGate;
    static std::map<std::wstring,std::shared_ptr<Pending>> pending;
    std::shared_ptr<Pending> request;
    {
        std::lock_guard lock(pendingGate);
        auto& current=pending[path];
        if (!current) current=std::make_shared<Pending>();
        request=current;
    }
    std::call_once(request->once,[&] {
        std::string error;
        loadWaveFile(path,request->decoded,error);
        std::lock_guard lock(pendingGate);
        pending.erase(path);
    });
    return request->decoded;
}

#ifdef _WIN32
// std::async may borrow a pool thread. Restore its priority before returning.
class FileWorkerPriority {
    int saved=GetThreadPriority(GetCurrentThread());
    bool changed=saved!=THREAD_PRIORITY_ERROR_RETURN && saved>=THREAD_PRIORITY_NORMAL &&
        SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
public:
    ~FileWorkerPriority() { if (changed) SetThreadPriority(GetCurrentThread(),saved); }
};
#endif

class Processor final : public AudioEffect {
    std::mutex gate;
    std::unique_ptr<InstrumentEngine> engine,nextEngine,retiredEngine;
    std::unique_ptr<InstrumentEngine> fading;
    std::atomic<bool> fadingLive{};
    // Only the producer and the short handoff take gate. The steady-state
    // audio path does not contend with project saves or the collector.
    std::atomic<bool> replacementReady{};
    int fadeLeft{}, fadeLength{}, warmupLeft{}, waitLeft{};
    bool rendered{};
    MeterTap meter;
    bool restoreControls{};
    InstrumentValues values{instrumentDefaults()},nextValues{instrumentDefaults()};
    std::array<std::atomic<double>,InstrumentControlCount> published{};
    SampleSlots samples;
    struct Note { int pitch{}; double velocity{}; int channel{}, id{}; };
    std::array<Note,128> notes{}; int noteCount{};
    int currentNote{60}; double currentVelocity{}; bool noteGate{};
    void publish(const InstrumentValues& v){ values=v; for(int i=0;i<InstrumentControlCount;++i) published[i].store(v[i]); }
    std::condition_variable collectWake;
    std::thread collector;
    bool stopCollector{};
    void collectEngines() {
        std::unique_lock lock(gate);
        while (!stopCollector) {
            collectWake.wait(lock,[&]{return stopCollector || nextEngine || retiredEngine || fading;});
            if (stopCollector) break;
            auto parked=std::move(retiredEngine);
            std::unique_ptr<InstrumentEngine> finished;
            if (!fadingLive.load()) finished=std::move(fading);
            if (parked || finished) {
                lock.unlock();
                parked.reset();
                finished.reset();
                lock.lock();
            } else {
                // The audio thread never signals a condition variable.
                collectWake.wait_for(lock,std::chrono::milliseconds(40));
            }
        }
    }
    bool prepareEngine(const SampleSlots& slots) {
        if(!engine) return true;
        auto replacement=std::make_unique<InstrumentEngine>();
        if(!replacement->start(processSetup.sampleRate,slots)) return false;
        queueEngine(std::move(replacement));
        return true;
    }
    void queueEngine(std::unique_ptr<InstrumentEngine> replacement) {
        if (!collector.joinable()) collector=std::thread([this]{collectEngines();});
        retiredEngine.reset();
        nextEngine=std::move(replacement);
        replacementReady.store(true,std::memory_order_release);
        collectWake.notify_one();
    }
    struct LoadResult {
        std::string hash;
        decltype(SamplePreview::peaks) preview{};
        double duration{},rate{};
    };
    std::mutex jobGate;
    std::shared_future<LoadResult> job;
    int64 jobTicket{};
    std::atomic<uint64_t> restoreEpoch{};

    tresult sendPreview(IAttributeList* request) {
        int64 slot{};
        if (!request || request->getInt("Slot",slot)!=kResultOk || slot<0 || slot>=8) return kResultFalse;
        SampleSlot sample;
        {
            std::unique_lock lock(gate,std::try_to_lock);
            if (!lock) return kResultFalse;
            sample=samples[slot];
        }
        if (sample.path.empty()) return kResultFalse;
        auto reply=owned(allocateMessage());
        if (!reply) return kResultFalse;
        reply->setMessageID("Pulvis.BankPreview");
        auto* attrs=reply->getAttributes();
        if (!attrs) return kResultFalse;
        const auto path=toUtf8(sample.path);
        attrs->setInt("Slot",slot);
        attrs->setInt("Missing",!sample.wave);
        attrs->setBinary("Path",path.data(),uint32(path.size()));
        if (!sample.hash.empty()) attrs->setBinary("Hash",sample.hash.data(),uint32(sample.hash.size()));
        if (sample.wave) {
            const auto& preview=sample.wave->preview;
            attrs->setBinary("Peaks",preview.peaks.data(),sizeof(preview.peaks));
        }
        const double meta[2]{sample.duration,sample.sampleRate};
        attrs->setBinary("Meta",meta,sizeof(meta));
        return sendMessage(reply);
    }
    tresult requestLoad(IAttributeList* attrs) {
        int64 slot{}, ticket{};
        uint32 size{};
        const void* bytes{};
        if (!attrs || attrs->getInt("Slot",slot)!=kResultOk || slot<0 || slot>=8 ||
            attrs->getInt("Ticket",ticket)!=kResultOk ||
            attrs->getBinary("Path",bytes,size)!=kResultOk || !bytes || !size || size>131072)
            return kResultFalse;
        const auto path = fromUtf8(std::string(static_cast<const char*>(bytes),size));
        int64 locate{};
        attrs->getInt("Locate",locate);
        std::string expected;
        const auto epoch = restoreEpoch.load();
        if (locate) {
            std::lock_guard stateLock(gate);
            expected=samples[slot].hash;
        }
        if (path.empty() || path.find(L'\0')!=std::wstring::npos) return kResultFalse;
        std::lock_guard lock(jobGate);
        if (job.valid() && job.wait_for(std::chrono::seconds(0))!=std::future_status::ready)
            return kResultFalse;
        try {
            job = std::async(std::launch::async, [this,slot,path,epoch,expected] {
#ifdef _WIN32
                FileWorkerPriority priority;
#endif
                LoadResult result;
                auto sample=readForWorker(path);
                if (!sample.wave || (!expected.empty() && sample.hash!=expected)) return result;
                const auto& preview = sample.wave->preview;
                std::copy(preview.peaks.begin(),preview.peaks.end(),result.preview.begin());
                result.hash = sample.hash;
                result.duration=sample.duration;
                result.rate=sample.sampleRate;
                SampleSlots bank;
                double rate{};
                {
                    std::lock_guard stateLock(gate);
                    if (restoreEpoch.load()!=epoch) return LoadResult{};
                    bank=samples;
                    if (engine) rate=processSetup.sampleRate;
                }
                sample.rootNote=bank[slot].rootNote;
                bank[slot]=std::move(sample);
                // Decode and initialize the replacement without holding the
                // lock used by project saves, refreshes and the audio callback.
                std::unique_ptr<InstrumentEngine> prepared;
                if (rate>0) {
                    // Large Csound banks need private double-precision tables.
                    // Limit simultaneous allocations/copies across instances.
                    // Only file-load workers take this lock, never process(),
                    // state/activation callbacks or a worker holding gate.
                    static std::mutex largeTableBuild;
                    std::unique_lock<std::mutex> build(largeTableBuild,std::defer_lock);
                    size_t frames=0;
                    for (const auto& entry:bank) if (entry.wave) frames+=entry.wave->pcm.size();
                    if (frames>=4u*1024*1024) {
                        build.lock();
                        if (restoreEpoch.load()!=epoch) return LoadResult{};
                    }
                    prepared=std::make_unique<InstrumentEngine>();
                    if (!prepared->start(rate,bank)) return LoadResult{};
                }
                {
                    std::lock_guard stateLock(gate);
                    if (restoreEpoch.load()!=epoch) return LoadResult{};
                    if (engine) {
                        if (!prepared || processSetup.sampleRate!=rate) return LoadResult{};
                        for (int i=0;i<8;++i) prepared->setRoot(i,samples[i].rootNote);
                        queueEngine(std::move(prepared));
                    }
                    bank[slot].rootNote=samples[slot].rootNote;
                    std::swap(samples[slot],bank[slot]);
                }
                return result;
            }).share();
            jobTicket = ticket;
            return kResultOk;
        } catch (...) { return kResultFalse; }
    }
    tresult pollLoad(IAttributeList* attrs) {
        int64 ticket{};
        if (!attrs || attrs->getInt("Ticket",ticket)!=kResultOk) return kResultFalse;
        std::shared_future<LoadResult> done;
        {
            std::lock_guard lock(jobGate);
            if (job.valid() && jobTicket==ticket) {
                if (job.wait_for(std::chrono::seconds(0))!=std::future_status::ready) return kResultOk;
                done = job;
            }
        }
        auto reply = owned(allocateMessage());
        if (!reply) return kResultFalse;
        reply->setMessageID("Pulvis.LoadResult");
        auto* out = reply->getAttributes();
        if (!out || out->setInt("Ticket",ticket)!=kResultOk) return kResultFalse;
        try {
            if (done.valid()) {
                const auto& result = done.get();
                if (!result.hash.empty()) {
                    out->setBinary("Hash",result.hash.data(),uint32(result.hash.size()));
                    out->setBinary("Preview",result.preview.data(),sizeof(result.preview));
                    const double meta[2]{result.duration,result.rate};
                    out->setBinary("Meta",meta,sizeof(meta));
                }
            }
        } catch (...) { /* A result without a preview signals a failed load. */ }
        return sendMessage(reply);
    }
    void noteOn(const NoteOnEvent& event) {
        if (event.pitch < 0 || event.pitch > 127 || !std::isfinite(event.velocity)) return;
        if (event.velocity <= 0) {
            noteOff(event.pitch, event.channel, event.noteId);
            return;
        }
        if (noteCount == int(notes.size())) {
            std::move(notes.begin()+1, notes.end(), notes.begin());
            --noteCount;
        }
        currentNote = event.pitch;
        currentVelocity = std::clamp(double(event.velocity), 0., 1.);
        notes[noteCount++] = {currentNote, currentVelocity, event.channel, event.noteId};
        noteGate = true;
    }
    void noteOff(int pitch, int channel, int id) {
        for (int i = noteCount-1; i >= 0; --i) {
            const auto& note = notes[i];
            if (note.channel != channel || note.pitch != pitch ||
                (id >= 0 && note.id >= 0 && note.id != id)) continue;
            std::move(notes.begin()+i+1, notes.begin()+noteCount, notes.begin()+i);
            --noteCount;
            noteGate = noteCount > 0;
            if (noteGate) {
                currentNote = notes[noteCount-1].pitch;
                currentVelocity = notes[noteCount-1].velocity;
            }
            return;
        }
    }
public:
    ~Processor() override {
        if (job.valid()) job.wait();
        if (collector.joinable()) {
            { std::lock_guard lock(gate); stopCollector=true; }
            collectWake.notify_one();
            collector.join();
        }
    }
    Processor(){ processContextRequirements.needTempo(); setControllerClass(instrumentControllerId); publish(instrumentDefaults()); }
    static FUnknown* make(void*) { return static_cast<IAudioProcessor*>(new Processor); }
    tresult PLUGIN_API initialize(FUnknown* context) override {
        auto result=AudioEffect::initialize(context); if(result!=kResultOk)return result;
        addAudioOutput(STR16("Output"),SpeakerArr::kStereo);
        addEventInput(STR16("MIDI In"),16);
        return result;
    }
    tresult PLUGIN_API setBusArrangements(SpeakerArrangement*,int32 ni,SpeakerArrangement* out,int32 no) override {
        if(ni!=0||no!=1||!out||(out[0]!=SpeakerArr::kMono && out[0]!=SpeakerArr::kStereo)) return kResultFalse;
        return AudioEffect::setBusArrangements(nullptr,0,out,no);
    }
    tresult PLUGIN_API canProcessSampleSize(int32 size) override { return size==kSample32||size==kSample64?kResultTrue:kResultFalse; }
    tresult PLUGIN_API setActive(TBool active) override {
        std::lock_guard lock(gate);
        if(active&&!engine) { auto prepared=std::make_unique<InstrumentEngine>(); if(!prepared->start(processSetup.sampleRate,samples)) return kResultFalse; engine=std::move(prepared); }
        if(!active) {
            if(restoreControls) publish(nextValues);
            restoreControls=false;
            replacementReady.store(false,std::memory_order_release);
            engine.reset(); nextEngine.reset(); retiredEngine.reset(); fading.reset();
            fadingLive.store(false); fadeLeft=0; rendered=false;
            notes={}; noteCount=0; currentVelocity=0.; noteGate=false;
        }
        return AudioEffect::setActive(active);
    }
    tresult PLUGIN_API setProcessing(TBool processing) override {
        // A host can suspend the processor without deactivating the component
        // or delivering a final note-off. Keep loaded tables and project state.
        if (!processing) {
            noteCount=0;
            currentVelocity=0.;
            noteGate=false;
            if (engine) engine->resetGate();
            if (fadeLeft>0) fading->resetGate();
        }
        return kResultOk;
    }
    uint32 PLUGIN_API getLatencySamples() override { return InstrumentEngine::block; }
    uint32 PLUGIN_API getTailSamples() override {
        // Include one pending attack period and one buffered output period.
        return uint32(std::ceil(processSetup.sampleRate*.4))+2*InstrumentEngine::block;
    }
    tresult PLUGIN_API setState(IBStream* stream) override {
        try {
            InstrumentValues restored{}; SampleSlots loaded;
            if(!readInstrumentState(stream,restored,loaded)) return kResultFalse;
            resolveBank(loaded);
            std::lock_guard lock(gate);
            if(!prepareEngine(loaded)) return kResultFalse;
            ++restoreEpoch;
            samples=std::move(loaded);
            if(engine) { nextValues=restored; restoreControls=true; }
            else publish(restored);
            return kResultOk;
        } catch (const std::bad_alloc&) { return kOutOfMemory; }
          catch (...) { return kResultFalse; }
    }
    tresult PLUGIN_API getState(IBStream* stream) override {
        InstrumentValues out{}; SampleSlots saved;
        {
            std::lock_guard lock(gate);
            for(int i=0;i<InstrumentControlCount;++i)
                out[i]=restoreControls ? nextValues[i] : published[i].load();
            for(size_t i=0;i<saved.size();++i) {
                saved[i].path=samples[i].path;
                saved[i].hash=samples[i].hash;
                saved[i].rootNote=samples[i].rootNote;
            }
        }
        return writeInstrumentState(stream,out,saved)?kResultOk:kResultFalse;
    }
    tresult PLUGIN_API notify(IMessage* message) override {
        if(message && message->getMessageID() && !std::strcmp(message->getMessageID(),"Pulvis.ReadInstrumentDisplay")) {
            InstrumentDisplay frame{};
            {
                std::unique_lock lock(gate,std::try_to_lock);
                if (!lock) return kResultFalse;
                int64 fft{};
                if (auto* attrs=message->getAttributes()) attrs->getInt("FFT",fft);
                if (engine) frame=engine->display(fft!=0);
                meter.read(frame);
            }
            auto reply=owned(allocateMessage());
            if(!reply) return kOutOfMemory;
            reply->setMessageID("Pulvis.InstrumentDisplay");
            if(!reply->getAttributes() || reply->getAttributes()->setBinary("frame",&frame,sizeof(frame))!=kResultOk)
                return kResultFalse;
            return sendMessage(reply);
        }
        if (message && message->getMessageID()) {
            if (!std::strcmp(message->getMessageID(), "Pulvis.ReadPreview")) return sendPreview(message->getAttributes());
            if (!std::strcmp(message->getMessageID(), "Pulvis.LoadRequest")) return requestLoad(message->getAttributes());
            if (!std::strcmp(message->getMessageID(), "Pulvis.PollLoad")) return pollLoad(message->getAttributes());
        }
        if(message && message->getMessageID() && !std::strcmp(message->getMessageID(),"Pulvis.SampleRoot")) {
            int64 slot{},root{};
            auto* attrs=message->getAttributes();
            if(!attrs || attrs->getInt("Slot",slot)!=kResultTrue || attrs->getInt("Root",root)!=kResultTrue ||
               slot<0 || slot>=8 || root<0 || root>127) return kResultFalse;
            std::lock_guard lock(gate);
            auto& target=samples[size_t(slot)];
            target.rootNote = int(root);
            if (engine) engine->setRoot(int(slot), int(root));
            if (nextEngine) nextEngine->setRoot(int(slot), int(root));
            return kResultOk;
        }
        if(message && message->getMessageID() && std::strcmp(message->getMessageID(),"Pulvis.SampleLoaded")==0) {
            auto* attrs=message->getAttributes(); int64 which{}; uint32 n{}; const void* data{};
            if(attrs&&attrs->getInt("Slot",which)==kResultTrue&&which>=0&&which<8&&
               attrs->getBinary("Path",data,n)==kResultTrue&&data&&n>0&&n<131072) {
                SampleSlot sample; std::string error; const auto path=fromUtf8(std::string(static_cast<const char*>(data),size_t(n)));
                 if(loadWaveFile(path,sample,error)) {
                    uint32 hashBytes{}; const void* hashData{};
                    if(attrs->getBinary("Hash",hashData,hashBytes)==kResultTrue&&hashData&&hashBytes>0&&hashBytes<=128&&
                       sample.hash!=std::string(static_cast<const char*>(hashData),size_t(hashBytes)))
                        return kResultFalse;
                    int64 root{}; if(attrs->getInt("Root",root)==kResultTrue) sample.rootNote=std::clamp<int>(int(root),0,127);
                    std::lock_guard lock(gate);
                    auto& slot=samples[size_t(which)];
                    std::swap(slot,sample);
                    if(!prepareEngine(samples)) {
                        std::swap(slot,sample);
                        return kResultFalse;
                    }
                    ++restoreEpoch;
                    return kResultOk;
                }
            }
            return kResultFalse;
        }
        return AudioEffect::notify(message);
    }
    tresult PLUGIN_API process(ProcessData& data) override {
        if (replacementReady.load(std::memory_order_acquire)) {
            std::unique_lock lock(gate,std::try_to_lock);
            if (lock && nextEngine && (fadeLeft==0 || restoreControls)) {
                // prepareEngine reclaimed retiredEngine before publishing nextEngine.
                retiredEngine=std::move(fading);
                fading=std::move(engine);
                engine=std::move(nextEngine);
                replacementReady.store(false,std::memory_order_release);
                fadeLeft=0;
                if (rendered && !restoreControls && fading) {
                    const double rate=processSetup.sampleRate;
                    const double grainMs=2.+398.*values[IGrainSize];
                    warmupLeft=InstrumentEngine::block+int(rate*std::min(.1,grainMs*.0005));
                    waitLeft=int(rate*.4);
                    fadeLength=std::max(2,int(rate*.05));
                    fadeLeft=fadeLength;
                }
                fadingLive.store(fadeLeft!=0);
                if(restoreControls) publish(nextValues);
                restoreControls=false;
            }
        }
        int32 nextChange = std::numeric_limits<int32>::max();
        std::array<ParamCursor,InstrumentControlCount> cursors{};
        if (auto* changes = data.inputParameterChanges) {
            for (int i = 0; i < changes->getParameterCount(); ++i) {
                auto* queue = changes->getParameterData(i);
                if (!queue || queue->getParameterId() >= InstrumentControlCount || !instrumentControlVisible(queue->getParameterId())) continue;
                auto& cursor = cursors[queue->getParameterId()];
                cursor.queue = queue;
                cursor.next();
                if (cursor.queue) nextChange = std::min(nextChange, cursor.offset);
            }
        }
        auto update = [&](int32 frame) {
            if (frame < nextChange) return;
            nextChange = std::numeric_limits<int32>::max();
            for (int id = 0; id < InstrumentControlCount; ++id) {
                auto& cursor = cursors[id];
                while (cursor.queue && cursor.offset <= frame) {
                    if (std::isfinite(cursor.value)) {
                        double value = std::clamp(cursor.value, 0., 1.);
                        if (instrumentControls[id].toggle) value = value >= .5;
                        values[id] = value;
                        published[id].store(value);
                    }
                    cursor.next();
                }
                if (cursor.queue) nextChange = std::min(nextChange, cursor.offset);
            }
        };
        int eventIndex=0;
        const int eventCount=data.inputEvents?data.inputEvents->getEventCount():0;
        Event event{};
        bool haveEvent=eventCount>0 && data.inputEvents->getEvent(0,event)==kResultTrue;
        auto consumeEvents=[&](int32 frame) {
            while(haveEvent && event.sampleOffset<=frame) {
                if(event.type==Event::kNoteOnEvent) noteOn(event.noteOn);
                else if(event.type==Event::kNoteOffEvent) noteOff(event.noteOff.pitch,event.noteOff.channel,event.noteOff.noteId);
                ++eventIndex;
                haveEvent=eventIndex<eventCount && data.inputEvents->getEvent(eventIndex,event)==kResultTrue;
            }
        };
        if(data.numSamples<=0 || data.numOutputs<=0 || !data.outputs ||
           (data.outputs[0].numChannels!=1 && data.outputs[0].numChannels!=2)) {
            consumeEvents(std::max(0,data.numSamples));
            update(std::max(0,data.numSamples));
            return kResultOk;
        }
        rendered=true;
        auto& out=data.outputs[0];
        const bool mono=out.numChannels==1;
        uint32 silence=mono?1:3;
        double tempo=120.;
        if(data.processContext && (data.processContext->state&ProcessContext::kTempoValid) &&
           std::isfinite(data.processContext->tempo) && data.processContext->tempo>0)
            tempo=data.processContext->tempo;
        PeakBlock peaks;
        for(int32 i=0;i<data.numSamples;++i) {
            consumeEvents(i);
            update(i); double l{},r{}; if(engine) engine->frame(currentNote,currentVelocity,noteGate,values,tempo,l,r);
            if (fadeLeft>0) {
                double oldL{},oldR{};
                fading->frame(currentNote,currentVelocity,noteGate,values,tempo,oldL,oldR);
                if (warmupLeft>0) {
                    --warmupLeft; l=oldL; r=oldR;
                } else if (fadeLeft==fadeLength && waitLeft>0 && noteGate && std::max(std::abs(l),std::abs(r))<1e-6) {
                    --waitLeft; l=oldL; r=oldR;
                } else {
                    const double mix=double(fadeLength-fadeLeft)/(fadeLength-1);
                    l=oldL+(l-oldL)*mix; r=oldR+(r-oldR)*mix;
                    if (--fadeLeft==0) fadingLive.store(false);
                }
            }
            if (mono) l=r=(l+r)*.5;
            if(data.symbolicSampleSize==kSample64) {
                if(out.channelBuffers64 && out.channelBuffers64[0]) out.channelBuffers64[0][i]=l;
                if(!mono && out.channelBuffers64 && out.channelBuffers64[1]) out.channelBuffers64[1][i]=r;
            } else {
                if(out.channelBuffers32 && out.channelBuffers32[0]) out.channelBuffers32[0][i]=float(l);
                if(!mono && out.channelBuffers32 && out.channelBuffers32[1]) out.channelBuffers32[1][i]=float(r);
            }
            peaks.add(l,r);
            if(l!=0)silence&=~1u;if(r!=0)silence&=~2u;
        }
        meter.publish(peaks,noteGate?currentNote:-1,currentVelocity);
        out.silenceFlags=silence; return kResultOk;
    }
};
}
BEGIN_FACTORY("Pulvis","https://pulvis.cnquake.xyz","",Steinberg::PFactoryInfo::kNoFlags)
#if defined(PULVIS_GRAIN_OSC_PLUGIN)
DEF_VST3_CLASS("Pulvis Grain Osc","Instrument|Synth",Steinberg::Vst::kDistributable,"1.0",
    INSTRUMENT_PROCESSOR,pulvis::Processor::make,INSTRUMENT_CONTROLLER,pulvis::Controller::make)
#else
DEF_VST3_CLASS("Pulvis Grain Sample","Instrument|Sampler",Steinberg::Vst::kDistributable,"1.0",
    INSTRUMENT_PROCESSOR,pulvis::Processor::make,INSTRUMENT_CONTROLLER,pulvis::Controller::make)
#endif
END_FACTORY
