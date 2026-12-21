/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "update_service.h"
#include "ch32x035.h"
#include "ch32x035_usb.h"
#include "system_port.h"
#include "board_power.h"
void board_enter_rom_isp(void){
    board_power_disable();NVIC_DisableIRQ(USBFS_IRQn);USBFSD->BASE_CTRL=0;
    SystemReset_StartMode(Start_Mode_BOOT);NVIC_SystemReset();
    for(;;){}
}

#if EL_HID_APPLICATION
void board_enter_hid_boot(void){
    board_power_disable();NVIC_DisableIRQ(USBFS_IRQn);USBFSD->BASE_CTRL=0;
    *(volatile uint32_t*)0x20000000=0x48494442u;
    NVIC_SystemReset();for(;;){}
}
#endif
