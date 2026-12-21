/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "usbpd_policy.h"
#include <stddef.h>
static uint16_t min_current(uint16_t requested, uint16_t advertised)
{
    if (requested > USBPD_MAX_REQUEST_MA) requested = USBPD_MAX_REQUEST_MA;
    return requested < advertised ? requested : advertised;
}
static int select_fixed(const uint32_t *pdos, uint8_t count, uint16_t mv,
                        uint16_t ma, usbpd_selection_t *out)
{
    uint8_t i, found=0;
    for (i = 0; i < count; ++i) {
        uint32_t pdo = pdos[i];
        uint16_t current;
        if ((pdo >> 30) != 0 || (((pdo >> 10) & 0x3ffu) * 50u) != mv) continue;
        current = min_current(ma, (uint16_t)((pdo & 0x3ffu) * 10u));
        current = (uint16_t)((current / 10u) * 10u);
        if (current == 0) continue;
        if(found && current <= out->ma)continue;
        found=1;
        out->index = (uint8_t)(i + 1u);
        out->mv = mv;
        out->ma = current;
        out->is_pps = 0;
        /* NoUSB Suspend, operating=max current; USB data/GiveBack cleared. */
        out->rdo = ((uint32_t)out->index << 28) | (1u << 24) |
                   ((uint32_t)(current / 10u) << 10) | (current / 10u);
    }
    return found;
}
int usbpd_policy_select(const uint32_t *pdos, uint8_t count,
                       uint8_t want_pps, uint8_t pps_allowed,
                       uint16_t mv, uint16_t ma, usbpd_selection_t *out)
{
    uint8_t i;
    if (out == NULL) return -1;
    *out = (usbpd_selection_t){0};
    if (pdos == NULL || count == 0 || count > USBPD_MAX_PDOS || ma == 0) return -1;
    if (!want_pps && select_fixed(pdos, count, mv, ma, out)) return 1;
    if (want_pps && pps_allowed && mv >= 3300u && mv <= 21000u && mv % 20u == 0) {
        uint8_t found=0;
        for (i = 0; i < count; ++i) {
            uint32_t pdo = pdos[i];
            uint16_t minimum, maximum, current;
            if ((pdo & 0xf0000000u) != 0xc0000000u) continue; /* PPS subtype only. */
            minimum = (uint16_t)(((pdo >> 8) & 0xffu) * 100u);
            maximum = (uint16_t)(((pdo >> 17) & 0xffu) * 100u);
            if (mv < minimum || mv > maximum) continue;
            current = min_current(ma, (uint16_t)((pdo & 0x7fu) * 50u));
            current = (uint16_t)((current / 50u) * 50u);
            if (current == 0) continue;
            if(found && current <= out->ma)continue;
            found=1;
            out->index = (uint8_t)(i + 1u);
            out->mv = mv;
            out->ma = current;
            out->is_pps = 1;
            out->rdo = ((uint32_t)out->index << 28) | (1u << 24) |
                       ((uint32_t)(mv / 20u) << 9) | (current / 50u);
        }
        if(found)return 1;
    }
    if (select_fixed(pdos, count, 5000u, ma, out)) {
        out->fallback_5v = 1;
        return 0;
    }
    return -1;
}
