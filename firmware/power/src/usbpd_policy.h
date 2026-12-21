/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef USBPD_POLICY_H
#define USBPD_POLICY_H
#include <stdint.h>
#include "board_config.h"
#define USBPD_MAX_PDOS 7u
#define USBPD_MAX_REQUEST_MA BOARD_PD_MAX_MA
typedef struct {
    uint32_t rdo;
    uint16_t mv, ma;
    uint8_t index, is_pps, fallback_5v;
} usbpd_selection_t;
/* Pure policy: 1=exact match; 0=fixed 5V fallback; -1=no valid 5V either.
 * pps_allowed must be false for PD2.0. Input count is bounded to 1..7.
 * Battery/variable/EPR/AVS PDOs are not selected. */
int usbpd_policy_select(const uint32_t *pdos, uint8_t count,
    uint8_t want_pps, uint8_t pps_allowed, uint16_t mv, uint16_t ma,
    usbpd_selection_t *out);
#endif
