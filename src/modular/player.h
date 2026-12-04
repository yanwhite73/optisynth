#pragma once
#include "runtime.h"
#include "../drum/drum_fx.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>
#include <optional>

namespace optisynth {
// Master insert at the engine's fixed 48 kHz, after patch gain and crossfades.
class MasterDynamics {
public:
    static constexpr float ceiling=.89125094f; // -1 dBFS sample peak
    void process(float& left,float& right,bool enabled) noexcept {
        if(!std::isfinite(left))left=0;
        if(!std::isfinite(right))right=0;
        const float peak=std::max(std::abs(left),std::abs(right));
        // Linked peak envelope, 8 ms attack and 120 ms release. Above -9 dBFS,
        // sqrt(threshold / envelope) gives a 2:1 ratio in dB with unity makeup.
        envelope_+=(peak-envelope_)*(peak>envelope_?attack_:release_);
        const float compression=envelope_>threshold?std::sqrt(threshold/envelope_):1.f;
        const float compressedPeak=peak*compression;
        const float limit=compressedPeak>ceiling?ceiling/compressedPeak:1.f;
        if(limit<limiterGain_)limiterGain_=limit;
        else limiterGain_+=(limit-limiterGain_)*limiterRelease_;
        wet_=std::clamp(wet_+(enabled?1.f:-1.f)/240.f,0.f,1.f);
        const float gain=(1.f-wet_)+wet_*(compression*limiterGain_);
        left*=gain;right*=gain;
    }
    // The device-rate interpolator can overshoot even bounded input. Apply
    // the same trim to both channels for any remaining overshoot.
    static void limitDevicePeak(float& left,float& right) noexcept {
        const float peak=std::max(std::abs(left),std::abs(right));
        if(peak>ceiling){const float gain=ceiling/peak;left*=gain;right*=gain;}
    }
private:
    static constexpr float threshold=.3548134f;
    const float attack_=float(-std::expm1(-1./(48000*.008)));
    const float release_=float(-std::expm1(-1./(48000*.120)));
    const float limiterRelease_=float(-std::expm1(-1./(48000*.080)));
    float envelope_=0,wet_=1;
    double limiterGain_=1;
};

// Audio-thread state for one layer. Both inserts sleep once their bypass ramp finishes.
class LayerInserts {
public:
    static constexpr float defaultCutHz = 80.f, defaultThresholdDb = -18.f;
    void prepare(bool cut, float hz, bool comp, float threshold) noexcept {
        cutOn = cut;
        compOn = comp;
        if (cut && hz != cutoff) {
            cutoff = hz;
            for (auto& channel : filter) channel.set(hz, .70710678f);
        }
        if (comp && threshold != thresholdDb) {
            thresholdDb = threshold;
            compressor.set({threshold, 3.f, 10.f, 120.f, 0.f, 1.f});
        }
    }
    void process(float& left, float& right) noexcept {
        if (cutOn || cutMix > 0) {
            cutMix = ramp(cutMix, cutOn);
            left += cutMix * (filter[0].tick(left).high - left);
            right += cutMix * (filter[1].tick(right).high - right);
            if (cutMix == 0) for (auto& channel : filter) channel.reset();
        }
        if (compOn || compMix > 0) {
            compMix = ramp(compMix, compOn);
            float wetL = left, wetR = right;
            compressor.process(&wetL, &wetR, 1);
            left += compMix * (wetL - left);
            right += compMix * (wetR - right);
            if (compMix == 0) { compressor = {}; thresholdDb = 1.f; }
        }
    }
    float reduction() const noexcept { return compMix * compressor.reduction(); }
private:
    static float ramp(float amount, bool on) noexcept {
        return std::clamp(amount + (on ? 1.f : -1.f) / 240.f, 0.f, 1.f);
    }
    std::array<drum::Svf,2> filter;
    drum::Compressor compressor;
    bool cutOn = false, compOn = false;
    float cutoff = 0, thresholdDb = 1.f, cutMix = 0, compMix = 0;
};

// Single UI producer / audio consumer. No deletion in the audio callback.
// Caller must stop audio before destruction. A 5 ms crossfade retires old plans.
// Request 234: four layers (A–D), each a complete patch with its own runtime,
// crossfade and mixer strip, play together on one transport into the master.
// publish() and gain address the selected layer, so single-patch callers are unchanged.
class Player {
public:
    static constexpr int layerCount=4;
    struct LayerMix {
        std::atomic<float> level{1},pan{0};      // fader 0..1.5, pan −1..1
        std::atomic<bool> mute{false},solo{false};
        std::atomic<bool> lowCut{false}, compress{false};
        std::atomic<float> cutoffHz{LayerInserts::defaultCutHz}, thresholdDb{LayerInserts::defaultThresholdDb}, reductionDb{0};
        std::atomic<bool> keys{false};           // receives keys while another layer is selected
        std::atomic<float> peak{0};              // post-fader peak of the last block
        std::atomic<bool> loaded{false};         // UI bookkeeping: a runtime has been published
        std::atomic<bool> running{false};        // its DSP ran in the last block (request 241: paused while Multi is off)
    };
    ~Player() {
        for(auto& s:layers_){delete s.active;delete s.fading;delete s.pending.load();delete s.retired.load();}
    }
    void publish(std::unique_ptr<Runtime> next,bool movementEdit=false) {publish(selectedLayer(),std::move(next),movementEdit);}
    void publish(int layer,std::unique_ptr<Runtime> next,bool movementEdit=false) {
        auto& s=slot(layer);
        if(!movementEdit){if(layer==selectedLayer())cancelAudition();++s.generation;}
        next->patchGeneration_=s.generation;
        s.clear.store(false,std::memory_order_release);
        delete s.pending.exchange(next.release());s.mix.loaded=true;collect();
    }
    // Fade a layer out and drop its patch.
    void clearLayer(int layer){auto& s=slot(layer);delete s.pending.exchange(nullptr);s.clear.store(true,std::memory_order_release);s.mix.loaded=false;++s.generation;collect();}
    void collect() { for(auto& s:layers_)delete s.retired.exchange(nullptr); }
    LayerMix& mix(int layer) {return slot(layer).mix;}
    // The patch gain of a layer that is not selected (the selected one follows gain).
    void setLayerGain(int layer,float patchGain) {slot(layer).patchGain.store(patchGain,std::memory_order_relaxed);}
    void selectLayer(int layer) {selected.store(std::clamp(layer,0,layerCount-1),std::memory_order_release);}
    int selectedLayer() const {return std::clamp(selected.load(std::memory_order_acquire),0,layerCount-1);}
    // Bind the preview to the published rack. A previous rack may still be fading
    // when the UI requests an audition, so its start is timed by the audio consumer.
    void auditionGenerated(bool sequenced) noexcept {
        if((sequenced && playing.load()) || (!sequenced && (packed_.load() & 1)))return;
        auditionRequest_.store((slot(selectedLayer()).generation<<1) | uint64_t(sequenced),std::memory_order_release);
    }
    void cancelAudition() noexcept {auditionRequest_.store(0,std::memory_order_release);}
    // UI thread only. A packed event prevents torn pitch/gate/sequence reads.
    void note(int midi,bool gate) {
        cancelAudition();
        packed_.store((++serial_<<8) | (std::clamp(midi,0,127)<<1) | int(gate),std::memory_order_release);
    }
    // Polyphonic key events for voice groups. One producer (UI/message thread),
    // drained on the audio thread. Full ring drops the event rather than blocking.
    void noteEvent(int midi,float velocity,bool on) noexcept {pushKey(uint8_t(std::clamp(midi,0,127)),on?2:1,velocity);}
    void releaseAll() noexcept {pushKey(0,3,0);}
    std::atomic<float> bend{0},wheel{0}; // semitones, 0..1 (MIDI thread may write)
    std::atomic<float> load{0}; // smoothed DSP time / real time of the rendered audio
    std::atomic<float> gain{.25f};          // patch gain of the selected layer
    std::atomic<int> selected{0};
    std::atomic<bool> selectedOnly{false};  // request 241: Multi off, only the selected layer sounds
    std::atomic<float> masterOutput{1.f};
    std::atomic<bool> masterDynamicsEnabled{true};
    std::atomic<float> peak{0};
    std::atomic<float> tempo{120};
    std::atomic<bool> playing{false};
    std::atomic<double> beat{0};
    // Plug-in audio thread only, before rendering the next host block.
    void hostTransport(bool running, double bpm, int beats, int unit, std::optional<double> seek) noexcept {
        hostClock_ = true;
        clock_.tempo(bpm);
        clock_.meter(beats, unit);
        if (seek) clock_.seek(*seek);
        clock_.play(running);
        playing.store(running, std::memory_order_relaxed);
    }
    void restart() noexcept {restart_.fetch_add(1,std::memory_order_release);}
    void render(float* output,int n) noexcept {
        std::array<float,quantum> right;
        while(n>0){const int count=std::min(n,quantum);render(output,right.data(),count);output+=count;n-=count;}
    }
    void render(float* output,float* right,int n) noexcept {
        while(n>0) {
            const int count=std::min(n,quantum);
            const auto reset=restart_.load(std::memory_order_acquire);
            if(reset!=seenRestart_){clock_.seek(0);seenRestart_=reset;}
            float bpm=tempo.load(std::memory_order_relaxed);
            if(!std::isfinite(bpm))bpm=120;bpm=std::clamp(bpm,20.f,300.f);
            if(!hostClock_ && bpm!=lastTempo_){clock_.tempo(bpm);lastTempo_=bpm;}
            clock_.play(playing.load(std::memory_order_relaxed));
            std::array<ClockFrame,quantum> time;
            for(int i=0;i<count;++i)time[i]=clock_.next();
            beat.store(time[count-1].beat,std::memory_order_relaxed);
            const auto packed=packed_.load(std::memory_order_acquire);
            Note note{int((packed>>1)&127),.8f,bool(packed&1),false};
            note.trigger=(packed>>8)!=seen_ && note.gate;seen_=packed>>8;
            float b=bend.load(std::memory_order_relaxed),w=wheel.load(std::memory_order_relaxed);
            note.bend=std::isfinite(b)?std::clamp(b,-24.f,24.f):0.f;note.wheel=std::isfinite(w)?std::clamp(w,0.f,1.f):0.f;
            keys_.begin(uint32_t(count));
            drainKeys();
            const int sel=selectedLayer();
            for(int l=0;l<layerCount;++l)swapIn(layers_[size_t(l)],count);
            std::fill_n(output,count,0.f);
            std::fill_n(right,count,0.f);
            const auto started=std::chrono::steady_clock::now();
            applyAudition(note,time,count,bpm);
            bool anySolo=false;
            for(const auto& s:layers_)anySolo|=s.mix.solo.load(std::memory_order_relaxed);
            float selectedGain=gain.load(std::memory_order_relaxed);
            if(!std::isfinite(selectedGain))selectedGain=0;
            for(int l=0;l<layerCount;++l)renderLayer(layers_[size_t(l)],l==sel,selectedGain,anySolo,note,time,count,output,right);
            const float spent=std::chrono::duration<float>(std::chrono::steady_clock::now()-started).count();
            smoothedLoad_+=(spent*48000.f/float(count)-smoothedLoad_)*.002f;
            load.store(smoothedLoad_,std::memory_order_relaxed);
            float max=0;
            const bool dynamicsOn=masterDynamicsEnabled.load(std::memory_order_relaxed);
            const float targetMaster=std::clamp(masterOutput.load(std::memory_order_relaxed),0.f,1.f);
            const float change=(targetMaster-masterLevel_)/count;
            for(int i=0;i<count;++i) {
                masterLevel_+=change;
                float x=output[i],y=right[i];
                dynamics_.process(x,y,dynamicsOn);
                output[i]=std::clamp(x,-.95f,.95f)*masterLevel_;
                right[i]=std::clamp(y,-.95f,.95f)*masterLevel_;
                max=std::max(max,std::max(std::abs(output[i]),std::abs(right[i])));
            }
            masterLevel_=targetMaster;
            peak.store(max,std::memory_order_relaxed);
            output+=count;right+=count;n-=count;
        }
    }
private:
    struct Slot {
        std::atomic<Runtime*> pending{nullptr},retired{nullptr};
        std::atomic<bool> clear{false};
        Runtime *active=nullptr,*fading=nullptr;
        uint64_t generation=0;   // UI producer only
        int fade=240;
        bool fresh=false,hadKeys=false;
        std::atomic<float> patchGain{.25f};
        float smoothedGain=0;
        LayerMix mix;
        LayerInserts inserts;
        std::array<float,quantum> left{},right{},oldLeft{},oldRight{};
    };
    Slot& slot(int layer){return layers_[size_t(std::clamp(layer,0,layerCount-1))];}
    // Takes a newly published plan, or a clear request, at a block boundary.
    void swapIn(Slot& s,int) noexcept {
        if(s.fading||s.retired.load(std::memory_order_acquire))return;
        if(s.clear.exchange(false,std::memory_order_acq_rel)){
            if(s.active){s.fading=s.active;s.active=nullptr;s.fade=0;}
            return;
        }
        if(auto* next=s.pending.exchange(nullptr,std::memory_order_acq_rel)) {
            if(s.active && s.active->patchGeneration_==next->patchGeneration_){
                next->continueMovementFrom(*s.active);
                s.retired.store(s.active,std::memory_order_release);
                s.active=next;
            }else{s.fading=s.active;s.active=next;s.fade=0;s.fresh=true;}
        }
    }
    void renderLayer(Slot& s,bool isSelected,float selectedGain,bool anySolo,const Note& note,
                     const std::array<ClockFrame,quantum>& time,int count,float* output,float* right) noexcept {
        if(!s.active&&!s.fading){if(s.mix.running.load(std::memory_order_relaxed)){s.mix.reductionDb.store(0,std::memory_order_relaxed);s.inserts={};}s.mix.peak.store(0,std::memory_order_relaxed);s.mix.running.store(false,std::memory_order_relaxed);s.fresh=false;return;}
        const bool only=selectedOnly.load(std::memory_order_relaxed);
        if(only&&!isSelected&&!s.hadKeys&&s.smoothedGain<1e-5f){
            // Request 241: with Multi off, a layer that is not being edited fades out and then stops
            // rendering, so it costs no DSP. It resumes where the transport is when Multi is on again.
            if(s.fading){s.retired.store(s.fading,std::memory_order_release);s.fading=nullptr;}
            s.smoothedGain=0;if(s.mix.running.load(std::memory_order_relaxed)){s.mix.reductionDb.store(0,std::memory_order_relaxed);s.inserts={};}s.mix.peak.store(0,std::memory_order_relaxed);s.mix.running.store(false,std::memory_order_relaxed);return;
        }
        s.mix.running.store(true,std::memory_order_relaxed);
        const bool keyed=isSelected||(!only&&s.mix.keys.load(std::memory_order_relaxed));
        Note layerNote=keyed?note:Note{note.midi,.8f,false,false,note.bend,note.wheel};
        const NoteEventBlock* events=nullptr;
        if(keyed && s.fresh){
            // A new patch receives every key still held.
            layerNote.trigger=layerNote.gate;
            fresh_.begin(uint32_t(count));
            for(int k=0;k<128;++k)if(held_[size_t(k)]>0)fresh_.push({0,1,uint64_t(k)+1,NoteEventKind::On,k,held_[size_t(k)]});
            events=&fresh_;
        }else if(keyed)events=&keys_;
        else if(s.hadKeys){resetKeys_.begin(uint32_t(count));resetKeys_.push({0,1,0,NoteEventKind::Reset,0,0});events=&resetKeys_;}
        s.hadKeys=keyed;s.fresh=false;
        auto t=time;
        if(s.active)s.active->render(s.left.data(),s.right.data(),count,layerNote,t.data(),events);
        else{std::fill_n(s.left.data(),count,0.f);std::fill_n(s.right.data(),count,0.f);}
        if(s.fading){
            Note oldNote=layerNote;oldNote.trigger=false;oldNote.gate=false;
            for(int i=0;i<count;++i)t[size_t(i)]=time[size_t(i)],t[size_t(i)].playing=false;
            s.fading->render(s.oldLeft.data(),s.oldRight.data(),count,oldNote,t.data());
        }
        const auto& m=s.mix;
        const bool audible=!m.mute.load(std::memory_order_relaxed)&&(!anySolo||m.solo.load(std::memory_order_relaxed))
                           &&(isSelected||!selectedOnly.load(std::memory_order_relaxed));
        float level=m.level.load(std::memory_order_relaxed);if(!std::isfinite(level))level=0;
        float patch=isSelected?selectedGain:s.patchGain.load(std::memory_order_relaxed);if(!std::isfinite(patch))patch=0;
        const float target=audible?std::clamp(patch,0.f,1.f)*std::clamp(level,0.f,1.5f):0.f;
        float pan=m.pan.load(std::memory_order_relaxed);pan=std::isfinite(pan)?std::clamp(pan,-1.f,1.f):0.f;
        const float angle=(pan+1.f)*.78539816f,panLeft=std::cos(angle)*1.41421356f,panRight=std::sin(angle)*1.41421356f;
        s.inserts.prepare(!only && m.lowCut.load(), m.cutoffHz.load(),
                          !only && m.compress.load(), m.thresholdDb.load());
        float max=0;
        for(int i=0;i<count;++i){
            s.fade=std::min(240,s.fade+1);
            const float mixIn=float(s.fade)/240.f;
            s.smoothedGain+=(target-s.smoothedGain)*.004f;
            float x=s.left[size_t(i)]*mixIn+(s.fading?s.oldLeft[size_t(i)]*(1-mixIn):0.f);
            float y=s.right[size_t(i)]*mixIn+(s.fading?s.oldRight[size_t(i)]*(1-mixIn):0.f);
            // Guard the stateful inserts as well as the master against invalid module output.
            if(!std::isfinite(x))x=0;
            if(!std::isfinite(y))y=0;
            s.inserts.process(x,y);
            x = x*s.smoothedGain*panLeft;
            y = y*s.smoothedGain*panRight;
            output[i]+=std::isfinite(x)?x:0.f;right[i]+=std::isfinite(y)?y:0.f;
            max=std::max(max,std::max(std::abs(x),std::abs(y)));
        }
        if(s.fading && s.fade>=240){s.retired.store(s.fading,std::memory_order_release);s.fading=nullptr;}
        s.mix.peak.store(max,std::memory_order_relaxed);
        s.mix.reductionDb.store(s.inserts.reduction(),std::memory_order_relaxed);
    }
    void applyAudition(Note& note,std::array<ClockFrame,quantum>& time,int count,float bpm) noexcept {
        const auto request=auditionRequest_.load(std::memory_order_acquire);
        const auto* active=layers_[size_t(selectedLayer())].active;
        if(!request || !active || (request>>1)!=active->patchGeneration_){releaseAuditionKey();return;}
        if(request!=lastAudition_){
            lastAudition_=request;
            auditionFrame_=0;
            auditionClock_.tempo(bpm);auditionClock_.seek(0);auditionClock_.play(true);
        }
        constexpr int second=48000;
        if(auditionFrame_>=3*second){releaseAuditionKey();return;}
        if(request&1){
            if(playing.load(std::memory_order_relaxed)){auditionFrame_=3*second;return;}
            for(int i=0;i<count;++i)time[i]=auditionClock_.next();
        }else{
            constexpr int pitches[]={57,60,64};
            const int step=auditionFrame_/second,within=auditionFrame_%second;
            // Device callbacks can end partway through a quantum. Trigger on the
            // first block of each step even when its first sample straddles the beat.
            note.midi=pitches[step];note.velocity=.8f;note.gate=within<38400;
            note.trigger=step!=auditionStep_ || auditionFrame_==0;
            auditionStep_=step;
            // Request 206: voice groups (the analog pads) play from key events, not the mono note.
            if(note.trigger){releaseAuditionKey();keys_.push({0,1,uint64_t(note.midi)+1,NoteEventKind::On,note.midi,.8f});auditionKey_=note.midi;}
            else if(!note.gate)releaseAuditionKey();
        }
        auditionFrame_+=count;
    }
    std::atomic<uint64_t> auditionRequest_{0};
    uint64_t lastAudition_=0;
    int auditionFrame_=0,auditionStep_=-1,auditionKey_=-1;
    void releaseAuditionKey() noexcept {
        if(auditionKey_<0)return;
        keys_.push({0,1,uint64_t(auditionKey_)+1,NoteEventKind::Off,auditionKey_,0.f});auditionKey_=-1;
    }
    SampleClock auditionClock_;
    struct Key { uint8_t pitch=0,kind=0; float velocity=0; };
    void pushKey(uint8_t pitch,uint8_t kind,float velocity) noexcept {
        const auto head=keyHead_.load(std::memory_order_relaxed);
        if(head-keyTail_.load(std::memory_order_acquire)>=ring_.size())return;
        ring_[head%ring_.size()]={pitch,kind,std::isfinite(velocity)?std::clamp(velocity,0.f,1.f):.8f};
        keyHead_.store(head+1,std::memory_order_release);
    }
    void drainKeys() noexcept {
        auto tail=keyTail_.load(std::memory_order_relaxed);
        const auto head=keyHead_.load(std::memory_order_acquire);
        for(;tail!=head;++tail){
            const auto key=ring_[tail%ring_.size()];
            if(key.kind==3){held_.fill(0);keys_.push({0,1,0,NoteEventKind::Reset,0,0});continue;}
            const bool on=key.kind==2;
            held_[key.pitch]=on?std::max(key.velocity,.001f):0.f;
            keys_.push({0,1,uint64_t(key.pitch)+1,on?NoteEventKind::On:NoteEventKind::Off,int(key.pitch),key.velocity});
        }
        keyTail_.store(tail,std::memory_order_release);
    }
    std::array<Key,256> ring_{};
    std::atomic<uint64_t> keyHead_{0},keyTail_{0};
    std::array<float,128> held_{};
    NoteEventBlock keys_,fresh_,resetKeys_;
    std::array<Slot,layerCount> layers_;
    SampleClock clock_;
    bool hostClock_ = false;
    std::atomic<uint64_t> restart_{0};
    uint64_t seenRestart_=0;float lastTempo_=120;
    std::atomic<uint64_t> packed_{48<<1};
    uint64_t serial_=0,seen_=0;
    MasterDynamics dynamics_;
    float smoothedLoad_=0, masterLevel_=1;
};

// Bounded, causal 32-tap / 256-phase windowed-sinc output conversion. Tables
// prepared off-thread; no callback allocation or locks. ~16 internal samples
// latency. Fixed-rate DSP keeps its pitch and drum timing at every device rate.
class OutputConverter {
public:
    void prepare(double deviceRate) {
        if(!std::isfinite(deviceRate)||deviceRate<8000||deviceRate>384000)
            throw std::invalid_argument("Unsupported device sample rate");
        ratio_=48000/deviceRate;position_=0;write_=0;index_=available_=0;history_.fill(0);historyRight_.fill(0);
        const double cutoff=.46*std::min(1.,deviceRate/48000);
        for(int phase=0;phase<256;++phase) {
            double sum=0;
            for(int k=0;k<32;++k) {
                const double distance=k+phase/256.-15;
                const double x=2*cutoff*distance;
                const double sinc=std::abs(x)<1e-10?1:std::sin(3.141592653589793*x)/(3.141592653589793*x);
                const double window=.5+.5*std::cos(3.141592653589793*distance/16);
                table_[phase][k]=float(2*cutoff*sinc*window);sum+=table_[phase][k];
            }
            for(auto& c:table_[phase])c/=float(sum);
        }
    }
    void render(Player& player,float* out,int frames) noexcept {
        std::array<float,quantum> right;
        while(frames>0){const int n=std::min(frames,quantum);render(player,out,right.data(),n);out+=n;frames-=n;}
    }
    void render(Player& player,float* out,float* right,int frames, bool stopAtBoundary=false) noexcept {
        const bool dynamicsOn=player.masterDynamicsEnabled.load(std::memory_order_relaxed);
        for(int i=0;i<frames;++i) {
            while(position_>=0) {
                if(index_==available_) {
                    // A host MIDI or transport event may follow the last output frame.
                    available_=stopAtBoundary ? std::clamp(int(std::min(double(quantum),
                        std::floor(position_ + (frames-1-i)*ratio_) + 1)),1,quantum) : quantum;
                    player.render(block_.data(),blockRight_.data(),available_);
                    index_=0;
                }
                write_=(write_+1)&31;history_[write_]=block_[index_];historyRight_[write_]=blockRight_[index_++];position_-=1;
            }
            const int phase=std::clamp(int((position_+1)*256),0,255);
            float sample=0,sampleRight=0;
            for(int k=0;k<32;++k){sample+=table_[phase][k]*history_[(write_-k)&31];sampleRight+=table_[phase][k]*historyRight_[(write_-k)&31];}
            if(!std::isfinite(sample))sample=0;
            if(!std::isfinite(sampleRight))sampleRight=0;
            if(dynamicsOn)MasterDynamics::limitDevicePeak(sample,sampleRight);
            out[i]=std::clamp(sample,-.95f,.95f);
            right[i]=std::clamp(sampleRight,-.95f,.95f);
            position_+=ratio_;
        }
    }
private:
    std::array<std::array<float,32>,256> table_{};
    std::array<float,32> history_{};
    std::array<float,32> historyRight_{};
    std::array<float,quantum> block_{};
    std::array<float,quantum> blockRight_{};
    double ratio_=1,position_=0;
    int write_=0,index_=0,available_=0;
};
} // namespace optisynth
