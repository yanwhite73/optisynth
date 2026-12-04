// Compare the 48 kHz rack outputs with the 31.25 kHz board and exercise cable timing and isolation.
namespace {
void spansRackChecks() {
    using Frame=std::array<float,6>;
    auto render=[](int chunk,bool random){
        NodeSpec spec{"spans","mod.segments",{{"type1",2},{"pot1",random?.64f:0.f},{"slider1",0},
            {"type2",1},{"slider2",.2f},{"pot2",0},{"type3",1},{"slider3",.5f},{"pot3",0},
            {"type4",1},{"slider4",.8f},{"pot4",0},{"slider5",.22f},{"slider6",.4f}}};
        auto unit=spans::make(spec);
        unit->patched({1,0,0,0,1,0});
        std::array<std::array<float,24>,12> inputs{};
        std::array<std::array<float,24>,6> outputs{};
        const float* in[12];float* out[6];
        for(size_t j=0;j<inputs.size();++j)in[j]=inputs[j].data();
        for(size_t j=0;j<outputs.size();++j)out[j]=outputs[j].data();
        std::vector<Frame> result(48000);
        allocations=0;
        for(int at=0;at<int(result.size());at+=chunk){
            int count=std::min(chunk,int(result.size())-at);
            for(int j=0;j<count;++j){
                // One host sample, positioned on alternating sides of a native sample boundary.
                inputs[0][j]=float((at+j)%4801==201);
                inputs[4][j]=float(at+j==803);
            }
            watchAllocations=true;unit->process({count,{},in,out});watchAllocations=false;
            for(int j=0;j<count;++j)for(size_t c=0;c<outputs.size();++c)result[at+j][c]=outputs[c][j];
        }
        check(allocations==0,"Spans rack render and gate regrouping allocate nothing");
        return result;
    };
    const auto forward=render(24,false);
    check(forward==render(7,false),"Spans clock and interpolation survive split host callbacks");
    bool advances=true;
    for(int k=0;k<10;++k){
        const float pitch[]={.2f,.5f,.8f};
        advances &= std::abs(forward[301+k*4801][0]-1.6f*pitch[(k+1)%3])<.0001f;
    }
    check(advances,"All single-sample gate pulses advance Spans exactly once at the board's pitch scaling");
    SpansEngine board;
    SpansEngine::Layout layout{};layout[4].gatePatched=true;board.configure(layout);
    SpansEngine::Controls c{};c[4].slider=.22f;c[5].slider=.4f;
    double maxError=0;
    // Align to the center of the bridge's eight-frame processing buffer and interpolation history.
    for(int at=0;at<30000;at+=8){
        SpansEngine::Gates g{};SpansEngine::Outputs y{};
        for(int j=0;j<8;++j)g[4][j]=at+j==523;
        board.process(c,g,y);
        for(int j=0;j<8;++j){
            int host=int(std::lround((at+j+10)*192./125.))-1;
            maxError=std::max(maxError,std::abs(double(forward[host][4])-1.6*y[4][j]));
        }
    }
    check(maxError<.012,"Spans rack attack and decay track the native firmware contour");
    const auto random=render(19,true);
    check(random!=forward && random==render(24,true),"Independent Spans boards reproduce their own random direction sequence");
}
}
