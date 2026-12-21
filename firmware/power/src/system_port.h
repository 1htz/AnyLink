/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef SYSTEM_PORT_H
#define SYSTEM_PORT_H
#include <stdint.h>
extern volatile uint32_t milliseconds;
extern uint32_t SystemCoreClock;
uint32_t board_chip_id(void);
uint32_t now_us(void);
void delay_us(uint32_t us);
uint32_t stack_used(void);
#endif
