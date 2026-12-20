#pragma once
// Platform drawing primitives used by the shared 800 x 480 editor.
// Keep AppKit and its global types out of the C++ plug-in translation units.
struct CGContext;
namespace pulvis::panel {
using COLORREF=std::uint32_t;
using BYTE=std::uint8_t;
using UINT=unsigned;
constexpr UINT TA_LEFT=0,TA_RIGHT=2,TA_CENTER=6;
constexpr COLORREF RGB(unsigned r,unsigned g,unsigned b) { return r|(g<<8)|(b<<16); }
constexpr BYTE GetRValue(COLORREF c) { return BYTE(c); }
constexpr BYTE GetGValue(COLORREF c) { return BYTE(c>>8); }
constexpr BYTE GetBValue(COLORREF c) { return BYTE(c>>16); }
template<size_t N,typename... Args>
inline int swprintf_s(wchar_t (&value)[N],const wchar_t* format,Args... args) {
    return std::swprintf(value,N,format,args...);
}
struct Point { float x,y; };
struct Bounds { float left,top,right,bottom; };
struct RoundedBox { Bounds rect; float rx,ry; };
struct Oval { Point center; float rx,ry; };
struct Paint {
    COLORREF color;
    float alpha;
    float y{},height{};
    COLORREF top{},bottom{};
};
class Canvas {
    CGContext* context{};
    void paintPath(Paint,float width=0,int style=0);
public:
    Motion motion;
    bool begin(void* target,int width,int height);
    void end();
    void pushClip(Bounds);
    void popClip();
    bool beginSheet(float opacity);
    void endSheet();
    void pushOffset(float y);
    void popOffset();
    Canvas* operator->() { return this; }
    Paint ink(COLORREF color,float alpha=1) { return {color,alpha}; }
    Paint finish(float y,float height,COLORREF top,COLORREF middle,COLORREF bottom) {
        return {middle,1,y,height,top,bottom};
    }
    int cap(bool dashed=false) const { return dashed?2:1; }
    int dashes() const { return 3; }
    void FillRectangle(Bounds,Paint);
    void FillRoundedRectangle(RoundedBox,Paint);
    void DrawRoundedRectangle(RoundedBox,Paint,float width,int style=0);
    void FillEllipse(Oval,Paint);
    void DrawEllipse(Oval,Paint,float width);
    void DrawLine(Point,Point,Paint,float width,int style=0);
    void path(const Point*,int count,Paint,float width,int style);
    float measure(Face,const wchar_t*);
    void drawText(Face,float x,float y,const wchar_t*,COLORREF,UINT align);
};
inline void polyline(Canvas& dc,const Point* points,int count,COLORREF c,float width,bool dashed=false) {
    dc.path(points,count,dc.ink(c),width,dc.cap(dashed));
}
inline void polygon(Canvas& dc,const Point* points,int count,COLORREF c,float alpha=1.f) {
    dc.path(points,count,dc.ink(c,alpha),0,0);
}
}
