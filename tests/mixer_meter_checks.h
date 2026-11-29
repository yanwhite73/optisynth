#pragma once
namespace {
void mixerMeterChecks(){
    const auto registry=moduleRegistry();
    for(std::string type:{"utility.mix","utility.stereo_mix"}){
        const bool stereo=type=="utility.stereo_mix";
        auto def=std::find_if(registry.begin(),registry.end(),[&](const auto& t){return t.id==type;});
        auto prepared=def->create({"mix",type,{{"gain_a",1},{"gain_b",1}}},{48000,24,Scope::Voice,0});
        auto* mix=dynamic_cast<AudioModule*>(prepared.get());
        float a[]{.2f,-.75f},b[]{.1f,-.5f},ar[]{.2f,.1f},br[]{.1f,0},l[2],r[2];
        const float* ins[]={a,b},*rights[]={ar,br};float* out[]={l},*outR[]={r};
        auto render=[&]{mix->process({2,{},ins,out,rights,outR});};
        render();auto& m=mix->controls->meters;
        check(l[1]==-1.25f && m[0].load()==1.25f && m[2].load()==1,"Mixer detects negative overload after summing and passes its audio");
        check(m[3].load()==0 && std::abs(m[1].load()-(stereo?.3f:0.f))<1e-6,"Mixer stereo channels meter independently");
        m[0]=0;a[1]=b[1]=0;render();check(m[0].load()<.31f && m[2].load()==1,"Peak refresh leaves overload latched");
        m[2]=0;ar[0]=1;br[0]=0;render();check(m[2].load()==0 && m[3].load()==(stereo?1:0),"Clear and exact full scale on right");
    }
}
}
