#pragma once
#include "panel.hpp"
#include "licensing/sheet.hpp"
#include <cerrno>

namespace pulvis::panel {
inline constexpr const wchar_t* windowRu[]={L"Ханна",L"Треуг.",L"Блэкмана"};
inline constexpr const wchar_t* syncNames[]={L"Free",L"1/1",L"1/2",L"1/4",L"1/8",L"1/8T",L"1/16",L"1/16T",L"1/32"};
inline constexpr const wchar_t* scaleNames[]={L"Free",L"Oct",L"Oct+5",L"Maj P",L"Min P",L"Major",L"Minor",L"Dorian"};
inline constexpr const wchar_t* scaleZh[]={L"自由",L"八度",L"八度+五度",L"大五声",L"小五声",L"大调",L"小调",L"多利亚"};
inline constexpr const wchar_t* cpuNames[]={L"Auto",L"Eco",L"Bal",L"HQ"};
inline constexpr const wchar_t* cpuZh[]={L"自动",L"省电",L"均衡",L"高质量"};
inline constexpr const wchar_t* keyNames[]={L"C",L"C#",L"D",L"D#",L"E",L"F",L"F#",L"G",L"G#",L"A",L"A#",L"B"};
inline constexpr const wchar_t* languages[]={L"English",L"简体中文",L"Русский"};
inline constexpr const wchar_t* scaleRu[]={L"Выкл.",L"Окт.",L"Окт.+5",L"Маж.П",L"Мин.П",L"Мажор",L"Минор",L"Дор."};
inline constexpr const wchar_t* cpuRu[]={L"Авто",L"Эко",L"Норм.",L"HQ"};
inline constexpr const wchar_t* syncRu[]={L"Выкл.",L"1/1",L"1/2",L"1/4",L"1/8",L"1/8T",L"1/16",L"1/16T",L"1/32"};
inline constexpr const wchar_t* syncZh[]={L"自由",L"1/1",L"1/2",L"1/4",L"1/8",L"1/8T",L"1/16",L"1/16T",L"1/32"};
inline const wchar_t* const* scaleLabels(int language) {
    return language==2 ? scaleRu : language==1 ? scaleZh : scaleNames;
}
struct Settings {
    enum Choice { View, Sync, Cpu, Scale, Root, Language, Reset, About, License, Close, None };
    struct Group {
        Choice choice;
        int x,y,columns,count;
        const wchar_t* name;
        const wchar_t* const* labels;
        int selected;
        bool disabled=false;
        float edge(int i) const { return x+(i%columns)*220.f/columns; }
        int top(int i) const { return y+i/columns*26; }
        float width(int) const { return 220.f/columns-4; }
    };
    int language;
    bool relative;
    std::array<Group,6> groups;
    Settings(int lang,int view,int sync,int cpu,int scale,int root,bool relativeOnly=false):
        language(lang),relative(relativeOnly),groups{{
        {View,312,98,3,3,localized(lang,L"View",L"视图",L"Экран"),viewLabels(lang),view},
        {Sync,312,152,5,9,localized(lang,L"Tempo sync",L"节拍同步",L"Синхронизация"),lang==2?syncRu:lang==1?syncZh:syncNames,sync},
        {Cpu,312,232,4,4,localized(lang,L"CPU mode",L"性能模式",L"Режим ЦП"),lang==2?cpuRu:lang==1?cpuZh:cpuNames,cpu},
        {Scale,544,98,4,8,localized(lang,L"Pitch quantize",L"音高量化",L"Квантование высоты"),scaleLabels(lang),scale},
        {Root,544,178,6,12,relativeOnly?localized(lang,L"Relative intervals only",L"仅相对音程",L"Только интервалы"):
            localized(lang,L"Key root",L"主音",L"Тоника"),keyNames,root,relativeOnly || scale==0},
        {Language,544,258,3,3,localized(lang,L"Language",L"语言",L"Язык"),languages,lang}
    }} {}
    void draw(Canvas& dc,const Type& type,Theme theme) const {
        dc->FillRoundedRectangle({{295,47,777,342},11,11},dc.ink(black,.65f));
        roundBox(dc,296,44,480,294,10,RGB(32,33,37),raisedLine);
        text(dc,Face::bold13,312,66,localized(language,L"Settings",L"设置",L"Настройки"),textHi);
        button(dc,type,544,52,182,26,localized(language,L"License Manager",L"授权管理",L"Лицензии"),textHi,theme.deep,theme.accent);
        text(dc,Face::regular16,758,65,L"×",textMid,TA_CENTER);
        for (const auto& g:groups) {
            text(dc,type.small,g.x,g.y-12,g.name,textLo);
            for (int i=0;i<g.count;++i) {
                const float x=g.edge(i),y=g.top(i),w=g.width(i);
                const bool on=i==g.selected && !g.disabled;
                roundBox(dc,x,y,w,22,5,on?theme.deep:raised,on?theme.accent:raisedLine);
                text(dc,type.small,x+w*.5f,y+11,g.labels[i],g.disabled?textLo:on?theme.soft:textMid,TA_CENTER);
            }
        }
        fill(dc,312,298,448,1,line);
        text(dc,type.normal,312,318,localized(language,L"Reset all parameters",L"全部参数复位",L"Сбросить все параметры"),textHi);
        text(dc,type.normal,544,318,localized(language,L"About Pulvis…",L"关于 Pulvis…",L"О Pulvis…"),textHi);
    }
    Choice hit(int x,int y,int& index) const {
        if (x<296 || x>=776 || y<44 || y>=338 || (x>=744 && y<80)) return Close;
        for (const auto& g:groups) {
            if (g.disabled) continue;
            for (int i=0;i<g.count;++i) {
                if (x>=g.edge(i) && x<g.edge(i)+g.width(i) && y>=g.top(i) && y<g.top(i)+22) {
                    index=i;
                    return g.choice;
                }
            }
        }
        if(x>=544 && x<726 && y>=52 && y<78) return License;
        if (y>=304 && y<332) {
            if (x>=312 && x<528) return Reset;
            if (x>=544 && x<760) return About;
        }
        return None;
    }
};
inline void about(Canvas& dc,const Type& type,Theme theme,const wchar_t* name,int language) {
    fill(dc,0,0,800,480,RGB(16,17,19),.78f);
    roundBox(dc,220,130,360,220,12,RGB(32,33,37),raisedLine);
    dot(dc,258,176,5,theme.accent); dot(dc,272,183,4,textMid); dot(dc,260,192,3,textLo);
    text(dc,Face::wordmark,286,182,L"pulvis",textHi);
    text(dc,type.normal,244,222,(std::wstring(name)+L" · 1.0").c_str(),textMid);
    text(dc,type.help,244,246,localized(language,L"Granular engine ported from Pulvis Pro",L"颗粒引擎移植自 Pulvis Pro",L"Гранулярный движок из Pulvis Pro"),textLo);
    text(dc,type.help,244,267,L"Csound © contributors · licenses/Csound-LGPL.txt",textLo);
    text(dc,type.help,244,288,L"© 2026 Zhang Shengwei · PSAL-1.0",textMid);
    text(dc,type.help,244,311,L"Steinberg VST3 SDK · SOURCES.md",textLo);
    button(dc,type,492,306,72,28,localized(language,L"Close",L"关闭",L"Закрыть"),textHi,raised,raisedLine);
}
inline void drawSheet(Canvas& dc,const Type& type,const Settings& options,int overlay,const LicenseSheet& licenseSheet,Theme theme,const wchar_t* name) {
    auto& motion=dc.motion;
    if (overlay) motion.sheet=overlay;
    const float alpha=motion.approach(Motion::Overlay,overlay?1.f:0.f,160);
    if (!motion.sheet || alpha<=0) return;
    const bool layer=dc.beginSheet(alpha);
    if (motion.sheet==1) {
        dc.pushOffset(-7*(1-alpha));
        options.draw(dc,type,theme);
        dc.popOffset();
    } else if(motion.sheet==3) licenseSheet.draw(dc,type,theme,options.language);
    else about(dc,type,theme,name,options.language);
    if (layer) dc.endSheet();
}

class OutputMeter {
    static constexpr float floorDb=-60;
    std::array<float,2> level{floorDb,floorDb},hold{floorDb,floorDb};
    std::array<std::uint64_t,2> until{};
    std::uint64_t last{};
    int left{};
    bool clipped{};
    static float scaled(float db) {
        return std::clamp((db-floorDb)/-floorDb,0.f,1.f);
    }
public:
    bool hit(int x,int y) const { return left>0 && x>=left && x<left+156 && y>=448 && y<472; }
    void reset() {
        hold.fill(floorDb);
        until.fill(0);
        clipped=false;
    }
    bool update(const DisplayFrame& frame) {
        const auto now=ticks();
        const float delta=std::min(1.f,(now-last)*.001f);
        const auto oldLevel=level,oldHold=hold;
        for(int i=0;i<2;++i) {
            const float p=frame.peaks[i];
            const float db=p>.001f && std::isfinite(p)?20*std::log10(p):floorDb;
            level[i]=std::max(db,level[i]-delta*32);
            if (db>=hold[i]) {
                hold[i]=db;
                until[i]=now+1200;
            } else if (now>until[i]) hold[i]=std::max(level[i],hold[i]-delta*18);
            if (p>=1.f) clipped=true;
        }
        last=now;
        return oldLevel!=level || oldHold!=hold;
    }
    int draw(Canvas& dc,Theme theme,int right) {
        left=right-156;
        roundBox(dc,left,451,100,18,4,display,panelLine);
        for (int c=0;c<2;++c) {
            const int y=455+c*6;
            for (int i=0;i<23;++i) {
                const auto tint=i>=22?RGB(235,174,103):i>=19?theme.soft:theme.accent;
                fill(dc,left+5+i*4,y,3,4,(i<scaled(level[c])*23)?tint:track);
            }
            if (hold[c]>floorDb) fill(dc,left+5+int(scaled(hold[c])*90),y,1.5f,4,
                                       hold[c]>=0?alert:white);
        }
        const float peak=std::max(hold[0],hold[1]);
        wchar_t readout[24]{};
        if (clipped) swprintf_s(readout,L"CLIP");
        else if (peak<=floorDb) swprintf_s(readout,L"−∞");
        else swprintf_s(readout,L"%.1f",peak);
        text(dc,Face::readout,right-5,460,readout,clipped?alert:peak<=floorDb?textLo:textMid,TA_RIGHT);
        return left;
    }
};

inline std::wstring parameterHelp(const wchar_t* name,const std::wstring& value,int language,bool dragging) {
    std::wstring result=name;
    result+=L"  ";
    result+=value;
    if (dragging) return result+localized(language,L"   ·   Shift for fine adjustment",L"   ·   Shift 精调",L" · Shift точнее");
    return result+localized(language,L"   ·   Shift fine   Alt type   2× reset",L"   ·   Shift 精调   Alt 输入   双击复位",L" · Shift точно   Alt ввод   2× сброс");
}
inline int footer(Canvas& dc,const Type& type,const Settings& settings,Theme theme,int grains,const std::wstring& help,OutputMeter& meter) {
    const int lang=settings.language;
    const auto& groups=settings.groups;
    const int scale=groups[Settings::Scale].selected, cpu=groups[Settings::Cpu].selected;
    const int cap=cpu==1?16:cpu==2?48:64;
    const auto count=std::to_wstring(std::clamp(grains,0,64))+L" / "+std::to_wstring(cap);
    text(dc,type.readout,776,460,count.c_str(),textMid,TA_RIGHT);
    int x=776-textWidth(dc,type.readout,count.c_str())-12;
    auto put=[&](const std::wstring& label) {
        const int width=textWidth(dc,type.small,label.c_str())+16;
        x-=width;
        chip(dc,type,x,450,width,label.c_str(),false,theme);
        x-=6;
    };
    put(std::wstring(L"CPU ")+groups[Settings::Cpu].labels[cpu]);
    std::wstring key=settings.relative ? localized(lang,L"Pitch ",L"量化 ",L"Тон ") : localized(lang,L"Key ",L"调性 ",L"Лад ");
    if(!groups[Settings::Root].disabled) key+=std::wstring(keyNames[groups[Settings::Root].selected])+L" ";
    put(key+groups[Settings::Scale].labels[scale]);
    put(std::wstring(localized(lang,L"Sync ",L"同步 ",L"Синхр. "))+groups[Settings::Sync].labels[groups[Settings::Sync].selected]);
    const int meterX=meter.draw(dc,theme,x-5);
    fitText(dc,type.help,24,460,meterX-32,help.empty()?localized(lang,L"Hover a control for details",L"把鼠标停在控件上查看说明",L"Наведите курсор для подсказки"):help,
            help.empty()?textLo:textMid);
    return x+6;
}
inline std::wstring editString(std::wstring label) {
    const auto first=label.find_first_not_of(L"#±");
    if (first!=std::wstring::npos) label.erase(0,first);
    std::replace(label.begin(),label.end(),L'−',L'-');
    const auto suffix=label.find_first_of(L"% /");
    if (suffix!=std::wstring::npos) label.resize(suffix);
    return label;
}
enum class Unit { Plain, Pan, Percent, Feedback };
inline bool parseEntry(std::wstring input,Unit unit,double low,double high,double& result) {
    const auto first=input.find_first_not_of(L" \t");
    if (first==std::wstring::npos) return false;
    input=input.substr(first,input.find_last_not_of(L" \t")-first+1);
    std::replace(input.begin(),input.end(),L'−',L'-');
    const auto prefix=std::towupper(input.front());
    if (unit==Unit::Pan && prefix==L'C' && input.size()==1) {
        result=(low+high)*.5;
        return true;
    }
    const bool side=unit==Unit::Pan && (prefix==L'L' || prefix==L'R');
    const auto* start=input.c_str()+(side?1:0);
    wchar_t* end{};
    errno=0;
    double value=std::wcstod(start,&end);
    if (start==end || !std::isfinite(value) || errno==ERANGE) return false;
    if (*end==L'%' && unit!=Unit::Plain) ++end;
    if (*end) return false;
    if (side) value=(high+low)*.5+(prefix==L'L'?-1:1)*std::abs(value)*(high-low)/100.;
    if (unit==Unit::Percent) value=low+(high-low)*value/100.;
    if (unit==Unit::Feedback) value/=100.;
    result=std::clamp(value,low,high);
    return true;
}
}
