/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "transport_router.h"
#include "demo.h"
#include "iic_monitor.h"
#include "dshot_rx.h"
bool transport_cdc_accept(uint8_t byte){return uart_put(byte);}
uint8_t transport_cdc_packet(uint8_t *out){
    if(demo_mode==MODE_IIC_MONITOR)return iic_monitor_packet(out);
    if(demo_mode==MODE_DSHOT_RX)return dshot_rx_packet(out);
    uint8_t n=0;while(n<64&&uart_get(out+n))++n;return n;
}
void transport_hid_request(const uint8_t *in,uint8_t length,uint8_t *out){dap_process(in,length,out);}
