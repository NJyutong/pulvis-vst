#pragma once
#include <chrono>
#include <cstdint>
#ifdef _WIN32
#include <windows.h>
#endif
#include <array>
#include <algorithm>
#include <cmath>

namespace pulvis::panel {
inline std::uint64_t ticks() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
#ifndef _WIN32
bool reduceMotion();
#endif
// Per-editor transitions in logical pixels. The values used by the processor
// and hit tests change immediately. Animation never feeds back into parameters.
class Motion {
    struct Track {
        std::uint64_t start{};
        float from{},to{};
        bool initialized{};
        float sample(std::uint64_t now,unsigned duration) const {
            const float distance=1-std::min(1.f,float(now-start)/duration);
            return to+(from-to)*distance*distance*distance;
        }
    };
    bool enabled{true},running{},timer{};
    std::uint64_t now{},pressedAt{};
    int pressX{-1},pressY{-1};
public:
    enum Key { Knob=0, Slot=24, Wave=32, Freeze=36, Capture, Source, Hold, Quant, Settings,
               Language, Power, Tabs, ActiveTab, Overlay, Snow, SlotLight, Count };
private:
    std::array<Track,Count> tracks{};
public:
    int mouseX{-1},mouseY{-1},sheet{};
    void preferences() {
#ifdef _WIN32
        BOOL animate=TRUE;
        if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&animate,0)) enabled=animate!=FALSE;
#else
        enabled=!reduceMotion();
#endif
    }
    void begin(int x,int y,bool overlay) {
        running=false;
        now=ticks();
        mouseX=overlay?-1:x;
        mouseY=overlay?-1:y;
    }
    void press(int x,int y) {
        pressX=x;
        pressY=y;
        pressedAt=ticks();
    }
    float approach(int id,float target,unsigned duration=140) {
        auto& t=tracks[id];
        if (!enabled || !t.initialized) {
            t={now,target,target,true};
            return target;
        }
        if (target!=t.to) t={now,t.sample(now,duration),target,true};
        if (t.to==t.from || now-t.start>=duration) return t.to;
        running=true;
        return t.sample(now,duration);
    }
    float feedback(Key key,int x,int y,int w,int h) {
        auto inside=[&](int a,int b){return a>=x && a<x+w && b>=y && b<y+h;};
        const float hover=approach(key,inside(mouseX,mouseY)?1.f:0.f);
        if (!enabled || now-pressedAt>=190 || !inside(pressX,pressY)) return hover;
        running=true;
        const float decay=1-float(now-pressedAt)/190;
        return hover+decay*decay;
    }
    bool needsFrame() const { return running; }
#ifdef _WIN32
    void schedule(HWND window) {
        if (timer==running || !window) return;
        if (running) timer=SetTimer(window,2,16,nullptr)!=0;
        else { KillTimer(window,2); timer=false; }
    }
#endif
    bool animates() const { return enabled; }
};
}
