#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace optisynth::dld {
#include "../../third_party/4ms/dld/equal_pow_pan_padded.h"

// DLD v5 runs two codecs and a common 32 MiB SDRAM. Keep logical STM32
// addresses (including zero as the upstream queue sentinel) inside each rack.
struct Core {
    static constexpr unsigned NUM_CHAN=2,codec_BUFF_LEN=32;
    static constexpr unsigned SDRAM_BASE=0xd0000000,LOOP_SIZE=0x1000000;
    static constexpr double AUTO_MUTE_ATTACK=.02,AUTO_MUTE_DECAY=.02;
    enum {TIME,LEVEL,REGEN,MIX_DRY,MIX_WET,NUM_PARAMS};
    enum {INF,REV,PING_LOCKED,SEND_RETURN_BEFORE_LOOP,NUM_CHAN_MODES};
    enum {INF_OFF,INF_ON,INF_TRANSITIONING_OFF,INF_TRANSITIONING_ON};
    enum {AUTO_MUTE,SOFTCLIP,RUNAWAYDC_BLOCK,CALIBRATE,NUM_GLOBAL_MODES};
    enum {FAST_FADE_SAMPLES,SLOW_FADE_SAMPLES,FAST_FADE_INCREMENT,SLOW_FADE_INCREMENT,NUM_GLOBAL_PARAMS};
    float param[2][NUM_PARAMS]{},global_param[NUM_GLOBAL_PARAMS]{};
    uint8_t mode[2][NUM_CHAN_MODES]{},global_mode[NUM_GLOBAL_MODES]{};
    uint8_t flag_pot_changed_revdown[2]{},flag_inf_change[2]{};
    int16_t CODEC_DAC_CALIBRATION_DCOFFSET[4]{};
    uint8_t auto_muting_main_state[2]{},auto_muting_aux_state[2]{};
    float auto_muting_main_fade[2]{},auto_muting_aux_fade[2]{};
    uint32_t loopClockFrames[2]{};
    std::vector<int16_t> ram;

    void initialise(){
        ram.resize(LOOP_SIZE); // Two channels of LOOP_SIZE bytes each.
        global_mode[SOFTCLIP]=global_mode[RUNAWAYDC_BLOCK]=global_mode[AUTO_MUTE]=1;
        global_param[FAST_FADE_SAMPLES]=global_param[SLOW_FADE_SAMPLES]=196;
        global_param[FAST_FADE_INCREMENT]=global_param[SLOW_FADE_INCREMENT]=1.f/50;
        ping_time=24000;
        for(auto& p:param)p[TIME]=1;
        audio_buffer_init();
    }
    void reset_loopled_tmr(uint8_t ch){loopClockFrames[ch]=0;}
    void memory_clear(uint8_t ch){
        auto first=ram.begin()+ch*(LOOP_SIZE/2);
        std::fill_n(first,LOOP_SIZE/2,0);
    }
    int16_t& word(uint32_t address,uint8_t ch){
        auto index=((address-LOOP_RAM_BASE[ch])&(LOOP_SIZE-1))/2;
        return ram[ch*(LOOP_SIZE/2)+index];
    }
    uint32_t advance(uint32_t address,uint8_t ch,bool backward){
        return backward?dec_addr(address,ch):inc_addr(address,ch);
    }
    uint32_t memory_read(uint32_t* head,uint8_t ch,int32_t* block,unsigned count,uint32_t target,bool back){
        bool crossed=false;
        for(unsigned i=0;i<count;++i){
            block[i]=word(head[ch],ch);head[ch]=advance(head[ch],ch,back);crossed|=head[ch]==target;
        }
        return crossed;
    }
    void memory_write(uint32_t* head,uint8_t ch,const int32_t* block,unsigned count,bool back){
        for(unsigned i=0;i<count;++i){word(head[ch],ch)=int16_t(block[i]);head[ch]=advance(head[ch],ch,back);}
    }
    void memory_fade_write(uint32_t* head,uint8_t ch,const int32_t* block,unsigned count,bool back,float fade){
        for(unsigned i=0;i<count;++i){
            auto& sample=word(head[ch],ch);sample=int16_t(block[i]*fade+sample*(1.0-fade));
            head[ch]=advance(head[ch],ch,back);
        }
    }
#include "../../third_party/4ms/dld/compressor.inc"
#include "../../third_party/4ms/dld/looping_delay.inc"
};
} // namespace optisynth::dld
