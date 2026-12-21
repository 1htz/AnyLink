/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "update_service.h"
#include "feature_config.h"
#include "protocol_api.h"
#include "usb_transport.h"
#include "system_port.h"
#include "binary_codec.h"
#include "app.h"
#include "power_service.h"
#include "usbpd_sink.h"
#include "storage_port.h"
#if EL_HID_APPLICATION
#include "usb_identity.h"
static bool hid_boot;
extern void board_enter_hid_boot(void);
#endif
static bool pending;static uint32_t requested_at;
void update_command(const uint8_t *in,uint8_t length,uint8_t *out){
    out[1]=ERR_ARGUMENT;
    if(in[1]==0x38){
        if(length<5||!in[4]||in[4]>48)return;
        unsigned offset=get16(in+2),bytes=in[4];
        if(offset>=1024||bytes>1024-offset)return;
        for(unsigned n=0;n<bytes;n++)if(!storage_read((offset+n)/512,(offset+n)%512,out+4+n,1)){out[1]=ERR_VERIFY;return;}
        out[1]=0;out[2]=1;out[3]=bytes;return;
    }
#if EL_HID_APPLICATION
    if(in[1]==0x48){
        if(length<3)return;
        if(in[2]==0){out[1]=0;out[2]=1;out[3]=0;out[4]=EL_USB_DEVICE_INDEX;out[5]=3;
#if EL_RESTRICTED_HID2
        out[5]=2;
#endif
        return;}
        if(in[2]!=4)return;
    }else
#endif
    if(length<6||memcmp(in+2,"ELUP",4))return;
    const usbpd_sink_status_t *pd=usbpd_sink_get_status();
    if(demo_mode!=MODE_SAFE||power_output_active()||(pd->connected&&pd->state!=USBPD_NO_CAPABILITIES)){
        out[1]=ERR_BUSY;return;
    }
#if EL_HID_APPLICATION
    hid_boot=in[1]==0x48;
#endif
    (void)app_external_mode(MODE_SAFE);pending=true;requested_at=milliseconds;out[1]=0;out[2]=1;
}
void update_poll(void){
    if(pending&&(uint32_t)(milliseconds-requested_at)>=150u){
        pending=false;protocols_stop();power_stop();
#if EL_HID_APPLICATION
        if(hid_boot)board_enter_hid_boot();
#endif
        board_enter_rom_isp();
    }
}
