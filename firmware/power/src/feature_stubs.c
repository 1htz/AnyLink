/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "demo.h"
#include "extended.h"
#include "dshot_rx.h"
#include "iic_monitor.h"
#include "measurement.h"
#include "calibration_store.h"
#include "power_service.h"
#include "usbpd_sink.h"
void command_vendor(const uint8_t *,unsigned,uint8_t *);
void dap_process(const uint8_t *in,uint8_t n,uint8_t *out){
 memset(out,0,64);out[0]=n?in[0]:255;out[1]=255;
 if(n&&in[0]==0x80)command_vendor(in,n,out);
 else if(n>=2&&in[0]==0){out[1]=1;out[2]=0;if(in[1]==0xff){out[1]=2;put16(out+2,64);}else if(in[1]==0xfe)out[2]=1;}
 else if(n&&in[0]==2)out[1]=0;
}
uint32_t iic_transactions,iic_nacks,iic_faults;uint16_t iic_khz=100;
void extended_reset(void){}
void extended_command(const uint8_t *in,uint8_t n,uint8_t *out){
 out[1]=ERR_UNSUPPORTED;
}
uint32_t iic_monitor_events,iic_monitor_overruns;
void iic_monitor_reset(void){}void iic_monitor_poll(void){}
uint8_t iic_monitor_packet(uint8_t *out){return 0;}
uint32_t dshot_rx_frames,dshot_rx_crc_errors,dshot_rx_timing_errors,dshot_rx_overruns,dshot_rx_last_ms;
uint16_t dshot_rx_value,dshot_rx_raw;uint8_t dshot_rx_telemetry;
void dshot_rx_reset(void){}void dshot_rx_poll(void){}
uint8_t dshot_rx_packet(uint8_t *out){return 0;}
void dshot_status(uint8_t *out){out[1]=ERR_UNSUPPORTED;}
#if !FEATURE_DIAGNOSTICS
void debug_mailbox_poll(void){}
#endif

#include "programmer.h"
static programmer_status_t programmer_state;
const programmer_status_t *programmer_get(void){return &programmer_state;}
void programmer_stop(void){}void programmer_poll(void){}
void programmer_command(const uint8_t *in,uint8_t n,uint8_t *out){out[1]=ERR_UNSUPPORTED;}

void wch_set_wire(uint8_t wire){}
uint8_t wch_get_wire(void){return 1;}
