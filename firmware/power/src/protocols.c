/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "core_types.h"
#include "feature_config.h"
#include "demo.h"
#include "app_config.h"
#include "ch32x035.h"
#include "PIOC_SFR.h"

#include "extended.h"
#include "iic_monitor.h"
#include "dshot_rx.h"
#include "feature_registry.h"
#include "programmer.h"
volatile uint8_t demo_mode;
uint32_t pio_timeouts, uart_tx_bytes, uart_rx_bytes, uart_dropped, dshot_frames;
uint16_t dshot_value, dshot_rate=600, dshot_hz=1000;
bool dshot_active;
uint32_t swd_requested_hz=100000;
static volatile uint8_t *const regs=(volatile uint8_t *)(PIOC_SFR_BASE+0x20);

static void pins_release(void) {
    GPIO_InitTypeDef pin={0};
    R8_SYS_CFG=RB_MST_RESET;
    pin.GPIO_Pin=GPIO_Pin_18|GPIO_Pin_19;
    pin.GPIO_Mode=GPIO_Mode_IN_FLOATING; GPIO_Init(GPIOC,&pin);
    GPIO_PinRemapConfig(GPIO_Remap_SWJ_Disable,DISABLE);
}
void protocols_stop(void) {
    dshot_stop();programmer_stop();
    pins_release(); demo_mode=MODE_SAFE;
    extended_reset();
    iic_monitor_reset();
}
bool uart_line_valid(const uint8_t *coding) {
    uint32_t baud=get32(coding);
    if(coding[4]!=0 || coding[5]!=0 || coding[6]!=8) return false;
    return baud<=APP_UART_MAX_BAUD&&(baud==9600 || baud==19200 || baud==38400 || baud==57600 || baud==115200 ||
           baud==230400 || baud==460800 || baud==576000 || baud==768000 || baud==921600 || baud==1000000 || baud==1500000 || baud==2000000 || baud==3000000);
}
void uart_reconfigure(void) {
}
bool uart_is_swapped(void) {
    return false;
}
uint8_t uart_set_swapped(bool swapped) {
    (void)swapped;return ERR_UNSUPPORTED;
}
uint8_t mode_set(uint8_t mode) {
    if(mode>MODE_LAST_SUPPORTED || mode==MODE_REMOVED_CUSTOM || mode==MODE_RESERVED_10) return ERR_ARGUMENT;
    if(mode!=MODE_SAFE)return ERR_UNSUPPORTED;
    protocols_stop();
    usb_uart_flush();
    return ERR_OK;
}
bool uart_put(uint8_t b){return true;}
bool uart_get(uint8_t *b){return false;}
uint8_t dshot_config(uint16_t r,uint16_t h){return ERR_UNSUPPORTED;}
uint8_t dshot_set(uint16_t v){return ERR_UNSUPPORTED;}
uint8_t dshot_set_telemetry(uint16_t v,bool t){return ERR_UNSUPPORTED;}
void dshot_stop(void){}
void protocols_poll(void) {
    programmer_poll();
    if(demo_mode==MODE_DSHOT_RX)dshot_rx_poll();
    if(demo_mode==MODE_IIC_MONITOR)iic_monitor_poll();
}
void swd_clock(uint32_t hz){}
bool swd_sequence(uint8_t bits,bool input,uint8_t *data){return false;}
uint8_t swd_pins(uint8_t output,uint8_t select){return 0;}
uint8_t pio_selftest(uint8_t *out){return ERR_UNSUPPORTED;}
bool pio_enter_extended(uint8_t mode) {
    return false;
}
void dshot_internal_test(uint32_t out[8]){memset(out,0,32);}
void pio_diagnostics(uint8_t *out){
 out[1]=0;out[2]=R8_SYS_CFG;out[3]=R8_TMR0_CTRL;out[4]=R8_TMR0_COUNT;out[5]=R8_PORT_DIR;out[6]=R8_PORT_IO;
 for(unsigned i=0;i<32;i++)out[8+i]=regs[i];
}
