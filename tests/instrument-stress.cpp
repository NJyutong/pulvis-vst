#include "instrument_engine.hpp"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/plugprovider.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/common/memorystream.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>

using namespace Steinberg;
using namespace Steinberg::Vst;
using Clock=std::chrono::steady_clock;
constexpr int rate=48000;
void require(bool ok,const char* why){if(!ok)throw std::runtime_error(why);}
double ms(Clock::duration d){return std::chrono::duration<double,std::milli>(d).count();}
template<class T> void append(std::vector<char>& out,T v){
    const char* p=reinterpret_cast<const char*>(&v);out.insert(out.end(),p,p+sizeof(v));
}
std::vector<char> project(const std::string& path){
    std::vector<char> state;
    append(state,int32(0x33564950));append(state,int32(2));
    auto values=pulvis::instrumentDefaults();values[pulvis::ISource]=1;values[pulvis::IDensity]=1;
    values[pulvis::IGrainSize]=.7;
    for(double v:values)append(state,v);
    for(int i=0;i<8;i++){
        append(state,int32(i<2?path.size():0));if(i<2)state.insert(state.end(),path.begin(),path.end());
        append(state,int32(0));append(state,int32(i==1?65:60));
    }
    return state;
}
struct Track {
    PlugProvider provider;
    FUnknownPtr<IAudioProcessor> dsp;
    const int blockSize;
    double restoreMs{},editorMs{},initial{},last{},minRms=1e9,maxJump{},prev[2]{};
    int silent{},maxZeros{},zeros[2]{};
    Track(const VST3::Hosting::PluginFactory& factory,const VST3::Hosting::ClassInfo& info,std::vector<char>& state,int frames)
        :provider(factory,info,true),blockSize(frames){
        require(provider.initialize(),"initialize");
        auto component=provider.getComponentPtr();
        dsp=FUnknownPtr<IAudioProcessor>(component);
        MemoryStream stream(state.data(),state.size());
        auto t=Clock::now();
        require(component->setState(&stream)==kResultOk,"restore");
        restoreMs=ms(Clock::now()-t);
        stream.seek(0,IBStream::kIBSeekSet,nullptr);
        t=Clock::now();
        require(provider.getControllerPtr()->setComponentState(&stream)==kResultOk,"controller restore");
        editorMs=ms(Clock::now()-t);
        ProcessSetup setup{kRealtime,kSample32,blockSize,rate};
        require(dsp && dsp->setupProcessing(setup)==kResultOk && component->setActive(true)==kResultOk,"activate");
        dsp->setProcessing(true);
    }
    ~Track(){if(dsp){dsp->setProcessing(false);provider.getComponentPtr()->setActive(false);}}
    void load(const std::string& path,int ticket){
        auto msg=owned(new HostMessage);
        msg->setMessageID("Pulvis.LoadRequest");
        auto* attrs=msg->getAttributes();
        attrs->setInt("Slot",0);attrs->setInt("Ticket",ticket);attrs->setBinary("Path",path.data(),uint32(path.size()));
        FUnknownPtr<Steinberg::Vst::IConnectionPoint> peer(provider.getComponentPtr());
        require(peer && peer->notify(msg)==kResultOk,"load request");
    }
    void render(IEventList* events,bool measure,std::vector<float>* capture=nullptr){
        std::array<float,512> l{},r{};float* channels[]{l.data(),r.data()};
        AudioBusBuffers out{};out.numChannels=2;out.channelBuffers32=channels;
        ProcessData data{};data.numSamples=blockSize;data.numOutputs=1;data.outputs=&out;data.inputEvents=events;
        require(dsp->process(data)==kResultOk,"process");
        double power[2]{};
        for(int ch=0;ch<2;ch++)for(int i=0;i<blockSize;i++){
            const double x=channels[ch][i];
            require(std::isfinite(x),"nonfinite output");power[ch]+=x*x;
            if(measure){
                maxJump=std::max(maxJump,std::abs(x-prev[ch]));
                zeros[ch]=std::abs(x)<1e-8?zeros[ch]+1:0;maxZeros=std::max(maxZeros,zeros[ch]);
            }
            if(capture) capture->push_back(channels[ch][i]);
            prev[ch]=x;
        }
        last=std::sqrt(std::min(power[0],power[1])/blockSize);
        if(measure){minRms=std::min(minRms,last);if(last<1e-7)++silent;}
    }
};
#include "host-matrix.hpp"
#include "backend-regression.hpp"
// Render each module separately so its resources come from its own bundle.
// Replacements are intentionally excluded here because worker completion is
// nondeterministic. The timing test below covers this transition.
std::vector<float> captureModule(const char* bundle,const char* wave) {
    std::string error;
    auto module=VST3::Hosting::Module::create(std::filesystem::absolute(bundle).u8string(),error);
    require(bool(module),error.c_str());
    std::vector<float> audio;
    for(const auto& info:module->getFactory().classInfos()) if(info.category()==kVstAudioEffectClass) {
        require(info.name().find("Grain Sample")!=std::string::npos,"expected Grain Sample");
        auto state=project(std::filesystem::absolute(wave).u8string());
        Track track(module->getFactory(),info,state,128);
        for(int block=0;block<1500;++block) {
            EventList notes;
            Event e{};
            e.type=Event::kNoteOnEvent;
            e.noteOn.velocity=1;
            e.noteOn.pitch=block==750?59:60;
            if(block%375==0) notes.addEvent(e);
            track.render(block%375==0?&notes:nullptr,false,&audio);
        }
        break;
    }
    require(!audio.empty() && *std::max_element(audio.begin(),audio.end())>.001f,"empty comparison");
    return audio;
}
int compareModules(const char* before,const char* after,const char* wave) {
    HostApplication host;
    PluginContextFactory::instance().setPluginContext(&host);
    const auto a=captureModule(before,wave),b=captureModule(after,wave);
    PluginContextFactory::instance().setPluginContext(nullptr);
    require(a.size()==b.size(),"comparison length");
    double peak=0,power=0;
    size_t different=0;
    for(size_t i=0;i<a.size();++i) {
        const double delta=double(a[i])-b[i];
        if(delta!=0) ++different;
        peak=std::max(peak,std::abs(delta));
        power+=delta*delta;
    }
    std::cout<<"values="<<a.size()<<" different="<<different<<" max_abs_error="<<peak
             <<" rms_error="<<std::sqrt(power/a.size())<<"\n";
    require(peak<=1.e-7,"module PCM mismatch");
    return 0;
}
int main(int argc,char** argv){
    try{
        if(argc==5 && std::string(argv[1])=="--compare")return compareModules(argv[2],argv[3],argv[4]);
        if(argc==4 && std::string(argv[1])=="--regression")return regression::run(argv[2],argv[3]);
        if(argc==4 && std::string(argv[1])=="--matrix")return matrix::run(argv[2],argv[3]);
        require(argc>=6 && argc<=8,"bundle old.wav new.wav instances report-only(0/1) [128|256|512] [rounds]");
        const int blockSize=argc>=7?std::stoi(argv[6]):128;
        const int rounds=argc==8?std::stoi(argv[7]):1;
        require(blockSize==128 || blockSize==256 || blockSize==512,"unsupported block size");
        require(rounds>=1 && rounds<=600,"rounds out of range");
        std::string error;auto module=VST3::Hosting::Module::create(std::filesystem::absolute(argv[1]).u8string(),error);require(bool(module),error.c_str());
        HostApplication host;PluginContextFactory::instance().setPluginContext(&host);
        const auto oldSample=std::filesystem::absolute(argv[2]).u8string();
        const auto newSample=std::filesystem::absolute(argv[3]).u8string();
        auto state=project(oldSample);
        const int n=std::stoi(argv[4]);require(n>0 && n<=16,"instance count");
        std::vector<std::unique_ptr<Track>> tracks;
        for(const auto& info:module->getFactory().classInfos())if(info.category()==kVstAudioEffectClass){
            require(info.name().find("Grain Sample")!=std::string::npos,"use the Grain Sample bundle");
            for(int i=0;i<n;++i)tracks.emplace_back(std::make_unique<Track>(module->getFactory(),info,state,blockSize));
            break;
        }
        require(int(tracks.size())==n,"instance count");
        EventList events;Event note{};note.type=Event::kNoteOnEvent;note.noteOn.pitch=60;note.noteOn.velocity=1;events.addEvent(note);
        for(int i=0;i*blockSize<rate;++i)for(auto& t:tracks)t->render(i==0?&events:nullptr,false);
        for(auto& t:tracks){require(t->last>.001,"restored source silent");t->initial=t->last;}
        const int blocks=(6*rate+blockSize-1)/blockSize;
        std::vector<double> timings;
        timings.reserve(blocks*rounds);
        // Optional per-thread cycles distinguish expensive rendering from
        // wall-clock spikes while this host thread is off a CPU. Keep both
        // probes outside the existing four-instance timing interval.
        const bool profile=GetEnvironmentVariableW(L"PULVIS_PROFILE_CYCLES",nullptr,0)>0;
        std::vector<ULONG64> cycles;
        if(profile) cycles.reserve(blocks*rounds);
        int worstBlock{}; double worstTime{};
        const double budget=1000.*blockSize/rate;
        bool pass=true;
        auto start=Clock::now();
        for(int round=0;round<rounds;++round){
            // Fixtures have a 3:1 level ratio. Check every transition so a dropped
            // request cannot be hidden by a later replacement of the same slot.
            const bool loud=round%2==0;
            for(auto& t:tracks)t->load(loud?newSample:oldSample,100+round);
            for(int b=0;b<blocks;++b){
                ULONG64 cycleStart{},cycleEnd{};
                if(profile) require(QueryThreadCycleTime(GetCurrentThread(),&cycleStart)!=0,"cycle counter");
                auto tick=Clock::now();
                for(auto& t:tracks)t->render(nullptr,true);
                timings.push_back(ms(Clock::now()-tick));
                if(profile){
                    require(QueryThreadCycleTime(GetCurrentThread(),&cycleEnd)!=0,"cycle counter");
                    cycles.push_back(cycleEnd-cycleStart);
                }
                if(timings.back()>worstTime){worstBlock=round*blocks+b;worstTime=timings.back();}
                std::this_thread::sleep_until(start+std::chrono::microseconds((round*blocks+b+1)*int64_t(blockSize)*1000000/rate));
            }
            int changed=0;
            for(auto& t:tracks){
                const double ratio=t->last/t->initial;
                if(loud?ratio>2:(ratio>.5 && ratio<1.6))++changed;
            }
            pass &= changed==n;
            PROCESS_MEMORY_COUNTERS_EX usage{};
            usage.cb=sizeof(usage);
            std::cout<<"round="<<round+1<<" target="<<(loud?"new":"old")<<" matched="<<changed<<"/"<<n;
            if(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&usage),sizeof(usage)))
                std::cout<<" private_MiB="<<usage.PrivateUsage/1048576.;
            std::cout<<std::endl;
        }
        if(profile){
            auto sorted=cycles;
            std::sort(sorted.begin(),sorted.end());
            auto median=std::max<ULONG64>(1,sorted[sorted.size()/2]);
            std::cout<<"group_cycles median="<<median<<" p99="<<sorted[sorted.size()*99/100]
                     <<" worst_wall_cycles="<<cycles[worstBlock]<<"\n";
            for(size_t i=0;i<timings.size();++i) if(timings[i]>budget)
                std::cout<<"overrun block="<<i<<" elapsed_ms="<<timings[i]
                         <<" cycles_vs_median="<<double(cycles[i])/median<<"\n";
        }
        std::sort(timings.begin(),timings.end());
        std::cout<<"instances="<<n<<" frames="<<blockSize<<" serial group budget_ms="<<budget<<" p99_ms="<<timings[timings.size()*99/100]<<" max_ms="<<timings.back()
                 <<" worst_block="<<worstBlock<<" over_budget="<<std::count_if(timings.begin(),timings.end(),[&](double v){return v>budget;})<<"/"<<timings.size()<<"\n";
        for(auto& t:tracks){
            std::cout<<"restore_ms="<<t->restoreMs<<" editor_ms="<<t->editorMs<<" before="<<t->initial<<" after="<<t->last<<" min_block_rms="<<t->minRms
                     <<" silent_blocks="<<t->silent<<" longest_zero_run="<<t->maxZeros<<" max_sample_jump="<<t->maxJump<<"\n";
            pass &= t->maxZeros==0 && t->minRms>t->initial*.25 && t->maxJump<t->initial*.25;
        }
        PROCESS_MEMORY_COUNTERS_EX mem{};mem.cb=sizeof(mem);
        if(GetProcessMemoryInfo(GetCurrentProcess(),reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&mem),sizeof(mem)))
            std::cout<<"peak_commit_MiB="<<mem.PeakPagefileUsage/1048576.<<"\n";
        require(pass || std::stoi(argv[5])==1,"continuous audio bounds");return 0;
    }catch(const std::exception& e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}
