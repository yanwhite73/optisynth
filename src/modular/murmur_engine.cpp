// Murmur (requests 253-254): hosts the unchanged Ensemble Oscillator DSP (third_party/4ms/enosc).
// Built with TEST defined, as upstream's desktop test target is.
#include "murmur_engine.h"

#include <cstdlib>
#include <mutex>
#include <new>

// easiglib warns about code the oscillators never instantiate (PdmFilter's shifted constants).
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wshift-negative-value"
#pragma clang diagnostic ignored "-Wunused-parameter"
#pragma clang diagnostic ignored "-Wsign-compare"
#endif
#include "parameters.hh"
#include "dsp.hh"
#include "data.hh"
#include "polyptic_oscillator.hh"
#if defined(__clang__)
#pragma clang diagnostic pop
#endif

namespace optisynth::murmur {
namespace {
// DynamicData's constructor fills shared static tables; build them once, before any engine runs.
void prepareTables(){
    static std::once_flag once;
    std::call_once(once,[]{static DynamicData tables;(void)tables;});
}
}

// Control's ranges (src/control.hh): kPitchPotRange 6 octaves, kRootPotRange 9 octaves, kSpreadRange 12.
const f kPitchPotRangeValue=6_f*12_f,kRootPotRangeValue=9_f*12_f,kSpreadRangeValue=12_f;

struct Engine::Impl {
    Parameters params;
    PolypticOscillator<kBlockSize>* osc;
    bool frozen=false;
};

Engine::Engine(){
    prepareTables();
    // The firmware's state lives in zero-initialised globals on the hardware; easiglib's Float leaves
    // its value unset, so the engine must start in zeroed memory (see MURMUR.md).
    void* memory=std::calloc(1,sizeof(Impl));
    if(!memory)throw std::bad_alloc();
    impl=new(memory) Impl;   // Float's empty constructor leaves the zeros in place
    auto& p=impl->params;
    p.balance=1_f;p.root=54_f;p.pitch=0_f;p.spread=0_f;p.detune=0_f;
    p.modulation={ONE,0_f};p.scale={TWELVE,0};p.twist={FEEDBACK,0_f};p.warp={FOLD,0_f};
    p.alt={kMaxNumOsc,ALTERNATE,LOW_HIGH,0.125_f,{}};p.default_alt=p.alt;p.new_note=0_f;p.fine_tune=0_f;
    void* oscMemory=std::calloc(1,sizeof(PolypticOscillator<kBlockSize>));
    if(!oscMemory){std::free(memory);throw std::bad_alloc();}
    impl->osc=new(oscMemory) PolypticOscillator<kBlockSize>{impl->params};
}

Engine::~Engine(){
    impl->osc->~PolypticOscillator<kBlockSize>();
    std::free(impl->osc);
    impl->~Impl();
    std::free(impl);
}

void Engine::process(const EngineParameters& e,float* left,float* right) noexcept {
    auto& p=impl->params;
    p.balance=f(e.balance);p.root=f(e.root);p.pitch=f(e.pitch);p.spread=f(e.spread);p.detune=f(e.detune);
    p.modulation.mode=ModulationMode(e.modulationMode<0?0:e.modulationMode>2?2:e.modulationMode);p.modulation.value=f(e.modulation);
    p.scale.mode=ScaleMode(e.scaleGroup<0?0:e.scaleGroup>2?2:e.scaleGroup);p.scale.value=e.scale<0?0:e.scale>9?9:e.scale;
    p.twist.mode=TwistMode(e.twistMode<0?0:e.twistMode>2?2:e.twistMode);p.twist.value=f(e.twist);
    p.warp.mode=WarpMode(e.warpMode<0?0:e.warpMode>2?2:e.warpMode);p.warp.value=f(e.warp);
    p.alt.numOsc=e.oscillators<1?1:e.oscillators>kMaxNumOsc?kMaxNumOsc:e.oscillators;
    p.alt.stereo_mode=SplitMode(e.stereoMode<0?0:e.stereoMode>2?2:e.stereoMode);
    p.alt.freeze_mode=SplitMode(e.freezeMode<0?0:e.freezeMode>2?2:e.freezeMode);
    p.alt.crossfade_factor=f(e.crossfade);
    if(e.freeze!=impl->frozen){impl->frozen=e.freeze;impl->osc->set_freeze(e.freeze);}
    Buffer<Frame,kBlockSize> out;
    impl->osc->Process(out);
    for(int i=0;i<kBlockSize;++i){
        left[i]=float(out[size_t(i)].l.repr())/8388608.f;   // s9_23
        right[i]=float(out[size_t(i)].r.repr())/8388608.f;
    }
}

// Control::Poll's laws (src/control.hh at 1f38755), in easiglib arithmetic and the same order.
EngineParameters Engine::law(const Knobs& k) noexcept {
    EngineParameters e;
    e.modulationMode=k.modulationMode;e.scaleGroup=k.scaleGroup;e.twistMode=k.twistMode;e.warpMode=k.warpMode;
    e.oscillators=k.oscillators<1?1:k.oscillators>kMaxNumOsc?kMaxNumOsc:k.oscillators;
    e.stereoMode=k.stereoMode;e.freezeMode=k.freezeMode;e.freeze=k.freeze;e.scale=k.scale;
    { f detune=f(k.detune);
      detune=(detune*detune)*(detune*detune);
      detune*=10_f/f(kMaxNumOsc);
      e.detune=detune.repr(); }
    { f balance=f(k.balance);
      balance=balance*2_f-1_f;
      balance*=balance*balance;
      balance*=4_f;
      balance=Math::fast_exp2(balance);
      e.balance=balance.repr();
      if(k.crossfade>=0){f crossfade=f(k.crossfade);crossfade*=crossfade;crossfade=1_f-crossfade;crossfade*=0.5_f;e.crossfade=crossfade.repr();} }
    { f twist=Signal::crop_down(0.01_f,f(k.twist));
      if(k.twistMode==FEEDBACK){twist*=twist*0.7_f;}
      else if(k.twistMode==PULSAR){twist*=twist;twist=Math::fast_exp2(twist*6_f);}
      else if(k.twistMode==CRUSH){twist*=twist*0.5_f;}
      e.twist=twist.repr(); }
    { f warp=Signal::crop_down(0.01_f,f(k.warp));
      if(k.warpMode==FOLD){warp*=warp;warp*=0.9_f;warp+=0.004_f;}
      e.warp=warp.repr(); }
    { f mod=Signal::crop_down(0.01_f,f(k.crossFm));
      mod*=6_f/f(e.oscillators);
      if(k.modulationMode==ONE)mod*=6.0_f;
      else if(k.modulationMode==TWO)mod*=0.9_f;
      else if(k.modulationMode==THREE)mod*=4.0_f;
      e.modulation=mod.repr(); }
    { f spread=f(k.spread);
      spread*=10_f/f(kMaxNumOsc);
      e.spread=(spread*kSpreadRangeValue).repr()+k.spreadSemitones; }
    { f pitch=f(k.pitch);
      pitch*=kPitchPotRangeValue;
      pitch-=kPitchPotRangeValue*0.5_f;
      e.pitch=pitch.repr()+k.pitchSemitones; }
    { f root=f(k.root);
      root*=kRootPotRangeValue;
      e.root=root.max(0_f).repr(); }
    return e;
}

void Engine::process(const Knobs& k,float* left,float* right) noexcept {process(law(k),left,right);}

float Engine::lowestPitch() const noexcept {return impl->osc->lowest_pitch().repr();}

} // namespace optisynth::murmur
