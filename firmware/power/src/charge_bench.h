/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef CHARGE_BENCH_H
#define CHARGE_BENCH_H
#include <stdint.h>
#include <stdbool.h>
#include "feature_config.h"
#if FEATURE_POWER && FEATURE_DIAGNOSTICS
#define CHARGE_BENCH_MAGIC 0x43484731u
#define CHARGE_BENCH_ROWS 96u
/* command: magic (write last), cells, cutoff mV, limit mA, duration ms,
 * optional temporary zero Q8, VBUS trim, VBAT trim (gain 10000=unity),
 * explicit permission for a single unmodelled startup +20mV probe. */
/* Slots 9/10 reserved, must be zero. Live current changes are forbidden. */
extern volatile uint32_t g_charge_bench_command[11];
extern volatile uint32_t g_charge_bench_result[16];
extern volatile uint32_t g_charge_bench_trace[CHARGE_BENCH_ROWS][8];
extern volatile uint32_t g_charge_bench_adc[CHARGE_BENCH_ROWS][2];
extern volatile uint32_t g_charge_bench_latched;
void charge_bench_poll(uint32_t now);
/* SysTick cutoff is independent of the main loop and its watchdog feeding. */
void charge_bench_tick(uint32_t now);
#else
static inline void charge_bench_poll(uint32_t now){(void)now;}
#if FEATURE_POWER
#include "charge.h"
#include "board_power.h"
static inline void charge_bench_tick(uint32_t now){if(charge_guard_tick(now))board_power_disable();}
#else
static inline void charge_bench_tick(uint32_t now){(void)now;}
#endif
#endif
#endif
