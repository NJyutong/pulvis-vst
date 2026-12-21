namespace {
using namespace panel;
constexpr const wchar_t* windowLabels[]={L"Hann",L"Triangle",L"Blackman"};
constexpr const wchar_t* waveLabels[]={L"Sine",L"Triangle",L"Saw",L"Square"};
constexpr const wchar_t* waveLabelsZh[]={L"正弦",L"三角",L"锯齿",L"方波"};
constexpr const wchar_t* waveLabelsRu[]={L"Синус",L"Треуг.",L"Пила",L"Меандр"};
#if defined(PULVIS_GRAIN_SAMPLE_PLUGIN)
constexpr bool samplePlugin=true;
constexpr Theme familyTheme=sampleTheme;
constexpr const wchar_t* plugName=L"Grain Sample";
constexpr int primaryControls[]={IPosition,IScan,IDensity,IGrainSize,IPitch};
constexpr int secondaryControls[]={IPositionJitter,IPitchJitter,ITimeJitter,ISpread,IPan,ISeed,IHold,IDirection,IOutputGain};
#else
constexpr bool samplePlugin=false;
constexpr Theme familyTheme=oscTheme;
constexpr const wchar_t* plugName=L"Grain Osc";
constexpr int primaryControls[]={IPitch,IWarp,IDensity,IGrainSize,ISpread};
constexpr int secondaryControls[]={IPositionJitter,IPitchJitter,ITimeJitter,IPan,ISeed,IOutputGain};
#endif
bool uiInside(int x,int y,int left,int top,int width,int height) { return x>=left&&y>=top&&x<left+width&&y<top+height; }
double uiClamp01(double v) { return std::clamp(v,0.,1.); }
double uiWrap(double x) { return x-std::floor(x); }
void uiButton(Canvas& dc,const panel::Type& type,int x,int y,int w,int h,const wchar_t* name,bool selected,Theme th,const wchar_t* sub=nullptr) {
    roundBox(dc,x,y,w,h,8,selected?th.deep:raised,selected?th.accent:raisedLine);
    if(sub) {
        text(dc,type.small,x+w/2,y+h/2-9,sub,textLo,TA_CENTER);
        text(dc,type.normal,x+w/2,y+h/2+8,name,selected?th.soft:textHi,TA_CENTER);
    } else text(dc,type.normal,x+w/2,y+h/2,name,selected?th.soft:textHi,TA_CENTER);
}
}
using namespace panel;

class GrainView final : public EditorView {
    IPtr<Controller> ctl;
    InstrumentDisplay display{};
    InstrumentValues last{};
    uint64_t drawnRevision{};
    Spectrum spectrum;
    OutputMeter meter;
    LicenseSheet licenseSheet;
    int mouseX{-100},mouseY{-100},footerLeft{510};
    int active{-1},originY{};
    double originValue{};
    bool scrubbing{};
    std::wstring help;
    int helpSlot{-1};
    static constexpr double tau=6.2831853071795864769;

    const wchar_t* tr(const wchar_t* en,const wchar_t* zh,const wchar_t* ru) const {
        return localized(ctl->language,en,zh,ru);
    }
    Theme theme() const { return familyTheme; }
    int selectedSlot() const { return std::clamp(int(std::lround(ctl->getParamNormalized(ISampleSlot)*7)),0,7); }
    int plain(int id) const {
        const auto& spec=instrumentControls[id];
        return int(std::lround(spec.low+ctl->getParamNormalized(id)*(spec.high-spec.low)));
    }
    double plainDouble(int id) const {
        const auto& spec=instrumentControls[id];
        return spec.low+ctl->getParamNormalized(id)*(spec.high-spec.low);
    }
    int quantIndex() const { return std::clamp(plain(IScale),0,7); }
    int syncIndex() const { return std::clamp(plain(ISync),0,8); }
    int cpuIndex() const { return std::clamp(plain(IQuality),0,3); }
    int rootIndex() const { return std::clamp(plain(IKeyRoot),0,11); }
    int windowIndex() const { return std::clamp(plain(IWindow),0,2); }
    void setPlain(int id,double value) {
        const auto& spec=instrumentControls[id];
        const double normalized=uiClamp01((value-spec.low)/(spec.high-spec.low));
        ctl->setParamNormalized(id,normalized); ctl->performEdit(id,normalized);
        redraw();
    }
    void click(int id,double value) { ctl->beginEdit(id); setPlain(id,value); ctl->endEdit(id); }
    void clickDiscrete(int id,int value) { click(id,std::clamp(value,int(instrumentControls[id].low),int(instrumentControls[id].high))); }
    void editNorm(int id,double value) {
        value=uiClamp01(value);
        if(isStepped(id)) {
            const auto& spec=instrumentControls[id];
            const double next=std::round(spec.low+value*(spec.high-spec.low));
            value=(next-spec.low)/(spec.high-spec.low);
        }
        value=uiClamp01(value); ctl->setParamNormalized(id,value); ctl->performEdit(id,value);
        redraw();
    }
    void begin(int id) {
        finish(); active=id; originValue=ctl->getParamNormalized(id); ctl->beginEdit(id);
    }
    void finish() override { if(active>=0) { ctl->endEdit(active); active=-1; scrubbing=false; } }
    int waveIndex() const { return std::clamp(int(std::lround(ctl->getParamNormalized(IWaveform)*3)),0,3); }
    const wchar_t* waveName() const { return tr(waveLabels[waveIndex()],waveLabelsZh[waveIndex()],waveLabelsRu[waveIndex()]); }
    const wchar_t* windowName() const {
        if(ctl->language==2) return windowRu[windowIndex()];
        if(!ctl->language) return windowLabels[windowIndex()];
        static const wchar_t* zh[]={L"汉宁窗",L"三角窗",L"布莱克曼窗"}; return zh[windowIndex()];
    }
    const wchar_t* controlName(int id) const {
        if(id==IPositionJitter) return samplePlugin?tr(L"Pos. scatter",L"位置散布",L"Разб. поз."):tr(L"Phase scatter",L"相位散布",L"Разб. фазы");
        switch(id) {
        case IPosition: return tr(L"Position",L"位置",L"Позиция");
        case IScan: return tr(L"Scan",L"扫描",L"Сканир.");
        case IPitch: return tr(L"Pitch",L"音高",L"Высота");
        case IWarp: return tr(L"Phase warp",L"相位扭曲",L"Изгиб фазы");
        case IDensity: return tr(L"Density",L"密度",L"Плотность");
        case IGrainSize: return tr(L"Length",L"粒长",L"Длина");
        case ISpread: return tr(L"Spread",L"宽度",L"Ширина");
        case IPitchJitter: return tr(L"Pitch scatter",L"音高散布",L"Разб. тона");
        case ITimeJitter: return tr(L"Time scatter",L"时间散布",L"Разб. вр.");
        case IPan: return tr(L"Pan",L"声像",L"Панорама");
        case ISeed: return tr(L"Seed",L"种子",L"Сид");
        case IOutputGain: return tr(L"Output",L"输出",L"Выход");
        default: return L"";
        }
    }
    bool isBipolar(int id) const { return id==IPitch||id==IScan||id==IPan||id==IOutputGain; }
    bool isStepped(int id) const { return id==IPitch||id==IPitchJitter||id==ISeed; }
    std::wstring valueText(int id) const {
        wchar_t out[80]{}; const double value=plainDouble(id);
        if(id==IPan) {
            const double center=(instrumentControls[id].low+instrumentControls[id].high)*.5;
            const double span=(instrumentControls[id].high-instrumentControls[id].low)*.5;
            const double pan=(value-center)/span*50;
            if(std::abs(pan)<.5) return L"C";
            swprintf_s(out,L"%lc%.0f",pan>0?L'R':L'L',std::abs(pan)); return out;
        }
        if(id==ISeed) { swprintf_s(out,L"#%.0f",value); return out; }
        if(id==IPitchJitter) { value<10?swprintf_s(out,L"±%.1f st",value):swprintf_s(out,L"±%.0f st",value); return out; }
        if(id==IPitch) { const wchar_t* sign=value>0?L"+":value<0?L"−":L""; swprintf_s(out,L"%ls%.0f st",sign,std::abs(value)); return out; }
        if(id==IOutputGain) { const wchar_t* sign=value>0?L"+":value<0?L"−":L""; swprintf_s(out,L"%ls%.1f dB",sign,std::abs(value)); return out; }
        if(id==IDensity) { value<10?swprintf_s(out,L"%.1f/s",value):swprintf_s(out,L"%.0f/s",value); return out; }
        if(id==IGrainSize) { swprintf_s(out,L"%.0f ms",value); return out; }
        if(id==IPositionJitter) { swprintf_s(out,L"±%.0f%%",value/127.*100); return out; }
        if(id==ITimeJitter) { swprintf_s(out,L"±%.0f%%",value); return out; }
        if(id==IPosition) { swprintf_s(out,L"%.0f%%",value/127.*100); return out; }
        if(id==IScan) { const wchar_t* sign=value>0?L"+":value<0?L"−":L""; swprintf_s(out,L"%ls%.0f%%/s",sign,std::abs(value)); return out; }
        if(id==IWarp||id==ISpread) { swprintf_s(out,L"%.0f%%",value/127.*100); return out; }
        swprintf_s(out,L"%.0f%%",value); return out;
    }
    double waveAt(double x01) const {
        const int shape=waveIndex();
        const double pitch=plainDouble(IPitch);
        const double cycles=3*std::pow(2.,pitch/24.);
        const double warp=plainDouble(IWarp)/127.;
        const double phase=std::pow(uiWrap(x01*cycles),1+3*warp);
        if(shape==1) return 1-4*std::abs(phase-.5);
        if(shape==2) return 2*phase-1;
        if(shape==3) return phase<.5?1:-1;
        return std::sin(tau*phase);
    }
    std::wstring filename(int slot) const {
        const auto& sample=ctl->samples[size_t(slot)];
        if(sample.path.empty()) return tr(L"Empty slot",L"空槽",L"Пустой слот");
        return std::filesystem::path(sample.path).filename().wstring();
    }
    void drawHeader(Canvas& dc) {
        plate(dc,type,tr(plugName,samplePlugin?L"颗粒采样":L"颗粒振荡器",samplePlugin?L"Гранулярный сэмплер":L"Гранулярный осциллятор"),theme());
        button(dc,type,706,8,44,24,tr(L"EN",L"中文",L"RU"),textMid,panel::panel,raisedLine);
        button(dc,type,756,8,28,24,L"",textHi,panel::panel,raisedLine);
        ellipsisIcon(dc,770,20,textMid);
    }
    void drawSample(Canvas& dc) {
        const int slot=selectedSlot();
        const auto& sample=ctl->samples[slot];
        const auto& preview=ctl->previews[slot];
        if (ctl->pendingSlot==slot || ctl->previewPending[slot]) {
            text(dc,type.normal,308,122,tr(L"Decoding on a worker thread — audio keeps running",L"正在后台线程解码，音频不中断",L"Загрузка WAV в фоне, воспроизведение продолжается"),textMid,TA_CENTER);
            roundBox(dc,208,140,200,4,2,track,track,0);
            const float progress=dc.motion.animates()?.5f+.5f*float(std::sin(ticks()*.004)):.5f;
            roundBox(dc,208+152*progress,140,48,4,2,theme().accent,theme().accent,0);
            return;
        }
        if (sample.missing) {
            roundBox(dc,188,108,240,52,8,panel::panel,alert);
            const auto* reason=ctl->failedSlot==slot?tr(L"File does not match the saved WAV",L"文件与原采样不匹配",L"Файл не совпадает с исходным WAV"):
                tr(L"Saved WAV missing or changed",L"原采样缺失或内容已更改",L"Исходный WAV не найден или изменён");
            text(dc,type.small,308,122,reason,textHi,TA_CENTER);
            roundOutline(dc,222,134,80,20,5,theme().accent);
            text(dc,type.small,262,144,tr(L"Locate…",L"定位…",L"Найти…"),theme().accent,TA_CENTER);
            chip(dc,type,310,134,80,tr(L"Replace…",L"替换…",L"Заменить…"),false,theme());
            return;
        }
        if (!preview.available) {
            roundOutlineDashed(dc,158,104,300,60,8,raisedLine);
            text(dc,type.normal,308,126,tr(L"Drop a WAV here, or click to browse",L"把 WAV 拖到这里，或点击选择文件",L"Перетащите WAV или выберите файл"),textHi,TA_CENTER);
            text(dc,type.small,308,146,tr(L"WAV · PCM 8/16/24/32-bit · Float 32/64-bit",L"WAV · PCM 8/16/24/32 位 · 浮点 32/64 位",L"WAV · PCM 8/16/24/32 бит · Float 32/64 бита"),textLo,TA_CENTER);
            return;
        }
        const bool field=ctl->displayMode==0;
        const COLORREF ink=lerp(theme().accent,panel::display,field?.55:.3);
        for (int i=0;i<560;++i) {
            waveformColumn(dc,i,preview.peaks[size_t(i)*preview.peaks.size()/560],ink,theme());
        }
        if (!field) return;
        const bool live=display.frame[0]>0 && int(display.frame[659])==slot+1;
        const double pos=!scrubbing && live && (plainDouble(IScan)!=0 || plain(IHold))?
            display.frame[2]:ctl->getParamNormalized(IPosition);
        cursorBand(dc,pos,ctl->getParamNormalized(IPositionJitter),theme());
        if (live) drawGrains(dc,display,theme(),[&](float) { return 134-plainDouble(IPitch)*1.75; });
    }
    void drawOsc(Canvas& dc) {
        const bool field=ctl->displayMode==0;
        Point points[561];
        for (int i=0;i<=560;++i) points[i]={28.f+i,134.f-float(36*waveAt(i/560.))};
        polyline(dc,points,561,lerp(theme().accent,panel::display,field?.45:.1),field?1.5f:2.f);
        if (field) drawGrains(dc,display,theme(),[&](float pos){ return 134-waveAt(pos)*36; });
    }
    void drawWindow(Canvas& dc) {
        const wchar_t* window=windowName();
        text(dc,type.small,604,64,window,theme().accent);
        text(dc,type.normal,610+dc.measure(type.small,window),63,L"›",textLo);
        const double density=display.frame[662]>0?display.frame[662]:plainDouble(IDensity);
        wchar_t rate[32]{};
        if(syncIndex()>0) swprintf_s(rate,L"%ls",syncNames[syncIndex()]);
        else if(density>0) density<10?swprintf_s(rate,L"%.1f/s",density):swprintf_s(rate,L"%.0f/s",density);
        else swprintf_s(rate,L"—");
        text(dc,type.readout,772,64,rate,textMid,TA_RIGHT);
        windowCurve(dc,604,148,168,60,windowIndex(),theme());
        wchar_t length[40]{}; swprintf_s(length,L"%.0f ms",plainDouble(IGrainSize));
        text(dc,type.readout,688,160,length,textHi,TA_CENTER);
        timing(dc,type,density,plainDouble(ITimeJitter)/100.,plainDouble(ISeed));
    }
    void drawScreen(Canvas& dc) {
        insetWell(dc,16,48,768,152,10,panel::display);
        if(samplePlugin) {
            const int slot=selectedSlot(); const auto& sample=ctl->samples[size_t(slot)];
            std::wstring name;
            if(ctl->pendingSlot==slot) name=tr(L"Loading WAV…",L"正在载入 WAV…",L"Загрузка WAV…");
            else if(ctl->failedSlot==slot) name=tr(L"Load failed",L"载入失败",L"Ошибка загрузки");
            else if(sample.path.empty()) {
                wchar_t slotLabel[40]{}; swprintf_s(slotLabel,L"%ls%d%ls",tr(L"Slot ",L"槽 ",L"Слот "),slot+1,tr(L" · empty",L" · 空",L" · пусто"));
                name=slotLabel;
            } else {
                name=L"#"+std::to_wstring(slot+1)+L"  "+filename(slot);
                if(sample.missing) name=std::wstring(tr(L"Missing · ",L"缺失 · ",L"Нет файла · "))+filename(slot);
            }
            const COLORREF ink=sample.missing||ctl->failedSlot==slot?alert:sample.path.empty()?textMid:textHi;
            if (!sample.path.empty()) {
                const int rootNote=sample.rootNote;
                wchar_t root[32]{};
                swprintf_s(root,L"%ls %ls%d",tr(L"Root",L"根音",L"Нота"),keyNames[rootNote%12],rootNote/12-1);
                chip(dc,type,352,54,76,root,false,theme(),textHi);
            }
            int limit=sample.path.empty()?428:342;
            if (sample.sampleRate>0 && !sample.missing && ctl->pendingSlot!=slot && ctl->failedSlot!=slot) {
                wchar_t meta[64]{};
                swprintf_s(meta,L"%.2f s · %g kHz",sample.duration,sample.sampleRate/1000.);
                limit-=textWidth(dc,type.readout,meta)+10;
                const int x=std::min(limit,28+textWidth(dc,type.normal,name.c_str()))+10;
                text(dc,type.readout,x,64,meta,textLo);
            }
            fitText(dc,type.normal,28,64,limit-28,name,ink);
        } else {
            const bool playing=display.note>=0;
            const double pitch=playing && display.frame[0]>0?display.frame[10]:plainDouble(IPitch);
            const int midi=57+int(std::lround(pitch));
            const auto title=std::wstring(waveName())+L" · "+keyNames[((midi%12)+12)%12]+std::to_wstring(midi/12-1);
            wchar_t frequency[32]{}; swprintf_s(frequency,L"%.1f Hz",220*std::pow(2.,pitch/12.));
            text(dc,type.normal,28,64,title.c_str(),textHi);
            text(dc,type.readout,38+dc.measure(type.normal,title.c_str()),64,frequency,playing?theme().soft:textLo);
            if (playing) {
                wchar_t message[48]{};
                swprintf_s(message,L"MIDI %d   %ls %d",display.note,tr(L"Vel",L"力度",L"Сила"),display.velocity);
                dot(dc,244,64,2.4f,theme().accent);
                text(dc,type.readout,253,64,message,textMid);
            }
        }
        viewTabs(dc,type,ctl->displayMode,ctl->language);
        plotGrid(dc);
        dc.pushClip({28,78,588,190});
        if (ctl->displayMode==2) spectrum.draw(dc,type,display,theme());
        else if (samplePlugin) drawSample(dc);
        else drawOsc(dc);
        dc.popClip();
        fill(dc,596,60,1,128,line);
        drawWindow(dc);
    }
    void drawWaveIcon(Canvas& dc,int x,int y,int w,int h,int shape,COLORREF color) {
        auto wave=[&](double p) {
            p=uiWrap(p); if(shape==1)return 1-4*std::abs(p-.5); if(shape==2)return 2*p-1;
            if(shape==3)return p<.5?1.:-1.; return std::sin(tau*p);
        };
        Point points[31]{};
        const int count=std::min(w,30);
        for(int i=0;i<=count;++i) points[i]=Point{float(x+i),float(y+h/2-wave(double(i)/count)*h/2)};
        polyline(dc,points,count+1,color,2.f);
    }
    static int slotAt(int x,int y) {
        if(!samplePlugin || !uiInside(x,y,28,220,204,104)) return -1;
        const int col=(x-28)/52,row=(y-220)/54;
        if ((x-28)%52>=48 || (y-220)%54>=50) return -1;
        return row*4+col;
    }
    void drawSlot(Canvas& dc,int slot,int x,int y) {
        const auto th=theme();
        const auto& sample=ctl->samples[slot];
        const auto& preview=ctl->previews[slot];
        const bool selected=slot==selectedSlot(),loading=ctl->pendingSlot==slot || ctl->previewPending[slot];
        const bool missing=sample.missing || ctl->failedSlot==slot;
        const bool occupied=!sample.path.empty();
        const auto focus=dc.motion.feedback(Motion::Key(Motion::Slot+slot),x,y,48,50);
        const auto ink=missing?alert:selected?th.soft:lerp(textLo,textHi,std::min(1.f,.23f+focus*.6f));
        roundBox(dc,x,y,48,50,7,selected?th.deep:occupied?raised:panel::panel,
                 missing?alert:selected?th.accent:lerp(raisedLine,th.accent,std::min(.75f,focus*.5f)),selected?1.5f:1.f);
        if (focus>0) dc->FillRoundedRectangle({{float(x),float(y),x+48.f,y+50.f},7,7},dc.ink(th.accent,.068f*focus));
        text(dc,Face::bold12,x+7,y+11,std::to_wstring(slot+1).c_str(),selected?th.soft:occupied?textHi:textMid);
        if (selected) {
            const float light=dc.motion.approach(Motion::SlotLight,float(slot),190);
            dot(dc,x+38,y+10,4.f+std::min(3.f,std::abs(light-slot)),th.accent,.16f);
            dot(dc,x+38,y+10,2.1f,th.accent);
        }
        const float cx=x+24.f,cy=y+29.f-std::min(1.f,focus);
        if (loading) {
            for(int i=-2;i<=2;++i) {
                const float amplitude=dc.motion.animates()?float(std::sin(ticks()*.009+i*.85)):0;
                const float h=4.5f+3*amplitude;
                roundStroke(dc,cx+i*4,cy-h,cx+i*4,cy+h,th.accent,2);
            }
        } else if (missing) {
            const Point triangle[]={{cx,cy-9},{cx-10,cy+8},{cx+10,cy+8},{cx,cy-9}};
            polyline(dc,triangle,4,alert,1.5f);
            roundStroke(dc,cx,cy-2,cx,cy+1,alert,1.7f);
            dot(dc,cx,cy+4.5f,1,alert);
        } else if (preview.available) {
            // A short RMS window keeps rhythmic detail visible at pad size.
            // Separate the columns by a full pixel even at the compact scale.
            constexpr size_t bars=11;
            for(size_t k=0;k<bars;++k) {
                const auto n=preview.peaks.size();
                const auto a=k*n/bars, b=a+n/(bars*3);
                float sum=0;
                for(size_t j=a;j<b;++j) sum+=preview.peaks[j]*preview.peaks[j];
                const float h=std::clamp(std::sqrt(sum/(b-a))*19.f,.7f,10.f);
                const float bar=x+9.f+k*3;
                roundStroke(dc,bar,cy-h,bar,cy+h,selected?th.accent:textMid,1.6f);
            }
        } else {
            // Folded file with an inset add sign, drawn at the actual editor scale.
            const Point file[]={{cx-6,cy-10},{cx+2,cy-10},{cx+8,cy-4},{cx+8,cy+8},
                                {cx+7,cy+9},{cx-6,cy+9},{cx-7,cy+8},{cx-7,cy-9},{cx-6,cy-10}};
            const Point fold[]={{cx+2,cy-10},{cx+2,cy-4},{cx+8,cy-4}};
            polyline(dc,file,9,ink,1.35f);
            polyline(dc,fold,3,ink,1.25f);
            roundStroke(dc,cx-3,cy+2,cx+3,cy+2,ink,1.5f);
            roundStroke(dc,cx,cy-1,cx,cy+5,ink,1.5f);
        }
    }
    void drawActions(Canvas& dc) {
        if(samplePlugin) {
            for(int i=0;i<8;++i) drawSlot(dc,i,28+(i%4)*52,220+(i/4)*54);
        } else {
            for(int i=0;i<4;++i) {
                const int x=28+(i%2)*54,y=220+(i/2)*54;
                roundBox(dc,x,y,50,50,8,waveIndex()==i?theme().deep:raised,waveIndex()==i?theme().accent:raisedLine);
                keyLight(dc,Motion::Key(Motion::Wave+i),x,y,50,50,8,theme());
                drawWaveIcon(dc,x+10,y+17,30,16,i,waveIndex()==i?theme().soft:textMid);
            }
            const bool hold=ctl->getParamNormalized(IHold)>=.5;
            uiButton(dc,type,140,220,96,48,hold?tr(L"Hold",L"锁定",L"Фикс."):tr(L"Follow",L"跟随",L"Авто"),hold,theme(),tr(L"Warp",L"扭曲",L"Изгиб"));
            keyLight(dc,Motion::Hold,140,220,96,48,8,theme());
            wchar_t key[48]{};
            if(quantIndex()>0) swprintf_s(key,L"%ls %ls",keyNames[rootIndex()],scaleLabels(ctl->language)[quantIndex()]);
            else swprintf_s(key,L"%ls",scaleLabels(ctl->language)[quantIndex()]);
            uiButton(dc,type,140,276,96,48,key,false,theme(),tr(L"Key",L"调性",L"Тональность"));
            keyLight(dc,Motion::Quant,140,276,96,48,8,theme());
        }
    }
    void drawKnobCell(Canvas& dc,int id,float cx,bool big,int mouseX,int mouseY) {
        const int ly=big?226:354,ky=big?272:390,vy=big?318:422;
        const bool hover=active==id || (active<0 && parameterAt(mouseX,mouseY)==id);
        const bool disabled=id==IDensity&&syncIndex()>0;
        const std::wstring label=controlName(id),value=disabled?std::wstring(syncNames[syncIndex()])+tr(L" sync",L" 同步",L" синхр."):valueText(id);
        text(dc,big?type.normal:type.small,cx,ly,label.c_str(),hover?textHi:textMid,TA_CENTER);
        const bool dashed=id==IPositionJitter||id==IPitchJitter||id==ITimeJitter;
        knob(dc,cx,ky,big?30:18,ctl->getParamNormalized(id),theme(),id==IOutputGain?2./3.:isBipolar(id)?.5:0.,dc.motion.approach(id,hover?1.f:0.f),disabled,dashed);
        text(dc,big?type.readoutLarge:type.readout,cx,vy,value.c_str(),disabled?textLo:hover?theme().soft:textHi,TA_CENTER);
    }
    void drawToggleCell(Canvas& dc,int id,float cx,int width,int mx,int my) {
        const bool hover=uiInside(mx,my,cx-width/2,344,width,92),on=ctl->getParamNormalized(id)>=.5;
        text(dc,type.small,cx,354,id==IHold?tr(L"Scan hold",L"扫描锁定",L"Позиция"):tr(L"Direction",L"方向",L"Направл."),hover?textHi:textMid,TA_CENTER);
        if (id==IDirection) {
            direction(dc,type,cx,on,ctl->language,theme());
            return;
        }
        roundBox(dc,cx-34,377,68,26,6,on?theme().deep:raised,on?theme().accent:raisedLine);
        text(dc,type.small,cx,390,on?tr(L"Hold",L"锁定",L"Фикс."):tr(L"Follow",L"跟随",L"Авто"),on?theme().soft:textMid,TA_CENTER);
    }
    void drawCard(Canvas& dc,int mx,int my) {
        hardwareCard(dc,16,208,768,232,10);
        drawActions(dc);
        fill(dc,248,220,1,104,panelLine);
        for(int i=0;i<5;++i) drawKnobCell(dc,primaryControls[i],308+104*i,true,mx,my);
        fill(dc,28,340,744,1,panelLine);
        constexpr int count=int(std::size(secondaryControls));
        for (int i=0;i<count;++i) {
            const float cx=lowerCenter(i,count); const int id=secondaryControls[i];
            if (id==IHold || id==IDirection) drawToggleCell(dc,id,cx,768/count,mx,my);
            else drawKnobCell(dc,id,cx,false,mx,my);
        }
    }
    Settings settings() const {
        return {ctl->language,ctl->displayMode,syncIndex(),cpuIndex(),quantIndex(),rootIndex()};
    }
    void paint(Surface target,int width,int height) override {
        if (!canvas.begin(target,width,height)) return;
        auto& dc=canvas;
        dc.motion.begin(mouseX,mouseY,ctl->overlay!=0);
        drawHeader(dc);
        drawScreen(dc);
        drawCard(dc,dc.motion.mouseX,dc.motion.mouseY);
        keyLight(dc,Motion::Settings,756,8,28,24,6,theme());
        keyLight(dc,Motion::Language,706,8,44,24,6,theme());
        const auto options=settings();
        // A load can complete while the pointer is stationary, after the
        // file dialog has delivered its last button-up to this view.
        if (helpSlot>=0 && drawnRevision!=ctl->sampleRevision)
            updateSlotHelp();
        const auto hint=active>=0 ?
            parameterHelp(controlName(active),valueText(active),ctl->language,true) : help;
        footerLeft=footer(dc,type,options,theme(),int(display.frame[1]),hint,meter);
        drawSheet(dc,type,options,ctl->overlay,licenseSheet,theme(),tr(plugName,samplePlugin?L"颗粒采样":L"颗粒振荡器",samplePlugin?L"Гранулярный сэмплер":L"Гранулярный осциллятор"));
        canvas.end();
        drawnRevision=ctl->sampleRevision;
    }
    int parameterAt(int x,int y) const {
        if (ctl->overlay) return -1;
        if (y>=212 && y<334 && x>=256 && x<776 && syncIndex()>0 &&
            primaryControls[(x-256)/104]==IDensity) return -1;
        if(y>=212&&y<334&&x>=256&&x<776) return primaryControls[(x-256)/104];
        const int index=lowerIndex(x,y,int(std::size(secondaryControls)));
        return index<0?-1:secondaryControls[index];
    }
    void updateSlotHelp() {
        const auto label=ctl->pendingSlot==helpSlot ? std::wstring(tr(L"Loading WAV…",L"正在载入 WAV…",L"Загрузка WAV…")) :
            ctl->samples[helpSlot].path.empty() ? std::wstring(tr(L"Select · double-click or drop a WAV",L"选择槽 · 双击或拖入 WAV",L"Дважды нажмите или перетащите WAV")) :
            filename(helpSlot);
        help=std::to_wstring(helpSlot+1)+L"   ·   "+label;
    }
    void clearHelp() {
        helpSlot=-1;
        help.clear();
    }
    void setHelp(int x,int y) {
        clearHelp();
        if (meter.hit(x,y)) {
            help=tr(L"L / R output · peak dBFS · click to clear",L"左右声道输出 · 峰值 dBFS · 单击清除",L"Пики L / R в дБFS · нажмите для сброса");
            return;
        }
        const int id=parameterAt(x,y);
        if (id==IHold) help=tr(L"Hold the current scan position",L"锁定当前扫描位置",L"Зафиксировать текущую позицию");
        else if (id==IDirection) help=tr(L"Switch playback direction",L"切换播放方向",L"Сменить направление воспроизведения");
        else if(id>=0) {
            help=parameterHelp(controlName(id),valueText(id),ctl->language,false);
        } else if(uiInside(x,y,600,54,180,142)) help=tr(L"Grain window — click to cycle",L"颗粒窗函数 — 点击切换",L"Нажмите, чтобы сменить форму окна гранулы");
        else if(uiInside(x,y,438,54,150,20)) help=tr(L"Display view",L"显示视图",L"Режим экрана");
        else if(uiInside(x,y,footerLeft,450,728-footerLeft,20)) help=tr(L"Sync, quantize and CPU chips open Settings",L"同步、量化和性能按钮打开设置",L"Синхронизация, квантование и режим ЦП");
        else if(samplePlugin&&uiInside(x,y,28,220,204,104)) {
            helpSlot=slotAt(x,y);
            if (helpSlot>=0) updateSlotHelp();
        }
        else if(samplePlugin&&uiInside(x,y,352,54,76,20)) help=tr(L"Root note · click +1 · right-click −1",L"采样根音 · 左键 +1 · 右键 −1",L"Основная нота · левая кнопка +1 · правая −1");
        else if(samplePlugin&&uiInside(x,y,28,78,560,112) && ctl->displayMode!=2)
            help=ctl->samples[selectedSlot()].path.empty()?tr(L"Load a WAV into this slot",L"向当前槽载入 WAV",L"Загрузить WAV в этот слот"):
                tr(L"Drag to set position · right-click to replace",L"拖动设置位置 · 右键替换采样",L"Перетащите для перемотки · правая кнопка для замены");
        else if(samplePlugin&&uiInside(x,y,28,54,320,24)) help=tr(L"Click the file name to load or replace a WAV",L"点击文件名载入或替换 WAV",L"Нажмите на имя файла для загрузки или замены WAV");
        else if(!samplePlugin&&uiInside(x,y,28,220,108,104)) help=tr(L"Select oscillator waveform",L"选择振荡器波形",L"Выбрать форму волны");
        else if(!samplePlugin&&uiInside(x,y,140,220,96,48)) help=tr(L"Hold phase warp position",L"锁定相位扭曲位置",L"Зафиксировать изгиб фазы");
        else if(!samplePlugin&&uiInside(x,y,140,276,96,48)) help=tr(L"Pitch quantize and key",L"音高量化与调性",L"Квантование высоты и тональность");
        else if(uiInside(x,y,706,8,44,24)) help=tr(L"Language",L"界面语言",L"Язык");
        else if(uiInside(x,y,756,8,28,24)) help=tr(L"Settings",L"设置",L"Настройки");
    }
    void commitEntry(int entryParam,const std::wstring& value) override {
        const auto& spec=instrumentControls[entryParam];
        Unit unit=Unit::Plain;
        if (entryParam==IPan) unit=Unit::Pan;
        else if (entryParam==IPosition || entryParam==IPositionJitter || entryParam==IWarp || entryParam==ISpread) unit=Unit::Percent;
        double parsed{};
        if (parseEntry(value,unit,spec.low,spec.high,parsed))
            click(entryParam,isStepped(entryParam)?std::round(parsed):parsed);
    }
    void settingsClick(int x,int y) {
        int i{};
        switch(settings().hit(x,y,i)) {
        case Settings::View: ctl->displayMode=i; break;
        case Settings::Sync: click(ISync,i); break;
        case Settings::Cpu: click(IQuality,i); break;
        case Settings::Scale: click(IScale,i); break;
        case Settings::Root: click(IKeyRoot,i); break;
        case Settings::Language: ctl->language=i; break;
        case Settings::Reset:
            for (int id=0;id<InstrumentControlCount;++id)
                if (instrumentControlVisible(id)) click(id,instrumentInitial(id));
            ctl->overlay=0;
            break;
        case Settings::Close: ctl->overlay=0; break;
        case Settings::License: licenseSheet.open(); ctl->overlay=3; break;
        case Settings::About: ctl->overlay=2; break;
        case Settings::None: break;
        }
    }
    void down(int x,int y,bool option) override {
        if(!ctl->overlay) canvas.motion.press(x,y);
        if(active>=0) finish();
        if(ctl->overlay==1) { clearHelp(); settingsClick(x,y); return; }
        if(ctl->overlay==3) { licenseSheet.click(x,y,ctl->language,ctl->overlay); redraw(); return; }
        if(ctl->overlay==2) { ctl->overlay=0; return; }
        if(meter.hit(x,y)) { meter.reset(); return; }
        if(uiInside(x,y,706,8,44,24)) { ctl->language=(ctl->language+1)%3; return; }
        if(uiInside(x,y,756,8,28,24)) { ctl->overlay=1; return; }
        if(uiInside(x,y,438,54,150,20)) { ctl->displayMode=std::clamp((x-438)/50,0,2); return; }
        if(uiInside(x,y,600,54,180,142)) { clickDiscrete(IWindow,(windowIndex()+1)%3); return; }
        if(uiInside(x,y,footerLeft,450,728-footerLeft,20)) { ctl->overlay=1; return; }
        if(samplePlugin) {
            if(uiInside(x,y,28,54,320,24)) { ctl->chooseSample(selectedSlot()); return; }
            if(uiInside(x,y,352,54,76,20) && !ctl->samples[selectedSlot()].path.empty()) { ctl->setRoot(selectedSlot(),1); return; }
            if(uiInside(x,y,28,220,204,104)) {
                const int slot=slotAt(x,y);
                if(slot>=0 && slot!=selectedSlot()) clickDiscrete(ISampleSlot,slot+1);
                return;
            }
            if (uiInside(x,y,28,78,560,112) && ctl->displayMode!=2) {
                const int slot=selectedSlot();
                if (ctl->pendingSlot==slot || ctl->previewPending[slot]) return;
                if (ctl->samples[slot].missing) {
                    if (uiInside(x,y,222,134,80,20)) ctl->chooseSample(slot,true);
                    else if (uiInside(x,y,310,134,80,20)) ctl->chooseSample(slot);
                } else if (!ctl->previews[slot].available) ctl->chooseSample(slot);
                else {
                    begin(IPosition);
                    scrubbing=true;
                    editNorm(IPosition,(x-28)/559.);
                    capturePointer();
                }
                return;
            }
        } else {
            if(uiInside(x,y,28,220,108,104)) {
                const int col=std::clamp((x-28)/54,0,1),row=std::clamp((y-220)/54,0,1);
                clickDiscrete(IWaveform,row*2+col); return;
            }
            if(uiInside(x,y,140,220,96,48)) { click(IHold,ctl->getParamNormalized(IHold)>=.5?0:1); return; }
            if(uiInside(x,y,140,276,96,48)) { ctl->overlay=1; return; }
        }
        const int id=parameterAt(x,y);
        if(samplePlugin&&id==IHold) { click(IHold,ctl->getParamNormalized(IHold)>=.5?0:1); return; }
        if(samplePlugin&&id==IDirection) { click(IDirection,ctl->getParamNormalized(IDirection)>=.5?0:1); return; }
        if(id>=0) {
            const int cx=y<334?308+std::clamp((x-256)/104,0,4)*104:
                lowerCenter(lowerIndex(x,y,int(std::size(secondaryControls))),int(std::size(secondaryControls)));
            const int vy=y<334?318:422;
            if(option) { openNumeric(id,cx,vy,editString(valueText(id))); return; }
            begin(id); originY=y; capturePointer(); return;
        }
    }
    void resetAt(int x,int y) override {
        if (ctl->overlay) return;
        const int slot=slotAt(x,y);
        if (slot>=0) { ctl->chooseSample(slot); return; }
        const int id=parameterAt(x,y);
        if (id>=0 && !instrumentControls[id].toggle) click(id,instrumentInitial(id));
    }
    void refresh() override {
        if(ctl->overlay==3&&licenseSheet.refresh())redraw();
        ctl->pollLoad();
        ctl->pollPreview();
        {
            auto next=ctl->latestDisplay();
            if (meter.update(next) || next.note!=display.note || next.velocity!=display.velocity || next.frame!=display.frame || next.audio!=display.audio || ctl->pendingSlot>=0) {
                display=next;
                redraw();
            }
        }
        for(int id=0;id<InstrumentControlCount;++id) if(instrumentControlVisible(id)) {
            const double v=ctl->getParamNormalized(id); if(v!=last[id]) {last[id]=v;redraw();}
        }
        if(drawnRevision!=ctl->sampleRevision) redraw();
    }
    bool escape() override {
        if (!ctl->overlay) return false;
        ctl->overlay=0;
        return true;
    }
    void rightClick(int x,int y) override {
        if (ctl->overlay) ctl->overlay=0;
        else if(samplePlugin&&uiInside(x,y,352,54,76,20) && !ctl->samples[selectedSlot()].path.empty()) ctl->setRoot(selectedSlot(),-1);
        else if(samplePlugin&&uiInside(x,y,28,78,560,112)) ctl->chooseSample(selectedSlot());
        else ctl->overlay=1;
    }
    void leavePointer() override {
        mouseX=mouseY=-100;
        clearHelp();
    }
    void movePointer(int x,int y,bool shift) override {
        mouseX=x; mouseY=y;
        if (!ctl->overlay && active<0) setHelp(x,y);
        if(scrubbing) editNorm(IPosition,(x-28)/559.);
        else if(active>=0) {
            originValue=uiClamp01(originValue+(originY-y)/200.*(shift?.2:1.));
            originY=y;
            editNorm(active,originValue);
        }
    }
    void releasePointer(int x,int y) override {
        finish();
        if(x>=0 && y>=0 && !ctl->overlay) setHelp(x,y);
    }
    void wheel(int wx,int wy,double steps,bool shift) override {
        const int id=parameterAt(wx,wy);
        if(id>=0&&!instrumentControls[id].toggle) {
            const auto& spec=instrumentControls[id];
            const double step=isStepped(id)?1.:(spec.high-spec.low)/100.;
            const double precision=shift&&!isStepped(id)?.1:1.;
            click(id,plainDouble(id)+steps*step*precision);
            setHelp(wx,wy);
        }
    }
    void dropFile(int x,int y,const std::wstring& path) override {
        if(!samplePlugin || ctl->overlay || ctl->pendingSlot>=0) return;
        const int slot=slotAt(x,y);
        if(slot>=0) clickDiscrete(ISampleSlot,slot+1);
        ctl->beginLoad(slot>=0?slot:selectedSlot(),path);
    }
public:
    explicit GrainView(Controller* controller):EditorView(controller->logicalEditorWidth,plugName,samplePlugin),ctl(controller),last(instrumentDefaults()) {}
    ~GrainView() override { removedFromParent(); }
};
