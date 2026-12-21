/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef KEY_FILTER_H
#define KEY_FILTER_H
#include "board_input.h"
void key_charge_prompt(uint8_t enabled);
void key_filter_init(uint8_t raw,uint32_t ms);
key_event_t key_filter_update(uint8_t raw,uint32_t ms);
#endif
