/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "settings_store.h"
#include "storage_port.h"
#include "ui_theme.h"
#include <string.h>
#define MAGIC_V1 0x454c4331u
#define MAGIC_V2 0x454c4332u
#define MAGIC_V3 0x454c5632u /* ELV2: board-specific calibration, format 3. */
#define MAGIC_V4 0x454c5634u /* Frozen ADC models + residual trims, format 4. */
#define MAGIC_V5 0x454c5635u
#define SAVE_DELAY_MS 1500u
typedef struct {calibration_t calibration;display_settings_t display;} values_t;
typedef struct {uint32_t magic,sequence;uint16_t version,length;values_t value;uint32_t crc;} record_t;
typedef struct {uint32_t magic,sequence,gain[3],crc;} legacy_t;
typedef struct {uint32_t magic,sequence;uint16_t version,length;uint32_t gain[3];display_settings_t display;uint32_t crc;} old_record_t;
typedef char record_size_must_be_92[(sizeof(record_t)==92)?1:-1];
typedef struct {uint32_t magic,sequence;uint16_t version,length;values_t value;uint8_t preset[SETTINGS_PRESET_BYTES];uint32_t crc;} record5_t;
typedef char record5_size[(sizeof(record5_t)==248)?1:-1];
static values_t saved,pending;
static uint8_t preset_saved[SETTINGS_PRESET_BYTES],preset_pending[SETTINGS_PRESET_BYTES];
static uint32_t sequence,changed_at;
static uint8_t active,status;
/* Extend only the unused tail of the existing commit page. The record, old
 * commit words and LED preset remain byte-compatible with formats 4/5. */
static uint32_t crc32(const void *,unsigned);
static uint32_t ratio_saved,ratio_pending;
uint32_t settings_bus_ratio(void){return ratio_saved;}
static uint32_t read_ratio(unsigned slot,uint32_t seq){
    uint32_t words[5];
    if(!storage_read(slot,STORAGE_PAGE_BYTES,words,sizeof words)||words[1]!=seq||
       crc32(words,16)!=words[4]||words[3]<1000000u||words[3]>1100000u)return 0;
    return words[3];
}
display_settings_t display_settings_default(void){return (display_settings_t){0,30,ui_theme_default(),0};}
bool display_settings_valid(const display_settings_t *v){
    return v->rotation<=1&&v->brightness>=10&&v->brightness<=100&&v->brightness%10==0&&v->reserved==0&&ui_theme_available(v->theme);
}
static uint32_t crc32(const void *data,unsigned count){
    const uint8_t *p=data;uint32_t crc=0xffffffffu;
    while(count--){crc^=*p++;for(unsigned n=0;n<8;n++)crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u);}
    return ~crc;
}
/* CRC-covered on flash only. Unmarked v4/v5 records used the 5.1k ratio.
 * Older readers reject unknown validity bits instead of applying new trims. */
#define TAG_4700 0x47000000u
#define CURRENT_TAG (BOARD_CURRENT_INPUT_OHM==4700u ? TAG_4700 : 0u)
static bool decode_calibration(calibration_t *c){
    uint32_t tag=c->points_valid & ~3u;
    if(tag && tag!=TAG_4700)return false;
    c->points_valid&=3u;
    if(!calibration_valid(c))return false;
    if(tag!=CURRENT_TAG){
        c->points_valid&=1u;
        c->zero_q8=MEAS_ZERO_DEFAULT;
        c->current_gain=MEAS_GAIN_ONE;
        memset(c->current_input,0,sizeof c->current_input);
        memset(c->current_reference,0,sizeof c->current_reference);
    }
    return true;
}
static bool read_record(unsigned slot,values_t *v,uint32_t *seq,uint8_t *preset){
    memset(preset,0,SETTINGS_PRESET_BYTES);
    record_t r;uint32_t commit[3],crc;
    if(!storage_read(slot,0,&r,sizeof(r))||!storage_read(slot,STORAGE_PAGE_BYTES,commit,sizeof(commit)))return false;
    if(r.magic==MAGIC_V1){
        legacy_t old;memcpy(&old,&r,sizeof(old));
        crc=crc32(&old,sizeof(old)-4u);
        if(crc!=old.crc)return false;
        v->calibration=(calibration_t)MEAS_CALIBRATION_DEFAULT;
        v->display=display_settings_default();
    }else if(r.magic==MAGIC_V2||r.magic==MAGIC_V3){
        old_record_t old;memcpy(&old,&r,sizeof(old));
        if(old.version!=(r.magic==MAGIC_V2?2:3)||old.length!=sizeof(old))return false;
        crc=crc32(&old,sizeof(old)-4u);if(crc!=old.crc)return false;
        v->calibration=(calibration_t)MEAS_CALIBRATION_DEFAULT;v->display=old.display;
    }else if(r.magic==MAGIC_V4&&r.version==4&&r.length==sizeof(r)){
        crc=crc32(&r,sizeof(r)-4u);
        if(crc!=r.crc||!decode_calibration(&r.value.calibration))return false;
        *v=r.value;
    }else if(r.magic==MAGIC_V5&&r.version==5&&r.length==sizeof(record5_t)){
        record5_t r5;
        if(!storage_read(slot,0,&r5,sizeof(r5)))return false;
        crc=crc32(&r5,sizeof(r5)-4u);
        if(crc!=r5.crc||!decode_calibration(&r5.value.calibration))return false;
        *v=r5.value;memcpy(preset,r5.preset,SETTINGS_PRESET_BYTES);
    }else return false;
        /* A different skin subset must not discard a valid calibration. */
        if(!ui_theme_available(v->display.theme))v->display.theme=ui_theme_default();
        if(!display_settings_valid(&v->display))v->display=display_settings_default();
    *seq=r.sequence;
    return commit[0]==~r.magic&&commit[1]==r.sequence&&commit[2]==crc;
}
void settings_store_init(void){
    values_t v[2];uint32_t s[2];bool ok0=read_record(0,&v[0],&s[0],preset_saved),ok1=read_record(1,&v[1],&s[1],preset_pending);
    active=ok1&&(!ok0||(int32_t)(s[1]-s[0])>0)?1u:0u;
    if(ok0||ok1){saved=v[active];sequence=s[active];}
    else{saved.calibration=(calibration_t)MEAS_CALIBRATION_DEFAULT;saved.display=display_settings_default();active=1;sequence=0;}
    if(ok0||ok1){if(active)memcpy(preset_saved,preset_pending,SETTINGS_PRESET_BYTES);}
    else memset(preset_saved,0,SETTINGS_PRESET_BYTES);
    memcpy(preset_pending,preset_saved,SETTINGS_PRESET_BYTES);
    ratio_pending=ratio_saved=(ok0||ok1)?read_ratio(active,sequence):0;
    pending=saved;status=0;changed_at=0;
}
const display_settings_t *settings_store_display(void){return &pending.display;}
const calibration_t *settings_store_calibration(void){return &pending.calibration;}
uint8_t settings_store_status(void){return status;}
uint32_t settings_store_sequence(void){return sequence;}
static void changed(uint32_t now){
    status=(ratio_pending!=ratio_saved||memcmp(&saved,&pending,sizeof(saved))||memcmp(preset_saved,preset_pending,SETTINGS_PRESET_BYTES))?1:2;changed_at=now;
}
void settings_request_bus_ratio(uint32_t ratio,uint32_t now){
    ratio_pending=ratio;changed(now);
}
void settings_store_request_display(const display_settings_t *v,uint32_t now){
    if(!display_settings_valid(v))return;
    if(!memcmp(v,&pending.display,sizeof(*v))&&status!=3)return;
    pending.display=*v;changed(now);
}
void settings_store_request_calibration(const calibration_t *v,uint32_t now){
    if(!calibration_valid(v))return;
    if(!memcmp(v,&pending.calibration,sizeof(*v))&&status!=3)return;
    pending.calibration=*v;changed(now);
}
const uint8_t *settings_store_preset(void){return preset_saved;}
bool settings_store_request_preset(const uint8_t *data,uint32_t now){
    if(status==1)return false;
    memcpy(preset_pending,data,SETTINGS_PRESET_BYTES);changed(now);return true;
}
void settings_store_poll(uint32_t now,bool safe){
    if(status!=1||!safe||(uint32_t)(now-changed_at)<SAVE_DELAY_MS)return;
    uint32_t page[STORAGE_PAGE_BYTES/4];memset(page,255,sizeof(page));
    uint32_t magic,crc;unsigned length;
    /* Retain v4 while no preset exists; v5 preserves the same calibration. */
    if(preset_pending[0]){
        record5_t r={MAGIC_V5,sequence+1u,5,sizeof(r),pending,{0},0};
        memcpy(r.preset,preset_pending,SETTINGS_PRESET_BYTES);r.value.calibration.points_valid|=CURRENT_TAG;
        r.crc=crc32(&r,sizeof(r)-4u);
        memcpy(page,&r,sizeof(r));magic=r.magic;crc=r.crc;length=sizeof(r);
    }else{
        record_t r={MAGIC_V4,sequence+1u,4,sizeof(r),pending,0};r.value.calibration.points_valid|=CURRENT_TAG;
        r.crc=crc32(&r,sizeof(r)-4u);
        memcpy(page,&r,sizeof(r));magic=r.magic;crc=r.crc;length=sizeof(r);
    }
    uint8_t next=active^1u;uint8_t verify[STORAGE_PAGE_BYTES];
    bool ok=storage_erase(next)&&storage_write_page(next,0,page)&&storage_read(next,0,verify,length)&&!memcmp(page,verify,length);
    if(ok){memset(page,255,sizeof(page));page[0]=~magic;page[1]=sequence+1u;page[2]=crc;
        if(ratio_pending){page[3]=ratio_pending;page[4]=crc32(page,16);}
        ok=storage_write_page(next,1,page);}
    values_t check;uint32_t seq;
    if(ok&&read_ratio(next,sequence+1u)==ratio_pending&&read_record(next,&check,&seq,verify)&&seq==sequence+1u&&!memcmp(&check,&pending,sizeof(check))&&!memcmp(verify,preset_pending,SETTINGS_PRESET_BYTES)){
        ratio_saved=ratio_pending;saved=pending;memcpy(preset_saved,preset_pending,SETTINGS_PRESET_BYTES);sequence=seq;active=next;status=2;
    }else status=3;
}
