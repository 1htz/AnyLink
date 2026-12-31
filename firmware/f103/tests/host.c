#undef NDEBUG
#include <assert.h>
#include "probe.h"
#include <stdio.h>
#ifdef NDEBUG
#error tests require assertions
#endif
static unsigned wch_row_bytes(void){return 256;}
#include "model.inc"
static bool active;
void pins(bool enable){active=enable;wire=2;}
static uint8_t pages[6656],out[64];
static unsigned cmd(int op,int a,int b){
    uint8_t in[64]={'A','F','0','1',op,22,a,b};
    if(op==DATA&&a<26&&b<5)memcpy(in+8,pages+256*a+56*b,b==4?32:56);
    handle(in,out);assert(!memcmp(in,out,8));return out[8];
}
static int scan_mode(unsigned rewrite){
    int e=cmd(BEGIN,rewrite,0); if(e)return e;
    for(int i=0;i<248;i+=8)if((e=cmd(7,i,0)))return e;
    return 0;
}
static int scan(void){return scan_mode(0);}
static int page(int i){
    for(int j=0;j<5;j++){int e=cmd(DATA,i,j);if(e)return e;}
    return 0;
}
int main(void){
    assert(!cmd(INFO,0,0)&&out[16]==3);
    FILE *f=fopen("build/pages.bin","rb");assert(f&&fread(pages,1,6656,f)==6656);fclose(f);
    memset(flash,0xff,sizeof flash);running=true;
    assert(cmd(CHECK,0,0)==WRONG_CHIP&&running&&!active);
    chip=0x03560671;
    assert(cmd(CHECK,0,0)==OK&&running&&!active);
    running=false;assert(cmd(BEGIN,0,0)==BUSY&&!running);running=true;
    protected=true;assert(scan()==PROTECTED&&running);protected=false;
    flash[0xf400/4]=0;assert(scan()==OCCUPIED&&running);flash[0xf400/4]=~0u;
    flash[500]=0;assert(scan()==OCCUPIED);flash[500]=~0u;
    assert(!scan()&&cmd(DATA,0,0)==PROTOCOL&&!active);
    assert(!scan()&&cmd(FINISH,0,0)==PROTOCOL);
    pages[6500]^=1;assert(!scan()&&page(25)==IMAGE);pages[6500]^=1;
    assert(!programs&&!erases);
    assert(!scan()&&!page(25)&&programs==0&&!page(24)); abort_session();assert(running&&!active&&programs==1);
    assert(!scan());for(int i=25;i>=0;i--)assert(!page(i));
    assert(!cmd(FINISH,0,0)&&programs==25&&!erases&&running&&!active);
    assert(!memcmp(flash,pages,6656));
    for(int i=6656/4;i<16384;i++)assert(flash[i]==0xffffffff);
    memset(flash,0xff,sizeof flash);corrupt=true;
    assert(!scan()&&!page(25)&&page(24)==VERIFY&&running&&!active);
    assert(scan()==OCCUPIED&&programs==26&&!erases);
    puts("PASS legacy blank-only client, blank target, interruption, readback failure");
    corrupt=false;
    for(unsigned i=0;i<16384;i++)flash[i]=0xdead0000u+i;
    protected=true;assert(scan_mode(1)==PROTECTED&&running&&!active);protected=false;
    assert(!scan_mode(1)&&cmd(DATA,26,0)==PROTOCOL);
    pages[6500]^=1;assert(!scan_mode(1)&&page(25)==IMAGE);pages[6500]^=1;
    assert(!erases&&programs==26);
    assert(!scan_mode(1)&&!page(25)&&!page(24));
    abort_session();assert(running&&!active&&erases==2);
    assert(scan()==OCCUPIED);
    for(int pass=0;pass<2;pass++){
        assert(!scan_mode(1));for(int i=25;i>=0;i--)assert(!page(i));
        assert(!cmd(FINISH,0,0)&&running&&!active&&erases==26&&programs==52);
        assert(!memcmp(flash,pages,6656));
        for(unsigned i=6656/4;i<16384;i++)assert(flash[i]==0xdead0000u+i);
    }
    puts("PASS nonblank, protection, CRC before erase, boot-only page bounds, resume, identical page skip, app and parameters intact");
    return 0;
}
