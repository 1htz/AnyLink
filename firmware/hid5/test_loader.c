/* Host-only HID.5 regression. No physical devices or USB calls. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "layout.h"

static uint8_t memory[0xf800];
static int writes, erases, fail_program;
static unsigned now_us(void){return 320;}
#define FLASH_BASE ((uintptr_t)memory)
#define FLASH_COMPLETE 0
#define EL_USB_DEVICE_INDEX 1
static int FLASH_ROM_ERASE(uintptr_t at, unsigned len){
    assert(at>=FLASH_BASE+0x1600 && at<=FLASH_BASE+0xf300 && len==256 && (at-FLASH_BASE)%256==0);
    ++erases;
    memset((void*)at,255,len);
    return 0;
}
static int FLASH_ROM_WRITE(uintptr_t at, uint32_t *p, unsigned len){
    assert(at>=FLASH_BASE+0x1600 && at<=FLASH_BASE+0xf300 && len==256 && (at-FLASH_BASE)%256==0);
    ++writes;
    if(fail_program)return 1;
    memcpy((void*)at,p,len);
    return 0;
}
#define HID5_HOST_TEST 1
#include "boot.c"
static uint8_t app[56576], in[64], reply[64];
static int send(unsigned op){
    in[0]=0x80;in[1]=0x48;in[2]=op;
    transport_hid_request(in,64,reply);
    assert(reply[0]==0x80);
    return reply[1];
}
static void prepare(unsigned n){
    memset(in,0,sizeof in);
    hash_image(app,n<=sizeof app?n:0,in+3);
    in[35]=n;in[36]=n>>8;in[37]=0x16;in[38]=0x53;
}
static int block(unsigned off,unsigned n){
    in[3]=off;in[4]=off>>8;in[5]=n;
    if(n<=56 && off+n<=sizeof app)memcpy(in+6,app+off,n);
    return send(2);
}
static void push(unsigned n){
    for(unsigned off=0;off<n;){
        unsigned size=256-off%256;
        if(size>56)size=56;
        if(size>n-off)size=n-off;
        assert(block(off,size)==0);
        off+=size;
        assert((reply[2]|reply[3]<<8)==off);
    }
}
static void untouched(void){
    for(unsigned i=0;i<0x1600;i++)assert(memory[i]==0xa5);
    for(unsigned i=0xf400;i<sizeof memory;i++)assert(memory[i]==0xa5);
}
int main(void){
    memset(memory,0xa5,sizeof memory);
    for(unsigned i=0;i<sizeof app;i++)app[i]=(uint8_t)(i*17u+(i>>8));
    assert(send(0)==0 && reply[3]==1 && reply[4]==1 && reply[5]==5 && reply[6]==22 && reply[7]==83);
    prepare(255);assert(send(1)!=0);
    prepare(56577);assert(send(1)!=0);
    prepare(4096);in[37]=in[38]=0;assert(send(1)!=0 && erases==0);
    prepare(4096);assert(!send(1));
    assert(block(0,57)!=0 && block(1,10)!=0 && block(0,0)!=0);
    push(256);assert(send(3)!=0 && memory[0xf300]==255);
    prepare(256);assert(!send(1));push(256);
    memory[0x1600]^=1;assert(send(3)!=0 && memory[0xf300]==255);
    prepare(256);assert(!send(1));fail_program=1;
    for(unsigned i=0;i<224;i+=56)assert(!block(i,56));
    assert(block(224,33)!=0 && block(224,32)==7 && send(3)!=0);
    fail_program=0;untouched();
    unsigned lengths[]={256,257,55520,56576};
    for(unsigned i=0;i<4;i++){
        unsigned n=lengths[i];reset_pending=0;
        prepare(n);assert(!send(1));push(n);
        assert(!send(3)&&reset_pending);
        app_meta_t meta;memcpy(&meta,memory+0xf300,sizeof meta);
        assert(meta.magic==0x414e494d && meta.bytes==n && matches_digest(n,meta.digest));
        assert(!memcmp(memory+0x1600,app,n));untouched();
    }
    printf("PASS HID.5 bounds, abort, restart, corruption, lengths, settings (%d erases / %d writes)\n",erases,writes);
}
