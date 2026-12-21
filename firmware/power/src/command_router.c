/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "core_types.h"
#include "feature_config.h"
#include "feature_config.h"
#include "protocol_api.h"
#include "usb_transport.h"
#include "system_port.h"
#include "binary_codec.h"
#include "app.h"
#include "extended.h"
#include "usbpd_sink.h"
#include "dshot_rx.h"
#include "measurement.h"
#include "feature_registry.h"
#include "programmer.h"
#include "update_service.h"
#include "ui.h"
#if FEATURE_POWER
#include "charge.h"
#endif
void pio_diagnostics(uint8_t *out);
void command_vendor(const uint8_t *in,unsigned length,uint8_t *out) {
    if(length<2) {out[1]=ERR_ARGUMENT;return;}
    out[1]=ERR_UNSUPPORTED;
    switch(in[1]) {
    case 0: /* status */
        out[1]=ERR_OK; out[2]=1; out[3]=demo_mode; out[4]=recovery_lock;
        out[5]=dshot_active; put16(out+6,dshot_rate); put16(out+8,dshot_hz);
        put16(out+10,dshot_value); put32(out+12,milliseconds);
        put32(out+16,pio_timeouts); put32(out+20,uart_tx_bytes); put32(out+24,uart_rx_bytes);
        put32(out+28,uart_dropped); put32(out+32,dshot_frames); put32(out+36,SystemCoreClock);
        put32(out+40,0x20004000); put32(out+44,16384);
        put32(out+48,stack_used()); put32(out+52,2048);
        put32(out+56,board_chip_id()); break;
    case 1:out[1]=length>=3?app_external_mode(in[2]):ERR_ARGUMENT;break;
    case 0x30:app_diagnostics(out);break;
    case 0x33:measurement_diagnostics(out);out[0]=0x80;break;
    case 0x34:app_settings_command(in,length,out);break;
    case 0x31:
        if(length>=3&&in[2]>=1&&in[2]<=6){app_event(in[2]);out[1]=0;}else out[1]=ERR_ARGUMENT;
        break;
    case 0x32:
        out[1]=0;out[2]=usbpd_sink_get_status()->source_pdo_count;
        for(unsigned i=1;i<=out[2];i++)put32(out+4+(i-1)*4,usbpd_sink_get_source_pdo(i));
        break;
    case 5:out[1]=pio_selftest(out+2);break;
    case 6:pio_diagnostics(out);break;
#if EL_HID_APPLICATION
    case 0x48:update_command(in,length,out);break;
#endif
    case 0x37:case 0x38:update_command(in,length,out);break;
    case 0x36:app_parameter_command(in,length,out);break;
    case 0x35:feature_diagnostics(out);break;
    case 0x3d:app_web_text(in,length,out);break;
    case 0x3c:app_web_navigation(in,length,out);break;
#if FEATURE_POWER
    case 0x43:charge_diagnostics(out);break;
#endif
    case 0x3a:ui_diagnostics(out);break;
    case 0x3b:usb_uart_diagnostics(in,length,out);break;
    case 0x50:programmer_command(in,length,out);break;
    default:extended_command(in,length,out);break;
    }
}
