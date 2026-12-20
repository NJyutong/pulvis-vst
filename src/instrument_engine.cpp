#include "instrument_engine.hpp"
#include "runtime_library.hpp"
#ifdef _WIN32
#include <bcrypt.h>
#include <share.h>
#else
#include <CommonCrypto/CommonDigest.h>
#endif
#include <csound.h>
#include <algorithm>
#include <atomic>
#include <map>
#include <mutex>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <stdexcept>


namespace pulvis {
void SamplePreview::build(const std::vector<float>& pcm) {
        *this = {};
        if (pcm.empty()) return;
        available = true;
        for (size_t i = 0; i < pcm.size(); ++i) {
            auto& bin = peaks[i * peaks.size() / pcm.size()];
            bin = std::max(bin, std::abs(pcm[i]));
        }
}
namespace {
constexpr uint32_t maxWaveSeconds = 60;
constexpr size_t maxWaveBytes = 256u * 1024u * 1024u;
uint16_t u16(const uint8_t* p) { return uint16_t(p[0]) | (uint16_t(p[1]) << 8); }
uint32_t u32(const uint8_t* p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }
class WaveReader {
    std::ifstream file;
public:
    size_t size{};
    explicit WaveReader(const std::wstring& path)
#ifdef _WIN32
        : file(path, std::ios::binary | std::ios::ate, _SH_DENYWR) {
#else
        : file(std::filesystem::path(path), std::ios::binary | std::ios::ate) {
#endif
        if (!file) throw std::runtime_error("Cannot open WAV");
        const auto end = file.tellg();
        if (end < 44 || end > std::streamoff(maxWaveBytes)) throw std::runtime_error("Invalid WAV size");
        size = size_t(end);
        seek(0);
    }
    void seek(size_t offset) { file.seekg(std::streamoff(offset)); }
    void read(void* dest, size_t count) {
        if (!file.read(static_cast<char*>(dest),std::streamsize(count))) throw std::runtime_error("Truncated WAV");
    }
    std::string digest() {
#ifdef _WIN32
        struct Hash {
            BCRYPT_HASH_HANDLE handle{};
            ~Hash() { if (handle) BCryptDestroyHash(handle); }
        } hash;
        if (BCryptCreateHash(BCRYPT_SHA256_ALG_HANDLE,&hash.handle,nullptr,0,nullptr,0,0)<0)
            throw std::runtime_error("SHA-256 unavailable");
#else
        CC_SHA256_CTX hash{};
        if (!CC_SHA256_Init(&hash)) throw std::runtime_error("SHA-256 unavailable");
#endif
        std::vector<uint8_t> chunk(512*1024);
        for (size_t remaining=size; remaining;) {
            const size_t count=std::min(remaining,chunk.size());
            read(chunk.data(),count);
#ifdef _WIN32
            if (BCryptHashData(hash.handle,chunk.data(),ULONG(count),0)<0) throw std::runtime_error("SHA-256 read failed");
#else
            if (!CC_SHA256_Update(&hash,chunk.data(),CC_LONG(count))) throw std::runtime_error("SHA-256 read failed");
#endif
            remaining-=count;
        }
        std::array<uint8_t,32> bytes{};
#ifdef _WIN32
        if (BCryptFinishHash(hash.handle,bytes.data(),ULONG(bytes.size()),0)<0) throw std::runtime_error("SHA-256 failed");
#else
        if (!CC_SHA256_Final(bytes.data(),&hash)) throw std::runtime_error("SHA-256 failed");
#endif
        std::string text;
        for (auto v : bytes) {
            constexpr char hex[]="0123456789abcdef";
            text.push_back(hex[v>>4]); text.push_back(hex[v&15]);
        }
        seek(0);
        return text;
    }
};
float decodeSample(const uint8_t* p, uint16_t format, uint16_t bits) {
    if (format == 3 && bits == 32) { float v; std::memcpy(&v,p,4); return v; }
    if (format == 3 && bits == 64) { double v; std::memcpy(&v,p,8); return float(v); }
    if (format != 1) throw std::runtime_error("Only PCM and IEEE float WAV files are supported");
    if (bits == 8) return (float(p[0])-128.f)/128.f;
    if (bits == 16) return float(int16_t(u16(p)))/32768.f;
    if (bits == 24) {
        int32_t v = int32_t(p[0]) | (int32_t(p[1])<<8) | (int32_t(p[2])<<16);
        if (v & 0x800000) v |= ~0xffffff;
        return float(v)/8388608.f;
    }
    if (bits == 32) return float(int32_t(u32(p)))/2147483648.f;
    throw std::runtime_error("Unsupported WAV bit depth");
}
std::string replaceOne(std::string text, const std::string& marker, const std::string& value) {
    const auto at=text.find(marker);
    if (at==std::string::npos) throw std::runtime_error("Missing Csound template marker: "+marker);
    text.replace(at,marker.size(),value);
    return text;
}
}

std::string hashWaveFile(const std::wstring& path, std::string& error) {
    try { return WaveReader(path).digest(); }
    catch (const std::exception& e) { error=e.what(); return {}; }
}

bool loadWaveFile(const std::wstring& path, SampleSlot& out, std::string& error) {
    try {
        WaveReader file(path);
        SampleSlot next;
        next.path=path;
        next.rootNote=out.rootNote;
        next.hash=file.digest();
        // Content, including metadata chunks, is verified on each distinct path.
        // Weak entries release PCM when the last processor/controller lets go.
        struct Cache {
            std::mutex gate;
            std::map<std::string,std::weak_ptr<const WaveData>> entries;
        };
        static std::array<Cache,16> caches;
        auto& cache = caches[std::hash<std::string>{}(next.hash) % caches.size()];
        std::lock_guard lock(cache.gate);
        for (auto it=cache.entries.begin(); it!=cache.entries.end();) {
            if (it->second.expired()) it=cache.entries.erase(it); else ++it;
        }
        if (auto existing=cache.entries[next.hash].lock()) {
            next.wave=std::move(existing);
            next.sampleRate=next.wave->rate;
            next.duration=next.wave->rate>0?double(next.wave->pcm.size())/next.wave->rate:0.;
            out=std::move(next);
            return true;
        }
        std::array<uint8_t,40> fmt{};
        std::array<uint8_t,12> header{};
        file.read(header.data(),12);
        if (std::memcmp(header.data(),"RIFF",4) || std::memcmp(header.data()+8,"WAVE",4))
            throw std::runtime_error("Not RIFF/WAVE");
        const size_t riffEnd=size_t(u32(header.data()+4))+8;
        if (riffEnd<12 || riffEnd>file.size) throw std::runtime_error("Invalid RIFF length");
        size_t dataOffset{}, dataSize{}, fmtSize{};
        for (size_t p=12; p<riffEnd;) {
            if (riffEnd-p<8) throw std::runtime_error("Truncated WAV chunk header");
            file.seek(p); file.read(header.data(),8);
            const size_t n=u32(header.data()+4);
            if (n>riffEnd-p-8) throw std::runtime_error("Damaged WAV chunk");
            if (!std::memcmp(header.data(),"fmt ",4)) {
                if (fmtSize || n<16) throw std::runtime_error("Invalid WAV format chunk");
                fmtSize=n; file.read(fmt.data(),std::min(n,fmt.size()));
            } else if (!std::memcmp(header.data(),"data",4)) {
                if (dataOffset) throw std::runtime_error("Multiple WAV data chunks");
                dataOffset=p+8; dataSize=n;
            }
            p+=8+n;
            if (p<riffEnd) p+=n&1; // Accept unpadded odd-length final PCM8 chunks.
        }
        if (fmtSize<16 || !dataSize) throw std::runtime_error("Missing WAV format or audio");
        uint16_t format=u16(fmt.data()),channels=u16(fmt.data()+2),bits=u16(fmt.data()+14);
        const uint32_t rate=u32(fmt.data()+4),align=u16(fmt.data()+12);
        if (format==0xfffe) {
            constexpr uint8_t subtypeTail[]{0,0,0x10,0,0x80,0,0,0xaa,0,0x38,0x9b,0x71};
            const auto extra=u16(fmt.data()+16),valid=u16(fmt.data()+18);
            const auto subtype=u32(fmt.data()+24);
            const auto mask=u32(fmt.data()+20);
            unsigned speakers=0;
            for(auto remaining=mask;remaining;remaining&=remaining-1) ++speakers;
            if (fmtSize<40 || extra<22 || 18u+extra>fmtSize ||
                (subtype!=1 && subtype!=3) || std::memcmp(fmt.data()+28,subtypeTail,sizeof(subtypeTail)) ||
                !valid || valid>bits || (subtype==3 && valid!=bits) || (mask && speakers!=channels))
                throw std::runtime_error("Invalid extensible WAV format");
            format=uint16_t(subtype);
        }
        if (!channels || channels>8 || rate<8000 || rate>384000 || !align || bits%8 ||
            align!=uint32_t(channels)*(bits/8) || u32(fmt.data()+8)!=uint64_t(rate)*align)
            throw std::runtime_error("Invalid WAV format");
        if (!((format==1 && (bits==8||bits==16||bits==24||bits==32)) || (format==3 && (bits==32||bits==64))))
            throw std::runtime_error("Unsupported WAV encoding");
        const size_t frames=dataSize/align;
        if (!frames || frames>uint64_t(rate)*maxWaveSeconds) throw std::runtime_error("WAV duration must be at most 60 seconds");
        if (dataSize%align) throw std::runtime_error("Partial WAV frame");
        auto wave=std::make_shared<WaveData>();
        wave->rate=rate;
        wave->pcm.resize(frames);
        const size_t batch=std::max<size_t>(1,512*1024/align);
        std::vector<uint8_t> chunk(std::min(frames,batch)*align);
        file.seek(dataOffset);
        for (size_t offset=0; offset<frames;) {
            const size_t count=std::min(batch,frames-offset);
            file.read(chunk.data(),count*align);
            for (size_t j=0;j<count;++j) {
                const float value=decodeSample(chunk.data()+j*align,format,bits);
                if (!std::isfinite(value)) throw std::runtime_error("Non-finite WAV sample");
                wave->pcm[offset+j]=std::clamp(value,-1.f,1.f);
            }
            offset+=count;
        }
        wave->preview.build(wave->pcm);
        cache.entries[next.hash]=wave;
        next.wave=std::move(wave);
        next.sampleRate=rate;
        next.duration=rate>0?double(frames)/rate:0.;
        out=std::move(next);
        return true;
    } catch (const std::exception& e) { error=e.what(); return false; }
}

bool installFixedReader(CSOUND*);

struct InstrumentEngine::Runtime {
    runtime::Handle library{};
    CSOUND* cs{};
    decltype(&csoundDestroy) destroy{};
    decltype(&csoundPerformKsmps) perform{};
    std::array<cs_float*,InstrumentControlCount> params{};
    cs_float *note{},*gate{},*attack{},*velocity{},*root{},*bpm{};
    std::array<std::atomic<int>,8> roots{};
    const cs_float* output{};
    cs_float* view{};
    cs_float* viewRequested{};
    int cursor{};
    bool hasOutput{},wasGated{},pendingAttack{};
    double rate{};
    std::array<cs_float*,8> tables{};
    OutputMonitor monitor;
    ~Runtime() { if (cs) destroy(cs); if (library) runtime::close(library); }
    template<typename T> T symbol(const char* name) const {
        auto f=reinterpret_cast<T>(runtime::symbol(library,name));
        if (!f) throw std::runtime_error(name);
        return f;
    }
};

InstrumentEngine::InstrumentEngine() = default;
InstrumentEngine::~InstrumentEngine() = default;
void InstrumentEngine::stop() { rt.reset(); }
void InstrumentEngine::resetGate() {
    if (rt) rt->wasGated=rt->pendingAttack=false;
}
InstrumentDisplay InstrumentEngine::display(bool fft) const {
    return rt ? rt->monitor.read(fft) : InstrumentDisplay{};
}

bool InstrumentEngine::start(double rate,const SampleSlots& samples,bool cacheSinc) {
    if (!std::isfinite(rate) || rate < 1 || rate > 2000000) return false;
    try {
        const auto resources = runtime::resources();
        const auto dir = resources / "csound";
        auto next = std::make_unique<Runtime>();
        next->library = runtime::open(dir);
        if (!next->library) return false;
#define CS_FUNCTION(name) next->symbol<decltype(&name)>(#name)
        if (CS_FUNCTION(csoundGetSizeOfMYFLT)()!=sizeof(cs_float)) return false;
        CS_FUNCTION(csoundInitialize)(CSOUNDINIT_NO_SIGNAL_HANDLER|CSOUNDINIT_NO_ATEXIT);
        next->destroy=CS_FUNCTION(csoundDestroy);
        next->perform=CS_FUNCTION(csoundPerformKsmps);
        next->cs=CS_FUNCTION(csoundCreate)(nullptr,(dir/"opcodes").u8string().c_str());
        if (!next->cs) return false;
        CS_FUNCTION(csoundSetMessageStringCallback)(next->cs,[](CSOUND*,int32_t,const char* s){runtime::debug(s);});
        std::ifstream file(resources/"Grain.csd",std::ios::binary);
        std::string csd{std::istreambuf_iterator<char>(file),{}};
        if (csd.empty()) return false;
        constexpr auto fixed="#define PULVIS_FIXED_READ #1#";
        if (csd.find(fixed)!=std::string::npos && (!cacheSinc || !installFixedReader(next->cs)))
            csd=replaceOne(std::move(csd),fixed,"");
        csd=replaceOne(std::move(csd),"@SAMPLE_RATE@",std::to_string(rate));
        std::string tableLines;
        std::array<int,8> owner{};
        for (int i=0;i<8;++i) {
            const auto& slot=samples[i];
            const int frames=std::max(2,slot.wave ? int(slot.wave->pcm.size()) : 0);
            const double sourceRate=slot.wave ? slot.wave->rate : rate;
            owner[i]=i;
            for (int j=0;j<i;++j) if (samples[j].wave==slot.wave) { owner[i]=j; break; }
            if (owner[i]==i) tableLines += "giSampleTable"+std::to_string(i)+" ftgen "+std::to_string(101+i)+", 0, -"+std::to_string(frames)+", -2, 0\n";
            tableLines += "giGrainSampleTables["+std::to_string(i)+"] = "+std::to_string(101+owner[i])+"\n";
            tableLines += "giGrainSampleFrames["+std::to_string(i)+"] = "+std::to_string(frames)+"\n";
            tableLines += "giGrainSampleRates["+std::to_string(i)+"] = "+std::to_string(sourceRate)+"\n";
            next->roots[i].store(std::clamp(slot.rootNote,0,127), std::memory_order_relaxed);
        }
        csd=replaceOne(std::move(csd),"@SLOT_TABLES@",tableLines);
        if (CS_FUNCTION(csoundCompileCSD)(next->cs,csd.c_str(),1,0) || CS_FUNCTION(csoundStart)(next->cs)) return false;
        auto getChannel=CS_FUNCTION(csoundGetChannelPtr);
        for (int i=0;i<InstrumentControlCount;++i) {
            void* ptr{};
            if (getChannel(next->cs,&ptr,instrumentControls[i].channel,CSOUND_CONTROL_CHANNEL|CSOUND_INPUT_CHANNEL)) return false;
            next->params[i]=static_cast<cs_float*>(ptr);
        }
        auto input=[&](const char* n) { void* p{}; if(getChannel(next->cs,&p,n,CSOUND_CONTROL_CHANNEL|CSOUND_INPUT_CHANNEL)) throw std::runtime_error(n); return static_cast<cs_float*>(p); };
        next->root=input("sample_root"); next->note=input("note"); next->gate=input("gate"); next->velocity=input("velocity"); next->bpm=input("bpm");
        next->attack=input("pulvis_attack");
        next->viewRequested=input("pulvis_view_requested");
        *next->viewRequested=0;
        auto getTable=CS_FUNCTION(csoundGetTable);
        if (getTable(next->cs,&next->view,90)!=736) return false;
        for(int i=0;i<8;++i) {
            if (owner[i]!=i) continue;
            const auto& wave=samples[i].wave;
            const int frames=std::max(2,wave ? int(wave->pcm.size()) : 0);
            if(getTable(next->cs,&next->tables[i],101+i)!=frames) return false;
            if(wave)
                std::transform(wave->pcm.begin(),wave->pcm.end(),next->tables[i],[](float v){return static_cast<cs_float>(v);});
        }
        next->output=CS_FUNCTION(csoundGetSpout)(next->cs);
        if(!next->output) return false;
        // Instantiate the score instrument and its opcode tables on the
        // preparation thread before the first host audio callback.
        const auto initial=instrumentDefaults();
        for (int i=0;i<InstrumentControlCount;++i) {
            const auto& spec=instrumentControls[i];
            *next->params[i]=spec.low+initial[i]*(spec.high-spec.low);
        }
        *next->gate=0; *next->velocity=0; *next->note=60; *next->root=60; *next->bpm=120;
        if (next->perform(next->cs)!=0) return false;
        next->rate=rate;
#undef CS_FUNCTION
        rt=std::move(next);
        return true;
    } catch(const std::exception& e) { runtime::debug(e.what()); return false; }
}

void InstrumentEngine::setRoot(int slot, int root) {
    if (rt && slot >= 0 && slot < 8)
        rt->roots[slot].store(std::clamp(root, 0, 127), std::memory_order_relaxed);
}

void InstrumentEngine::frame(int note,double velocity,bool gate,const InstrumentValues& values,double tempo,double& left,double& right) {
    if(!rt){left=right=0;return;}
    auto& r=*rt;
    // Keep an attack until the next Csound control period even when the key
    // has already been released. The note stack retains its last velocity.
    if(gate && !r.wasGated) r.pendingAttack=true;
    r.wasGated=gate;
    if(r.cursor==0) {
        for(int i=0;i<InstrumentControlCount;++i) {
            const auto& c=instrumentControls[i];
            *r.params[i]=c.low+values[i]*(c.high-c.low);
        }
#if defined(PULVIS_GRAIN_SAMPLE_PLUGIN)
        *r.params[ISource]=1;
#else
        *r.params[ISource]=0;
#endif
        *r.bpm=std::clamp(std::isfinite(tempo)?tempo:120.,20.,300.);
        const auto slot = std::clamp(int(std::lround(values[ISampleSlot]*7)), 0, 7);
        *r.root = r.roots[slot].load(std::memory_order_relaxed);
        *r.note=note;
        *r.gate=(gate || r.pendingAttack)?1:0;
        *r.attack=r.pendingAttack?1:0;
        r.pendingAttack=false;
        *r.velocity=std::clamp(velocity,0.0,1.0);
    }
    const int offset=2*r.cursor;
    left=r.hasOutput?r.output[offset]:0;
    right=r.hasOutput?r.output[offset+1]:0;
    if (++r.cursor == block) {
        const bool capture=r.monitor.wantsFrame();
        *r.viewRequested=capture?1:0;
        r.hasOutput = r.perform(r.cs) == 0;
        if (r.hasOutput) r.monitor.update(r.view, r.output, block, r.rate, capture);
        r.cursor = 0;
    }
}
}
