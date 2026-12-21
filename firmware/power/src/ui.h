/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef UI_H
#define UI_H
#include <stdint.h>

void ui_init(void);
void ui_poll(void);
extern uint32_t ui_frames,ui_frame_ms,ui_row_us_max;
uint32_t ui_errors(void);
extern uint32_t ui_cpu_us_total;
void ui_diagnostics(uint8_t *out);

#endif
