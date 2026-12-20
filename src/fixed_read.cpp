// Reuse Csound's own windowed-sinc response for constant integral steps.
// The Csound score supplies the impulse response. No alternative resampler,
// shorter filter or lower voice limit is used here.
#include <algorithm>
#include <cmath>
#include <csdl.h>

namespace pulvis {
namespace {
struct FixedRead {
    OPDS header;
    cs_float *out,*used;
    cs_float *impulse,*update,*slot,*table,*position,*step;
    cs_float taps[64][32];
};

int32_t initFixed(CSOUND*,void* memory) {
    auto& p=*static_cast<FixedRead*>(memory);
    for(auto& row:p.taps) std::fill_n(row,32,cs_float(0));
    return 0;
}

int32_t readFixed(CSOUND* cs,void* memory) {
    auto& p=*static_cast<FixedRead*>(memory);
    *p.used=0;
    if(GetLocalKsmps(&p.header)!=32 || !(*p.slot>=0 && *p.slot<64)) return 0;
    auto& taps=p.taps[int(*p.slot)];
    if(*p.update!=0) {
        // Probe samples range from phase - 16 through phase + 15.
        // Reverse them to multiply source indices base - 15 through base + 16.
        for(int i=0;i<32;++i) taps[i]=p.impulse[31-i];
    }
    const auto* table=cs->FTFind(cs,p.table);
    if(!table || !table->ftable || !(*p.position>=15 && *p.position<table->flen) ||
       !(std::abs(*p.step)<=4 && std::trunc(*p.step)==*p.step)) return 0;
    const auto base=static_cast<int64_t>(*p.position);
    const int stride=int(*p.step);
    const auto last=base+31*stride;
    if(std::min(base,last)<15 || std::max(base,last)+16>=table->flen) return 0;
    for(int i=0;i<32;++i) {
        const auto* samples=table->ftable+base+i*stride-15;
        cs_float sum=0;
        for(int j=0;j<32;++j) sum+=samples[j]*taps[j];
        p.out[i]=sum;
    }
    *p.used=1;
    return 0;
}
}

bool installFixedReader(CSOUND* cs) {
    return cs->AppendOpcode(cs,"pulvisFixedRead",sizeof(FixedRead),0,"ak","akkkkk",
                            initFixed,readFixed,nullptr)==0;
}
}
