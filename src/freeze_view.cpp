#include "freeze_view.hpp"
#include "editor_controls.hpp"
#include "spectrum.hpp"
#include "editor_view.hpp"
#ifdef _WIN32
#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#endif
#include <algorithm>
#include <cmath>
#include <cstring>
#include <cwchar>

namespace pulvis {
using namespace Steinberg;
using namespace Steinberg::Vst;

FreezeDisplay FreezeController::latestDisplay() {
    if(auto request=owned(allocateMessage())) { request->setMessageID("Pulvis.ReadDisplay");
        if (auto* attrs=request->getAttributes()) attrs->setInt("FFT",displayMode==2);
        sendMessage(request); }
    std::lock_guard lock(displayGate);
    return received;
}
tresult PLUGIN_API FreezeController::notify(IMessage* message) {
    if(!message || !message->getMessageID() || std::strcmp(message->getMessageID(),"Pulvis.Display"))
        return EditController::notify(message);
    const void* bytes{}; uint32 size{};
    if(!message->getAttributes() || message->getAttributes()->getBinary("frame",bytes,size)!=kResultTrue || !bytes || size!=sizeof(received)) return kResultFalse;
    std::lock_guard lock(displayGate); std::memcpy(&received,bytes,size); return kResultOk;
}

namespace {
using namespace panel;
constexpr int primary[]={Position,Density,Size,Pitch,Mix};
constexpr int secondary[]={Feedback,PosJitter,TimeJitter,PitchJitter,Spread,Pan,Seed,-1,Gain};
constexpr const wchar_t* windows[]={L"Hann",L"Triangle",L"Blackman"};

bool inside(int x,int y,int left,int top,int width,int height) {
    return x>=left&&y>=top&&x<left+width&&y<top+height;
}
double plainValue(FreezeController& ctl,int id) {
    const auto& spec=controls[id]; return spec.low+ctl.getParamNormalized(id)*(spec.high-spec.low);
}
int discreteValue(FreezeController& ctl,int id) {
    return std::clamp(int(std::lround(plainValue(ctl,id))),0,int(std::lround(controls[id].high)));
}
void putParam(FreezeController& ctl,int id,double plain) {
    const auto& spec=controls[id];
    double v=std::clamp((plain-spec.low)/(spec.high-spec.low),0.,1.);
    if(spec.toggle) v=v>=.5?1.:0.;
    ctl.setParamNormalized(id,v); ctl.performEdit(id,v);
}
class FreezeView final : public EditorView {
    IPtr<FreezeController> ctl;
    FreezeDisplay display{};
    int active{-1},initialY{};
    double initialValue{};
    std::uint64_t captureStarted{};
    bool releasePending{},scrubbing{};
    Spectrum spectrum;
    OutputMeter meter;
    LicenseSheet licenseSheet;
    int mouseX{-100},mouseY{-100},footerLeft{510};
    Values last{defaults()};
    std::wstring help;
    static constexpr double tau=6.2831853071795864769;

    const wchar_t* tr(const wchar_t* en,const wchar_t* zh,const wchar_t* ru) const {
        return localized(ctl->language,en,zh,ru);
    }
    int windowIndex() const { return discreteValue(*ctl,Window); }
    int syncIndex() const { return discreteValue(*ctl,Sync); }
    int scaleIndex() const { return discreteValue(*ctl,Scale); }
    int cpuIndex() const { return discreteValue(*ctl,Quality); }
    const wchar_t* windowName() const { return tr(windows[windowIndex()],windowIndex()==0?L"汉宁窗":windowIndex()==1?L"三角窗":L"布莱克曼窗",windowRu[windowIndex()]); }
    void setDiscrete(int id,int value,int max) { clickDiscrete(id,std::clamp(value,0,max),max); }
    void begin(int id) {
        if(active>=0) finish();
        active=id; initialY=0; initialValue=ctl->getParamNormalized(id); ctl->beginEdit(id);
    }
    void editNormalized(int id,double value) {
        value=std::clamp(value,0.,1.);
        if(id==Pitch||id==PitchJitter||id==Seed) {
            const auto& spec=controls[id];
            const double plain=std::round(spec.low+value*(spec.high-spec.low));
            value=(plain-spec.low)/(spec.high-spec.low);
        }
        value=std::clamp(value,0.,1.); ctl->setParamNormalized(id,value); ctl->performEdit(id,value);
        redraw();
    }
    void finish() override {
        if(active<0) return;
        if(active==Capture) {
            editNormalized(Capture,0);
            releasePending=false;
        }
        ctl->endEdit(active); active=-1; scrubbing=false;
    }
    void releaseGesture() {
        // Hosts can coalesce a press and release delivered in one audio
        // block. Keep short UI taps high through the next host poll.
        if (active==Capture && ticks()-captureStarted<80) {
            releasePending=true;
            return;
        }
        finish();
    }
    void change(int id,double plain) { putParam(*ctl,id,plain); redraw(); }
    void click(int id,double plain) { ctl->beginEdit(id); change(id,plain); ctl->endEdit(id); }
    void clickDiscrete(int id,int value,int max) { click(id,double(std::clamp(value,0,max))); }

    std::wstring valueText(int id) const {
        const double value=plainValue(*ctl,id); wchar_t out[80]{};
        if(id==Pan) {
            const double d=value-50.;
            if(std::abs(d)<.5) return L"C";
            swprintf_s(out,L"%lc%.0f",d>0?L'R':L'L',std::abs(d)); return out;
        }
        if(id==Seed) { swprintf_s(out,L"#%.0f",value); return out; }
        if(id==Feedback) { swprintf_s(out,L"%.0f%%",value*100); return out; }
        if(id==PitchJitter) { value<10?swprintf_s(out,L"±%.1f st",value):swprintf_s(out,L"±%.0f st",value); return out; }
        if(id==PosJitter||id==TimeJitter) { swprintf_s(out,L"±%.0f%%",value); return out; }
        if(id==Pitch) { const wchar_t* sign=value>0?L"+":value<0?L"−":L""; swprintf_s(out,L"%ls%.0f st",sign,std::abs(value)); return out; }
        if(id==Gain) { const wchar_t* sign=value>0?L"+":value<0?L"−":L""; swprintf_s(out,L"%ls%.1f dB",sign,std::abs(value)); return out; }
        if(id==Size) { swprintf_s(out,L"%.0f ms",value); return out; }
        if(id==Density) { value<10?swprintf_s(out,L"%.1f/s",value):swprintf_s(out,L"%.0f/s",value); return out; }
        swprintf_s(out,L"%.0f%%",value); return out;
    }
    const wchar_t* label(int id) const {
        static const wchar_t* zh[Count]={L"捕捉",L"声源",L"干湿",L"密度",L"粒长",L"回看",L"输出",L"旁路",L"方向",L"冻结",L"反馈",L"音高",L"音高散布",L"位置散布",L"窗函数",L"声像",L"宽度",L"种子",L"时间散布",L"音高量化",L"节拍同步",L"性能",L"量化方式",L"调性"};
        static const wchar_t* en[Count]={L"Capture",L"Source",L"Dry / Wet",L"Density",L"Length",L"Lookback",L"Output",L"Bypass",L"Direction",L"Freeze",L"Feedback",L"Pitch",L"Pitch scatter",L"Pos. scatter",L"Window",L"Pan",L"Spread",L"Seed",L"Time scatter",L"Pitch quantize",L"Tempo sync",L"CPU mode",L"Quantize mode",L"Key root"};
        static const wchar_t* ru[Count]={L"Снимок",L"Источник",L"Смесь",L"Плотность",L"Длина",L"Глубина",L"Выход",L"Обход",L"Направл.",L"Заморозка",L"Обрат. св.",L"Высота",L"Разб. тона",L"Разб. поз.",L"Окно",L"Панорама",L"Ширина",L"Сид",L"Разб. вр.",L"Квантование",L"Синхронизация",L"Режим ЦП",L"Режим высоты",L"Тоника"};
        return tr(en[id],zh[id],ru[id]);
    }
    void drawKnobCell(Canvas& dc,int id,float cx,bool big,bool hovered) {
        const int ly=big?226:354, ky=big?272:390, vy=big?318:422;
        const double norm=ctl->getParamNormalized(id);
        const double origin=id==Gain?2./3.:id==Pitch||id==Pan?.5:0.;
        hovered=active<0?hovered:active==id;
        bool disabled=id==Density&&syncIndex()>0;
        text(dc,big?type.normal:type.small,cx,ly,label(id),hovered?textHi:textMid,TA_CENTER);
        const bool dashed=id==PosJitter||id==TimeJitter||id==PitchJitter;
        knob(dc,cx,ky,big?30:18,norm,freezeTheme,origin,dc.motion.approach(id,hovered?1.f:0.f),disabled,dashed);
        std::wstring shown=disabled?std::wstring(syncNames[syncIndex()])+tr(L" sync",L" 同步",L" синхр."):valueText(id);
        text(dc,big?type.readoutLarge:type.readout,cx,vy,shown.c_str(),disabled?textLo:hovered?freezeTheme.soft:textHi,TA_CENTER);
    }
    // The Freeze key keeps the original six branched arms in both states.
    void drawSnowflake(Canvas& dc,float cx,float cy,COLORREF color) {
        for (int i=0;i<6;++i) {
            const float dx=float(std::cos(tau*i/6)),dy=float(std::sin(tau*i/6));
            roundStroke(dc,cx,cy,cx+13*dx,cy+13*dy,color,2.f);
            for (float side : {-2.4f,2.4f})
                roundStroke(dc,cx+6.6f*dx,cy+6.6f*dy,cx+9.2f*dx-side*dy,cy+9.2f*dy+side*dx,color,1.9f);
        }
    }
    void drawActions(Canvas& dc) {
        const bool frozen=ctl->getParamNormalized(Freeze)>=.5;
        roundBox(dc,28,220,104,104,10,frozen?freezeTheme.deep:raised,frozen?freezeTheme.accent:raisedLine,frozen?2:1);
        const float light=dc.motion.approach(Motion::Snow,frozen?1.f:0.f,220);
        if (light>0) {
            for (int i=3;i>0;--i) dot(dc,80,258,12+i*4*light,freezeTheme.accent,.052f*light);
        }
        drawSnowflake(dc,80,258,lerp(textMid,RGB(216,233,255),light));
        keyLight(dc,Motion::Freeze,28,220,104,104,10,freezeTheme);
        spacedText(dc,Face::bold12,80,300,frozen?tr(L"FROZEN",L"已冻结",L"ЗАМОРОЖ."):tr(L"FREEZE",L"冻结",L"ЗАМОРОЗКА"),frozen?freezeTheme.soft:textMid,1.5f);
        roundBox(dc,140,220,96,48,8,active==Capture?freezeTheme.accent:panel::panel,freezeTheme.accent);
        text(dc,type.normal,188,244,tr(L"Capture",L"捕捉",L"Снимок"),active==Capture?panel::display:freezeTheme.accent,TA_CENTER);
        keyLight(dc,Motion::Capture,140,220,96,48,8,freezeTheme);
        const bool source=ctl->getParamNormalized(Source)>=.5;
        roundBox(dc,140,276,96,48,8,raised,raisedLine);
        roundBox(dc,142+dc.motion.approach(Motion::Source,source?46.f:0.f,140),278,46,44,6,freezeTheme.deep,freezeTheme.accent);
        text(dc,type.normal,165,300,tr(L"Live",L"实时",L"Вход"),source?textMid:freezeTheme.soft,TA_CENTER);
        text(dc,type.normal,211,300,tr(L"Snap",L"快照",L"Сним."),source?freezeTheme.soft:textMid,TA_CENTER);
    }
    void drawHeader(Canvas& dc) {
        panel::plate(dc,type,tr(L"Freeze FX",L"冻结效果",L"Заморозка"),freezeTheme);
        button(dc,type,672,8,44,24,tr(L"EN",L"中文",L"RU"),textMid,panel::panel,raisedLine);
        button(dc,type,722,8,28,24,L"",freezeTheme.accent,panel::panel,raisedLine);
        keyLight(dc,Motion::Power,722,8,28,24,6,freezeTheme);
        powerIcon(dc,736,20,ctl->getParamNormalized(Bypass)>=.5?textLo:freezeTheme.accent);
        button(dc,type,756,8,28,24,L"",textHi,panel::panel,raisedLine);
        ellipsisIcon(dc,770,20,textMid);
    }
    void drawWindow(Canvas& dc) {
        const wchar_t* window=windowName();
        text(dc,type.small,604,64,window,freezeTheme.accent);
        text(dc,type.normal,610+dc.measure(type.small,window),63,L"›",textLo);
        text(dc,type.readout,772,64,syncIndex()?syncNames[syncIndex()]:valueText(Density).c_str(),textMid,TA_RIGHT);
        windowCurve(dc,604,148,168,60,windowIndex(),freezeTheme);
        wchar_t length[48]{}; swprintf_s(length,L"%.0f ms",plainValue(*ctl,Size));
        text(dc,type.readout,688,160,length,textHi,TA_CENTER);
        timing(dc,type,syncIndex()?display.frame[662]:plainValue(*ctl,Density),
               plainValue(*ctl,TimeJitter)/100.,plainValue(*ctl,Seed));
    }
    void drawScreen(Canvas& dc) {
        insetWell(dc,16,48,768,152,10,panel::display);
        const bool snapshot=ctl->getParamNormalized(Source)>=.5;
        const wchar_t* source=snapshot?tr(L"Snapshot",L"快照",L"Снимок"):tr(L"Live input",L"实时输入",L"Вход");
        int x=28;
        const int sourceWidth=textWidth(dc,type.small,source)+16;
        chip(dc,type,x,54,sourceWidth,source,false,freezeTheme,textHi); x+=sourceWidth+6;
        if(ctl->getParamNormalized(Freeze)>=.5) {
            const wchar_t* frozen=tr(L"Frozen",L"已冻结",L"Заморожено");
            const int frozenWidth=textWidth(dc,type.small,frozen)+16;
            chip(dc,type,x,54,frozenWidth,frozen,true,freezeTheme); x+=frozenWidth+6;
        }
        wchar_t duration[64]{};
        const double seconds=snapshot ? display.seconds : 8.;
        swprintf_s(duration, snapshot?L"%.1f s":tr(L"%.1f s buffer",L"%.1f 秒缓冲",L"Буфер %.1f с"),seconds);
        text(dc,type.small,x+2,64,duration,textLo);
        viewTabs(dc,type,ctl->displayMode,ctl->language);
        plotGrid(dc);
        dc.pushClip({28,78,588,190});
        if(ctl->displayMode==2) {
            spectrum.draw(dc,type,display,freezeTheme);
        } else if (snapshot && display.seconds<=0) {
            text(dc,type.normal,308,134,tr(L"Capture audio to play a snapshot",L"捕捉音频后即可播放快照",L"Сначала сделайте снимок входного сигнала"),textMid,TA_CENTER);
        } else {
            const bool frozen=ctl->getParamNormalized(Freeze)>=.5;
            const auto ink=lerp(freezeTheme.accent,panel::display,frozen?.35:.60);
            for (int i=0;i<560;++i)
                waveformColumn(dc,i,snapshot?display.snapshotPeaks[i]:display.frame[16+i*192/560],ink,freezeTheme);
            const double head=std::clamp(double(display.frame[4]),0.,1.);
            const double fraction=std::clamp(double(display.frame[5]),0.,1.);
            if (ctl->displayMode==0 && (snapshot || fraction>0)) {
                const double amount=snapshot?1.:fraction;
                const double position=(snapshot?1.:head)-ctl->getParamNormalized(Position)*amount;
                cursorBand(dc,snapshot?std::min(position,.998):position-std::floor(position),
                    ctl->getParamNormalized(PosJitter)*amount,freezeTheme,true);
                const float start=snapshot && fraction>=1?float(head):0.f;
                if (snapshot==(display.frame[11]>.5f))
                    drawGrains(dc,display,freezeTheme,[&](float) { return 134-plainValue(*ctl,Pitch)*1.75; },
                               start,snapshot?float(fraction):1.f);
            }
            if (!snapshot) fill(dc,28+float(head)*560,80,1,108,frozen?textLo:textHi);
        }
        dc.popClip();
        fill(dc,596,60,1,128,line);
        drawWindow(dc);
    }
    void drawCard(Canvas& dc,int mouseX,int mouseY) {
        hardwareCard(dc,16,208,768,232,10);
        drawActions(dc);
        fill(dc,248,220,1,104,panelLine);
        for(int i=0;i<5;++i) {
            const int cx=308+104*i;
            const bool hovered=inside(mouseX,mouseY,cx-52,212,104,122);
            drawKnobCell(dc,primary[i],cx,true,hovered);
        }
        fill(dc,28,340,744,1,panelLine);
        for(int i=0;i<9;++i) {
            const float cx=lowerCenter(i,9); const int id=secondary[i];
            const bool hovered=lowerIndex(mouseX,mouseY,9)==i;
            if(id>=0) drawKnobCell(dc,id,cx,false,hovered);
            else {
                const bool on=ctl->getParamNormalized(Reverse)>=.5;
                text(dc,type.small,cx,354,tr(L"Direction",L"方向",L"Направл."),hovered?textHi:textMid,TA_CENTER);
                direction(dc,type,cx,on,ctl->language,freezeTheme);
            }
        }
    }
    Settings settings() const {
        return {ctl->language,ctl->displayMode,syncIndex(),cpuIndex(),scaleIndex(),discreteValue(*ctl,KeyRoot),true};
    }
    void paint(Surface target,int width,int height) override {
        if (!canvas.begin(target,width,height)) return;
        auto& dc=canvas;
        dc.motion.begin(mouseX,mouseY,ctl->overlay!=0);
        drawHeader(dc);
        drawScreen(dc);
        drawCard(dc,dc.motion.mouseX,dc.motion.mouseY);
        keyLight(dc,Motion::Settings,756,8,28,24,6,freezeTheme);
        keyLight(dc,Motion::Language,672,8,44,24,6,freezeTheme);
        const auto options=settings();
        const auto hint=active>=0 && active!=Capture ?
            parameterHelp(label(active),valueText(active),ctl->language,true) : help;
        footerLeft=footer(dc,type,options,freezeTheme,int(display.frame[1]),hint,meter);
        if (ctl->getParamNormalized(Bypass)>=.5) {
            dim(dc,41,.66f);
            roundBox(dc,300,112,200,30,6,panel::panel,raisedLine);
            text(dc,type.small,400,127,tr(L"Bypassed — audio passes through",L"已旁路 — 音频直通",L"Обход включён, сигнал проходит без обработки"),textMid,TA_CENTER);
        }
        drawSheet(dc,type,options,ctl->overlay,licenseSheet,freezeTheme,tr(L"Freeze FX",L"冻结效果",L"Заморозка"));
        canvas.end();
    }
    int parameterAt(int x,int y) const {
        if (ctl->overlay || ctl->getParamNormalized(Bypass)>=.5) return -1;
        if (y>=212 && y<334 && x>=256 && x<776 && syncIndex()>0 &&
            primary[(x-256)/104]==Density) return -1;
        if(y>=212&&y<334&&x>=256&&x<776) return primary[std::clamp((x-256)/104,0,4)];
        const int index=lowerIndex(x,y,9);
        return index<0?-1:secondary[index];
    }
    void setHelp(int x,int y) {
        help.clear();
        if (meter.hit(x,y)) {
            help=tr(L"L / R output · peak dBFS · click to clear",L"左右声道输出 · 峰值 dBFS · 单击清除",L"Пики L / R в дБFS · нажмите для сброса");
            return;
        }
        const int id=parameterAt(x,y);
        if(id>=0) {
            help=parameterHelp(label(id),valueText(id),ctl->language,false);
        } else if(inside(x,y,600,54,180,142)) help=tr(L"Grain window — click to cycle",L"颗粒窗函数 — 点击切换",L"Нажмите, чтобы сменить форму окна гранулы");
        else if(inside(x,y,28,78,560,112) && ctl->displayMode==0 && ctl->getParamNormalized(Source)>=.5)
            help=tr(L"Drag the snapshot to set Lookback",L"在快照上拖动以调整回看位置",L"Перетащите снимок, чтобы выбрать глубину чтения");
        else if(inside(x,y,438,54,150,20)) help=tr(L"Display view",L"显示视图",L"Режим экрана");
        else if(inside(x,y,footerLeft,450,728-footerLeft,20)) help=tr(L"Sync, quantize and CPU controls open Settings",L"节拍同步、音高量化与性能设置",L"Синхронизация, квантование и режим ЦП");
        else if(inside(x,y,28,220,104,104)) help=tr(L"Freeze — stop writing to the buffer",L"冻结 — 停止写入缓冲",L"Остановить запись в буфер");
        else if(inside(x,y,140,220,96,48)) help=tr(L"Capture a snapshot (momentary)",L"捕捉快照（瞬时）",L"Сделать снимок буфера");
        else if(inside(x,y,140,276,96,48)) help=tr(L"Choose live input or captured snapshot",L"选择实时输入或快照",L"Выбрать входной сигнал или снимок");
        else if(inside(x,y,756,8,28,24)) help=tr(L"Settings",L"设置",L"Настройки");
        else if(inside(x,y,722,8,28,24)) help=tr(L"Bypass",L"旁路",L"Обход");
        else if(inside(x,y,672,8,44,24)) help=tr(L"Language",L"语言",L"Язык");
    }
    void commitEntry(int entryParam,const std::wstring& value) override {
        const auto& spec=controls[entryParam];
        const auto unit=entryParam==Pan?Unit::Pan:entryParam==Feedback?Unit::Feedback:Unit::Plain;
        double parsed{};
        if (parseEntry(value,unit,spec.low,spec.high,parsed)) {
            if (entryParam==Pitch || entryParam==PitchJitter || entryParam==Seed) parsed=std::round(parsed);
            click(entryParam,parsed);
        }
    }
    void settingsClick(int x,int y) {
        int i{};
        switch(settings().hit(x,y,i)) {
        case Settings::View: ctl->displayMode=i; break;
        case Settings::Sync: click(Sync,i); break;
        case Settings::Cpu: click(Quality,i); break;
        case Settings::Scale: click(Scale,i); break;
        case Settings::Root: click(KeyRoot,i); break;
        case Settings::Language: ctl->language=i; break;
        case Settings::Reset:
            for (int id=0;id<Count;++id) click(id,controls[id].initial);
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
        if(ctl->overlay==1) { help.clear(); settingsClick(x,y); return; }
        if(ctl->overlay==3) { licenseSheet.click(x,y,ctl->language,ctl->overlay); redraw(); return; }
        if(ctl->overlay==2) { ctl->overlay=0; return; }
        if(meter.hit(x,y)) { meter.reset(); return; }
        if(inside(x,y,672,8,44,24)) { ctl->language=(ctl->language+1)%3; return; }
        if(inside(x,y,722,8,28,24)) { click(Bypass,ctl->getParamNormalized(Bypass)>=.5?0:1); return; }
        if(inside(x,y,756,8,28,24)) { ctl->overlay=1; return; }
        if(ctl->getParamNormalized(Bypass)>=.5) return;
        if (inside(x,y,28,78,560,112) && ctl->displayMode==0 &&
            ctl->getParamNormalized(Source)>=.5 && display.seconds>0) {
            begin(Position); scrubbing=true;
            editNormalized(Position,1-(x-28)/559.);
            capturePointer();
            return;
        }
        if(inside(x,y,438,54,150,20)) { ctl->displayMode=std::clamp((x-438)/50,0,2); return; }
        if(inside(x,y,600,54,180,142)) { setDiscrete(Window,(windowIndex()+1)%3,2); return; }
        if(inside(x,y,28,220,104,104)) { click(Freeze,ctl->getParamNormalized(Freeze)>=.5?0:1); return; }
        if(inside(x,y,140,220,96,48)) {
            click(Source,1);
            begin(Capture);
            captureStarted=ticks();
            editNormalized(Capture,1);
            capturePointer();
            return;
        }
        if(inside(x,y,140,276,48,48)) { click(Source,0); return; }
        if(inside(x,y,188,276,48,48)) { click(Source,1); return; }
        if(inside(x,y,footerLeft,450,728-footerLeft,20)) { ctl->overlay=1; return; }
        if(lowerIndex(x,y,9)==7) { click(Reverse,ctl->getParamNormalized(Reverse)>=.5?0:1); return; }
        int id=parameterAt(x,y);
        if(id>=0) {
            const bool big=y<334; const int cx=big?308+std::clamp((x-256)/104,0,4)*104:lowerCenter(lowerIndex(x,y,9),9);
            const int vy=big?318:422;
            if(option) { openNumeric(id,cx,vy,editString(valueText(id))); return; }
            begin(id); initialY=y; capturePointer(); return;
        }
    }
    void resetAt(int x,int y) override { const int id=parameterAt(x,y); if(id>=0) click(id,controls[id].initial); }
    void refresh() override {
        if(ctl->overlay==3&&licenseSheet.refresh())redraw();
        if (releasePending) releaseGesture();
        auto next=ctl->latestDisplay();
        bool changed=meter.update(next) || next.frame!=display.frame || next.audio!=display.audio ||
            next.seconds!=display.seconds || next.snapshotPeaks!=display.snapshotPeaks;
        display=next;
        for (int id=0;id<Count;++id) {
            const double v=ctl->getParamNormalized(id);
            if (v!=last[id]) { last[id]=v; changed=true; }
        }
        if (changed) redraw();
    }
    bool escape() override {
        if (!ctl->overlay) return false;
        ctl->overlay=0;
        return true;
    }
    void rightClick(int,int) override {
        ctl->overlay=1;
    }
    void leavePointer() override {
        mouseX=mouseY=-100;
        help.clear();
    }
    void movePointer(int x,int y,bool shift) override {
        mouseX=x; mouseY=y;
        if (!ctl->overlay && active<0) setHelp(x,y);
        if(scrubbing) editNormalized(Position,1-(x-28)/559.);
        else if(active>=0 && active!=Capture) {
            const double factor=shift?0.2:1.;
            initialValue=std::clamp(initialValue+(initialY-y)/200.*factor,0.,1.);
            initialY=y;
            editNormalized(active,initialValue);
        }
    }
    void releasePointer(int x,int y) override {
        releaseGesture();
        if(x>=0 && y>=0 && !ctl->overlay) setHelp(x,y);
    }
    void wheel(int wx,int wy,double steps,bool shift) override {
        const int id=parameterAt(wx,wy);
        if(id>=0&&!controls[id].toggle) {
            const double step=(id==Seed||id==Pitch||id==PitchJitter)?1.:(controls[id].high-controls[id].low)/100.;
            const double precision=shift&&id!=Seed&&id!=Pitch&&id!=PitchJitter?.1:1.;
            click(id,plainValue(*ctl,id)+steps*step*precision);
            setHelp(wx,wy);
        }
    }
public:
    explicit FreezeView(FreezeController& controller):EditorView(controller.logicalEditorWidth,L"Pulvis Freeze FX"),ctl(&controller) {}
    ~FreezeView() override { removedFromParent(); }
};
}
IPlugView* createFreezeView(FreezeController& controller) { return new FreezeView(controller); }
}
