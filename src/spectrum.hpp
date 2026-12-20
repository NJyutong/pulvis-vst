#pragma once
#include "panel.hpp"

namespace pulvis::panel {
// Build the FFT plan on first use in the editor. The render callback only
// publishes recent PCM. Axis positions and bin limits use the actual host rate.
class Spectrum {
    static constexpr int size=2048;
    static constexpr int columns=280;
    using Complex = std::complex<float>;
    struct Plan {
        std::array<float,size> window;
        std::array<Complex,size/2> factors;
        std::array<int,size> reverse{};
        Plan() {
            constexpr double tau=6.283185307179586;
            for(int i=0;i<size;++i) {
                window[i]=float(.5-.5*std::cos(tau*i/(size-1)));
                reverse[i]=(reverse[i/2]>>1)|((i&1)*(size/2));
            }
            for(int i=0;i<size/2;++i)
                factors[i]=std::polar(1.f,float(-tau*i/size));
        }
    };
    std::array<Complex,size> bins{};
    std::array<float,columns+1> heights{};
    std::array<float,size> previous{};
    float lastRate{};
public:
    void draw(Canvas& dc,const Type& type,const DisplayFrame& data,Theme theme) {
        const float rate=data.frame[12]>0?data.frame[12]:48000.f;
        if(lastRate!=rate || data.audio!=previous) {
            static const Plan plan;
            for (int i=0;i<size;++i) bins[plan.reverse[i]]=data.audio[i]*plan.window[i];
            for(int width=2;width<=size;width*=2) {
                for(int start=0;start<size;start+=width) {
                    for(int i=0;i<width/2;++i) {
                        auto& even=bins[start+i];
                        auto& odd=bins[start+i+width/2];
                        const Complex term=odd*plan.factors[i*(size/width)];
                        odd=even-term;
                        even+=term;
                    }
                }
            }
            // Peak aggregation preserves narrow high harmonics. Interpolate
            // low bands where adjacent columns are less than one bin apart.
            float from=20.f*size/rate;
            for(int i=0;i<=columns;++i) {
                const float bin=20.f*std::pow(1000.f,float(i)/columns)*size/rate;
                float peak=0;
                if(bin<=size/2) {
                    const int a=int(bin), b=std::min(a+1,size/2);
                    peak=std::abs(bins[a])*(1-(bin-a))+std::abs(bins[b])*(bin-a);
                    for(int j=int(std::ceil(from)); j<=a; ++j) peak=std::max(peak,std::abs(bins[j]));
                }
                const float db=20*std::log10(std::max(1.e-6f,peak*4.f/size));
                heights[i]=std::clamp((db+72.f)/72.f,0.f,1.f);
                from=bin;
            }
            previous=data.audio;
            lastRate=rate;
        }
        Point curve[columns+3];
        curve[0]={28,190};
        for(int i=0;i<=columns;++i) curve[i+1]={28+2.f*i,186-104*heights[i]};
        curve[columns+2]={588,190};
        polygon(dc,curve,columns+3,theme.deep,.7f);
        polyline(dc,curve+1,columns+1,theme.accent,1.5f);
        for(int freq:{100,1000,10000}) {
            const float x=28+560*std::log10(freq/20.f)/3;
            fill(dc,x,80,1,96,axis);
            text(dc,type.readout,x+4,182,freq==100?L"100":freq==1000?L"1k":L"10k",textMid);
        }
    }
};
}
