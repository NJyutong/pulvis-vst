#pragma once
#include "canvas.hpp"
#include "display.hpp"
#include <complex>
#include <cwctype>
#include "pluginterfaces/gui/iplugview.h"

namespace pulvis::panel {
inline const wchar_t* localized(int language,const wchar_t* en,const wchar_t* zh,const wchar_t* ru) {
    return language==2 ? ru : language==1 ? zh : en;
}
inline const wchar_t* const* viewLabels(int language) {
    static constexpr const wchar_t* labels[][3]={{L"Field",L"Wave",L"FFT"},{L"粒子",L"波形",L"FFT"},{L"Поле",L"Волна",L"FFT"}};
    return labels[language];
}
struct Theme { COLORREF accent, deep, soft; };
inline constexpr Theme freezeTheme{RGB(127,167,217),RGB(47,69,96),RGB(185,207,234)};
inline constexpr Theme oscTheme{RGB(103,184,154),RGB(42,76,64),RGB(169,216,197)};
inline constexpr Theme sampleTheme{RGB(210,180,90),RGB(84,72,42),RGB(231,215,162)};
inline constexpr COLORREF base=RGB(28,29,32), header=RGB(24,25,28), line=RGB(44,46,51),
    display=RGB(20,21,24), grid=RGB(29,31,35), axis=RGB(38,40,45), panel=RGB(34,35,39),
    panelLine=RGB(48,50,55), raised=RGB(42,44,48), raisedLine=RGB(58,60,66), track=RGB(52,54,59),
    body=RGB(44,46,51), bodyEdge=RGB(67,69,75), textHi=RGB(230,230,227), textMid=RGB(154,155,160),
    textLo=RGB(100,102,108), alert=RGB(229,96,90), white=RGB(250,250,248), black=RGB(12,13,15);

namespace metric {
inline constexpr int width=800,height=480,headerH=40,displayX=16,displayY=48,displayW=768,displayH=152,
    plotX=28,plotY=78,plotW=560,plotH=112,lensX=604,lensW=168,cardX=16,cardY=208,cardW=768,cardH=232,
    footerY=450,margin=16,minWidth=680,maxWidth=1400;
}

inline COLORREF lerp(COLORREF a,COLORREF b,double t) {
    return RGB(BYTE(std::lround(GetRValue(a)*(1-t)+GetRValue(b)*t)),
               BYTE(std::lround(GetGValue(a)*(1-t)+GetGValue(b)*t)),
               BYTE(std::lround(GetBValue(a)*(1-t)+GetBValue(b)*t)));
}
inline void roundBox(Canvas& dc,float x,float y,float w,float h,float r,COLORREF bg,COLORREF border=panelLine,float width=1) {
    const RoundedBox box{{x,y,x+w,y+h},r,r};
    const bool lit=bg==freezeTheme.deep || bg==oscTheme.deep || bg==sampleTheme.deep;
    const bool key=bg==raised || lit || (bg==panel && h<=50);
    if (key) {
        const RoundedBox shadow{{x,y+1.5f,x+w,y+h+1.5f},r,r};
        dc->FillRoundedRectangle(shadow,dc.ink(black,.48f));
        dc->FillRoundedRectangle(box,dc.finish(y,h,lerp(bg,white,lit?.063:.042),bg,lerp(bg,black,.19)));
        dc->DrawRoundedRectangle({{x+1,y+1,x+w-1,y+h-1},r-1,r-1},dc.ink(white,.027f),.8f);
    } else if (bg==panel || bg==display || bg==RGB(32,33,37)) {
        const bool well=bg==display;
        dc->FillRoundedRectangle(box,dc.finish(y,h,well?RGB(15,16,19):lerp(bg,white,.019),
                                 bg,well?RGB(22,23,26):lerp(bg,black,.12)));
    } else dc->FillRoundedRectangle(box,dc.ink(bg));
    if (width>0) dc->DrawRoundedRectangle(box,dc.ink(border),width);
}
inline void keyLight(Canvas& dc,Motion::Key key,int x,int y,int w,int h,float radius,Theme theme) {
    const auto intensity=dc.motion.feedback(key,x,y,w,h);
    if (intensity<=0) return;
    const RoundedBox box{{float(x),float(y),float(x+w),float(y+h)},radius,radius};
    dc->FillRoundedRectangle(box,dc.ink(theme.accent,.068f*intensity));
    dc->DrawRoundedRectangle(box,dc.ink(theme.accent,.46f*intensity),1);
}
inline void roundOutline(Canvas& dc,float x,float y,float w,float h,float r,COLORREF c,float width=1) {
    dc->DrawRoundedRectangle({{x,y,x+w,y+h},r,r},dc.ink(c),width);
}
inline void roundOutlineDashed(Canvas& dc,float x,float y,float w,float h,float r,COLORREF c) {
    dc->DrawRoundedRectangle({{x,y,x+w,y+h},r,r},dc.ink(c),1.f,dc.dashes());
}
inline void dot(Canvas& dc,float x,float y,float radius,COLORREF c,float alpha=1) {
    dc->FillEllipse({{x,y},radius,radius},dc.ink(c,alpha));
}
inline void hardwareCard(Canvas& dc,int x,int y,int w,int h,int radius) {
    roundBox(dc,x,y+2,w,h,radius,RGB(18,19,21),black,0);
    roundBox(dc,x,y,w,h,radius,panel,panelLine);
    fill(dc,x+radius,y+1,w-2*radius,1,white,.035f);
}
inline void insetWell(Canvas& dc,int x,int y,int w,int h,int radius,COLORREF bg) {
    roundBox(dc,x,y+1,w,h,radius,RGB(50,52,57),line,0);
    roundBox(dc,x,y,w,h,radius,bg,line);
    fill(dc,x+radius,y+1,w-2*radius,1,black,.7f);
}
inline void arc(Canvas& dc,float x,float y,float radius,double from,double to,COLORREF c,float width,bool dashed=false) {
    if (to-from<.0002) return;
    constexpr double pi=3.141592653589793;
    const int steps=std::max(2,int(std::ceil((to-from)*72)));
    Point points[73];
    for (int i=0;i<=steps;++i) {
        const double a=pi*(.75+1.5*(from+(to-from)*i/steps));
        points[i]={x+float(std::cos(a))*radius,y+float(std::sin(a))*radius};
    }
    polyline(dc,points,steps+1,c,width,dashed);
}
inline void plate(Canvas& dc,const Type& type,const wchar_t* model,Theme theme) {
    fill(dc,0,0,metric::width,metric::height,base);
    fill(dc,0,0,metric::width,metric::headerH,header);
    fill(dc,0,metric::headerH,metric::width,1,line);
    dot(dc,19,16,3,theme.accent);
    dot(dc,27,20,2.3f,textMid);
    dot(dc,20,25,1.8f,textLo);
    text(dc,type.brand,36,20,L"pulvis",textHi);
    text(dc,Face::regular16,101,21,L"/",textLo);
    text(dc,type.title,113,21,model,textMid);
}
inline void button(Canvas& dc,const Type& type,int x,int y,int w,int h,const wchar_t* label,
                   COLORREF fg= textMid,COLORREF bg=panel,COLORREF border=raisedLine,bool active=false) {
    roundBox(dc,x,y,w,h,6,bg,border,active?2:1);
    text(dc,type.normal,x+w/2,y+h/2,label,fg,TA_CENTER);
}
inline void ellipsisIcon(Canvas& dc,int cx,int cy,COLORREF ink) {
    text(dc,Face::normal,cx,cy,L"⋯",ink,TA_CENTER);
}
inline void plusIcon(Canvas& dc,int cx,int cy,COLORREF ink) {
    roundStroke(dc,float(cx-3),float(cy),float(cx+3),float(cy),ink,1.4f);
    roundStroke(dc,float(cx),float(cy-3),float(cx),float(cy+3),ink,1.4f);
}
inline void powerIcon(Canvas& dc,int cx,int cy,COLORREF ink) {
    constexpr double start=-1.57079632679+.75,end=4.71238898038-.75;
    Point points[33];
    for(int i=0;i<=32;++i) {
        const double a=start+(end-start)*i/32;
        points[i]={float(cx+6*std::cos(a)),float(cy+1+6*std::sin(a))};
    }
    polyline(dc,points,33,ink,1.8f);
    roundStroke(dc,float(cx),float(cy-6),float(cx),float(cy),ink,1.8f);
}
inline void chip(Canvas& dc,const Type& type,int x,int y,int w,const wchar_t* label,
                 bool active=false,Theme theme=freezeTheme,COLORREF foreground=textMid) {
    if(active) roundBox(dc,x,y,w,20,5,theme.deep,theme.accent);
    else roundOutline(dc,x,y,w,20,5,raisedLine);
    text(dc,type.small,x+w/2,y+10,label,active?theme.soft:foreground,TA_CENTER);
}
inline void knob(Canvas& dc,float x,int y,int radius,double value,Theme theme,double origin,
                 float hover=0,bool disabled=false,bool dashed=false) {
    value=std::clamp(value,0.0,1.0);
    const bool big=radius==30;
    const float r=big?24.f:13.f, width=big?3.f:2.5f;
    const float cx=float(x),cy=float(y);
    auto point=[&](double v,float length) {
        const double a=3.141592653589793*(.75+1.5*v);
        return Point{cx+float(std::cos(a))*length,cy+float(std::sin(a))*length};
    };
    arc(dc,cx,cy+.65f,radius,0,1,RGB(62,64,69),width+.65f);
    arc(dc,cx,cy,radius,0,1,RGB(21,22,25),width+1.f);
    arc(dc,cx,cy,radius,0,1,track,width);
    if (origin>0) dc->DrawLine(point(origin,radius+5.f),point(origin,radius+8.f),dc.ink(textLo),1.5f,dc.cap());
    arc(dc,cx,cy,radius,std::min(value,origin),std::max(value,origin),
        disabled?textLo:theme.accent,width,dashed);
    // A soft contact shadow and a narrow bevel give the dial depth while
    // preserving the reference radii, value arc, tick and pointer positions.
    for(int i=3;i>0;--i)
        dot(dc,cx,cy+(big?1.9f:1.2f),r+i*.67f,black,.24f);
    const Oval face{{cx,cy},r,r};
    dc->FillEllipse(face,dc.finish(cy-r,2*r,RGB(61,64,71),body,RGB(34,36,41)));
    dc->DrawEllipse(face,dc.finish(cy-r,2*r,RGB(99,102,111),bodyEdge,RGB(38,40,44)),1.15f);
    arc(dc,cx,cy,r-1.3f,.23,.77,RGB(72,75,82),.75f);
    if (hover>0) {
        dc->DrawEllipse(face,dc.ink(theme.accent,.85f*hover),1.3f);
        dc->FillEllipse(face,dc.ink(theme.accent,.065f*hover));
        const auto tip=point(value,r-3);
        dot(dc,tip.x,tip.y,3.8f,theme.accent,.23f*hover);
    }
    dc->DrawLine(point(value,r*.42f),point(value,r-3),dc.ink(disabled?textLo:textHi),big?2.5f:2.f,dc.cap());
}

inline float lowerCenter(int i,int cells) {
    return 16+(i+.5f)*768/cells;
}
inline int lowerIndex(int x,int y,int cells) {
    if (x<16 || x>=784 || y<344 || y>=436) return -1;
    return (x-16)*cells/768;
}
inline void dim(Canvas& dc,float top,float opacity) {
    fill(dc,0,top,800,480-top,header,opacity);
}
inline void direction(Canvas& dc,const Type& type,float cx,bool reverse,int language,Theme theme) {
    const auto ink=reverse?theme.soft:textMid;
    roundBox(dc,cx-34,377,68,26,6,reverse?theme.deep:raised,reverse?theme.accent:raisedLine);
    text(dc,type.small,cx,390,reverse?localized(language,L"◀ Rev",L"◀ 反向",L"◀ Назад"):
         localized(language,L"▶ Fwd",L"▶ 正向",L"▶ Вперёд"),ink,TA_CENTER);
}
inline double windowValue(int shape,double p) {
    if(shape==1) return 1.-std::abs(2.*p-1.);
    if(shape==2) return .42-.5*std::cos(6.2831853071795864769*p)+.08*std::cos(12.566370614359172954*p);
    return .5-.5*std::cos(6.2831853071795864769*p);
}
inline void windowCurve(Canvas& dc,int x,int baseline,int width,int height,int shape,Theme theme) {
    constexpr int samples=168;
    Point curve[samples+1]{},area[samples+3]{};
    for(int i=0;i<=samples;++i) {
        const double p=double(i)/samples;
        curve[i]={float(x+width*p),float(baseline-height*windowValue(shape,p))};
        area[i+1]=curve[i];
    }
    area[0]={float(x),float(baseline)};
    area[samples+2]={float(x+width),float(baseline)};
    polygon(dc,area,samples+3,lerp(theme.deep,display,.25));
    polyline(dc,curve,samples+1,theme.accent,2);
    fill(dc,x,baseline,width,1,axis);
}

inline void timing(Canvas& dc,const Type& type,double rate,double jitter,double seed) {
    fill(dc,604,186,168,1,track);
    for (int i=0;i<rate && i<200;++i) {
        const double r=std::sin((i+seed)*127.1+311.7)*43758.5453;
        const double t=(i+((r-std::floor(r))*2-1)*jitter*.45)/rate;
        if(t>=0 && t<1) fill(dc,604+float(t*168),177,1,9,textMid);
    }
    text(dc,type.readout,772,194,L"1 s",textLo,TA_RIGHT);
}
inline void waveformColumn(Canvas& dc,int col,float peak,COLORREF ink,Theme th) {
    if (peak<=0) return;
    const float h=46*std::min(peak,1.f);
    fill(dc,28+col,134-h,1,std::max(1.f,2*h),ink);
    if (h>2) {
        fill(dc,28+col,134-h,1,1,th.accent,.49f);
        fill(dc,28+col,134+h-1,1,1,th.accent,.29f);
        fill(dc,28+col,134-h*.44f,1,h*.88f,th.soft,.085f);
    }
}
inline void cursorBand(Canvas& dc,double position,double scatter,Theme th,bool buffer=false) {
    const float x=28+float(std::clamp(position,0.,1.))*560;
    const float half=280*float(scatter);
    fill(dc,x-half,80,half*2,108,buffer?lerp(th.deep,display,.2):th.deep,buffer?.55f:.5f);
    fill(dc,x+(buffer?0.f:-.25f),80,buffer?1.f:1.5f,108,th.soft);
    const Point tip[]={{x-4,80},{x+5,80},{x+.5f,85}};
    polygon(dc,tip,3,th.soft);
}
template<typename Vertical>
void drawGrains(Canvas& dc,const DisplayFrame& data,Theme theme,Vertical yAt,float first=0,float span=1) {
    const int count=std::clamp(int(data.frame[1]),0,64);
    for(int i=0;i<count;++i) {
        float pos=data.frame[208+3*i];
        if (pos<0 || span<=0) continue;
        pos-=first;
        if (pos<0) pos+=1;
        pos/=span;
        const float weight=std::clamp(data.frame[210+3*i],0.f,1.f);
        if (pos<0 || pos>1) continue;
        const float x=28+pos*560, y=std::clamp(float(yAt(pos)),82.f,186.f);
        dot(dc,x,y,2.5f+4*weight,theme.accent,.14f*weight);
        dot(dc,x,y,1.5f+3*weight,theme.accent,.25f+.75f*weight);
    }
}
inline void plotGrid(Canvas& dc) {
    for(int i=1;i<10;++i) fill(dc,28+i*56,78,1,112,grid);
    fill(dc,28,134,560,1,axis);
}
inline void viewTabs(Canvas& dc,const Type& type,int selected,int language) {
    const auto* labels=viewLabels(language);
    roundOutline(dc,438,54,150,20,5,raisedLine);
    const float tab=dc.motion.approach(Motion::ActiveTab,float(selected),150);
    roundBox(dc,440+50*tab,56,46,16,4,raised,raised,0);
    for(int i=0;i<3;++i) {
        const int x=438+i*50;
        const bool hovered=dc.motion.mouseY>=54 && dc.motion.mouseY<74 &&
            dc.motion.mouseX>=x && dc.motion.mouseX<x+50;
        text(dc,type.small,x+25,64,labels[i],i==selected?textHi:hovered?textMid:textLo,TA_CENTER);
    }
}
inline Steinberg::tresult constrain(Steinberg::ViewRect* area,const Steinberg::ViewRect& current) {
    if(!area) return Steinberg::kInvalidArgument;
    const int w=area->getWidth(),h=area->getHeight();
    int width=std::abs(w-current.getWidth())*3>=std::abs(h-current.getHeight())*5?w:h*5/3;
    width=std::clamp(width,metric::minWidth,metric::maxWidth);
    area->right=area->left+width; area->bottom=area->top+width*3/5;
    return Steinberg::kResultTrue;
}
}
