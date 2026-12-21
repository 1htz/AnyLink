/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef DISPLAY_PORT_H
#define DISPLAY_PORT_H
#include <stdint.h>
#include <stdbool.h>
#define DISPLAY_BATCH_LINES 4u
void display_port_init(void);
bool display_port_ready(void);
bool display_port_rect(uint8_t y, uint8_t rows, const uint8_t *rgb565_be);
uint32_t display_port_errors(void);
void display_port_settings(uint8_t rotation,uint8_t brightness);
#endif
