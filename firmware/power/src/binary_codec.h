/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef BINARY_CODEC_H
#define BINARY_CODEC_H
#include "core_types.h"
static inline uint16_t get16(const uint8_t *p) { return p[0] | ((uint16_t)p[1] << 8); }
static inline uint32_t get32(const uint8_t *p) { return get16(p) | ((uint32_t)get16(p+2) << 16); }
static inline void put16(uint8_t *p, uint16_t v) { p[0]=v; p[1]=v>>8; }
static inline void put32(uint8_t *p, uint32_t v) { put16(p,v); put16(p+2,v>>16); }
#endif
