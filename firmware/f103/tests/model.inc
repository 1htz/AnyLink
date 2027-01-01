static uint32_t registers[128],x[32],flash[16384],latches[64],control=0x8080,address;
static uint8_t wire=1;static uint32_t csrs[4096];static bool running;
static bool require_repeat_resume;static unsigned resume_requests;
static int fail_register=-1;static uint32_t ticks;
uint32_t now_us(void){return ticks;}
static bool burst,bad_cable;static unsigned burst_reads,burst_writes;
void programmer_sdi_burst(bool enable){burst=enable;}
void programmer_wch_wire(uint8_t w){wire=w;}uint8_t programmer_wch_wire_get(void){return wire;}
static unsigned erases,programs,loads,flash_reads;static bool busy_once,latch_busy;static bool protected,corrupt,cancelled;static uint32_t chip=0x00300500;
#if EL_WCH_LINK
#include "wch_link.h"
bool programmer_cancelled(void){return cancelled&&!link_releasing_target();}
#else
bool programmer_cancelled(void){return cancelled;}
#endif
void programmer_wait_us(uint16_t us){}
static uint32_t mr(uint32_t a){if(a>=0x20000000&&a<0x20005000)return 100u+(a-0x20000000u)/4u;if(a==0x1ffff704)return chip;if(a==0x4002201c)return protected?2:0;if(a==0x40022010)return control;if(a==0x4002200c){bool was=latch_busy;latch_busy=false;return was;}
 if(a==0x1ffff7e8)return 0x01234567;
 if(a==0x1ffff7ec)return 0x89abcdef;
 if(a==0x40022020)return 0xffffffff;
 assert(a>=0x08000000&&a<0x08010000);++flash_reads;return flash[(a-0x08000000)/4];}
static void mw(uint32_t a,uint32_t v){
 static uint32_t key_reg;
 if(a==0x40022004||a==0x40022024){
  if(v==0x45670123)key_reg=a;
  else{
   assert(key_reg==a&&v==0xcdef89ab);
   control&=~(a==0x40022004?0x80u:0x8000u);key_reg=0;
  }
  return;
 }
 if(a==0x40022010&&v==0x8080){control=0x8080;return;}
 if(a==0x40022010||a==0x40022014||a==0x4002200c)assert(!(control&0x8080));
 if(a==0x40022010){control=v;
  if(v==0x20040){assert(address>=0x08000000 && address<0x08001600);assert(address%wch_row_bytes()==0);for(unsigned i=0;i<wch_row_bytes()/4;i++)flash[(address-0x08000000)/4+i]=0xffffffff;++erases;}
  if(v==0x50000){++loads;latch_busy=busy_once;busy_once=false;}
  if(v==0x90000)memset(latches,255,sizeof(latches));
  if(v==0x10040){assert(address>=0x08000000 && address<0x08001600);for(unsigned i=0;i<wch_row_bytes()/4;i++)flash[(address-0x08000000)/4+i]&=latches[i];if(corrupt)flash[(address-0x08000000)/4]^=1;++programs;}return;
 }
 if(a==0x40022014){address=v;return;}if(a>=0x40022000&&a<=0x40022024)return;
 assert(a>=0x08000000&&a<0x08010000);latches[(a%wch_row_bytes())/4]=v;
}
bool programmer_dmi(uint8_t reg,bool write,uint32_t *v){
 ticks+=150;if((int)reg==fail_register){fail_register=-1;return false;}
 if(programmer_cancelled())return false;
 if(burst){assert(wire==2);if(write)++burst_writes;else ++burst_reads;if(bad_cable)return false;}
 if(!write){*v=reg==0x11?(running?0xc00:0x300):reg==0x16?(wire==2?0x08000002u:0):registers[reg];return true;}
 registers[reg]=*v;
 if(reg==0x10){
  if(*v&0x80000000){running=false;resume_requests=0;}
  if(*v&0x40000000){++resume_requests;
   if(!require_repeat_resume||resume_requests==2){running=true;if(csrs[0x7b0]&4){csrs[0x7b1]+=4;running=false;}}}
  else resume_requests=0;
 }
 if(reg==0x17){unsigned r=*v&0xffff;uint32_t *core=r>=0x1000&&r<=0x101f?&x[r&31]:&csrs[r&4095];
  if(*v&(1u<<17)){if(*v&(1u<<16))*core=registers[4];else registers[4]=*core;}
  if(*v&(1u<<18)){
   if(registers[0x20]==0x0491c080){
    assert(registers[0x21]==0x00050437&&registers[0x22]==0x45fdc900&&registers[0x23]==0x88554540&&registers[0x24]==0x15fdc019&&registers[0x25]==0x9002fde5);
    mw(x[9],x[8]);x[9]+=4;mw(x[10]+16,0x50000);x[11]=31;
    do{x[8]=mr(x[10]+12)&0x15;}while(x[8]&&--x[11]);
   }else if(registers[0x20]==0x0084a023)mw(x[9],x[8]);
   else if(registers[0x20]==0x0004a403){x[8]=mr(x[9]);if(registers[0x21]==0x00448493){assert(registers[0x22]==0x00100073);x[9]+=4;}}
   else assert(0);
  }
 }
 return true;
}
