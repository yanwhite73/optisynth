// Build separately against the pinned reference and the vendored source. The hardware
// generator has static storage, so initialize each independent run the same way.
#include "tides2/poly_slope_generator.h"
#include "tides2/ramp/ramp_extractor.h"
#include <cstdio>
#include <new>

int main() {
    static constexpr float rate=62500;
    for(int mode=0;mode<3;++mode)for(int output=0;output<4;++output)for(int range=0;range<2;++range){
        alignas(tides::PolySlopeGenerator) unsigned char generatorStorage[sizeof(tides::PolySlopeGenerator)]{};
        alignas(tides::RampExtractor) unsigned char clockStorage[sizeof(tides::RampExtractor)]{};
        auto* generator=new(generatorStorage)tides::PolySlopeGenerator;
        auto* clock=new(clockStorage)tides::RampExtractor;
        generator->Init();clock->Init(rate,40/rate);
        stmlib::GateFlags clockState=0,triggerState=0;
        const int frames=output>=2?4:8;
        for(int block=0;block<32000;++block){
            float ramp[8]{};
            stmlib::GateFlags clockFlags[8]{},trigger[8]{};
            tides::PolySlopeGenerator::OutputSample samples[8]{};
            for(int i=0;i<frames;++i){
                const int t=block*frames+i;
                clockFlags[i]=clockState=stmlib::ExtractGateFlags(clockState,t%3906>=20 && t%3906<120);
                trigger[i]=triggerState=stmlib::ExtractGateFlags(triggerState,t%9721<1763);
            }
            const float f=clock->Process(range!=0,range!=0&&mode==2,{1.5f,2},clockFlags,ramp,frames);
            generator->Render(tides::RampMode(mode),tides::OutputMode(output),tides::Range(range),
                block<16000?220/rate:f,.37f,.21f,.68f,.82f,trigger,block<16000?nullptr:ramp,samples,frames);
            // Sample every 257th block to cover evolving phase and external lock.
            if(block%257==0 && std::fwrite(samples,sizeof(samples[0]),frames,stdout)!=size_t(frames))return 1;
        }
        clock->~RampExtractor();generator->~PolySlopeGenerator();
    }
}
