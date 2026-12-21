/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef USBPD_PHY_H
#define USBPD_PHY_H
#include "core_types.h"
bool usbpd_phy_init(void);void usbpd_phy_reset(bool detached);
uint8_t usbpd_phy_send(uint8_t type,const uint32_t *objects,uint8_t count,uint8_t revision,uint8_t id);
uint8_t usbpd_phy_poll(uint32_t now,uint8_t packet[30]);
void usbpd_phy_receive(void);bool usbpd_phy_busy(void);
uint8_t usbpd_phy_cc(bool connected);void usbpd_phy_select(uint8_t cc);
#endif
