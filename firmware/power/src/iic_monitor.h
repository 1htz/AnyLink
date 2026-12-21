/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef IIC_MONITOR_H
#define IIC_MONITOR_H
#include <stdint.h>
extern uint32_t iic_monitor_events,iic_monitor_overruns;
void iic_monitor_reset(void);
void iic_monitor_poll(void);
uint8_t iic_monitor_packet(uint8_t *out);
#endif
