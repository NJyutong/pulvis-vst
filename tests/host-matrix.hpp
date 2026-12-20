// Audio-only SDK host. Exercise negotiation and repeated lifecycle changes
// on the same objects, without assuming a DAW name or creating an editor.
#include <type_traits>
#include <limits>
#include <string>
#include <cmath>

namespace matrix {
constexpr int lengths[]={1,7,31,32,63,64,127,128,255,256,511,512,1024,2048};
constexpr int capacity=2048;

template<class T>
void exercise(IAudioProcessor& dsp, int ins,int outs,int rate,int mode,bool alias) {
    constexpr auto fmt=std::is_same_v<T,double> ? kSample64 : kSample32;
    ProcessData data{};
    data.processMode=mode;
    data.symbolicSampleSize=fmt;
    require(dsp.process(data)==kResultOk,"empty flush");
    AudioBusBuffers in{},out{};
    in.numChannels=ins;out.numChannels=outs;
    T left[capacity+1],right[capacity+1],destL[capacity+1],destR[capacity+1];
    T* sources[]={left,right};
    T* dests[]={alias ? left : destL,outs==1 ? destR : alias ? right : destR};
    if constexpr(std::is_same_v<T,double>){in.channelBuffers64=sources;out.channelBuffers64=dests;}
    else {in.channelBuffers32=sources;out.channelBuffers32=dests;}
    data.numInputs=ins?1:0;data.inputs=ins?&in:nullptr;
    data.numOutputs=1;data.outputs=&out;
    EventList events;
    Event e{};e.type=Event::kNoteOnEvent;e.sampleOffset=3;e.noteOn.channel=0;
    e.noteOn.pitch=60;e.noteOn.velocity=.8f;e.noteOn.noteId=42;
    require(events.addEvent(e)==kResultOk,"note event");
    double peak[2]{};
    int pos=0;
    constexpr T guard=T(-1234.5);
    for(int b=0;b<35 || pos<rate/3;b++){
        const int n=lengths[b%std::size(lengths)];
        data.numSamples=n;
        data.inputEvents=!ins&&b==1 ? &events : nullptr;
        for(int i=0;i<n;++i){
            left[i]=T(.07*std::cos((pos+i)*.033));
            right[i]=T(.04*std::cos((pos+i)*.012));
            destL[i]=std::numeric_limits<T>::quiet_NaN();
            destR[i]=outs==1 ? guard : destL[i];
        }
        dests[0][n]=guard;dests[1][n]=guard;
        out.silenceFlags=~uint64(0);
        require(dsp.process(data)==kResultOk,"audio render");
        require(dests[0][n]==guard && dests[1][n]==guard,"overrun");
        uint64 expected=outs==1?1:3;
        for(int i=0;i<n;++i){
            if(outs==1)require(destR[i]==guard,"write beyond mono bus");
            for(int ch=0;ch<outs;++ch){
                const double x=dests[ch][i];
                require(std::isfinite(x) && std::abs(x)<4,"unwritten or invalid output");
                if(x!=0)expected &= ~(uint64(1)<<ch);
                peak[ch]=std::max(peak[ch],std::abs(x));
            }
        }
        require(out.silenceFlags==expected,"incorrect silence flags");
        pos+=n;
    }
    require(peak[0]>1e-6 && (outs==1 || peak[1]>1e-6),"missing signal");
}

int run(const char* root,const char* wave) {
    HostApplication host;
    PluginContextFactory::instance().setPluginContext(&host);
    int total=0;
    for(const std::string name:{"Pulvis Freeze FX","Pulvis Grain Osc","Pulvis Grain Sample"}){
        std::string error;
        auto file=std::filesystem::absolute(root)/(name+".vst3");
        auto module=VST3::Hosting::Module::create(file.u8string(),error);
        if(!module)throw std::runtime_error(error);
        bool fx=name=="Pulvis Freeze FX";
        bool sample=name=="Pulvis Grain Sample";
        int count=0;
        for(const auto& info:module->getFactory().classInfos())if(info.category()==kVstAudioEffectClass){
            PlugProvider provider(module->getFactory(),info,true);
            require(provider.initialize(),"init");
            auto component=provider.getComponentPtr();
            auto editor=provider.getControllerPtr();
            FUnknownPtr<IAudioProcessor> dsp(component);
            require(component && editor && dsp,"interfaces");
            auto slots=project(std::filesystem::absolute(wave).u8string());
            if(sample){
                MemoryStream state(slots.data(),slots.size());
                require(component->setState(&state)==kResultOk,"external WAV");
            }
            require(component->getBusCount(kAudio,kInput)==(fx?1:0) &&
                    component->getBusCount(kAudio,kOutput)==1,"advertised buses");
            SpeakerArrangement orig{};
            require(dsp->getBusArrangement(kOutput,0,orig)==kResultTrue && orig==SpeakerArr::kStereo,"stereo default");
            auto bad=SpeakerArr::k51;
            require(dsp->setBusArrangements(fx?&orig:nullptr,fx?1:0,&bad,1)==kResultFalse,"unexpected surround");
            for(int rate:{44100,48000,88200,96000,192000})
            for(int mode:{kRealtime,kOffline})
            for(int fmt:{kSample32,kSample64})
            for(int ins=fx?1:0;ins<=(fx?2:0);++ins)
            for(int outs:{1,2}) {
                std::cout<<name<<" "<<rate<<" "<<mode<<" "<<fmt<<" "<<ins<<"->"<<outs<<std::flush;
                SpeakerArrangement input=ins==1?SpeakerArr::kMono:SpeakerArr::kStereo;
                SpeakerArrangement output=outs==1?SpeakerArr::kMono:SpeakerArr::kStereo;
                require(dsp->setBusArrangements(ins?&input:nullptr,ins?1:0,&output,1)==kResultTrue,"bus layout");
                SpeakerArrangement negotiated{};
                require(dsp->getBusArrangement(kOutput,0,negotiated)==kResultTrue && negotiated==output,"layout readback");
                BusInfo bus{};
                require(component->getBusInfo(kAudio,kOutput,0,bus)==kResultOk && bus.channelCount==outs,"bus info");
                require(dsp->canProcessSampleSize(fmt)==kResultTrue,"precision");
                ProcessSetup setup{mode,fmt,capacity,double(rate)};
                require(dsp->setupProcessing(setup)==kResultOk,"setup");
                if(ins)require(component->activateBus(kAudio,kInput,0,true)==kResultOk,"input");
                else require(component->activateBus(kEvent,kInput,0,true)==kResultOk,"events");
                require(component->activateBus(kAudio,kOutput,0,true)==kResultOk,"output");
                require(component->setActive(true)==kResultOk,"activate");
                dsp->setProcessing(true);
                bool inplace=ins==outs && mode==kRealtime;
                if(fmt==kSample32)exercise<float>(*dsp,ins,outs,rate,mode,inplace);
                else exercise<double>(*dsp,ins,outs,rate,mode,inplace);
                dsp->setProcessing(false);
                MemoryStream saved;
                require(component->getState(&saved)==kResultOk && saved.getSize()>0,"save");
                require(component->setActive(false)==kResultOk,"deactivate");
                saved.seek(0,IBStream::kIBSeekSet,nullptr);
                require(component->setState(&saved)==kResultOk,"restore processor");
                saved.seek(0,IBStream::kIBSeekSet,nullptr);
                require(editor->setComponentState(&saved)==kResultOk,"restore controller");
                std::cout<<" OK\n";++count;
            }
        }
        require(count==(fx?80:40),"case count");
        total+=count;
    }
    std::cout<<"PASS "<<total<<" layouts/rates/modes/precisions\n";
    return 0;
}
} // namespace matrix
