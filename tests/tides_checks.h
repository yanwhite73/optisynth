// Exercise the public host, including the board-rate bridge, patch detection and typed rack outputs.
namespace {
using EstuaryFrame=std::array<float,8>;
std::vector<EstuaryFrame> estuaryRender(std::vector<std::pair<std::string,float>> params,int frames,int chunk,
                                       bool trigger=false,bool clock=false,float pitchVolts=0,bool audioClock=false,float audioFm=0) {
    auto unit=estuary::make({"unit","mod.poly_slope",std::move(params)});
    unit->patched({trigger,clock,pitchVolts!=0,0,0,0,0,0,audioClock,audioFm!=0});
    std::vector<EstuaryFrame> result(frames);
    std::array<std::array<float,24>,10> inputs{};
    std::array<std::array<float,24>,8> outputs{};
    const float* in[10];float* out[8];
    for(int i=0;i<10;++i)in[i]=inputs[i].data();
    for(int i=0;i<8;++i)out[i]=outputs[i].data();
    allocations=0;
    for(int offset=0;offset<frames;offset+=chunk){
        const int n=std::min(chunk,frames-offset);
        for(int j=0;j<n;++j){
            const int t=offset+j;
            inputs[0][j]=(t>=48000 && t<96000)?1.f:0.f;
            inputs[1][j]=t%12000<6000?1.f:0.f;
            inputs[2][j]=pitchVolts/5.f;
            inputs[8][j]=inputs[1][j];inputs[9][j]=audioFm/5.f;
        }
        watchAllocations=true;
        unit->process({n,{},in,out});
        watchAllocations=false;
        for(int i=0;i<n;++i)for(int k=0;k<8;++k)result[offset+i][k]=out[k][i];
    }
    check(allocations==0,"Estuary render uses no callback allocations");
    return result;
}
int estuaryCycles(const std::vector<EstuaryFrame>& x,int first,int channel=0){
    int rises=0;
    for(size_t i=size_t(first);i<x.size();++i)if(x[i-1][channel]<0 && x[i][channel]>=0)++rises;
    return rises;
}
void tidesChecks(){
    using Values=std::vector<std::pair<std::string,float>>;
    Values normal={{"output",2},{"shift",.85f}};
    auto a=estuaryRender(normal,96000,24);
    check(a==estuaryRender(normal,96000,17),"Estuary DAC bridge is independent of rack callback length");
    check(std::abs(estuaryCycles(a,48000)-131)<=1,"Estuary audio centre is C3 at half-rate synthesis");
    auto octave=estuaryRender(normal,96000,24,false,false,1);
    check(std::abs(estuaryCycles(octave,48000)-262)<=2,"Estuary pitch input tracks one octave per volt");
    auto four=estuaryRender({{"output",3},{"shift",1}},96000,24);
    check(std::abs(estuaryCycles(four,48000,3)-8*130.81)<2,"Estuary fourth frequency reaches eight times the fundamental");
    auto routed=estuaryRender({{"output",0},{"range",1},{"shift",1}},480000,24,false,true);
    check(std::abs(estuaryCycles(routed,384000)-8)<=1,"Estuary tracks an external 4 Hz clock at unity");
    auto highOnLoad=estuaryRender({{"output",0},{"range",2},{"shift",1}},96000,24,false,true);
    check(std::isfinite(highOnLoad.back()[0]),"Audio PLL accepts a clock already high on the first sample");
    check(highOnLoad==estuaryRender({{"output",0},{"range",2},{"shift",1}},96000,24,false,false,0,true),
          "The audio clock jack and the CV clock drive the same PLL");
    auto fm=estuaryRender({{"output",2},{"fm_amt",1}},96000,24,false,false,0,false,1);
    check(std::abs(estuaryCycles(fm,48000)-262)<=2,"The audio FM jack tracks its attenuverter at one volt per octave");
    auto faster=estuaryRender({{"output",0},{"range",1},{"shift",1},{"frequency",18}},480000,24,false,true);
    check(estuaryCycles(faster,384000)>estuaryCycles(routed,384000),"Frequency control multiplies the external clock");
    auto ad=estuaryRender({{"range",1},{"mode",0},{"shift",1}},144000,24,true);
    auto ar=estuaryRender({{"range",1},{"mode",2},{"shift",1}},144000,24,true);
    float peak=0;
    for(int i=48000;i<72000;++i)peak=std::max(peak,ad[i][0]);
    check(peak>1.4f && std::abs(ad[95000][0])<.02f,"Estuary attack-decay completes while the trigger stays high");
    check(ar[95000][0]>1.4f && std::abs(ar.back()[0])<.02f,"Estuary attack-release holds until gate release");
    for(int range=0;range<3;++range)for(int output=0;output<4;++output)for(int mode=0;mode<3;++mode){
        auto x=estuaryRender({{"range",float(range)},{"output",float(output)},{"mode",float(mode)},{"shift",.82f}},6000,19);
        bool valid=true;
        for(const auto& sample:x)for(int c=0;c<4;++c)
            valid=valid && sample[c]==sample[c+4] && std::isfinite(sample[c]) && std::abs(sample[c])<2.f;
        check(valid,"All Estuary modes produce finite matching CV and audio ports");
    }
    auto unit=estuary::make({"bench","mod.poly_slope",{{"output",3},{"shift",.7f}}});
    std::array<std::array<float,24>,8> buffers{};
    float* outputs[8];
    for(int k=0;k<8;++k)outputs[k]=buffers[k].data();
    const auto start=std::chrono::steady_clock::now();
    for(int block=0;block<20000;++block)unit->process({24,{},nullptr,outputs});
    std::printf("Estuary four-frequency audio: 10 seconds rendered in %.4f seconds\n",
        std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
}
}
