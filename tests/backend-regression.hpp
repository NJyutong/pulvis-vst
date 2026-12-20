// Exercise the actual module binaries through the same SDK host as --matrix.
namespace regression {
namespace fs = std::filesystem;

inline std::vector<char> save(IComponent& component) {
    MemoryStream stream;
    require(component.getState(&stream)==kResultOk && stream.getSize()>0,"save component");
    return {stream.getData(),stream.getData()+stream.getSize()};
}
inline bool restore(IComponent& component,std::vector<char>& state) {
    MemoryStream stream(state.data(),state.size());
    return component.setState(&stream)==kResultOk;
}

void freeze(IComponent& component,IEditController& controller) {
    for (int version=1;version<=4;++version) {
        std::vector<char> state;
        append(state,int32(version));
        const int count=version<3?8:version==3?19:24;
        for(int i=0;i<count;++i) append(state,i==0?1.:.25);
        if(version>1) {
            append(state,48000.);
            append(state,int32(2));
            append(state,.125f);
            append(state,-.25f);
        }
        require(restore(component,state),"legacy Freeze state");
        MemoryStream reader(state.data(),state.size());
        require(controller.setComponentState(&reader)==kResultOk,"legacy Freeze controller");
        auto saved=save(component);
        require(saved.size()==4+24*8+12+(version>1?8:0) && saved[0]==4,"Freeze v4 layout");
        double capture{};
        std::memcpy(&capture,saved.data()+4,sizeof(capture));
        require(capture==0 && controller.getParamNormalized(0)==0,"capture must be released");
        if(version>1) require(std::equal(state.end()-20,state.end(),saved.end()-20),"Freeze PCM round trip");
        state.pop_back();
        require(!restore(component,state) && save(component)==saved,"truncated state replaced Freeze");
        MemoryStream bad(state.data(),state.size());
        require(controller.setComponentState(&bad)!=kResultOk,"controller accepted truncated Freeze state");
    }
}

// A 32-bit subformat number followed by the remaining 12 bytes of KSDATAFORMAT_SUBTYPE_PCM.
void wave(IComponent& component,const fs::path& dir) {
    const auto path=dir/L"regression-\u5fae\u7c92-\u0417\u0432\u0443\u043a.wav";
    std::vector<char> wav;
    auto label=[&](const char* s){wav.insert(wav.end(),s,s+4);};
    label("RIFF");append(wav,uint32(64));label("WAVE");label("fmt ");append(wav,uint32(40));
    append(wav,uint16(0xfffe));append(wav,uint16(1));append(wav,uint32(48000));
    append(wav,uint32(96000));append(wav,uint16(2));append(wav,uint16(16));
    append(wav,uint16(22));append(wav,uint16(16));append(wav,uint32(4));
    append(wav,uint32(1));append(wav,uint32(0x00100000));append(wav,uint32(0xaa000080));append(wav,uint32(0x719b3800));
    label("data");append(wav,uint32(4));append(wav,uint32(0x40004000));
    auto state=project(path.u8string());
    auto check=[&](bool expected,const char* why) {
        std::ofstream file(path,std::ios::binary);
        file.write(wav.data(),wav.size());file.close();require(bool(file),"write fixture");
        // Empty hash is populated only when the file really decoded. Missing
        // files remain in the project so the user can relink them.
        require(restore(component,state),"restore WAV state");
        auto saved=save(component);
        const size_t hashPos=8+24*8+4+path.u8string().size();
        require(saved.size()>hashPos && saved[hashPos]==(expected?64:0),why);
        return saved;
    };
    auto linked=check(true,"valid extensible PCM");
    wav.back()^=1;
    check(true,"replacement WAV");
    require(restore(component,linked) && save(component)==linked,"changed WAV overwrote expected hash");
    wav.back()^=1;
    for(auto offset:{59,42,38,36,32,28,4}) {
        wav[offset]^=1;
        check(false,"invalid GUID, valid bits, extension, alignment, byte rate or RIFF size accepted");
        wav[offset]^=1;
    }
    // Keep eight bits of a valid GUID out of the PCM shortcut as well.
    wav[46]=1;
    check(false,"non-PCM subtype with matching low word");
    wav[46]=0;
    wav[44]=3;wav[32]=4;wav[34]=32;wav[38]=32;
    wav[28]=0;wav[29]=char(0xee);wav[30]=2; // 48 kHz * four bytes
    check(true,"valid extensible float WAV");
    wav[70]=char(0xc0);wav[71]=char(0x7f);
    check(false,"non-finite IEEE float");
    state.pop_back();
    auto before=save(component);
    require(!restore(component,state) && save(component)==before,"broken state replaced sample bank");
}

void midi(IComponent& component,IAudioProcessor& dsp,bool sample,const fs::path& fixture) {
    if(sample) {
        auto state=project(fixture.u8string());
        require(restore(component,state),"sample WAV state");
    }
    ProcessSetup setup{kRealtime,kSample32,128,48000.};
    require(dsp.setupProcessing(setup)==kResultOk && component.setActive(true)==kResultOk,"activate MIDI test");
    dsp.setProcessing(true);
    EventList on,off,tap;
    Event e{};e.type=Event::kNoteOnEvent;e.sampleOffset=3;e.noteOn.pitch=60;e.noteOn.velocity=.9f;e.noteOn.noteId=17;
    on.addEvent(e);tap.addEvent(e);
    e={};e.type=Event::kNoteOffEvent;e.sampleOffset=9;e.noteOff.pitch=60;e.noteOff.noteId=17;
    tap.addEvent(e);e.sampleOffset=0;off.addEvent(e);
    auto play=[&](IEventList* events,int blocks){
        float left[128]{},right[128]{};
        float* channels[]{left,right};
        AudioBusBuffers output{};output.numChannels=2;output.channelBuffers32=channels;
        ProcessData data{};data.numSamples=128;data.numOutputs=1;data.outputs=&output;
        double peak=0;
        for(int i=0;i<blocks;++i){
            data.inputEvents=i==0?events:nullptr;
            require(dsp.process(data)==kResultOk,"MIDI process");
            for(float x:left){require(std::isfinite(x),"non-finite MIDI output");peak=std::max(peak,std::abs(double(x)));}
        }
        return peak;
    };
    const bool attack=play(&tap,200)>1e-5;
    require(play(&on,160)>1e-5,"sustained note silent");
    ProcessData flush{};flush.inputEvents=&off;
    require(dsp.process(flush)==kResultOk,"note-off flush");
    play(nullptr,180);
    const bool released=play(nullptr,100)<1e-7;
    require(play(&on,160)>1e-5,"second note silent");
    dsp.setProcessing(false);
    dsp.setProcessing(true);
    play(nullptr,180);
    const bool stopped=play(nullptr,100)<1e-7;
    dsp.setProcessing(false);component.setActive(false);
    std::cout<<"short note="<<attack<<" flush release="<<released<<" stop release="<<stopped<<"\n";
    require(attack && released && stopped,"MIDI lifecycle");
}

int run(const char* root,const char* wavePath) {
    HostApplication host;
    PluginContextFactory::instance().setPluginContext(&host);
    int passed=0,expected=0;
    auto test=[&](const char* name,auto fn){
        ++expected;
        try{fn();++passed;std::cout<<"PASS "<<name<<"\n";}
        catch(const std::exception& e){std::cout<<"FAIL "<<name<<": "<<e.what()<<"\n";}
    };
    const auto fixture=fs::absolute(wavePath);
    for(const std::string name:{"Pulvis Freeze FX","Pulvis Grain Osc","Pulvis Grain Sample"}){
        std::string error;
        auto module=VST3::Hosting::Module::create((fs::absolute(root)/(name+".vst3")).u8string(),error);
        if(!module)throw std::runtime_error(error);
        for(const auto& info:module->getFactory().classInfos())if(info.category()==kVstAudioEffectClass){
            PlugProvider provider(module->getFactory(),info,true);
            require(provider.initialize(),"init");
            auto c=provider.getComponentPtr();
            FUnknownPtr<IAudioProcessor> dsp(c);
            if(name=="Pulvis Freeze FX"){
                test("Freeze versions 1-4",[&]{freeze(*c,*provider.getControllerPtr());});
            } else {
                bool sample=name=="Pulvis Grain Sample";
                if(sample)test("WAV and state integrity",[&]{wave(*c,fixture.parent_path());});
                test(name.c_str(),[&]{midi(*c,*dsp,sample,fixture);});
            }
        }
    }
    require(expected==4 && passed==expected,"backend regression checks");
    return 0;
}
} // namespace regression
