#!/usr/bin/env python3
"""Compare Carillon's firmware core with an independent build of pinned 4ms/SMR (request 245).

Reference: the pristine upstream files (filter.c, rotation.c, params.c, envout_pwm.c, lpf.c,
audio_util.c) at REVISION, built as C with GCC and the firmware's -fsingle-precision-constant.
Stub headers turn GPIO pins and timer registers into plain memory. The only source changes:
hardware set-up functions are deleted, the power-on Freq Nudge wake-up gate starts open, and the
ARM `usat` instruction is written in C (the same rules 5 and 6 as tools/import_smr_firmware.py).

Port: optisynth::smr::Core (src/modular/carillon_firmware.h), built as C++ with clang.

Both read the same scenario scripts, run the same schedule (main loop, TIM10 and TIM9 work at the
start of each 16-sample block), and write every codec output word and Env Out value. The script
reports the first difference or the matching SHA-256.

Usage: tools/compare_smr_firmware.py <local clone of github.com/4ms/SMR> [--gcc gcc-15]
"""
import argparse
import hashlib
import re
import subprocess
import tempfile
from pathlib import Path

REVISION = '79bc953bb4b9cf47614d317b4ba9fc9f615c43ea'
ROOT = Path(__file__).resolve().parents[1]

STM32_STUB = r'''#pragma once
#include <stdint.h>
#include <stddef.h>
#define __IO volatile
typedef struct { volatile uint32_t IDR, ODR; volatile uint16_t BSRRL, BSRRH; } GPIO_TypeDef;
typedef struct { volatile uint32_t CCR1, CCR2, CCR3, CCR4, ARR; } TIM_TypeDef;
extern GPIO_TypeDef stubGPIO[7];
extern TIM_TypeDef stubTIM1, stubTIM3;
#define GPIOA (&stubGPIO[0])
#define GPIOB (&stubGPIO[1])
#define GPIOC (&stubGPIO[2])
#define GPIOD (&stubGPIO[3])
#define GPIOE (&stubGPIO[4])
#define GPIOF (&stubGPIO[5])
#define GPIOG (&stubGPIO[6])
#define TIM1 (&stubTIM1)
#define TIM3 (&stubTIM3)
''' + ''.join(f'#define GPIO_Pin_{i} 0x{1 << i:04x}\n' for i in range(16))

# Parsed by both drivers. One command per line: "<block> <command> <args...>", ending with "end".
SCENARIOS = {
    'noise-drone': [
        '0 in 1 6000000', '0 pot 0 2400', '0 adc 0 1200',
        *[f'0 pot {1 + c} {900 + 500 * c}' for c in range(6)],
        '1200 pot 0 3900', '2400 pot 0 4095', '3600 end 3600'],
    'struck-chords': [
        '0 in 2 90000000 2400', '0 pot 0 3000', '0 adc 0 2600', *[f'0 pot {1 + c} 3800' for c in range(6)],
        '300 rot 1', '301 rot 1', '302 rot 1', '900 adc 11 1500', '1500 scl 1', '1900 bank 6', '2300 rot -1',
        '2600 adc 0 200', '2700 bank 13', '2800 scl -1', '3000 pot 0 3700', '3600 end 3600'],
    'cv-sequencing': [
        '0 in 3 40000000 480', '0 pot 0 2000', '0 adc 0 900', *[f'0 pot {1 + c} 3500' for c in range(6)],
        '200 adc 12 1000', '500 adc 12 2600', '800 adc 12 300', '1100 adc 10 2000', '1400 adc 10 4000',
        '1500 sw range 1', '1600 rot 1', '1601 rot 1', '1602 rot 1', '1603 rot 1', '1900 adc 10 100',
        '2000 sw range 0', '2600 end 2600'],
    'locks-and-tuning': [
        '0 in 1 30000000', '0 pot 0 3300', '0 adc 0 700', *[f'0 pot {1 + c} 3000' for c in range(6)],
        '100 lock 2', '120 rot 1', '200 qlock 4 1200', '260 pot 0 3950', '400 tr 1 4', '410 tr 2 -3', '420 tr 5 6',
        '500 forbid 0', '520 rot 1', '540 rot 1', '700 adc 8 2500', '800 adc 9 1200', '900 sw mod135 1',
        '1000 sw mod246 1', '1100 adc 8 200', '1200 lock 2', '1250 lock 4', '1300 rot -1', '1400 clearforbid',
        '1500 adc 13 1500', '1600 adc 14 3000', '1800 sw mod135 0', '1900 adc 13 400', '2000 ljack 0',
        '2100 ljack 1', '2200 rot 1', '2300 adc 11 3000', '2600 end 2600'],
    'filter-types': [
        '0 in 1 30000000', '0 pot 0 2900', '0 adc 0 1500', *[f'0 pot {1 + c} 3200' for c in range(6)],
        '600 filter 1', '1200 filter 2', '1300 adc 8 1800', '1400 adc 9 3000', '1500 adc 13 2000',
        '1700 rot 1', '2000 filter 0', '2100 bank 19', '2250 bank 7', '2300 filter 2', '2800 end 2800'],
    'env-outputs': [
        '0 in 2 120000000 1700', '0 pot 0 2600', '0 adc 0 800', *[f'0 pot {1 + c} 2500' for c in range(6)],
        '0 env 1', '400 env 0', '800 env 2', '1000 adc 2 2000', '1100 sw pre 1', '1200 pot 1 4095',
        '1300 sw pre 0', '1400 env 3', '1500 rot 1', '1600 sw pre 1', '1601 adc 0 3500', '1700 rot 1',
        '1900 sw cvlag 1', '2000 adc 3 0', '2100 adc 3 4095', '2300 sw cvlag 0', '2600 end 2600'],
    'clipping': [
        '0 in 3 2000000000 96', '0 pot 0 4095', '0 adc 0 0', *[f'0 pot {1 + c} 4095' for c in range(6)],
        '800 in 1 2000000000', '1600 end 1600'],
}

DRIVER_COMMON = r'''#include <stdint.h>
#define MAX_BLOCKS 4000  /* 4000 blocks x 152 bytes = 0.6 MB per run */
static unsigned long long lcg=1;
static int32_t gen(int mode,long long amp,long long period,long long n,int right){
    if(mode==1){lcg=lcg*6364136223846793005ULL+1442695040888963407ULL;return (int32_t)((((long long)(int32_t)(lcg>>32))*amp)>>31)&~0xff;}
    if(mode==2){long long p=(n+(right?period/3:0))%period;return p<4?((int32_t)amp&~0xff):0;}
    if(mode==3){long long p=(n+(right?period/4:0))%period;return ((int32_t)(p<period/2?amp:-amp))&~0xff;}
    return 0;
}
'''

REF_DRIVER = r'''
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include "globals.h"
#include "dig_inouts.h"
#include "system_mode.h"
#include "rotation.h"
#include "params.h"
#include "envout_pwm.h"
#include "filter.h"
#include "lpf.h"
GPIO_TypeDef stubGPIO[7]; TIM_TypeDef stubTIM1, stubTIM3;
__IO uint16_t adc_buffer[NUM_ADCS]; __IO uint16_t potadc_buffer[NUM_ADC3S];
uint8_t do_LOCK135, do_LOCK246, do_ROTUP, do_ROTDOWN, flag_update_LED_ring;
enum UI_Modes ui_mode = PLAY;
uint8_t slider_led_mode = SHOW_CLIPPING;
const uint32_t slider_led[6] = {1,2,4,8,16,32};
uint8_t editscale_notelocked, editscale_tracklocked, editscale_voctlocked;
uint32_t rotary_state; uint8_t cur_param_bank, cur_colsch;
float user_scalebank[231];
USER_SCALE_DEFAULTS
extern uint8_t lock[6], q_locked[6], note[6], scale_bank[6]; extern float qval_goal[6], coarse_adj[6], freq_nudge[6];
extern float f_nudge_odds, f_nudge_evens; extern uint32_t freqblock; extern int num_freq_blocked; extern int8_t motion_spread_dir[6];
extern enum Env_Out_Modes env_track_mode; extern float envspeed_attack, envspeed_decay; extern int8_t spread;
extern enum Filter_Modes filter_mode; extern uint8_t user_turned_Q_pot;
void set_default_param_values(void); void init_freq_lpf(void); void param_read_switches(void); void process_lock_jacks(void);
int8_t read_spread(void); void process_rotateCV(void); void process_scaleCV(void);
void param_read_freq(void); void update_motion(void); void update_ENVOUT_PWM(void); void process_audio_block(int16_t*, int16_t*, uint16_t);
void rotate_up(void); void rotate_down(void); void change_scale_up(void); void change_scale_down(void);
STUB_FUNCTIONS
static void pin(GPIO_TypeDef* g,uint32_t p,int high){if(high)g->IDR|=p;else g->IDR&=~p;}
static int sw_fast=1, sw_slow=0;
static void switches(void){pin(GPIOE,GPIO_Pin_9,!sw_fast);pin(GPIOB,GPIO_Pin_3,!sw_slow);pin(GPIOD,GPIO_Pin_9,1);}
static void env(int m){
    sw_fast=m==ENV_FAST||m==ENV_VOLTOCT; sw_slow=m==ENV_SLOW; switches();
    if(m==(int)env_track_mode)return; env_track_mode=(enum Env_Out_Modes)m;
    if(m==ENV_FAST||m==ENV_VOLTOCT){envspeed_attack=0.9990;envspeed_decay=0.9991;}
    else if(m==ENV_SLOW){envspeed_attack=0.9995;envspeed_decay=0.9999;} else {envspeed_attack=0.0;envspeed_decay=0.0;}
}
extern float param_read_freq_saved_coarse_shadow[6];
static void transpose(int i,int s){
    static const float up[7]={1.0,1.05946309436,1.12246204831,1.189207115,1.25992104989,1.33483985417,1.41421356237};
    if(s<-6)s=-6; if(s>6)s=6; coarse_adj[i]=s>=0?up[s]:1.0/up[-s];
    SAVED_COARSE_HOOK
    if(lock[i])freq_nudge[i]=(i&1?f_nudge_evens:f_nudge_odds)*coarse_adj[i];
}
int main(int argc,char** argv){
    FILE* sc=fopen(argv[1],"r"); FILE* out=fopen(argv[2],"wb");
    for(int i=0;i<6;i++)adc_buffer[2+i]=4095;
    pin(GPIOD,GPIO_Pin_8,1);pin(GPIOB,GPIO_Pin_2,1);pin(GPIOD,GPIO_Pin_15,1);pin(GPIOE,GPIO_Pin_8,0);pin(GPIOD,GPIO_Pin_14,0);switches();
    set_default_param_values();
    for(int j=0;j<11;j++)for(int i=0;i<21;i++)user_scalebank[i+j*21]=DEFAULT_user_scalebank[i];
    spread=(adc_buffer[11]>>8)+1; init_freq_lpf();
    int mode=0; long long amp=0, period=1, n=0; char line[256]; long long nextBlock=-1; char cmd[32]; char word[32]; long long a1=0,a2=0,a3=0; int have=0; long long end=0;
    uint32_t t10=0,t9=0; int16_t in[64], o[64];
    for(long long b=0;;b++){
        for(;;){
            if(!have){ if(!fgets(line,sizeof line,sc))break; a1=a2=a3=0; word[0]=0; sscanf(line,"%lld %31s %lld %lld %lld",&nextBlock,cmd,&a1,&a2,&a3); have=1;
                if(!strcmp(cmd,"sw")){sscanf(line,"%*lld %*s %31s %lld",word,&a1);} }
            if(!strcmp(cmd,"end")){end=a1;break;}
            if(nextBlock>b)break;
            if(!strcmp(cmd,"in")){mode=(int)a1;amp=a2;period=a3>0?a3:1;}
            else if(!strcmp(cmd,"adc"))adc_buffer[a1]=(uint16_t)a2;
            else if(!strcmp(cmd,"pot"))potadc_buffer[a1]=(uint16_t)a2;
            else if(!strcmp(cmd,"rot")){if(a1>0)rotate_up();else rotate_down();}
            else if(!strcmp(cmd,"scl")){if(a1>0)change_scale_up();else change_scale_down();}
            else if(!strcmp(cmd,"bank")){for(int i=0;i<6;i++)if(lock[i]!=1)scale_bank[i]=(uint8_t)a1;}
            else if(!strcmp(cmd,"lock")){int i=(int)a1;if(lock[i]==0){lock[i]=1;motion_spread_dir[i]=0;}else{lock[i]=0;q_locked[i]=0;}}
            else if(!strcmp(cmd,"qlock")){q_locked[a1]=1;qval_goal[a1]=(float)a2;}
            else if(!strcmp(cmd,"tr"))transpose((int)a1,(int)a2);
            else if(!strcmp(cmd,"forbid")){int i=(int)a1;if(!(freqblock&(1u<<note[i]))&&num_freq_blocked<14){freqblock|=(1u<<note[i]);num_freq_blocked+=1;}else if(freqblock&(1u<<note[i])){freqblock&=~(1u<<note[i]);num_freq_blocked-=1;}}
            else if(!strcmp(cmd,"clearforbid")){freqblock=0;num_freq_blocked=0;}
            else if(!strcmp(cmd,"filter")){filter_mode=a1==0?TWOPASS:ONEPASS;change_filter_type(a1==2?BPRE:MAXQ);}
            else if(!strcmp(cmd,"env"))env((int)a1);
            else if(!strcmp(cmd,"ljack")){if(a1)do_LOCK246=1;else do_LOCK135=1;}
            else if(!strcmp(cmd,"sw")){int v=a1!=0;   /* pins and polarity from dig_inouts.h */
                if(!strcmp(word,"pre"))pin(GPIOD,GPIO_Pin_8,!v); else if(!strcmp(word,"mod135"))pin(GPIOB,GPIO_Pin_2,!v);
                else if(!strcmp(word,"mod246"))pin(GPIOD,GPIO_Pin_15,!v); else if(!strcmp(word,"range"))pin(GPIOD,GPIO_Pin_14,v);
                else if(!strcmp(word,"cvlag"))pin(GPIOE,GPIO_Pin_8,v);
            }
            have=0;
        }
        if((end&&b>=end)||b>=MAX_BLOCKS)break;
        SWITCH_HOOK
        for(int k=0;k<16;k++){int32_t L=gen(mode,amp,period,n,0),R=gen(mode,amp,period,n,1);n++;
            in[4*k]=(int16_t)(L>>16);in[4*k+1]=(int16_t)(L&0xffff);in[4*k+2]=(int16_t)(R>>16);in[4*k+3]=(int16_t)(R&0xffff);}
        param_read_switches(); process_lock_jacks(); {int8_t t=read_spread(); if(t!=-1)update_spread(t);} process_rotateCV(); process_scaleCV();
        for(t10+=28000;t10>=8196;t10-=8196){param_read_freq();update_motion();}
        for(t9+=28000;t9>=30001;t9-=30001)update_ENVOUT_PWM();
        process_audio_block(in,o,0);
        uint32_t env[6]={stubTIM3.CCR3,stubTIM3.CCR4,stubTIM1.CCR1,stubTIM1.CCR3,stubTIM3.CCR1,stubTIM3.CCR2};
        fwrite(o,2,64,out); fwrite(env,4,6,out);
    }
    fclose(out); return 0;
}
'''

PORT_DRIVER = r'''
#include "src/modular/carillon_firmware.h"
#include <cstdio>
#include <cstring>
#include <memory>
using optisynth::smr::Core;
int main(int,char** argv){
    FILE* sc=fopen(argv[1],"r"); FILE* out=fopen(argv[2],"wb");
    auto c=std::make_unique<Core>();
    for(int i=0;i<6;i++)c->adc_buffer[2+i]=4095;
    c->boot();
    int mode=0; long long amp=0, period=1, n=0; char line[256]; long long nextBlock=-1; char cmd[32]; char word[32]; long long a1=0,a2=0,a3=0; int have=0; long long end=0;
    int16_t in[64], o[64];
    for(long long b=0;;b++){
        for(;;){
            if(!have){ if(!fgets(line,sizeof line,sc))break; a1=a2=a3=0; word[0]=0; sscanf(line,"%lld %31s %lld %lld %lld",&nextBlock,cmd,&a1,&a2,&a3); have=1;
                if(!strcmp(cmd,"sw")){sscanf(line,"%*lld %*s %31s %lld",word,&a1);} }
            if(!strcmp(cmd,"end")){end=a1;break;}
            if(nextBlock>b)break;
            if(!strcmp(cmd,"in")){mode=(int)a1;amp=a2;period=a3>0?a3:1;}
            else if(!strcmp(cmd,"adc"))c->adc_buffer[a1]=(uint16_t)a2;
            else if(!strcmp(cmd,"pot"))c->potadc_buffer[a1]=(uint16_t)a2;
            else if(!strcmp(cmd,"rot")){if(a1>0)c->rotate_up();else c->rotate_down();}
            else if(!strcmp(cmd,"scl")){if(a1>0)c->change_scale_up();else c->change_scale_down();}
            else if(!strcmp(cmd,"bank"))c->select_bank((int)a1);
            else if(!strcmp(cmd,"lock"))c->toggle_lock((int)a1);
            else if(!strcmp(cmd,"qlock"))c->q_lock((int)a1,(float)a2);
            else if(!strcmp(cmd,"tr"))c->transpose((int)a1,(int)a2);
            else if(!strcmp(cmd,"forbid"))c->forbid((int)a1);
            else if(!strcmp(cmd,"clearforbid"))c->clear_forbidden();
            else if(!strcmp(cmd,"filter"))c->select_filter((int)a1);
            else if(!strcmp(cmd,"env"))c->select_env_mode((Core::Env_Out_Modes)a1);
            else if(!strcmp(cmd,"ljack")){if(a1)c->do_LOCK246=1;else c->do_LOCK135=1;}
            else if(!strcmp(cmd,"sw")){bool v=a1!=0;
                if(!strcmp(word,"pre"))c->sw_env_pre=v; else if(!strcmp(word,"mod135"))c->sw_mod135_single=v;
                else if(!strcmp(word,"mod246"))c->sw_mod246_single=v; else if(!strcmp(word,"range"))c->sw_scale_rotation=v;
                else if(!strcmp(word,"cvlag"))c->sw_cvlag=v;}
            have=0;
        }
        if((end&&b>=end)||b>=MAX_BLOCKS)break;
        for(int k=0;k<16;k++){int32_t L=gen(mode,amp,period,n,0),R=gen(mode,amp,period,n,1);n++;
            in[4*k]=(int16_t)(L>>16);in[4*k+1]=(int16_t)(L&0xffff);in[4*k+2]=(int16_t)(R>>16);in[4*k+3]=(int16_t)(R&0xffff);}
        c->run_block(in,o);
        fwrite(o,2,64,out); fwrite(c->envout_cc,4,6,out);
    }
    fclose(out); return 0;
}
'''


def remove_function(text, name):
    m = re.search(r'^[A-Za-z_][\w \t\*]*\b' + re.escape(name) + r'\s*\([^;{]*\)\s*\{', text, flags=re.M)
    if not m:
        raise SystemExit(f'{name} not found')
    depth, i = 0, m.end() - 1
    while True:
        depth += text[i] == '{'
        depth -= text[i] == '}'
        i += 1
        if depth == 0:
            return text[:m.start()] + text[i:]


def build(upstream, gcc, work):
    def show(name):
        return subprocess.check_output(['git', '-C', str(upstream), 'show', f'{REVISION}:{name}'], text=True, errors='replace')
    stub = work / 'stub'
    stub.mkdir()
    (stub / 'stm32f4xx.h').write_text(STM32_STUB)
    (stub / 'arm_math.h').write_text('')
    src = work / 'src'
    src.mkdir()
    sources = {n: show(n) for n in ('filter.c', 'rotation.c', 'params.c', 'envout_pwm.c', 'lpf.c', 'audio_util.c')}
    for fn in ('init_envout_pwm', 'init_ENV_update_timer', 'ENV_update_IRQHandler'):
        sources['envout_pwm.c'] = remove_function(sources['envout_pwm.c'], fn)
    for fn in ('init_freq_update_timer', 'TIM1_UP_TIM10_IRQHandler'):
        sources['params.c'] = remove_function(sources['params.c'], fn)
    sources['params.c'] = sources['params.c'].replace('first_run[2]={1,1}', 'first_run[2]={0,0}')
    sources['envout_pwm.c'] = sources['envout_pwm.c'].replace(
        'asm("usat %[dst], #12, %[src]" : [dst] "=r" (result) : [src] "r" (result));',
        'result = (int32_t)result < 0 ? 0u : (result > 4095u ? 4095u : result);')
    for name, text in sources.items():
        (src / name).write_text(text)
    user = show('user_scales.c')
    defaults = re.search(r'float DEFAULT_user_scalebank\[21\]\s*=\s*\{[^}]*\};', user).group(0)
    driver = DRIVER_COMMON + REF_DRIVER.replace('USER_SCALE_DEFAULTS', defaults)
    # The saved coarse value is a function static in param_read_freq; the reference reaches it by
    # re-reading the knob crossing, so only the port needs to update its hoisted copy.
    driver = driver.replace('SAVED_COARSE_HOOK', '').replace('extern float param_read_freq_saved_coarse_shadow[6];', '')
    driver = driver.replace('SWITCH_HOOK', '')
    flags = ['-std=gnu99', '-O2', '-fsingle-precision-constant', '-ffp-contract=off', '-w', '-I', str(stub), '-I', str(upstream)]
    # Resolve the remaining externs (LED, flash, system-mode functions) with empty stubs.
    objects = []
    for name in sources:
        obj = work / (name + '.o')
        subprocess.run([gcc, *flags, '-c', str(src / name), '-o', str(obj)], check=True)
        objects.append(obj)
    stubs = ''
    (work / 'driver.c').write_text(driver.replace('STUB_FUNCTIONS', ''))
    for attempt in range(6):
        # Unused firmware functions (LEDs, flash, system mode) as empty bodies, in a file with no headers.
        (work / 'stubs.c').write_text(stubs)
        r = subprocess.run([gcc, *flags, str(work / 'driver.c'), str(work / 'stubs.c'), *map(str, objects), '-o', str(work / 'reference')],
                           capture_output=True, text=True)
        if r.returncode == 0:
            break
        missing = sorted(set(re.findall(r'"_(\w+)", referenced from', r.stderr)) | set(re.findall(r"undefined reference to `(\w+)'", r.stderr)))
        if not missing:
            raise SystemExit(r.stderr[-3000:])
        stubs += ''.join(f'void {m}(void){{}}\n' for m in missing)
    else:
        raise SystemExit('reference link failed')
    (work / 'port.cpp').write_text(DRIVER_COMMON + PORT_DRIVER)
    subprocess.run(['clang++', '-std=c++17', '-O2', '-ffp-contract=off', '-w', '-I', str(ROOT), str(work / 'port.cpp'),
                    str(ROOT / 'src/modular/carillon_tables.cpp'), '-o', str(work / 'port')], check=True)
    return stubs.count('void ')


MAX_OUTPUT_BYTES = 4000 * 152


def run_bounded(cmd, output, seconds=60):
    """Run one driver; stop its whole process group if the output outgrows the cap or time runs out."""
    import os
    import signal
    import time
    proc = subprocess.Popen(cmd, start_new_session=True)
    deadline = time.monotonic() + seconds
    try:
        while proc.poll() is None:
            size = output.stat().st_size if output.exists() else 0
            if size > MAX_OUTPUT_BYTES or time.monotonic() > deadline:
                os.killpg(proc.pid, signal.SIGKILL)
                proc.wait()
                output.unlink(missing_ok=True)
                raise SystemExit(f'{cmd[0]}: stopped at {size} bytes (cap {MAX_OUTPUT_BYTES}) or timeout')
            time.sleep(0.05)
    finally:
        if proc.poll() is None:
            os.killpg(proc.pid, signal.SIGKILL)
    if proc.returncode != 0 or output.stat().st_size > MAX_OUTPUT_BYTES:
        raise SystemExit(f'{cmd[0]} failed ({proc.returncode})')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('upstream')
    ap.add_argument('--gcc', default='gcc-15')
    args = ap.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        stubbed = build(Path(args.upstream), args.gcc, work)
        print(f'reference built ({stubbed} unused firmware functions stubbed)')
        all_ok = True
        total = hashlib.sha256()
        for name, lines in SCENARIOS.items():
            script = work / f'{name}.txt'
            script.write_text('\n'.join(lines) + '\n')
            last = lines[-1].split()
            if len(last) != 3 or last[1] != 'end' or int(last[2]) > 4000:
                raise SystemExit(f'{name}: script must finish with "<block> end <blocks>" of at most 4000 blocks')
            for prog in ('reference', 'port'):
                run_bounded([str(work / prog), str(script), str(work / f'{name}.{prog}')], work / f'{name}.{prog}')
            a = (work / f'{name}.reference').read_bytes()
            b = (work / f'{name}.port').read_bytes()
            total.update(a)
            if a == b:
                print(f'{name}: identical, {len(a) // 152} blocks, sha256 {hashlib.sha256(a).hexdigest()[:16]}')
            else:
                all_ok = False
                first = next(i for i in range(min(len(a), len(b))) if a[i] != b[i]) if len(a) == len(b) else min(len(a), len(b))
                print(f'{name}: DIFFERS at byte {first} (block {first // 152}, offset {first % 152}); lengths {len(a)} {len(b)}')
        print('ALL IDENTICAL, combined sha256 ' + total.hexdigest() if all_ok else 'MISMATCH')
        raise SystemExit(0 if all_ok else 1)


if __name__ == '__main__':
    main()
