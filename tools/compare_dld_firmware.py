#!/usr/bin/env python3
"""Compare the host audio core with an independent C build of pinned 4ms/DLD."""
import argparse
import hashlib
import re
import subprocess
import tempfile
from pathlib import Path

REVISION = 'dfc4295fc9ca71be6243217ab544c2ef71705e3b'
ROOT = Path(__file__).resolve().parents[1]


def compare(upstream):
    def source(name):
        return subprocess.check_output(['git', '-C', upstream, 'show', f'{REVISION}:{name}'], text=True)

    def uninclude(name):
        return re.sub(r'^#include[^\n]*', '', source(name), flags=re.M)

    mem = uninclude('audio_memory.c')
    mem = mem.replace('while(FMC_GetFlagStatus(FMC_Bank2_SDRAM, FMC_FLAG_Busy) != RESET){;}', '')
    mem = mem.replace('*((uint32_t *)i)', 'sdram.w32[(i-SDRAM_BASE)/4]')
    for typ in ('int16_t', 'int32_t'):
        for addr in ('(addr[channel])', 'addr[channel]'):
            old = f'*(({typ} *){addr})'
            mem = mem.replace(old, 'sdram.'+('w16[(addr[channel]-SDRAM_BASE)/2]' if typ=='int16_t' else 'w32[(addr[channel]-SDRAM_BASE)/4]'))

    engine = uninclude('looping_delay.c').replace('mute_on_boot_ctr=96000', 'mute_on_boot_ctr=0')
    engine = engine.replace('1<<31', '1u<<31')
    engine = re.sub(r'asm\("ssat[^\n]+?\);',lambda m:re.search(r'\((\w+)\)',m[0])[1]+' = sat16('+re.search(r'\((\w+)\)',m[0])[1]+');',engine)
    engine = re.sub(r'asm\("usat[^\n]+?\);','t = t>4095?4095:t;',engine)
    prelude = '''
#include <stdint.h>
#include <stdio.h>
#define MODE_24BIT_JUMPER 0
#define NUM_POT_ADCS 8
#define SDRAM_BASE 0xd0000000u
#define SDRAM_SIZE 0x02000000u
static union {int32_t w32[SDRAM_SIZE/4];int16_t w16[SDRAM_SIZE/2];} sdram;
int32_t sat16(int32_t n){return n < -32768?-32768:n>32767?32767:n;}
void reset_loopled_tmr(uint8_t ch){}
'''
    prelude += ''.join(uninclude(n) for n in ('globals.h','params.h','looping_delay.h','audio_memory.h','compressor.h'))
    c = prelude + '''
uint8_t flag_inf_change[2], flag_pot_changed_revdown[8], mode[2][NUM_CHAN_MODES], global_mode[NUM_GLOBAL_MODES];
float param[2][NUM_PARAMS],global_param[NUM_GLOBAL_PARAMS];
int16_t CODEC_DAC_CALIBRATION_DCOFFSET[4];
'''
    c += source('equal_pow_pan_padded.h')+mem+uninclude('compressor.c')+engine
    c += '''
#define F(x) x
#define K(x) x
void initialise(){
 global_mode[SOFTCLIP]=global_mode[RUNAWAYDC_BLOCK]=global_mode[AUTO_MUTE]=1;
 global_param[FAST_FADE_SAMPLES]=global_param[SLOW_FADE_SAMPLES]=196;
 global_param[FAST_FADE_INCREMENT]=global_param[SLOW_FADE_INCREMENT]=1.f/50;
 ping_time=24000;param[0][TIME]=param[1][TIME]=1;audio_buffer_init();
}
'''
    cpp = '''
#include "src/modular/dld_firmware.h"
#include <cstdio>
using optisynth::dld::Core;
Core port{};
#define F(x) port.x
#define K(x) Core::x
void initialise(){port.initialise();}
'''
    run = '''
int main(){
 initialise();
 uint32_t seed=1;
 for(int block=0;block<36000;++block){
  for(int ch=0;ch<2;++ch){
   if(block==0 || block==29000){
    F(param)[ch][K(TIME)]=(ch?.75f:.375f)*(block?1.5f:1.f);
    F(set_divmult_time)(ch);
    F(param)[ch][K(LEVEL)]=.81f;F(param)[ch][K(REGEN)]=.69f;
    F(param)[ch][K(MIX_DRY)]=.32f;F(param)[ch][K(MIX_WET)]=.84f;
   }
   if(ch && (block==11000 || block==26500))F(change_inf_mode)(ch);
   if(block==15000 || block==21000){
    F(mode)[ch][K(REV)]^=1;
    if(F(mode)[ch][K(INF)]!=K(INF_OFF))F(reverse_loop)(ch);
    else F(swap_read_write)(ch);
   }
   if(ch && block==18000)F(scroll_loop)(ch,.5f,1);
   int16_t in[16]={0},out[16]={0};
   for(int j=0;j<4;++j){
    seed=1664525u*seed+1013904223u;
    in[j*4]=(int16_t)(seed>>16);
    in[j*4+2]=((block/89)%5==0)?(int16_t)((seed>>18)-8192):0;
   }
   F(process_audio_block_codec)(in,out,8,ch);
   fwrite(out,sizeof(out),1,stdout);
  }
 }
 return ferror(stdout);
}
'''
    with tempfile.TemporaryDirectory() as work:
        work = Path(work)
        streams = []
        for name, compiler, unit, content in [('reference','clang','c',c),('port','clang++','cpp',cpp)]:
            src = work/(name+'.'+unit)
            src.write_text(content+run)
            subprocess.run([compiler,'-std=c17' if unit=='c' else '-std=c++17','-O2','-ffp-contract=off','-I',str(ROOT),str(src),'-o',str(work/name)],check=True)
            streams.append(subprocess.check_output([str(work/name)]))
        if streams[0]!=streams[1]:
            pos=next((i for i,(a,b) in enumerate(zip(*streams)) if a!=b),min(map(len,streams)))
            raise RuntimeError(f'First difference at codec byte {pos}')
        print(f'{len(streams[0])} matching codec bytes, SHA256 {hashlib.sha256(streams[0]).hexdigest()}')


if __name__ == '__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('upstream',type=Path,help='Local checkout containing the pinned upstream commit')
    compare(parser.parse_args().upstream)
