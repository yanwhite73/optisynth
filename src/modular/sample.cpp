#include "sample.h"
#include <algorithm>
#include <array>
#include <vector>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <stdexcept>

namespace optisynth {
namespace {
void need(bool ok,const char* message){if(!ok)throw std::invalid_argument(message);}
void cancel(const CancelSample& f){if(f&&f())throw std::runtime_error("Sample load cancelled");}
uint16_t u16(const uint8_t* p){return uint16_t(p[0])|(uint16_t(p[1])<<8);}
uint32_t u32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
void preview(SampleData& s){for(size_t i=0;i<s.mono.size();++i){auto bin=std::min(size_t(127),i*128/s.mono.size());s.peaks[bin]=std::max(s.peaks[bin],std::abs(s.mono[i]));}}
}
// Analyze the original mono WAV on the preparation thread. Level-relative
// gates ignore leading/trailing silence and make the role independent of gain.
StrikeProfile describeStrike(const std::vector<float>& mono,double rate,const CancelSample& cancelled){
    StrikeProfile result;
    if(mono.empty() || !(rate>=8000 && rate<=384000))return result;
    const size_t hop=size_t(std::lround(rate*.005));
    std::vector<double> power((mono.size()+hop-1)/hop);
    double peakPower=0;
    float minimum=mono[0],maximum=mono[0];
    for(size_t j=0;j<power.size();++j){
        if((j&63)==0)cancel(cancelled);
        const size_t end=std::min(mono.size(),(j+1)*hop);
        for(size_t i=j*hop;i<end;++i){
            const float x=mono[i];
            power[j]+=double(x)*x;
            minimum=std::min(minimum,x);maximum=std::max(maximum,x);
        }
        power[j]/=end-j*hop;
        peakPower=std::max(peakPower,power[j]);
    }
    if(peakPower<1e-12 || maximum-minimum<1e-6f){result.character="No measurable strike";return result;}
    const double gate=peakPower*.001;
    size_t first=0,last=power.size()-1;
    while(power[first]<gate)++first;
    while(power[last]<gate)--last;
    const double frameMs=1000*hop/rate;
    const auto peak=std::max_element(power.begin()+first,power.begin()+last+1);
    result.attackMs=float((size_t(peak-power.begin())-first)*frameMs);
    result.durationMs=float((last-first+1)*frameMs);

    int quiet=0;
    bool repeated=false;
    for(size_t j=first;j<=last;++j){
        if(power[j]<gate)++quiet;
        else if(power[j]>peakPower*.04){repeated|=quiet>=8;quiet=0;}
    }
    if(repeated || result.durationMs>1800){
        result.role=repeated?"Repeated hits / phrase":"Long sound";
        result.character="Use a single strike for a drum-role suggestion";return result;
    }
    // One-pole band estimates and an averaged, downsampled body for a short
    // normalized autocorrelation. Discard the first 10 ms for pitch.
    const double lowAlpha=1-std::exp(-6.2831853*200/rate),midAlpha=1-std::exp(-6.2831853*2000/rate);
    double low=0,mid=0,total=0,bass=0,bright=0,sum=0;
    std::vector<float> body;
    const size_t start=first*hop,end=std::min(mono.size(),(last+1)*hop);
    const size_t stride=size_t(std::lround(rate/4000.));
    for(size_t i=start;i<end;++i){
        if((i-start)%16384==0)cancel(cancelled);
        const double x=mono[i];
        low+=lowAlpha*(x-low);mid+=midAlpha*(x-mid);
        total+=x*x;bass+=low*low;bright+=(x-mid)*(x-mid);
        if(i-start>=2*hop && i-start<26*hop){
            sum+=x;
            if((i-start-2*hop+1)%stride==0){body.push_back(float(sum/stride));sum=0;}
        }
    }
    result.lowFraction=float(std::min(1.,bass/total));
    result.brightFraction=float(std::min(1.,bright/total));
    const double bodyRate=rate/stride;
    auto ringingPitch=[&](size_t from,size_t to)->float {
        const int maxLag=std::min(int(bodyRate/40),int((to-from)/3));
        const int minLag=std::max(2,int(bodyRate/1000));
        if(maxLag<=minLag+2)return 0;
        std::vector<double> correlation(size_t(maxLag+1));
        double best=.70;
        for(int lag=minLag;lag<=maxLag;++lag){
            double ab=0,aa=0,bb=0;
            for(size_t i=from+lag;i<to;++i){
                const double a=body[i],b=body[i-lag];ab+=a*b;aa+=a*a;bb+=b*b;
            }
            correlation[lag]=ab/std::sqrt(aa*bb+1e-30);
            best=std::max(best,correlation[lag]);
        }
        // The high correlation at lag zero is not a period. Take the first
        // strong interior peak to avoid preferring lower octave multiples.
        for(int k=minLag+1;k<maxLag;++k)
            if(correlation[k]>=std::max(.68,best*.91) && correlation[k]>correlation[k-1] && correlation[k]>=correlation[k+1])
                return float(bodyRate/k);
        return 0;
    };
    result.bodyHz=ringingPitch(0,body.size());
    const bool lowBody=result.lowFraction>.5f;
    const bool brightAttack=result.brightFraction>.29f;
    const bool shortTail=result.durationMs<145;
    if(result.lowFraction>.76f)result.role="Bass / dum-like";
    else if(lowBody && !brightAttack && !shortTail)result.role="Tom / low head";
    else if(result.bodyHz && result.bodyHz<420 && !brightAttack)result.role="Tom / tuned head";
    else if(brightAttack && result.lowFraction<.10f){
        if(result.attackMs>=15)result.role="Shaker / soft hat";
        else result.role=shortTail?"Closed hat / tick":"Open hat / cymbal";
    }else if(result.brightFraction>.065f && result.lowFraction>.10f && !result.bodyHz && !shortTail)
        result.role="Snare / slap";
    else if(shortTail && !lowBody)result.role="Rim / tak-like";
    else if(result.bodyHz)result.role="Ringing percussion";
    result.character=lowBody?"Low body":brightAttack?"Bright top":"Mid body";
    result.character+=result.attackMs>=15?", swelling":", sharp attack";
    result.character+=shortTail?", short":", sustained";
    if(body.size()>size_t(bodyRate*.10)){
        const float early=ringingPitch(0,body.size()/2),late=ringingPitch(body.size()/2,body.size());
        if(early && late){
            const float change=12*std::log2(late/early);
            if(std::abs(change)>.8f && std::abs(change)<8)
                result.character+=change>0?", pitch rises":", pitch falls";
        }
    }
    return result;
}
SamplePtr decodeWave(const std::vector<uint8_t>& bytes,const CancelSample& cancelled,bool normalize){
    need(bytes.size()>=12&&bytes.size()<=maximumSampleBytes,"WAV must be between 12 bytes and 32 MiB");
    const auto* b=bytes.data();need(!std::memcmp(b,"RIFF",4)&&!std::memcmp(b+8,"WAVE",4),"Expected little-endian RIFF WAV");
    const uint64_t end=uint64_t(u32(b+4))+8;need(end>=12&&end<=bytes.size(),"Truncated RIFF chunk");
    const uint8_t *fmt=nullptr,*data=nullptr;size_t fmtSize=0,dataSize=0;
    for(uint64_t p=12;p<end;){
        cancel(cancelled);need(end-p>=8,"Truncated WAV chunk header");const auto size=u32(b+p+4);const uint64_t next=p+8+size+(size&1);
        need(next<=end,"Truncated WAV chunk");
        if(!std::memcmp(b+p,"fmt ",4)){need(!fmt,"Duplicate WAV format chunk");fmt=b+p+8;fmtSize=size;}
        if(!std::memcmp(b+p,"data",4)){need(!data,"Duplicate WAV audio chunk");data=b+p+8;dataSize=size;}
        p=next;
    }
    need(fmt&&fmtSize>=16&&data&&dataSize,"WAV needs format and nonempty audio chunks");
    int tag=u16(fmt),channels=u16(fmt+2),bits=u16(fmt+14),valid=bits;const uint32_t rate=u32(fmt+4);const auto align=u16(fmt+12);
    if(tag==0xfffe){
        need(fmtSize>=40&&u16(fmt+16)>=22&&size_t(u16(fmt+16))+18<=fmtSize,"Invalid extensible WAV header");
        const uint8_t tail[]={0,0,0x10,0,0x80,0,0,0xaa,0,0x38,0x9b,0x71};
        need(!std::memcmp(fmt+28,tail,12),"Unsupported WAV subformat");tag=int(u32(fmt+24));valid=u16(fmt+18);
    }
    need(channels==1||channels==2,"Use a mono or stereo WAV");need(rate>=8000&&rate<=384000,"WAV sample rate must be 8–384 kHz");
    need((tag==1&&(bits==8||bits==16||bits==24||bits==32))||(tag==3&&(bits==32||bits==64)),"Use PCM or floating-point WAV");
    need(valid>0&&valid<=bits&&(tag!=3||valid==bits),"Invalid WAV valid-bit count");
    need(align==channels*bits/8&&dataSize%align==0,"Invalid WAV frame alignment");
    need(u32(fmt+8)==uint64_t(rate)*align,"Invalid WAV byte rate");
    const auto frames=dataSize/align;need(frames<=maximumSampleFrames,"Decoded sample exceeds 32 MiB");
    auto s=std::make_shared<SampleData>();s->rate=rate;s->sourceChannels=channels;s->mono.resize(frames);
    const bool keepStereo=channels==2&&frames<=maximumStereoFrames;
    if(keepStereo){s->left.resize(frames);s->right.resize(frames);}
    uint64_t hash=14695981039346656037ull;
    for(size_t i=0;i<bytes.size();++i){if((i&65535)==0)cancel(cancelled);hash=(hash^bytes[i])*1099511628211ull;}
    std::ostringstream hex;hex<<std::hex<<std::setfill('0')<<std::setw(16)<<hash;s->fingerprint=hex.str();
    for(size_t i=0;i<frames;++i){
        if((i&4095)==0)cancel(cancelled);double sum=0;
        for(int channel=0;channel<channels;++channel){const auto* p=data+i*align+channel*bits/8;double value=0;
            if(tag==3){if(bits==32){auto word=u32(p);float f;std::memcpy(&f,&word,4);value=f;}else{uint64_t word=uint64_t(u32(p))|(uint64_t(u32(p+4))<<32);std::memcpy(&value,&word,8);}}
            else if(bits==8)value=(int(p[0])-128)/128.;
            else{uint32_t word=0;for(int byte=0;byte<bits/8;++byte)word|=uint32_t(p[byte])<<(8*byte);
                const int64_t signedValue=(word&(uint32_t(1)<<(bits-1)))?int64_t(word)-(int64_t(1)<<bits):word;
                value=double(signedValue)/double(int64_t(1)<<(bits-1));}
            need(std::isfinite(value)&&std::abs(value)<=16,"WAV contains nonfinite or extreme sample values");sum+=value;
            if(keepStereo)(channel?s->right:s->left)[i]=float(value);
        }
        s->mono[i]=float(sum/channels);
    }
    if(normalize){
        double peak=0;
        for(size_t i=0;i<frames;++i){
            if((i&4095)==0)cancel(cancelled);
            peak=std::max(peak,std::abs(double(s->mono[i])));
            if(keepStereo)peak=std::max({peak,std::abs(double(s->left[i])),std::abs(double(s->right[i]))});
        }
        if(peak>0){
            const double gain=std::pow(10.0,-1.0/20.0)/peak;
            for(size_t i=0;i<frames;++i){
                if((i&4095)==0)cancel(cancelled);
                s->mono[i]=float(s->mono[i]*gain);
                if(keepStereo){s->left[i]=float(s->left[i]*gain);s->right[i]=float(s->right[i]*gain);}
            }
        }
    }
    preview(*s);
    s->strikePeak=std::max(.001f,*std::max_element(s->peaks.begin(),s->peaks.end()));
    while(s->strikeStart+1<s->mono.size() && std::abs(s->mono[s->strikeStart])<s->strikePeak*.012f)++s->strikeStart;
    s->strike=describeStrike(s->mono,s->rate,cancelled);return s;
}
SamplePtr loadWave(const std::string& path,const CancelSample& cancelled,bool normalize){
    cancel(cancelled);std::ifstream file(path,std::ios::binary|std::ios::ate);if(!file)throw std::runtime_error("Cannot open sample: "+path);
    const auto size=file.tellg();need(size>=12&&size<=std::streamoff(maximumSampleBytes),"WAV exceeds 32 MiB or is empty");
    std::vector<uint8_t> bytes(static_cast<size_t>(size));file.seekg(0);
    for(size_t p=0;p<bytes.size();){cancel(cancelled);auto n=std::min(size_t(65536),bytes.size()-p);file.read(reinterpret_cast<char*>(bytes.data()+p),std::streamsize(n));need(bool(file),"Could not read complete WAV");p+=n;}
    return decodeWave(bytes,cancelled,normalize);
}
SamplePtr vowelSample(){
    // Three voices of an A major chord, harmonics shaped by three formants that move ah > oh > oo > eh,
    // with a slow vibrato that differs between the channels and a little breath noise.
    constexpr double rate=48000,seconds=6;const size_t frames=size_t(rate*seconds);
    auto s=std::make_shared<SampleData>();s->fingerprint="builtin-vowels-v1";s->sourceChannels=2;
    s->left.assign(frames,0.f);s->right.assign(frames,0.f);s->mono.resize(frames);
    std::array<float,4096> table{};for(size_t i=0;i<table.size();++i)table[i]=float(std::sin(6.283185307179586*double(i)/double(table.size())));
    struct Vowel{double f[3],a[3];};
    const Vowel vowels[4]={{{730,1090,2440},{1,.5,.25}},{{570,840,2410},{1,.45,.12}},{{300,870,2240},{1,.25,.06}},{{530,1840,2480},{1,.4,.2}}};
    const double roots[3]={110.0,164.8138,277.1826};
    for(int channel=0;channel<2;++channel){
        auto& out=channel?s->right:s->left;
        for(int v=0;v<3;++v){
            const double detune=std::exp2((channel?2.0:-2.0)/1200.0),vibratoPhase=channel*1.3+v*2.1;
            const int harmonics=std::max(1,int(5000.0/roots[v]));
            std::vector<double> phase(size_t(harmonics),0.0);
            for(size_t start=0;start<frames;start+=64){
                const double t=double(start)/rate,where=std::clamp(t/seconds*3.0,0.0,2.999);
                const int k=int(where);const double m=where-k;
                double f[3],a[3];for(int j=0;j<3;++j){f[j]=vowels[k].f[j]+(vowels[k+1].f[j]-vowels[k].f[j])*m;a[j]=vowels[k].a[j]+(vowels[k+1].a[j]-vowels[k].a[j])*m;}
                const double vibrato=1+.004*std::sin(6.283185307179586*5.1*t+vibratoPhase),swell=.75+.25*std::sin(6.283185307179586*.23*t+v);
                for(int h=1;h<=harmonics;++h){
                    const double fh=roots[v]*detune*vibrato*h;double gain=0;
                    for(int j=0;j<3;++j){const double x=(fh-f[j])/(60+.06*f[j]);gain+=a[j]/(1+x*x);}
                    gain*=swell/std::sqrt(double(h));
                    const double step=fh/rate*double(table.size());auto& p=phase[size_t(h-1)];
                    for(size_t i=start;i<std::min(frames,start+64);++i){const size_t at=size_t(p);const double frac=p-double(at);
                        const double value=table[at&4095]+frac*(table[(at+1)&4095]-table[at&4095]);out[i]+=float(gain*value);p+=step;if(p>=4096)p-=4096;}
                }
            }
        }
        uint32_t noise=channel?91u:17u;double low=0,high=0;
        for(size_t i=0;i<frames;++i){noise=noise*1664525u+1013904223u;const double white=double(noise)/4294967295.*2-1;
            low+=.08*(white-low);high=white-low;out[i]+=float(.02*high);}
    }
    float peak=0;for(size_t i=0;i<frames;++i)peak=std::max({peak,std::abs(s->left[i]),std::abs(s->right[i])});
    const float scale=peak>0?.8f/peak:1.f;
    for(size_t i=0;i<frames;++i){
        const float fade=float(std::min({1.0,double(i)/2400.0,double(frames-1-i)/2400.0}));
        s->left[i]*=scale*fade;s->right[i]*=scale*fade;s->mono[i]=.5f*(s->left[i]+s->right[i]);}
    preview(*s);s->strikePeak=std::max(.001f,*std::max_element(s->peaks.begin(),s->peaks.end()));
    s->strike=describeStrike(s->mono,s->rate);return s;
}
SamplePtr demoSample(){
    auto s=std::make_shared<SampleData>();s->fingerprint="builtin-click-v1";s->mono.resize(4800);uint32_t noise=17;
    for(size_t i=0;i<s->mono.size();++i){noise=noise*1664525u+1013904223u;const double t=i/48000.;
        s->mono[i]=float((.5*std::sin(6.283185307179586*(1800*t-3500*t*t))+.3*(double(noise)/4294967295.*2-1))*std::exp(-t*95));}
    s->strike=describeStrike(s->mono,s->rate);preview(*s);return s;
}
}
