/* Fixed HID.3 job. No host-supplied addresses, chip erase or option commands. */
#include "probe.h"
#include "dmi.inc"
#include "image.h"
#define BASE 0x08000000u
#define ID 0x03560671u
#define SCAN 7
static uint32_t debug_cr, chip_id;
static bool saved_cr, claimed, touched, requested, rewrite_boot;
static uint8_t buf[256], readback[256];
static unsigned scanned, remaining, received;

static uint32_t crc(const uint8_t *data){
    uint32_t c=~0u;
    for(unsigned i=0;i<256;i++){
        c^=data[i];
        for(int k=0;k<8;k++) c=(c>>1)^(0xedb88320u & (0u-(c&1u)));
    }
    return ~c;
}
static bool blank(void){
    for(unsigned i=0;i<256;i++) if(readback[i]!=255)return false;
    return true;
}
static bool read_page(unsigned page){
    return page<248 && stream_read(BASE+256*page,readback,256);
}
static bool release(void){
    bool ok=true;
    if(claimed){
        if(touched && !mw(0x40022010,0x8080))ok=false;
        if(saved_cr && !core_write(0x7c0,debug_cr))ok=false;
        if(requested && !resume_target())ok=false;
        pins(false);
    }
    claimed=touched=requested=saved_cr=halted=scratch_valid=false;
    rewrite_boot=false;
    received=scanned=remaining=0;
    return ok;
}
void abort_session(void){(void)release();}
static int connect_target(void){
    uint32_t v;
    chip_id=0;
    pins(true); claimed=true;
    if(!wr(0x10,1)||!wr(0x10,1)||!rd(0x10,&v)||v!=1||!rd(0x11,&v))return NO_TARGET;
    if(v&0x300)return BUSY;
    if((v&0xf00)!=0xc00||!wr(0x16,0x08000700))return NO_TARGET;
    requested=true;
    if(!halt_target()||!memory(0x1ffff704,&chip_id,false))return LINK;
    if(chip_id!=ID)return WRONG_CHIP;
    if(((last_abstract>>24)&31)<3)return LINK;
    if(!memory(0x4002201c,&v,false))return LINK;
    if(v&2)return PROTECTED;
    if(!core_read(0x7c0,&debug_cr))return LINK;
    saved_cr=true;
    return core_write(0x7c0,debug_cr|0x300u)?OK:LINK;
}
static int program(unsigned page){
    uint32_t base=BASE+256*page,id;
    if(page>=26||crc(buf)!=page_crc[page])return IMAGE;
    if(!memory(0x1ffff704,&id,false)||id!=ID||!read_page(page))return LINK;
    if(!memcmp(buf,readback,256))return OK;
    bool erase=!blank();
    if(erase&&!rewrite_boot)return OCCUPIED;
    touched=true;
    if(!unlock()||!flash_wait()||!mw(0x4002200c,0x34))return PROGRAM;
    /* X035 fast erase, one 256-byte boot page only, after CRC and target checks. */
    if(erase && (!mw(0x40022010,0x20000)||!mw(0x40022014,base)||
       !mw(0x40022010,0x20040)||!flash_wait()))return PROGRAM;
    if(!mw(0x40022010,0x10000)||!mw(0x40022010,0x90000)||!flash_wait())return PROGRAM;
    for(unsigned i=0;i<256;i+=4){
        uint32_t v; memcpy(&v,buf+i,4);
        if(!mw(base+i,v)||!mw(0x40022010,0x50000)||!flash_wait())return PROGRAM;
    }
    if(!mw(0x40022014,base)||!mw(0x40022010,0x10040)||!flash_wait()||
       !mw(0x40022010,0)||!mw(0x40022010,0x8080))return PROGRAM;
    touched=false;
    if(!read_page(page))return LINK;
    return memcmp(buf,readback,256)?VERIFY:OK;
}
/* AF01, command, sequence, page, chunk, payload. Only one job at a time. */
static int dispatch(const uint8_t *p){
    if(memcmp(p,"AF01",4))return PROTOCOL;
    int e;
    switch(p[4]){
    case INFO: case STOP: return release()?OK:RELEASE;
    case CHECK: case BEGIN:
        if(!release())return RELEASE;
        /* Cached pages send BEGIN with byte 6 zero and cannot erase. */
        rewrite_boot=p[4]==BEGIN && p[6]==1;
        e=connect_target();
        if(!e && p[4]==CHECK && !release())return RELEASE;
        return e;
    case SCAN:
        if(!claimed||scanned>=248||p[6]!=scanned)return PROTOCOL;
        for(unsigned i=0;i<8;i++,scanned++){
            if(!read_page(scanned))return LINK;
            if(!rewrite_boot && !blank() && (scanned>=26||crc(readback)!=page_crc[scanned]))return OCCUPIED;
        }
        if(scanned==248)remaining=26;
        return OK;
    case DATA:
        if(!remaining||p[6]!=remaining-1||p[7]!=received/56)return PROTOCOL;
        unsigned n=256-received; if(n>56)n=56;
        memcpy(buf+received,p+8,n); received+=n;
        if(received==256){
            e=program(remaining-1);
            if(e)return e;
            received=0; remaining--;
        }
        return OK;
    case FINISH:
        if(!claimed||remaining||scanned!=248)return PROTOCOL;
        return release()?OK:RELEASE;
    default: return PROTOCOL;
    }
}
void handle(const uint8_t *p,uint8_t *out){
    memset(out,0,64); memcpy(out,p,8);
    int err=dispatch(p);
    out[8]=err;
    out[9]=scanned;
    if(!err&&p[4]==INFO)out[16]=3;
    memcpy(out+12,&chip_id,4);
    if(err && (!release()||err==RELEASE))out[10]=1;
}
