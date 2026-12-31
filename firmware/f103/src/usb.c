#include "tusb.h"
#include "probe.h"
static const tusb_desc_device_t device={
    .bLength=18,.bDescriptorType=TUSB_DESC_DEVICE,.bcdUSB=0x0200,
    .bMaxPacketSize0=64,.idVendor=0xcafe,.idProduct=0x4004,.bcdDevice=0x0100,
    .iManufacturer=1,.iProduct=2,.bNumConfigurations=1
};
static const uint8_t report[]={
    0x06,0x35,0xff,0x09,1,0xa1,1,0x15,0,0x26,255,0,0x75,8,
    0x95,64,0x09,2,0x81,2,0x95,64,0x09,3,0x91,2,0xc0
};
static const uint8_t config[]={
    TUD_CONFIG_DESCRIPTOR(1,1,0,TUD_CONFIG_DESC_LEN+TUD_HID_INOUT_DESC_LEN,0,100),
    TUD_HID_INOUT_DESCRIPTOR(0,0,HID_ITF_PROTOCOL_NONE,sizeof report,0x01,0x81,64,1)
};
uint8_t const *tud_descriptor_device_cb(void){return (const uint8_t*)&device;}
uint8_t const *tud_descriptor_configuration_cb(uint8_t i){return i?NULL:config;}
uint8_t const *tud_hid_descriptor_report_cb(uint8_t i){return i?NULL:report;}
uint16_t const *tud_descriptor_string_cb(uint8_t i,uint16_t lang){
    (void)lang;
    static uint16_t desc[32];
    if(i>2)return NULL;
    unsigned n=1;
    if(!i)desc[1]=0x0409;
    else{
        const char *s=i==1?"HertzStudio":"ANILINK F103 FirstFlash";
        for(n=0;s[n];n++)desc[n+1]=s[n];
    }
    desc[0]=0x0300|(2*n+2); return desc;
}
uint16_t tud_hid_get_report_cb(uint8_t i,uint8_t id,hid_report_type_t t,uint8_t *b,uint16_t len){
    (void)i;(void)id;(void)t;(void)b;(void)len;return 0;
}
static bool waiting,reply,reset_session;
static uint8_t request[64],response[64];
void tud_hid_set_report_cb(uint8_t i,uint8_t id,hid_report_type_t t,const uint8_t *b,uint16_t len){
    if(i||id||t!=HID_REPORT_TYPE_OUTPUT||len!=64||waiting||reply)return;
    memcpy(request,b,64); waiting=true;
}
void tud_umount_cb(void){reset_session=true;}
void tud_suspend_cb(bool remote){(void)remote;reset_session=true;}
void run_usb(void){
    tusb_init();
    uint32_t last=millis();
    for(;;){
        tud_task();
        if(reset_session||!tud_mounted()){
            reset_session=waiting=reply=false; abort_session(); continue;
        }
        if(millis()-last>10000){abort_session();last=millis();reply=false;}
        if(waiting){
            handle(request,response);
            waiting=false; reply=true; last=millis();
        }
        if(reply&&tud_hid_ready()&&tud_hid_report(0,response,64))reply=false;
    }
}
