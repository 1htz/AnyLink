/* Selected ANILINK wch_programmer.c routines, X035 only. See NOTICE. */
static uint32_t scratch8,scratch9,last_status,last_abstract;
static bool halted,scratch_valid;
static bool wr(uint8_t reg,uint32_t v){return programmer_dmi(reg,true,&v);}
static bool rd(uint8_t reg,uint32_t *v){return programmer_dmi(reg,false,v);}
static bool done(void){
    for(unsigned n=0;n<100;n++){uint32_t v;if(!rd(0x16,&v))return false;
        last_abstract=v;
        if(!(v&(1u<<12)))return !(v&0x700u);
        programmer_wait_us(10);}
    return false;
}
static bool command(uint32_t c){return wr(0x17,c)&&done();}
static bool core_read(uint16_t reg,uint32_t *value){return wr(0x16,0x700)&&command(0x00220000u|reg)&&rd(4,value);}
static bool core_write(uint16_t reg,uint32_t value){return wr(0x16,0x700)&&wr(4,value)&&command(0x00230000u|reg);}
static bool preserve_scratch(void){scratch_valid=core_read(0x1008,&scratch8)&&core_read(0x1009,&scratch9);return scratch_valid;}
static bool restore_scratch(void){return !scratch_valid||(core_write(0x1008,scratch8)&&core_write(0x1009,scratch9));}
static bool wait_hart(bool want_halt){
 for(unsigned n=0;n<100;n++){if(!rd(0x11,&last_status))return false;
  if(last_status&(want_halt?0x200u:0x800u)){halted=want_halt;return true;}programmer_wait_us(100);}
 return false;
}
static bool halt_target(void){return wr(0x10,0x80000001)&&wait_hart(true)&&preserve_scratch();}
static bool request_resume(void){return wr(0x10,0x40000001);}
static bool resume_target(void){return restore_scratch()&&request_resume()&&wait_hart(false)&&wr(0x10,1);}
static bool memory(uint32_t address,uint32_t *value,bool write){
    if(!wr(0x18,0)||!wr(0x16,0x700)||!wr(0x04,address)||!command(0x00231009))return false;
    if(!wr(0x20,write?0x0084a023u:0x0004a403u)||!wr(0x21,0x00100073))return false; /* sw/lw x8,0(x9); ebreak */
    if(write)return wr(0x04,*value)&&command(0x00271008);
    return command(0x00240000)&&command(0x00221008)&&rd(0x04,value);
}
static bool mw(uint32_t a,uint32_t v){return memory(a,&v,true);}
static bool flash_wait(void){
    for(unsigned n=0;n<100;n++){uint32_t status;if(!memory(0x4002200c,&status,false))return false;
        if(!(status&1u))return !(status&0x14u);
        programmer_wait_us(100);}
    return false;
}
static bool unlock(void){
    uint32_t r;if(!memory(0x4002201c,&r,false)||(r&2u))return false; /* protected: refuse */
    if(!mw(0x40022004,0x45670123)||!mw(0x40022004,0xcdef89ab)||
       !mw(0x40022024,0x45670123)||!mw(0x40022024,0xcdef89ab))return false;
    return memory(0x40022010,&r,false)&&!(r&0x8080u);
}
static bool stream_read(uint32_t addr,uint8_t *out,unsigned bytes){
    if(!wr(0x18,0)||!core_write(0x1009,addr)||!wr(0x20,0x0004a403)|| /* lw s0,0(s1) */
       !wr(0x21,0x00448493)||!wr(0x22,0x00100073)||!command(0x00240000))return false;
    for(unsigned i=0;i<bytes;i+=4){uint32_t v;
        /* Capture s0 before postexec fetches the next word. Last fetch must not run. */
        if(!command(i+4<bytes?0x00261008:0x00221008)||!rd(4,&v))return false;
        memcpy(out+i,&v,4);
    }
    return true;
}
