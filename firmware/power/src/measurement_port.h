/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef MEASUREMENT_PORT_H
#define MEASUREMENT_PORT_H
#include "core_types.h"
void measurement_port_init(void);
bool measurement_port_sane(void);
void measurement_bias_report(uint8_t *out);
void measurement_port_restart(void);
bool measurement_port_ready(void);
uint16_t measurement_port_read(void);
void measurement_port_start(uint8_t channel);
void measurement_port_diagnostics(uint8_t *out);
#endif
