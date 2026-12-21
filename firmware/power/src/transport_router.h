/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef TRANSPORT_ROUTER_H
#define TRANSPORT_ROUTER_H
#include "core_types.h"
bool transport_cdc_accept(uint8_t byte);
uint8_t transport_cdc_packet(uint8_t *out);
void transport_hid_request(const uint8_t *in,uint8_t length,uint8_t *out);
#endif
