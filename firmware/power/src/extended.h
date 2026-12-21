/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef EXTENDED_H
#define EXTENDED_H
#include "demo.h"
enum { IIC_OK, IIC_NACK, IIC_STRETCH, IIC_ARBITRATION, IIC_BUS_BUSY, IIC_ENGINE_ERROR=5 };
extern uint32_t iic_transactions, iic_nacks, iic_faults;
extern uint16_t iic_khz;
bool pio_enter_extended(uint8_t mode);
bool pio_wait_us(uint16_t timeout);
void extended_command(const uint8_t *in,uint8_t length,uint8_t *out);
void extended_reset(void);
#endif
