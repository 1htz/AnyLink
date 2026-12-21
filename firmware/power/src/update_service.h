/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef UPDATE_SERVICE_H
#define UPDATE_SERVICE_H
#include "core_types.h"
void update_command(const uint8_t *in,uint8_t length,uint8_t *out);
void update_poll(void);
void board_enter_rom_isp(void);
#endif
