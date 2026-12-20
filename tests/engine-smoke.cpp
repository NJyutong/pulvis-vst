#include "engine.hpp"
#include "instrument_engine.hpp"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>

void* moduleHandle = nullptr;
namespace {
void write16(std::ostream& f,uint16_t v){f.put(char(v));f.put(char(v>>8));}
void write32(std::ostream& f,uint32_t v){for(int i=0;i<4;++i)f.put(char(v>>(8*i)));}
struct Stats {double peak{},rms{};};
Stats writeWave(const std::filesystem::path& path,const std::vector<float>& audio,int rate){
    std::ofstream f(path,std::ios::binary); if(!f)throw std::runtime_error("cannot create WAV");
    const uint32_t dataBytes=uint32_t(audio.size()*sizeof(float));
    f.write("RIFF",4);write32(f,36+dataBytes);f.write("WAVEfmt ",8);write32(f,16);write16(f,3);write16(f,2);write32(f,rate);write32(f,rate*8);write16(f,8);write16(f,32);f.write("data",4);write32(f,dataBytes);
    double power=0;Stats s{};for(float x:audio){if(!std::isfinite(x))throw std::runtime_error("non-finite sample");s.peak=std::max(s.peak,double(std::abs(x)));power+=double(x)*x;f.write(reinterpret_cast<const char*>(&x),sizeof(x));}
    s.rms=std::sqrt(power/std::max<size_t>(1,audio.size()));return s;
}
void requireAudio(const Stats& s,const char* name){if(s.peak<0.0005||s.rms<0.00005)throw std::runtime_error(std::string(name)+" rendered silence");}
HMODULE loadPlugin(const std::filesystem::path& path){const auto absolute=std::filesystem::absolute(path);auto h=LoadLibraryW(absolute.c_str());if(!h)throw std::runtime_error("cannot load plugin module for resource lookup");moduleHandle=h;return h;}
void testFreeze(const std::filesystem::path& plugin,const std::filesystem::path& out){
    HMODULE pluginModule=loadPlugin(plugin);
    {
        pulvis::Snapshot synthetic;synthetic.rate=48000;synthetic.pcm.resize(48000);
        for(size_t i=0;i<synthetic.pcm.size();++i)synthetic.pcm[i]=0.3f*std::sin(2*3.141592653589793*220*i/48000.);
        pulvis::Engine probe;if(!probe.start(48000,synthetic))throw std::runtime_error("synthetic snapshot engine failed to start");
        auto values=pulvis::defaults();values[pulvis::Source]=1;values[pulvis::Mix]=1;values[pulvis::Position]=0.5;
        std::vector<float> audio(48000*2);bool capture=false;double left{},right{};
        for(int i=0;i<48000;++i){probe.frame(0,0,values,120.,capture,left,right);audio[size_t(i)*2]=float(left);audio[size_t(i)*2+1]=float(right);}
        const auto stats=writeWave(out/L"freeze-synthetic-restore.wav",audio,48000);
        std::cout<<"synthetic restored snapshot peak="<<stats.peak<<" rms="<<stats.rms<<"\n";
        requireAudio(stats,"synthetic freeze restore");
    }
    // A 33 kHz tone aliases to 15 kHz when naively decimated to 48 kHz.
    for (const int frequency : {3000, 33000}) {
        pulvis::Snapshot input{96000., std::vector<float>(9600)};
        for (size_t i=0; i<input.pcm.size(); ++i)
            input.pcm[i] = float(.5 * std::sin(6.283185307179586 * frequency * i / input.rate));
        pulvis::Engine restored;
        if (!restored.start(48000., input)) throw std::runtime_error("rate conversion failed");
        const auto result = restored.snapshot();
        if (result.pcm.size()!=4800) throw std::runtime_error("restored duration changed");
        double power = 0;
        for (size_t i=100; i<4700; ++i) power += double(result.pcm[i])*result.pcm[i];
        const double rms = std::sqrt(power/4600);
        std::cout << "96->48 kHz input " << frequency << " Hz: RMS " << rms << "\n";
        if (!std::isfinite(rms) || (frequency==3000 ? std::abs(rms-.353553)>.002 : rms>.001))
            throw std::runtime_error("snapshot resampling response");
    }
    pulvis::Snapshot saved;
    {
        pulvis::Engine engine;if(!engine.start(48000,{}))throw std::runtime_error("Freeze engine failed to start");
        auto values=pulvis::defaults();values[pulvis::Source]=1;values[pulvis::Mix]=1;values[pulvis::Density]=0.75;values[pulvis::Size]=0.35;values[pulvis::Position]=0.5;
        bool capture=false;double left{},right{};
        for(int i=0;i<96000;++i){if(i==48000)capture=true;const double t=double(i)/48000.;const double input=i<48000?0.35*std::sin(2*3.141592653589793*220*t):0.;engine.frame(input,input,values,120.,capture,left,right);}
        saved=engine.snapshot();
        double inputPeak=0;for(float x:saved.pcm)inputPeak=std::max(inputPeak,double(std::abs(x)));
        std::cout<<"freeze snapshot frames="<<saved.pcm.size()<<" peak="<<inputPeak<<"\n";
        if(saved.pcm.size()<24000||inputPeak<0.01)throw std::runtime_error("Freeze snapshot was not captured from non-silent input");
    }
    {
        pulvis::Engine restored;if(!restored.start(48000,saved))throw std::runtime_error("Freeze saved state did not restore");
        auto values=pulvis::defaults();values[pulvis::Source]=1;values[pulvis::Mix]=1;
        std::vector<float> audio(48000*2);bool capture=false;double left{},right{};
        for(int i=0;i<48000;++i){restored.frame(0,0,values,120.,capture,left,right);audio[size_t(i)*2]=float(left);audio[size_t(i)*2+1]=float(right);}
        auto stats=writeWave(out/L"freeze-restored.wav",audio,48000);
        requireAudio(stats,"captured freeze restore");
        std::cout<<"freeze restored frames="<<saved.pcm.size()<<" peak="<<stats.peak<<" rms="<<stats.rms<<"\n";
    }
    FreeLibrary(pluginModule);
}
void renderInstrument(pulvis::InstrumentEngine& engine,const std::filesystem::path& path,int rate,int waveform){
    auto values=pulvis::instrumentDefaults();values[pulvis::IWaveform]=waveform/3.;values[pulvis::IDensity]=0.75;values[pulvis::IGrainSize]=0.32;values[pulvis::IPosition]=0.25;values[pulvis::IOutputGain]=0.7;values[pulvis::IPan]=0.5;
    std::vector<float> audio(size_t(rate)*3*2);double left{},right{};
    for(int i=0;i<rate*3;++i){const bool gate=i<rate*2;engine.frame(60,0.8,gate,values,120.,left,right);audio[size_t(i)*2]=float(left);audio[size_t(i)*2+1]=float(right);}
    auto stats=writeWave(path,audio,rate);requireAudio(stats,"grain instrument");
    std::cout<<"grain rate="<<rate<<" waveform="<<waveform<<" peak="<<stats.peak<<" rms="<<stats.rms<<"\n";
}
void testDynamics(const pulvis::SampleSlots& slots) {
    auto values=pulvis::instrumentDefaults();
    values[pulvis::ISync]=1.; // 1/32 at 120 BPM = 16/s
    values[pulvis::IDensity]=0;
    values[pulvis::IOutputGain]=0; // -24 dB
    {
        pulvis::InstrumentEngine voice;
        if(!voice.start(48000,slots)) throw std::runtime_error("Hold test initialization failed");
        auto controls=values;
        auto check=[&](double position,bool hold,double bpm,double expected) {
            controls[pulvis::IPosition]=controls[pulvis::IWarp]=position;
            controls[pulvis::IHold]=hold;
            double l{},r{};
            for(int i=0;i<4096;++i) {
                if(i==4096-pulvis::InstrumentEngine::block) voice.display();
                voice.frame(60,1.,true,controls,bpm,l,r);
            }
            const auto view=voice.display();
            if(std::abs(view.frame[2]-expected)>.0001 || std::abs(view.frame[662]-bpm*8/60)>.001)
                throw std::runtime_error("Incorrect Hold position or tempo-sync density");
        };
        check(.72,true,120.,.72);
        check(.22,true,90.,.72);
        check(.22,false,90.,.22);
        std::cout<<"Hold initialized, retained, released and synced at 120/90 BPM\n";
    }
    auto exercise=[&](double velocity) {
        pulvis::InstrumentEngine voice;
        if(!voice.start(48000,slots)) throw std::runtime_error("MIDI test initialization failed");
        double on=0,tail=0,left=0,right=0,early=0;
        bool gotWave=false;
        for(int i=0;i<48000;++i) {
            voice.frame(60,velocity,i<24000,values,120.,left,right);
            if(!std::isfinite(left+right)) throw std::runtime_error("Invalid output");
            const auto peak=std::max(std::abs(left),std::abs(right));
            if(i<2400) early=std::max(early,peak);
            if(i<24000) on=std::max(on,peak);
            if(i>=44000) tail=std::max(tail,peak);
            if(i%1024==0) {
                auto data=voice.display(true);
                if (i>4096 && i<24000)
                    for(auto v:data.audio) if(std::abs(v)>1e-7f) gotWave=true;
            }
        }
        if(!gotWave || on<1e-6 || early<1e-6 || tail>1e-7)
            throw std::runtime_error("Sync gate, attack or FFT monitor check failed");
        return on;
    };
    const double full=exercise(1),soft=exercise(1./127);
    const double ratio=full/soft;
    if (std::abs(ratio-127)>.5) throw std::runtime_error("Velocity floor or gain error");
    std::cout<<"Sync attack <50 ms, tail silent, PCM monitor active, velocity ratio="<<ratio<<"\n";
}
#if defined(PULVIS_GRAIN_SAMPLE_PLUGIN)
void compareReaders() {
    // A non-periodic, non-power-of-two source exposes tap offsets, guard
    // point mistakes and reversed filters that a steady sine can hide.
    auto wave=std::make_shared<pulvis::WaveData>();
    wave->pcm.resize(51767);
    uint32_t seed=1234567;
    for(auto& x:wave->pcm) {
        seed=1664525u*seed+1013904223u;
        x=float(int(seed>>8)-8388608)/16777216;
    }
    pulvis::SampleSlots slots;
    slots[0].wave=wave;
    slots[0].rootNote=60;
    double worst=0;
    for(int step=1;step<=4;++step) {
        wave->rate=48000*step;
        pulvis::InstrumentEngine reference,cached;
        if(!reference.start(48000,slots,false) || !cached.start(48000,slots))
            throw std::runtime_error("Sinc comparison start failed");
        auto values=pulvis::instrumentDefaults();
        values[pulvis::IDensity]=1;
        values[pulvis::IGrainSize]=.7;
        double peak=0,error=0;
        for(int i=0;i<96000;++i) {
            if(i%12000==0) {
                values[pulvis::IDirection]=(i/12000)%2;
                values[pulvis::IPosition]=i<24000?.5:i<48000?0:i<72000?1:.27;
                values[pulvis::IQuality]=(i/24000)%2?2./3.:0;
            }
            const int note=i>=72000 && i<80000 ? 59:60;
            double l{},r{},a{},b{};
            reference.frame(note,1,true,values,120,l,r);
            cached.frame(note,1,true,values,120,a,b);
            if(!std::isfinite(a+b+l+r)) throw std::runtime_error("Nonfinite sinc comparison");
            peak=std::max(peak,std::abs(l));
            error=std::max({error,std::abs(a-l),std::abs(b-r)});
        }
        if(peak<.001) throw std::runtime_error("Sinc comparison silent");
        std::cout<<"sinc step="<<step<<" max_abs_error="<<error<<" peak="<<peak<<"\n";
        worst=std::max(worst,error);
    }
    if(worst>1.e-9) throw std::runtime_error("Sinc comparison mismatch");
}
#endif
void testInstrument(const std::filesystem::path& plugin,const std::filesystem::path& sampleFile,const std::filesystem::path& out){
    HMODULE pluginModule=loadPlugin(plugin);
#if defined(PULVIS_GRAIN_SAMPLE_PLUGIN)
    pulvis::SampleSlots slots;std::string error;
    if(!pulvis::loadWaveFile(sampleFile.wstring(),slots[0],error))throw std::runtime_error("WAV load failed: "+error);
    slots[0].rootNote=60;
    compareReaders();
    pulvis::InstrumentEngine engine;if(!engine.start(44100,slots))throw std::runtime_error("Sample engine failed to start");
    renderInstrument(engine,out/"grain-sample.wav",44100,0);
    std::cout<<"sample source rate="<<slots[0].wave->rate<<" Hz; engine rate=44100 Hz; frames="<<slots[0].wave->pcm.size()<<"\n";
#else
    pulvis::SampleSlots slots{};
    pulvis::InstrumentEngine engine;if(!engine.start(44100,slots))throw std::runtime_error("Oscillator engine failed to start");
    for(int waveform=0;waveform<4;++waveform)
        renderInstrument(engine,out/("grain-osc-wave-"+std::to_string(waveform)+".wav"),44100,waveform);
#endif
    engine.stop();
    testDynamics(slots);
    FreeLibrary(pluginModule);
}
}
int wmain(int argc,wchar_t** argv){
    try{
        if(argc!=5){std::wcerr<<L"usage: pulvis_engine_smoke.exe <freeze-plugin> <grain-plugin> <sample.wav> <output-dir>\n";return 2;}
        const std::filesystem::path out(argv[4]);std::filesystem::create_directories(out);
        testFreeze(argv[1],out);testInstrument(argv[2],argv[3],out);return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL: "<<e.what()<<"\n";return 1;}
}
