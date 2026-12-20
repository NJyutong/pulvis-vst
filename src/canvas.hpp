#pragma once
#include "motion.hpp"
#include <cwchar>
#include <iterator>
#ifdef _WIN32
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>
#endif
#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <string>
#include <utility>

#ifdef small
#undef small
#endif

namespace pulvis::panel {
enum class Face { brand, title, normal, smallLabel, readout, readoutLarge, help, wordmark, regular16, bold12, bold13, regular14, count };
struct Type {
    static constexpr Face brand=Face::brand, title=Face::title, normal=Face::normal,
        small=Face::smallLabel, readout=Face::readout, readoutLarge=Face::readoutLarge, help=Face::help;
#ifdef _WIN32
    HFONT entryFont{};
    HFONT editFont(int height) {
        if (entryFont) DeleteObject(entryFont);
        entryFont=CreateFontW(-height,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,
                              ANTIALIASED_QUALITY,0,L"Cascadia Mono");
        return entryFont;
    }
    ~Type() { if (entryFont) DeleteObject(entryFont); }
#endif
};
}

#ifdef _WIN32
namespace pulvis::panel {
using RoundedBox=D2D1_ROUNDED_RECT;
using Oval=D2D1_ELLIPSE;
using Microsoft::WRL::ComPtr;
using Point = D2D1_POINT_2F;

inline D2D1_COLOR_F color(COLORREF c, float alpha=1.f) {
    return D2D1::ColorF(GetRValue(c)/255.f,GetGValue(c)/255.f,GetBValue(c)/255.f,alpha);
}

// One CPU-backed render target per editor. Host paint and print DCs share the
// same logical transform, so glyphs, paths and mouse coordinates scale together.
class Canvas {
    ComPtr<ID2D1Factory> factory;
    ComPtr<IDWriteFactory> fonts;
    ComPtr<ID2D1DCRenderTarget> target;
    ComPtr<ID2D1Layer> sheetLayer;
    ComPtr<ID2D1SolidColorBrush> solid;
    std::map<std::array<COLORREF,3>,ComPtr<ID2D1LinearGradientBrush>> finishes;
    ComPtr<ID2D1StrokeStyle> rounded;
    ComPtr<ID2D1StrokeStyle> dotted;
    ComPtr<ID2D1StrokeStyle> outline;
    const wchar_t* sans=L"Segoe UI";
    const wchar_t* monoFamily=L"Consolas";
    struct Label {
        ComPtr<IDWriteTextLayout> layout;
        DWRITE_TEXT_METRICS metrics{};
    };
    std::array<ComPtr<IDWriteTextFormat>,size_t(Face::count)> formats;
    std::map<std::pair<Face,std::wstring>,Label> labels;

    bool createResources() {
        if (!factory && FAILED(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,
                                                 factory.GetAddressOf()))) return false;
        if (!fonts && FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),
                            reinterpret_cast<IUnknown**>(fonts.GetAddressOf())))) return false;
        if (!rounded || !dotted || !outline) {
            ComPtr<IDWriteFontCollection> system;
            if (SUCCEEDED(fonts->GetSystemFontCollection(system.GetAddressOf()))) {
                UINT32 index{}; BOOL exists{};
                if (SUCCEEDED(system->FindFamilyName(L"Segoe UI Variable Text",&index,&exists)) && exists)
                    sans=L"Segoe UI Variable Text";
                if (SUCCEEDED(system->FindFamilyName(L"Cascadia Mono",&index,&exists)) && exists)
                    monoFamily=L"Cascadia Mono";
            }
            auto style=D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,
                D2D1_CAP_STYLE_ROUND,D2D1_LINE_JOIN_ROUND);
            if (FAILED(factory->CreateStrokeStyle(style,nullptr,0,rounded.ReleaseAndGetAddressOf()))) return false;
            style.dashStyle=D2D1_DASH_STYLE_CUSTOM;
            const float intervals[]={1.2f,1.f};
            if (FAILED(factory->CreateStrokeStyle(style,intervals,2,dotted.ReleaseAndGetAddressOf()))) return false;
            const float dashes[]={5,4};
            style.dashCap=D2D1_CAP_STYLE_FLAT;
            if (FAILED(factory->CreateStrokeStyle(style,dashes,2,outline.ReleaseAndGetAddressOf()))) return false;
        }
        auto properties=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96.f,96.f);
        if (FAILED(factory->CreateDCRenderTarget(&properties,target.ReleaseAndGetAddressOf()))) return false;
        if (FAILED(target->CreateSolidColorBrush(D2D1::ColorF(0u),solid.ReleaseAndGetAddressOf()))) {
            target.Reset();
            return false;
        }
        target->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
        return true;
    }
    const Label* label(Face face,const wchar_t* value) {
        if (!value || !*value) return nullptr;
        const auto key=std::make_pair(face,std::wstring(value));
        auto found=labels.find(key);
        if (found!=labels.end()) return &found->second;
        const auto i=size_t(face);
        auto& format=formats[i];
        if (!format) {
            constexpr float sizes[]={20,14,13,12,12,13,12,28,16,12,13,14};
            const bool mono=face==Face::readout || face==Face::readoutLarge;
            const bool heavy=face==Face::brand || face==Face::wordmark || face==Face::bold12 || face==Face::bold13;
            const auto weight=heavy?DWRITE_FONT_WEIGHT_BOLD:mono||face==Face::help||face==Face::regular16||face==Face::regular14?
                DWRITE_FONT_WEIGHT_NORMAL:DWRITE_FONT_WEIGHT_SEMI_BOLD;
            if (FAILED(fonts->CreateTextFormat(mono?monoFamily:sans,nullptr,
                    weight,DWRITE_FONT_STYLE_NORMAL,DWRITE_FONT_STRETCH_NORMAL,sizes[i],
                    L"en-us",format.GetAddressOf()))) return nullptr;
            format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        }
        Label next;
        if (FAILED(fonts->CreateTextLayout(value,UINT32(key.second.size()),format.Get(),
                4096.f,64.f,next.layout.GetAddressOf()))) return nullptr;
        if (FAILED(next.layout->GetMetrics(&next.metrics))) return nullptr;
        if (labels.size()>=384) labels.clear();
        return &labels.emplace(key,std::move(next)).first->second;
    }
public:
    Motion motion;
    bool begin(HDC dc,int width,int height) {
        if (!dc || width<=0 || height<=0 || (!target && !createResources())) return false;
        const RECT bounds{0,0,width,height};
        if (FAILED(target->BindDC(dc,&bounds))) return false;
        target->BeginDraw();
        target->SetTransform(D2D1::Matrix3x2F::Scale(width/800.f,height/480.f));
        return true;
    }
    void end() {
        if (FAILED(target->EndDraw())) { finishes.clear(); sheetLayer.Reset(); solid.Reset(); target.Reset(); }
    }
    D2D1_MATRIX_3X2_F saved{};
    void pushOffset(float y) {
        target->GetTransform(&saved);
        auto shifted=saved;
        shifted._32+=y*saved._22;
        target->SetTransform(shifted);
    }
    void popOffset() { target->SetTransform(saved); }
    void pushClip(D2D1_RECT_F bounds) { target->PushAxisAlignedClip(bounds,D2D1_ANTIALIAS_MODE_ALIASED); }
    void popClip() { target->PopAxisAlignedClip(); }
    void endSheet() { target->PopLayer(); }
    bool beginSheet(float opacity) {
        if (opacity>=1 || (!sheetLayer && FAILED(target->CreateLayer(nullptr,sheetLayer.GetAddressOf())))) return false;
        auto params=D2D1::LayerParameters();
        params.opacity=opacity;
        target->PushLayer(params,sheetLayer.Get());
        return true;
    }
    ID2D1DCRenderTarget* operator->() const { return target.Get(); }
    ID2D1SolidColorBrush* ink(COLORREF c,float alpha=1.f) {
        solid->SetColor(color(c,alpha));
        return solid.Get();
    }
    // All buttons and dials share a small palette. Cache color stops per DC,
    // updating only brush coordinates as each surface is drawn.
    ID2D1Brush* finish(float y,float height,COLORREF top,COLORREF middle,COLORREF bottom) {
        const std::array<COLORREF,3> palette{top,middle,bottom};
        auto& brush=finishes[palette];
        if (!brush) {
            const D2D1_GRADIENT_STOP stops[]={{0,color(top)},{.52f,color(middle)},{1,color(bottom)}};
            ComPtr<ID2D1GradientStopCollection> colors;
            if (FAILED(target->CreateGradientStopCollection(stops,3,colors.GetAddressOf())) ||
                FAILED(target->CreateLinearGradientBrush(D2D1::LinearGradientBrushProperties({0,0},{0,1}),
                    colors.Get(),brush.GetAddressOf()))) return ink(middle);
        }
        brush->SetStartPoint({0,y});
        brush->SetEndPoint({0,y+height});
        return brush.Get();
    }
    ID2D1StrokeStyle* dashes() const { return outline.Get(); }
    ID2D1StrokeStyle* cap(bool dashed=false) const { return dashed?dotted.Get():rounded.Get(); }
    ComPtr<ID2D1PathGeometry> path(const Point* points,int count,bool closed) {
        ComPtr<ID2D1PathGeometry> geometry;
        ComPtr<ID2D1GeometrySink> sink;
        if (count<2 || FAILED(factory->CreatePathGeometry(geometry.GetAddressOf())) ||
            FAILED(geometry->Open(sink.GetAddressOf()))) return {};
        sink->BeginFigure(points[0],closed?D2D1_FIGURE_BEGIN_FILLED:D2D1_FIGURE_BEGIN_HOLLOW);
        sink->AddLines(points+1,count-1);
        sink->EndFigure(closed?D2D1_FIGURE_END_CLOSED:D2D1_FIGURE_END_OPEN);
        if (FAILED(sink->Close())) return {};
        return geometry;
    }
    float measure(Face face,const wchar_t* value) {
        auto layout=label(face,value);
        return layout?layout->metrics.widthIncludingTrailingWhitespace:0;
    }
    void drawText(Face face,float x,float y,const wchar_t* value,COLORREF c,UINT align) {
        auto run=label(face,value);
        if (!run) return;
        auto& metrics=run->metrics;
        if (align==TA_CENTER) x-=metrics.width*.5f;
        else if (align==TA_RIGHT) x-=metrics.width;
        // Match Canvas2D's middle baseline, which excludes external leading.
        const float offset=face==Face::brand||face==Face::wordmark?2.f:
            face==Face::readout?0.f:face==Face::smallLabel||face==Face::bold12?1.5f:1.f;
        target->DrawTextLayout({x,y-metrics.height*.5f-offset},run->layout.Get(),ink(c));
    }
};

}
#else
#include "native_canvas.hpp"
#endif

namespace pulvis::panel {
#ifdef _WIN32
inline void polyline(Canvas& dc,const Point* points,int count,COLORREF c,float width,bool dashed=false) {
    auto path=dc.path(points,count,false);
    if (path) dc->DrawGeometry(path.Get(),dc.ink(c),width,dc.cap(dashed));
}
inline void polygon(Canvas& dc,const Point* points,int count,COLORREF c,float alpha=1.f) {
    auto path=dc.path(points,count,true);
    if (path) dc->FillGeometry(path.Get(),dc.ink(c,alpha));
}
#endif
inline void fill(Canvas& dc,float x,float y,float w,float h,COLORREF c,float alpha=1.f) {
    if (w>0 && h>0) dc->FillRectangle({x,y,x+w,y+h},dc.ink(c,alpha));
}
inline void stroke(Canvas& dc,float x,float y,float ex,float ey,COLORREF c,float width=1) {
    dc->DrawLine({x,y},{ex,ey},dc.ink(c),width);
}
inline void roundStroke(Canvas& dc,float x,float y,float ex,float ey,COLORREF c,float width) {
    dc->DrawLine({x,y},{ex,ey},dc.ink(c),width,dc.cap());
}
inline void text(Canvas& dc,Face font,float x,float y,const wchar_t* value,COLORREF c,UINT align=TA_LEFT) {
    dc.drawText(font,x,y,value,c,align);
}
inline int textWidth(Canvas& dc,Face font,const wchar_t* value) {
    return int(std::lround(dc.measure(font,value)));
}
inline void fitText(Canvas& dc,Face font,int x,int y,int maxWidth,std::wstring value,COLORREF ink) {
    if (dc.measure(font,value.c_str())>maxWidth) {
        size_t lo=0, hi=value.size();
        while (lo<hi) {
            const size_t k=(lo+hi+1)/2;
            if (dc.measure(font,(value.substr(0,k)+L"…").c_str())<=maxWidth) lo=k;
            else hi=k-1;
        }
        if (lo>0 && value[lo-1]>=0xd800 && value[lo-1]<=0xdbff) --lo;
        value.resize(lo);
        value+=L"…";
    }
    text(dc,font,x,y,value.c_str(),ink);
}
inline void spacedText(Canvas& dc,Face font,int centerX,int y,const wchar_t* value,COLORREF ink,float spacing) {
    const auto length=wcslen(value);
    if (!length) return;
    float x=centerX-(dc.measure(font,value)+spacing*(length-1))*.5f;
    for (size_t i=0;i<length;++i) {
        const wchar_t glyph[]={value[i],0};
        text(dc,font,x,y,glyph,ink);
        x+=dc.measure(font,glyph)+spacing;
    }
}
}
