#pragma once
// Carillon (request 245): the 4ms SMR v5.1.1 firmware core, one instance per rack module.
// The generated fragments in third_party/4ms/smr are member functions of Core; the state
// below is the firmware's file-scope globals, in the same order as the upstream files.
// docs/research/modules/CARILLON.md describes the schedule and the host adaptations.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

// Match the firmware's arithmetic exactly: no fused multiply-adds (see tools/compare_smr_firmware.py).
#pragma STDC FP_CONTRACT OFF
#if defined(__clang__)
#pragma clang fp contract(off)
#endif

namespace optisynth::smr {

constexpr int NUM_FILTS=20,NUM_CHANNELS=6,NUMSCALES=11,NUMSCALEBANKS=20,NUM_ADCS=15,NUM_ADC3S=7;
constexpr int codec_BUFF_LEN=128,DMA_xfer_BUFF_LEN=codec_BUFF_LEN/2,STEREO_BUFSZ=DMA_xfer_BUFF_LEN/2,MONO_BUFSZ=STEREO_BUFSZ/2;
constexpr int SAMPLERATE=96000;

// Tables, unchanged from upstream (carillon_tables.cpp).
#define SMR_TABLE(name) extern const float name[231][3];
#define SMR_BANK(n) SMR_TABLE(filter_maxq_coefs_##n) SMR_TABLE(filter_bpre_coefs_##n##_800Q) SMR_TABLE(filter_bpre_coefs_##n##_2Q)
SMR_BANK(Major) SMR_BANK(Minor) SMR_BANK(western_eq) SMR_BANK(western_twointerval_eq) SMR_BANK(twelvetone) SMR_BANK(diatonic_eq)
SMR_BANK(western) SMR_BANK(western_twointerval) SMR_BANK(diatonic_just) SMR_BANK(indian) SMR_BANK(shrutis) SMR_BANK(mesopotamian)
SMR_BANK(gamelan) SMR_BANK(alpha_spread2) SMR_BANK(alpha_spread1) SMR_BANK(gammaspread1) SMR_BANK(17ET) SMR_BANK(bohlen_pierce) SMR_BANK(B296)
#undef SMR_BANK
#undef SMR_TABLE
extern float exp_4096[4096];
extern float exp_1voct[4096];
extern float log_4096[4096];
extern uint32_t twopass_calibration[3380];

// ARM VCVT saturates float-to-int conversion; C leaves overflow undefined.
inline int32_t smr_sat_add(int32_t acc,float add){
    const float x=float(acc)+add;
    if(!(x==x))return 0;
    if(x>=2147483648.f)return INT32_MAX;
    if(x<-2147483648.f)return INT32_MIN;
    return int32_t(x);
}

struct Core {
    // ---- constants (globals.h, params.h, filter.h, dig_inouts.h, lpf.h), single-precision as built ----
    static constexpr int SHOW_CLIPPING=0,DONT_SHOW_CLIPPING=1;
    static constexpr int32_t SLIDER_CLIP_LEVEL=0x50000000,INPUT_LED_CLIP_LEVEL=0x58000000;
    enum Filter_Modes { TWOPASS=2, ONEPASS=3 };
    enum Filter_Types { BPRE, MAXQ };
    static constexpr int PRE=0,POST=1;
    enum UI_Modes { PLAY, CHANGE_SCALE, PRE_SELECT_PARAMS, SELECT_PARAMS, PRE_EDIT_COLORS, EDIT_COLORS, EDIT_SCALES };
    enum Env_Out_Modes { ENV_SLOW, ENV_FAST, ENV_TRIG, ENV_VOLTOCT };
    static constexpr float FREQNUDGE_LPF=0.995f,FREQCV_LPF=0.99f,NUDGEPOT_MIN_CHANGE=0.0029304029304f;
    static constexpr int BASE_TRACKOFFSET=(-11),DISPLAYTIME_NUDGEBOTHSIDES=25000,DISPLAYTIME_NUDGEONESIDE=12000;
    static constexpr float CHANNEL_LEVEL_MIN_LPF=0.75f,QPOT_LPF=0.95f,QCV_LPF=0.95f,SCALECV_LPF=0.99f;
    static constexpr int QPOT_MIN_CHANGE=100,SPREAD_ADC_HYSTERESIS=75;
    static constexpr int CROSSFADE_POINT=4095*2/3,CROSSFADE_WIDTH=1800;
    static constexpr int CF_MIN=CROSSFADE_POINT-CROSSFADE_WIDTH/2,CF_MAX=CROSSFADE_POINT+CROSSFADE_WIDTH/2;
    static constexpr int MORPH_ADC=0,QVAL_ADC=1,LEVEL_ADC_BASE=2,FREQNUDGE1_ADC=8,FREQNUDGE6_ADC=9,SCALE_ADC=10,
                         SPREAD_ADC=11,ROTCV_ADC=12,FREQCV1_ADC=13,FREQCV6_ADC=14,QPOT_ADC=0,SLIDER_ADC_BASE=1;
    static constexpr int MAX_FIR_LPF_SIZE=40;
    enum AnalogPolarity { AP_UNIPOLAR, AP_BIPOLAR };
    struct o_analog {
        uint16_t raw_val; float lpf_val; int16_t bracketed_val; uint16_t iir_lpf_size; uint16_t fir_lpf_size;
        int16_t bracket_size; AnalogPolarity polarity; int32_t fir_lpf[MAX_FIR_LPF_SIZE]; uint32_t fir_lpf_i;
    };

    // ---- hardware stand-ins: what the ADCs, switches and LED pins would read or receive ----
    uint16_t adc_buffer[NUM_ADCS]{},potadc_buffer[NUM_ADC3S]{};
    bool sw_env_pre=false,sw_mod135_single=false,sw_mod246_single=false,sw_scale_rotation=false,sw_cvlag=false;
    bool sw_env_fast=true,sw_env_slow=false,sw_rotary=false;
    uint32_t envout_cc[NUM_CHANNELS]{};
    uint8_t do_LOCK135=0,do_LOCK246=0,flag_update_LED_ring=0;
    UI_Modes ui_mode=PLAY;
    uint8_t slider_led_mode=SHOW_CLIPPING;
    static constexpr uint32_t slider_led[6]={1,2,4,8,16,32};
    float user_scalebank[231]{};

    // ---- filter.c ----
    int32_t left_buffer[MONO_BUFSZ]{},right_buffer[MONO_BUFSZ]{},filtered_buffer[MONO_BUFSZ]{},filtered_bufferR[MONO_BUFSZ]{};
    float* c_hiq[6]{};
    float* c_loq[6]{};
    float buf_a[NUM_CHANNELS][NUMSCALES][NUM_FILTS][3]{};
    float buf[NUM_CHANNELS][NUMSCALES][NUM_FILTS][3]{};
    float comp_gain[6]{};
    float filter_out[NUM_FILTS][MONO_BUFSZ]{};
    Filter_Types new_filter_type{};
    Filter_Modes new_filter_mode{};
    uint8_t filter_type_changed=0,filter_mode_changed=0;
    // ---- rotation.c ----
    int8_t motion_fadeto_note[NUM_CHANNELS]{},motion_fadeto_scale[NUM_CHANNELS]{},motion_rotate=0;
    int8_t motion_spread_dest[NUM_CHANNELS]{},motion_spread_dir[NUM_CHANNELS]{},motion_notejump=0;
    int8_t motion_scale_dest[NUM_CHANNELS]{},motion_scalecv_overage[NUM_CHANNELS]{};
    float motion_morphpos[NUM_CHANNELS]{},f_morph=0;
    int8_t spread=0;
    float rot_dir[6]{};
    // ---- params.c ----
    Filter_Types filter_type=MAXQ;
    Filter_Modes filter_mode=TWOPASS;
    uint16_t old_adc_buffer[NUM_ADCS]{},old_potadc_buffer[NUM_ADC3S]{};
    float trackcomp[2]={1.0f,1.0f};
    int16_t trackoffset[2]={0,0};
    float freq_nudge[NUM_CHANNELS]={1.0f,1.0f};
    uint8_t ongoing_coarse_tuning[2]{},ongoing_fine_tuning[2]{};
    uint32_t fine_tuning_timeout[2]={0,0};
    float coarse_adj_led[NUM_CHANNELS]{};
    float coarse_adj[NUM_CHANNELS]={1.0f,1.0f,1.0f,1.0f,1.0f,1.0f};
    float freq_shift[NUM_CHANNELS]{};
    uint16_t mod_mode_135=0,mod_mode_246=0;
    uint8_t fine_timer[2]={1,1};
    float t_fo=0,t_fe=0;
    float f_nudge_odds=1,f_nudge_evens=1;
    o_analog freq_jack_conditioning[2]{};
    uint8_t lock[NUM_CHANNELS]{},lock_pressed[NUM_CHANNELS]{},lock_up[NUM_CHANNELS]{};
    uint32_t lock_down[NUM_CHANNELS]{};
    uint8_t num_clear_coarse_staged=0,already_handled_lock_release[NUM_CHANNELS]{};
    uint32_t env_prepost_mode=POST;
    int saved_envled_state[NUM_CHANNELS]={0b0001100,0b0001100,0b0001100,0b0001100,0b0001100,0b0001100};
    int cur_envled_state=0,fine_envled=0;
    Env_Out_Modes env_track_mode=ENV_SLOW;
    float envspeed_attack=0,envspeed_decay=0;
    uint16_t rotate_to_next_scale=0;
    uint32_t freqblock=0;
    int num_freq_blocked=0,rotary_switch_b=0;
    float channel_level[NUM_CHANNELS]{};
    float CHANNEL_LEVEL_LPF=0;
    uint32_t qval[NUM_CHANNELS]{};
    float qval_goal[NUM_CHANNELS]{};
    uint32_t qvalcv=0,qvalpot=0;
    uint8_t q_locked[NUM_CHANNELS]{},user_turned_Q_pot=0;
    uint8_t note[NUM_CHANNELS]{},scale[NUM_CHANNELS]{},scale_bank[NUM_CHANNELS]{};
    // ---- envout_pwm.c ----
    uint32_t ENVOUT_PWM[NUM_CHANNELS]{};
    float ENVOUT_preload[NUM_CHANNELS]{};
    float voltoct_pwm_tracking=1.0f;
    float stored_trigger_level[NUM_CHANNELS]{};

    // ---- function-scope statics, hoisted by the importer ----
#include "../../third_party/4ms/smr/smr_filter_state.inc"
#include "../../third_party/4ms/smr/smr_rotation_state.inc"
#include "../../third_party/4ms/smr/smr_params_state.inc"
#include "../../third_party/4ms/smr/smr_envout_state.inc"
#include "../../third_party/4ms/smr/smr_user_scales.inc"

    // ---- hardware macros the fragments read ----
#define ENV_MODE (sw_env_pre)
#define MOD135 (sw_mod135_single)
#define MOD246 (sw_mod246_single)
#define RANGE_MODE (sw_scale_rotation)
#define CVLAG (sw_cvlag)
#define ENVSPEEDFAST (sw_env_fast)
#define ENVSPEEDSLOW (sw_env_slow)
#define ROTARY_SW (sw_rotary)
#define LED_SLIDER_ON(x) ((void)(x))
#define LED_CLIPL_ON ((void)0)
#define LED_CLIPL_OFF ((void)0)
#define LED_CLIPR_ON ((void)0)
#define LED_CLIPR_OFF ((void)0)
#define LOCKLED_ON(x) ((void)(x))
#define LOCKLED_OFF(x) ((void)(x))
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#endif
#include "../../third_party/4ms/smr/smr_lpf.inc"
#include "../../third_party/4ms/smr/smr_audio_util.inc"
#include "../../third_party/4ms/smr/smr_rotation.inc"
#include "../../third_party/4ms/smr/smr_params.inc"
#include "../../third_party/4ms/smr/smr_envout.inc"
#include "../../third_party/4ms/smr/smr_filter.inc"
#if defined(__clang__)
#pragma clang diagnostic pop
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
#undef LOCKLED_ON
#undef LOCKLED_OFF
#undef ENV_MODE
#undef MOD135
#undef MOD246
#undef RANGE_MODE
#undef CVLAG
#undef ENVSPEEDFAST
#undef ENVSPEEDSLOW
#undef ROTARY_SW
#undef LED_SLIDER_ON
#undef LED_CLIPL_ON
#undef LED_CLIPL_OFF
#undef LED_CLIPR_ON
#undef LED_CLIPR_OFF

    // ---- boot, as main() does before the audio interrupt starts ----
    void boot(){
        set_default_param_values();
        for(int j=0;j<NUMSCALES;j++)for(int i=0;i<NUM_FILTS+1;i++)user_scalebank[i+j*21]=DEFAULT_user_scalebank[i];
        spread=int8_t((adc_buffer[SPREAD_ADC]>>8)+1);
        init_freq_lpf();
    }

    // ---- one codec block: 16 frames at 96 kHz (64 int16 words in, 64 out) ----
    // Main-loop work runs once per block; the TIM10 (168 MHz / 8196) and TIM9 (168 MHz / 30001)
    // interrupts run at block start as many times as their periods elapse in 16 samples (28 000 cycles).
    uint32_t tim10_cycles=0,tim9_cycles=0;
    void run_block(int16_t* codecIn,int16_t* codecOut){
        param_read_switches();
        process_lock_jacks();
        const int8_t t_spread=read_spread();
        if(t_spread!=-1)update_spread(t_spread);
        process_rotateCV();
        process_scaleCV();
        for(tim10_cycles+=28000;tim10_cycles>=8196;tim10_cycles-=8196){param_read_freq();update_motion();}
        for(tim9_cycles+=28000;tim9_cycles>=30001;tim9_cycles-=30001)update_ENVOUT_PWM();
        // BpRe has no tables for the custom bank: the firmware would read past user_scalebank (undefined).
        // Apply the firmware's own fallback for banks without BpRe tables instead (CARILLON.md).
        if((filter_type_changed?new_filter_type:filter_type)==BPRE && filter_mode!=TWOPASS)
            for(int i=0;i<NUM_CHANNELS;i++)if(scale_bank[i]==NUMSCALEBANKS-1){change_filter_type(MAXQ);break;}
        process_audio_block(codecIn,codecOut,0);
    }

    // ---- host controls: direct equivalents of the hardware gestures (CARILLON.md) ----
    // ROTATE release in PLAY mode: unlocked channels join the hovered bank.
    void select_bank(int bank){
        for(int i=0;i<NUM_CHANNELS;i++)if(lock[i]!=1)scale_bank[i]=uint8_t(std::clamp(bank,0,NUMSCALEBANKS-1));
    }
    // Lock button release in PLAY mode (process_lock_buttons).
    void toggle_lock(int i){
        if(lock[i]==0){lock[i]=1;motion_spread_dir[i]=0;}
        else{lock[i]=0;q_locked[i]=0;}
    }
    // Lock held while turning RES (param_read_q): the channel keeps this Q.
    void q_lock(int i,float qpot){q_locked[i]=1;qval_goal[i]=qpot;}
    // Lock held while turning Freq Nudge (param_read_freq): -6..+6 semitones, the firmware's constants.
    void transpose(int i,int semitones){
        static constexpr float up[7]={1.0f,1.05946309436f,1.12246204831f,1.189207115f,1.25992104989f,1.33483985417f,1.41421356237f};
        const int s=std::clamp(semitones,-6,6);
        coarse_adj[i]=s>=0?up[s]:1.0f/up[-s];
        param_read_freq__saved_coarse_adj[i]=coarse_adj[i];
        if(lock[i])freq_nudge[i]=(i&1?f_nudge_evens:f_nudge_odds)*coarse_adj[i];
    }
    // Lock held while tapping ROTATE (process_freq_blocks): forbid or allow the channel's note.
    void forbid(int i){
        if(!(freqblock&(1u<<note[i]))&&num_freq_blocked<14){freqblock|=(1u<<note[i]);num_freq_blocked+=1;}
        else if(freqblock&(1u<<note[i])){freqblock&=~(1u<<note[i]);num_freq_blocked-=1;}
    }
    void clear_forbidden(){freqblock=0;num_freq_blocked=0;}
    // System mode: Two-pass, One-pass or BpRe.
    void select_filter(int which){
        filter_mode=which==0?TWOPASS:ONEPASS;
        change_filter_type(which==2?BPRE:MAXQ);
    }
    // Fast | Trig | Slow switch, with ROTATE held for 1V/oct (param_read_switches).
    void select_env_mode(Env_Out_Modes m){
        sw_env_fast=m==ENV_FAST||m==ENV_VOLTOCT;sw_env_slow=m==ENV_SLOW;
        if(m==env_track_mode)return;
        env_track_mode=m;
        if(m==ENV_FAST||m==ENV_VOLTOCT){envspeed_attack=0.9990f;envspeed_decay=0.9991f;}
        else if(m==ENV_SLOW){envspeed_attack=0.9995f;envspeed_decay=0.9999f;}
        else{envspeed_attack=0.0f;envspeed_decay=0.0f;}
    }
};
} // namespace optisynth::smr
