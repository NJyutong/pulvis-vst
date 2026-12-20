#pragma once
#include "panel.hpp"
#include "public.sdk/source/common/pluginview.h"
#include "pluginterfaces/gui/iplugviewcontentscalesupport.h"
#include <algorithm>
#include <cmath>

namespace pulvis {
#ifdef _WIN32
using Surface=HDC;
#else
using Surface=void*;
#endif

// Both native views dispatch the same logical coordinates and gestures.
class EditorEvents {
protected:
    panel::Canvas canvas;
    panel::Type type;
public:
    virtual void paint(Surface,int width,int height)=0;
    virtual void refresh()=0;
    virtual void finish()=0;
    virtual void commitEntry(int id,const std::wstring& text)=0;
    virtual void down(int x,int y,bool option)=0;
    virtual void resetAt(int x,int y)=0;
    virtual void rightClick(int x,int y)=0;
    virtual void movePointer(int x,int y,bool shift)=0;
    virtual void leavePointer()=0;
    virtual void releasePointer(int x,int y)=0;
    virtual void wheel(int x,int y,double steps,bool shift)=0;
    virtual bool escape()=0;
    virtual void dropFile(int,int,const std::wstring&) {}
    void preferences() { canvas.motion.preferences(); }
    bool animating() const { return canvas.motion.needsFrame(); }
};
}
#ifndef _WIN32
#include "editor.hpp"
#else
#include <windowsx.h>
#include <commctrl.h>
#include <shellapi.h>
#include <cstring>

namespace pulvis {
// Keep one controller-local zoom in design units. The host owns the physical
// rectangle. Reusing the last physical width as the next logical width applies
// Cubase's display scale again each time the editor is opened.
class EditorView : public Steinberg::CPluginView, public Steinberg::IPlugViewContentScaleSupport, public EditorEvents {
    double& logicalWidth;
    ScaleFactor scale{1.f};
    bool negotiating{};
    Steinberg::ViewRect preferred() const {
        const double px=std::clamp(logicalWidth*scale,double(panel::metric::minWidth),double(panel::metric::maxWidth));
        const int width=int(std::lround(px));
        return {0,0,width,width*3/5};
    }
    HWND hwnd{},entry{};
    int entryParam{-1};
    const wchar_t* title;
    bool acceptsFiles;
    void finishEntry(bool commit) {
        if(!entry) return;
        HWND old=entry; entry=nullptr;
        if(commit && entryParam>=0) {
            wchar_t value[128]{};
            GetWindowTextW(old,value,int(std::size(value)));
            commitEntry(entryParam,value);
        }
        entryParam=-1;
        RemoveWindowSubclass(old,editDispatch,2);
        DestroyWindow(old);
        if(commit && hwnd) SetFocus(hwnd);
    }
    static LRESULT CALLBACK editDispatch(HWND window,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data) {
        auto& self=*reinterpret_cast<EditorView*>(data);
        if(msg==WM_KEYDOWN && (wp==VK_RETURN || wp==VK_ESCAPE)) { self.finishEntry(wp==VK_RETURN); return 0; }
        if(msg==WM_KILLFOCUS) { self.finishEntry(false); return 0; }
        return DefSubclassProc(window,msg,wp,lp);
    }
    static LRESULT CALLBACK dispatch(HWND window,UINT msg,WPARAM wp,LPARAM lp,UINT_PTR,DWORD_PTR data) {
        auto& self=*reinterpret_cast<EditorView*>(data);
        RECT r{}; GetClientRect(window,&r);
        const auto logicalX=[&](int p){return MulDiv(p,800,std::max(1L,r.right));};
        const auto logicalY=[&](int p){return MulDiv(p,480,std::max(1L,r.bottom));};
        const int x=logicalX(GET_X_LPARAM(lp)),y=logicalY(GET_Y_LPARAM(lp));
        switch(msg) {
        case WM_SETTINGCHANGE: self.preferences(); break;
        case WM_TIMER:
            if(wp==2) self.redraw();
            else self.refresh();
            return 0;
        case WM_KEYDOWN:
            if(wp==VK_ESCAPE && self.escape()) { self.redraw(); return 0; }
            break;
        case WM_PAINT: {
            PAINTSTRUCT ps{}; auto dc=BeginPaint(window,&ps);
            self.paint(dc,r.right,r.bottom); EndPaint(window,&ps);
            self.canvas.motion.schedule(window);
            return 0;
        }
        case WM_PRINTCLIENT: self.paint(reinterpret_cast<HDC>(wp),r.right,r.bottom); return 0;
        case WM_ERASEBKGND: return 1;
        case WM_LBUTTONDOWN: self.down(x,y,(GetKeyState(VK_MENU)&0x8000)!=0); self.redraw(); return 0;
        case WM_LBUTTONDBLCLK: self.resetAt(x,y); self.redraw(); return 0;
        case WM_RBUTTONDOWN: self.rightClick(x,y); self.redraw(); return 0;
        case WM_MOUSELEAVE: self.leavePointer(); self.redraw(); return 0;
        case WM_MOUSEMOVE: {
            TRACKMOUSEEVENT tracking{sizeof(TRACKMOUSEEVENT),TME_LEAVE,window,0};
            TrackMouseEvent(&tracking);
            self.movePointer(x,y,(GetKeyState(VK_SHIFT)&0x8000)!=0);
            self.redraw(); return 0;
        }
        case WM_MOUSEWHEEL: {
            POINT pt{GET_X_LPARAM(lp),GET_Y_LPARAM(lp)};
            ScreenToClient(window,&pt);
            self.wheel(logicalX(pt.x),logicalY(pt.y),GET_WHEEL_DELTA_WPARAM(wp)/120.,(GET_KEYSTATE_WPARAM(wp)&MK_SHIFT)!=0);
            return 0;
        }
        case WM_DROPFILES: {
            const auto drop=reinterpret_cast<HDROP>(wp);
            wchar_t path[32768]{};
            POINT pt{};
            const UINT len=DragQueryFileW(drop,0,nullptr,0);
            const bool valid=DragQueryFileW(drop,0xffffffff,nullptr,0)==1 && len>0 && len<std::size(path) &&
                DragQueryFileW(drop,0,path,UINT(std::size(path)))==len && DragQueryPoint(drop,&pt);
            DragFinish(drop);
            if(valid && self.acceptsFiles) self.dropFile(logicalX(pt.x),logicalY(pt.y),path);
            self.redraw(); return 0;
        }
        case WM_LBUTTONUP:
            self.releasePointer(x,y);
            if(GetCapture()==window) ReleaseCapture();
            self.redraw(); return 0;
        case WM_CAPTURECHANGED: self.releasePointer(-1,-1); return 0;
        case WM_NCDESTROY:
            KillTimer(window,2); KillTimer(window,1);
            self.finish(); self.finishEntry(false);
            RemoveWindowSubclass(window,dispatch,1); self.hwnd=nullptr; break;
        }
        return DefSubclassProc(window,msg,wp,lp);
    }
protected:
    explicit EditorView(double& width,const wchar_t* name,bool files=false)
        :logicalWidth(width),title(name),acceptsFiles(files) { rect=preferred(); }
    void redraw() { if(hwnd) InvalidateRect(hwnd,nullptr,FALSE); }
    void capturePointer() { SetCapture(hwnd); }
    void openNumeric(int id,int cx,int vy,const std::wstring& value) {
        finishEntry(false);
        RECT r{}; GetClientRect(hwnd,&r);
        const int left=MulDiv(cx-45,std::max(1L,r.right),800),top=MulDiv(vy-12,std::max(1L,r.bottom),480);
        const int width=MulDiv(90,std::max(1L,r.right),800),height=MulDiv(24,std::max(1L,r.bottom),480);
        entry=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",value.c_str(),WS_CHILD|WS_VISIBLE|ES_CENTER|ES_AUTOHSCROLL,
                              left,top,width,height,hwnd,nullptr,nullptr,nullptr);
        if(!entry) return;
        entryParam=id;
        SetWindowSubclass(entry,editDispatch,2,reinterpret_cast<DWORD_PTR>(this));
        SendMessageW(entry,WM_SETFONT,reinterpret_cast<WPARAM>(type.editFont(std::max(10,MulDiv(height,13,24)))),TRUE);
        SendMessageW(entry,EM_SETSEL,0,-1); SetFocus(entry);
    }
    void removedFromParent() override { if(hwnd) DestroyWindow(hwnd); }
public:
    Steinberg::tresult PLUGIN_API isPlatformTypeSupported(Steinberg::FIDString name) override {
        using namespace Steinberg;
        return name&&!std::strcmp(name,kPlatformTypeHWND)?kResultTrue:kResultFalse;
    }
    Steinberg::tresult PLUGIN_API attached(void* parent,Steinberg::FIDString name) override {
        using namespace Steinberg;
        if(!parent||hwnd||isPlatformTypeSupported(name)!=kResultTrue) return kResultFalse;
        hwnd=CreateWindowExW(0,L"STATIC",title,WS_CHILD|WS_VISIBLE|SS_NOTIFY,0,0,rect.getWidth(),rect.getHeight(),
                             static_cast<HWND>(parent),nullptr,nullptr,nullptr);
        if(!hwnd) return kResultFalse;
        if(!SetWindowSubclass(hwnd,dispatch,1,reinterpret_cast<DWORD_PTR>(this))) { removedFromParent(); hwnd=nullptr; return kResultFalse; }
        if(acceptsFiles) DragAcceptFiles(hwnd,TRUE);
        preferences();
        SetTimer(hwnd,1,33,nullptr);
        return CPluginView::attached(parent,name);
    }
    DEF_INTERFACES_1(Steinberg::IPlugViewContentScaleSupport,Steinberg::CPluginView)
    REFCOUNT_METHODS(Steinberg::CPluginView)

    Steinberg::tresult PLUGIN_API setContentScaleFactor(ScaleFactor factor) override {
        using namespace Steinberg;
        if(!std::isfinite(factor) || factor<=0.f) return kInvalidArgument;
        if(factor==scale) return kResultTrue;
        if(negotiating) return kResultFalse;
        const auto previous=scale;
        scale=factor;
        auto requested=preferred();
        if(rect.getWidth()==requested.getWidth() && rect.getHeight()==requested.getHeight())
            return kResultTrue;
        // Hosts can set the scale before asking getSize() or assigning a frame.
        if(!plugFrame || !isAttached()) return onSize(&requested);
        negotiating=true;
        const auto result=plugFrame->resizeView(this,&requested);
        negotiating=false;
        if(result!=kResultTrue) scale=previous;
        return result;
    }
    Steinberg::tresult PLUGIN_API canResize() override { return Steinberg::kResultTrue; }
    Steinberg::tresult PLUGIN_API checkSizeConstraint(Steinberg::ViewRect* area) override {
        return panel::constrain(area,rect);
    }
    Steinberg::tresult PLUGIN_API onSize(Steinberg::ViewRect* area) override {
        using namespace Steinberg;
        if(!area || area->getWidth()<=0 || area->getHeight()<=0) return kInvalidArgument;
        const auto w=area->getWidth(), h=area->getHeight();
        if(isAttached() && !negotiating && w!=preferred().getWidth() &&
           w>=panel::metric::minWidth && w<=panel::metric::maxWidth && std::abs(h-w*3/5)<=1)
            logicalWidth=double(w)/scale;
        if(hwnd) SetWindowPos(hwnd,nullptr,0,0,w,h,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
        return CPluginView::onSize(area);
    }
};
}

#endif
