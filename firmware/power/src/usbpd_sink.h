/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef USBPD_SINK_H
#define USBPD_SINK_H
#include <stdint.h>
#include "usbpd_policy.h"
typedef enum {
    USBPD_DETACHED = 0, USBPD_WAIT_CAPABILITIES, USBPD_WAIT_ACCEPT,
    USBPD_WAIT_PS_RDY, USBPD_READY, USBPD_RETRY_WAIT,
    USBPD_WAIT_SOFT_RESET, USBPD_CLOCK_ERROR, USBPD_NO_CAPABILITIES
} usbpd_sink_state_t;
typedef struct {
    usbpd_sink_state_t state;
    uint8_t connected, ready, is_pps, fallback_5v;
    uint8_t selected_pdo, source_pdo_count, cc, revision;
    uint16_t requested_mv, requested_ma;
    uint16_t contract_mv, contract_ma; /* Negotiated, NOT measured VBUS. */
    uint32_t errors, contracts;
} usbpd_sink_status_t;
void usbpd_sink_init(void);
/* Call frequently in main with monotonic 1ms clock; never from an ISR.
 * This module does not reserve a TIM peripheral. */
void usbpd_sink_process(uint32_t now_ms);
/* Return 0 for invalid input, retaining previous request. Current <= USBPD_MAX_REQUEST_MA. */
uint8_t usbpd_sink_set_fixed(uint16_t mv, uint16_t ma);
uint8_t usbpd_sink_set_pps(uint16_t mv, uint16_t ma);
/* A single approved +20mV charging step retains the live PPS contract while
 * Accept/PS_RDY is pending. Protocol faults still clear the physical output. */
uint8_t usbpd_sink_set_pps_step(uint16_t mv,uint16_t ma);
const usbpd_sink_status_t *usbpd_sink_get_status(void);
uint32_t usbpd_sink_get_source_pdo(uint8_t position); /* 1..7; invalid=0. */
/* Optional calibrated VBUS reading: below 800mV resets attachment. */
void usbpd_sink_notify_vbus(uint16_t mv);
void usbpd_sink_refresh_capabilities(void);
uint32_t usbpd_sink_capabilities_generation(void);
void usbpd_sink_shutdown(void);
#endif
