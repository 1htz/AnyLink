/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef USB_TRANSPORT_H
#define USB_TRANSPORT_H
#include "core_types.h"
extern volatile bool usb_configured, usb_suspended, usb_reset_pending;
extern volatile bool usb_cdc_dtr;
extern uint8_t line_coding[7];
void usb_init(void);
void usb_poll(void);
void usb_cdc_poll(void);
void usb_uart_flush(void);
void usb_uart_diagnostics(const uint8_t *in,unsigned length,uint8_t *out);
#endif
