/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "settings_store.h"
#include "storage_port.h"
#include "ui_theme.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t flash[1024],backup[1024];
static unsigned calls,fail_call,cut_bytes,erases;
bool storage_read(unsigned slot,unsigned offset,void *data,unsigned n){
    assert(slot<2&&offset+n<=512);memcpy(data,flash+slot*512+offset,n);return true;
}
bool storage_erase(unsigned slot){
    assert(slot<2);++calls;++erases;
    unsigned n=calls==fail_call?cut_bytes:512;
    memset(flash+slot*512,255,n);return calls!=fail_call;
}
bool storage_write_page(unsigned slot,unsigned page,const uint32_t *data){
    assert(slot<2&&page<2);++calls;
    unsigned n=calls==fail_call?cut_bytes:256;
    for(unsigned i=0;i<n;i++)flash[slot*512+page*256+i]&=((const uint8_t *)data)[i];
    return calls!=fail_call;
}
static uint32_t crc32(const void *data,unsigned n){
    const uint8_t *p=data;uint32_t c=0xffffffff;
    while(n--){c^=*p++;for(unsigned i=0;i<8;i++)c=(c>>1)^((0u-(c&1))&0xedb88320);}
    return ~c;
}
static void seal(unsigned slot,unsigned size){
    uint8_t *p=flash+slot*512;uint32_t c=crc32(p,size-4);memcpy(p+size-4,&c,4);
    uint32_t commit[3];memcpy(commit,p,8);commit[0]=~commit[0];commit[2]=c;memcpy(p+256,commit,12);
}
static void legacy(uint32_t seq){
    uint32_t r[]={0x454c4331,seq,10200,9900,750000,0};
    memset(flash,255,1024);memcpy(flash,r,sizeof(r));seal(0,sizeof(r));
}
int main(void){
    memset(flash,255,1024);settings_store_init();
    assert(!settings_bus_ratio());
    settings_request_bus_ratio(1043897,0);settings_store_poll(1501,true);settings_store_init();
    assert(settings_bus_ratio()==1043897);
    flash[268]^=1;settings_store_init();assert(!settings_bus_ratio());
    calls=erases=0;memset(flash,255,1024);settings_store_init();
    assert(settings_store_display()->brightness==30&&settings_store_sequence()==0);
    assert(settings_store_calibration()->voltage_gain==10000);
    display_settings_t v={1,30,UI_VOLCANO,0};
    settings_store_request_display(&v,0);settings_store_poll(1499,true);assert(calls==0);
    settings_store_poll(1500,false);assert(calls==0);
    settings_store_poll(1500,true);assert(calls==3&&settings_store_status()==2);
    settings_store_init();assert(!memcmp(&v,settings_store_display(),sizeof(v)));
    settings_store_request_display(&v,2000);settings_store_poll(9000,true);assert(calls==3);
    v.brightness=31;settings_store_request_display(&v,9000);assert(settings_store_display()->brightness==30);
    v.brightness=40;settings_store_request_display(&v,10000);
    v.brightness=50;settings_store_request_display(&v,11000);
    settings_store_poll(12499,true);assert(calls==3);settings_store_poll(12500,true);assert(calls==6);
    /* One transaction merges independent calibration and display changes. */
    calibration_t cal={10100,10300,MEAS_ZERO_DEFAULT+1000};settings_store_request_calibration(&cal,13000);
    v.brightness=60;settings_store_request_display(&v,13050);settings_store_poll(14550,true);
    settings_store_init();assert(settings_store_calibration()->current_gain==10300&&settings_store_display()->brightness==60);
    legacy(42);settings_store_init();assert(settings_store_calibration()->zero_q8==MEAS_ZERO_DEFAULT);
    assert(settings_store_display()->theme==ui_theme_default()&&settings_store_display()->brightness==30);
    memcpy(backup,flash,1024);
    /* Simulate power loss at EVERY byte boundary of erase/data/commit. */
    for(unsigned phase=1;phase<=3;phase++)for(unsigned cut=0;cut<=(phase==1?512u:256u);cut++){
        memcpy(flash,backup,1024);settings_store_init();calls=0;fail_call=phase;cut_bytes=cut;
        v.brightness=60;settings_store_request_display(&v,0);settings_store_poll(1500,true);
        settings_store_init();assert(settings_store_calibration()->zero_q8==MEAS_ZERO_DEFAULT);
        assert(settings_store_sequence()==42||settings_store_sequence()==43);
        assert(settings_store_display()->brightness==(settings_store_sequence()==42?30:60));
    }
    memcpy(flash,backup,1024);settings_store_init();calls=0;fail_call=0;
    settings_store_request_display(&v,0);settings_store_poll(1500,true);assert(settings_store_sequence()==43);
    flash[512+84]^=1;settings_store_init();assert(settings_store_sequence()==42);
    /* Valid CRC with unknown version must use the previous record. */
    flash[512+84]^=1;flash[512+8]=5;seal(1,92);settings_store_init();assert(settings_store_sequence()==42);
    flash[512+8]=4;flash[512+86]=250;seal(1,92);settings_store_init();
    assert(settings_store_sequence()==43&&settings_store_display()->theme==ui_theme_default());
    assert(settings_store_calibration()->zero_q8==MEAS_ZERO_DEFAULT);
    flash[512+85]=1;seal(1,92);settings_store_init();assert(settings_store_display()->brightness==30);
    legacy(0xffffffff);settings_store_init();settings_store_request_display(&v,0);settings_store_poll(1500,true);
    settings_store_init();assert(settings_store_sequence()==0&&settings_store_display()->brightness==60);
    /* Unsigned delay arithmetic across millisecond rollover. */
    v.brightness=70;calls=0;settings_store_request_display(&v,0xffffff00);
    settings_store_poll(1000,true);assert(calls==0);settings_store_poll(1244,true);assert(calls==3);
    /* CRC-valid V1-board format 2: retain display, discard physical calibration. */
    uint32_t old[]={0x454c4332,100,0x00200002,10200,9900,750000,0x00011e01,0};
    memset(flash,255,1024);memcpy(flash,old,sizeof(old));seal(0,sizeof(old));
    settings_store_init();assert(settings_store_sequence()==100);
    assert(settings_store_display()->brightness==30&&settings_store_display()->rotation==1);
    assert(settings_store_calibration()->zero_q8==MEAS_ZERO_DEFAULT&&settings_store_calibration()->voltage_gain==10000);
    settings_store_request_calibration(&cal,0);settings_store_poll(1500,true);settings_store_init();
    assert(settings_store_calibration()->zero_q8==cal.zero_q8&&settings_store_calibration()->current_gain==10300);
    /* The v3 board calibration must not be multiplied by the new models. */
    uint32_t v3[]={0x454c5632,101,0x00200003,11000,9500,419149,0x00011e01,0};
    memset(flash,255,1024);memcpy(flash,v3,sizeof(v3));seal(0,sizeof(v3));
    settings_store_init();assert(settings_store_sequence()==101);
    assert(settings_store_display()->brightness==30&&settings_store_display()->rotation==1);
    assert(settings_store_calibration()->zero_q8==MEAS_ZERO_DEFAULT&&settings_store_calibration()->current_gain==10000);
    settings_store_request_calibration(&cal,0);settings_store_poll(1500,true);settings_store_init();
    assert(settings_store_calibration()->zero_q8==cal.zero_q8);
    cal.points_valid=3;
    for(unsigned i=0;i<4;i++){cal.voltage_input[i]=5000000*(i+1);cal.voltage_reference[i]=5000*(i+1);}
    for(unsigned i=0;i<3;i++){cal.current_input[i]=200000+1200000*i;cal.current_reference[i]=200+1200*i;}
    settings_store_request_calibration(&cal,0);settings_store_poll(1500,true);settings_store_init();
    assert(!memcmp(settings_store_calibration(),&cal,sizeof(cal)));
    /* Swap R2 on a valid CRC record. Voltage and display survive, but no
     * old current point may authorize the new assembly. */
    memcpy(backup,flash,sizeof flash);
    for(unsigned slot=0;slot<2;slot++){
        flash[slot*512+83]^=0x47;
        seal(slot,92);
    }
    settings_store_init();
    const calibration_t *migrated=settings_store_calibration();
    assert(migrated->points_valid==1&&migrated->zero_q8==MEAS_ZERO_DEFAULT);
    assert(migrated->current_gain==10000&&!migrated->current_input[1]);
    assert(migrated->voltage_gain==cal.voltage_gain&&migrated->voltage_input[2]==15000000);
    memcpy(flash,backup,sizeof flash);settings_store_init();
    /* Disabled skin IDs must retain valid display and calibration records. */
    for(unsigned disabled=UI_DOSSOLES;disabled<=UI_IDEAL_CITY;disabled++){
        assert(!ui_theme_available(disabled));
        memcpy(backup,flash,sizeof(flash));
        for(unsigned slot=0;slot<2;slot++){
            flash[slot*512+86]=disabled;
            seal(slot,92);
        }
        uint32_t retained=settings_store_sequence();
        settings_store_init();
        assert(settings_store_sequence()==retained);
        assert(settings_store_display()->theme==ui_theme_default());
        assert(settings_store_display()->brightness==30&&settings_store_display()->rotation==1);
        assert(!memcmp(settings_store_calibration(),&cal,sizeof(cal)));
        memcpy(flash,backup,sizeof(flash));settings_store_init();
    }
    calibration_t invalid=cal;invalid.current_reference[1]=1200; /* gap exactly 1A */
    settings_store_request_calibration(&invalid,0);assert(!memcmp(settings_store_calibration(),&cal,sizeof(cal)));
    /* Format 5 has its own CRC and a preset after the display settings. */
    uint8_t preset[SETTINGS_PRESET_BYTES]={1,2,3};
    assert(settings_store_request_preset(preset,0));settings_store_poll(1500,true);
    settings_store_init();
    assert(!memcmp(settings_store_calibration(),&cal,sizeof cal));
    for(unsigned slot=0;slot<2;slot++){
        uint8_t *p=flash+slot*512;
        if(p[8]!=5)continue;
        assert(p[83]==(BOARD_CURRENT_INPUT_OHM==4700u ? 0x47 : 0));
        p[83]^=0x47;seal(slot,248);
    }
    settings_store_init();
    assert(!memcmp(settings_store_preset(),preset,sizeof preset));
    assert(settings_store_calibration()->points_valid==1);
    assert(settings_store_calibration()->current_gain==MEAS_GAIN_ONE);
    puts("PASS: migration, coalescing, safe gate, 1027 power-cut points, CRC/version fallback, calibration retention and rollover");
    return 0;
}
