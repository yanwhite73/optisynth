#pragma once
#include "runtime.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <stdexcept>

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

// Single UI producer / audio consumer. No deletion in the audio callback.
// Caller must stop audio before destruction. A 5 ms crossfade retires old plans.
class Player {
public:
    ~Player() { delete active_;delete fading_;delete pending_.load();delete retired_.load(); }
    void publish(std::unique_ptr<Runtime> next,bool movementEdit=false) {
        if(!movementEdit){cancelAudition();++generation_;}
        next->patchGeneration_=generation_;
        delete pending_.exchange(next.release());collect();
    }
    void collect() { delete retired_.exchange(nullptr); }
    // Bind the preview to the published rack. A previous rack may still be fading
    // when the UI requests an audition, so its start is timed by the audio consumer.
    void auditionGenerated(bool sequenced) noexcept {
        if((sequenced && playing.load()) || (!sequenced && (packed_.load() & 1)))return;
        auditionRequest_.store((generation_<<1) | uint64_t(sequenced),std::memory_order_release);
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
    std::atomic<float> gain{.25f};
    std::atomic<bool> masterDynamicsEnabled{true};
    std::atomic<float> peak{0};
    std::atomic<float> tempo{120};
    std::atomic<bool> playing{false};
    std::atomic<double> beat{0};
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
            if(bpm!=lastTempo_){clock_.tempo(bpm);lastTempo_=bpm;}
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
            if(!fading_ && !retired_.load(std::memory_order_acquire)) {
                if(auto* next=pending_.exchange(nullptr,std::memory_order_acq_rel)) {
                    if(active_ && active_->patchGeneration_==next->patchGeneration_){
                        next->continueMovementFrom(*active_);
                        retired_.store(active_,std::memory_order_release);
                        active_=next;
                    }else{
                        fading_=active_;active_=next;fade_=0;note.trigger=note.gate;
                        // A new patch receives every key still held.
                        keys_.begin(uint32_t(count));
                        for(int k=0;k<128;++k)if(held_[size_t(k)]>0)keys_.push({0,1,uint64_t(k)+1,NoteEventKind::On,k,held_[size_t(k)]});
                    }
                }
            }
            std::fill_n(output,count,0.f);
            std::fill_n(right,count,0.f);
            const auto started=std::chrono::steady_clock::now();
            applyAudition(note,time,count,bpm);
            if(active_)active_->render(output,right,count,note,time.data(),&keys_);
            if(fading_) {
                Note oldNote=note;oldNote.trigger=false;oldNote.gate=false;
                for(int i=0;i<count;++i)time[i].playing=false;
                fading_->render(old_.data(),oldRight_.data(),count,oldNote,time.data());
            }
            const float spent=std::chrono::duration<float>(std::chrono::steady_clock::now()-started).count();
            smoothedLoad_+=(spent*48000.f/float(count)-smoothedLoad_)*.002f;
            load.store(smoothedLoad_,std::memory_order_relaxed);
            float max=0;
            const bool dynamicsOn=masterDynamicsEnabled.load(std::memory_order_relaxed);
            float target=gain.load(std::memory_order_relaxed);
            if(!std::isfinite(target))target=0;
            target=std::clamp(target,0.f,1.f);
            for(int i=0;i<count;++i) {
                fade_=std::min(240,fade_+1);
                const float mix=fade_/240.f;
                float x=output[i]*mix+(fading_?old_[i]*(1-mix):0);
                smoothedGain_ += (target-smoothedGain_)*.004f;
                x*=smoothedGain_;
                float y=(right[i]*mix+(fading_?oldRight_[i]*(1-mix):0))*smoothedGain_;
                dynamics_.process(x,y,dynamicsOn);
                output[i]=std::clamp(x,-.95f,.95f);
                right[i]=std::clamp(y,-.95f,.95f);
                max=std::max(max,std::max(std::abs(output[i]),std::abs(right[i])));
            }
            if(fading_ && fade_>=240) { retired_.store(fading_,std::memory_order_release);fading_=nullptr; }
            peak.store(max,std::memory_order_relaxed);
            output+=count;right+=count;n-=count;
        }
    }
private:
    void applyAudition(Note& note,std::array<ClockFrame,quantum>& time,int count,float bpm) noexcept {
        const auto request=auditionRequest_.load(std::memory_order_acquire);
        if(!request || !active_ || (request>>1)!=active_->patchGeneration_){releaseAuditionKey();return;}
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
    NoteEventBlock keys_;
    std::atomic<Runtime*> pending_{nullptr},retired_{nullptr};
    Runtime *active_=nullptr,*fading_=nullptr;
    uint64_t generation_=0; // UI producer only
    SampleClock clock_;
    std::atomic<uint64_t> restart_{0};
    uint64_t seenRestart_=0;float lastTempo_=120;
    std::atomic<uint64_t> packed_{48<<1};
    uint64_t serial_=0,seen_=0;
    int fade_=0;
    MasterDynamics dynamics_;
    float smoothedGain_=0,smoothedLoad_=0;
    std::array<float,quantum> old_{};
    std::array<float,quantum> oldRight_{};
};

// Bounded, causal 32-tap / 256-phase windowed-sinc output conversion. Tables
// prepared off-thread; no callback allocation or locks. ~16 internal samples
// latency. Fixed-rate DSP keeps its pitch and drum timing at every device rate.
class OutputConverter {
public:
    void prepare(double deviceRate) {
        if(!std::isfinite(deviceRate)||deviceRate<8000||deviceRate>384000)
            throw std::invalid_argument("Unsupported device sample rate");
        ratio_=48000/deviceRate;position_=0;write_=0;index_=quantum;history_.fill(0);historyRight_.fill(0);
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
    void render(Player& player,float* out,float* right,int frames) noexcept {
        const bool dynamicsOn=player.masterDynamicsEnabled.load(std::memory_order_relaxed);
        for(int i=0;i<frames;++i) {
            while(position_>=0) {
                if(index_==quantum) { player.render(block_.data(),blockRight_.data(),quantum);index_=0; }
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
    int write_=0,index_=quantum;
};
} // namespace optisynth
