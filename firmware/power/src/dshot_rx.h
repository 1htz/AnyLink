/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef DSHOT_RX_H
#define DSHOT_RX_H
#include <stdint.h>
extern uint32_t dshot_rx_frames,dshot_rx_crc_errors,dshot_rx_timing_errors,dshot_rx_overruns,dshot_rx_last_ms;
extern uint16_t dshot_rx_value,dshot_rx_raw;
extern uint8_t dshot_rx_telemetry;
void dshot_rx_reset(void);
void dshot_rx_poll(void);
uint8_t dshot_rx_packet(uint8_t *out);
void dshot_status(uint8_t *out);
#endif
