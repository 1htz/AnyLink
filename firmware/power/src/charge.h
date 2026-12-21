/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef CHARGE_H
#define CHARGE_H
#include <stdint.h>
#include <stdbool.h>
#include "measurement.h"

#if EL_CHARGE_GUARD
#define CHARGE_MAX_MA 1000u
#define CHARGE_MAX_CELL_MV 4100u
#define CHARGE_SESSION_MS 600000u
#else
#define CHARGE_MAX_MA BOARD_PD_MAX_MA
#define CHARGE_MAX_CELL_MV 4200u
#endif
#define CHARGE_STEP_MV 20u
#define CHARGE_MIN_MA 500u
#define CHARGE_SAMPLE_TIMEOUT_MS 25u
typedef enum {
    CHARGE_IDLE,CHARGE_WAIT_ALIGN,CHARGE_ALIGN,CHARGE_MEASURE,CHARGE_REGULATE,
    CHARGE_WAIT_STEP,CHARGE_STEP_SETTLE,CHARGE_RETRY,CHARGE_DONE,CHARGE_FAULT
} charge_phase_t;
typedef enum {
    CHARGE_OK,CHARGE_CONFIG,CHARGE_ADC,CHARGE_BAT_RANGE,CHARGE_CUTOFF,
    CHARGE_NO_PPS,CHARGE_PD_LOST,CHARGE_TIMEOUT,CHARGE_OVERCURRENT,
    CHARGE_REVERSE,CHARGE_MODEL,CHARGE_BUSY,CHARGE_CAL,CHARGE_SOURCE,CHARGE_ZERO,CHARGE_LIMIT_TIME,CHARGE_CONFIRM,CHARGE_MATCH,CHARGE_SENSOR
} charge_error_t;
typedef struct {uint16_t limit_ma,cutoff_mv;uint8_t cells;} charge_config_t;
typedef struct {
    charge_config_t config;
    uint16_t live_limit_ma;
    uint16_t pd_mv,bat_mv,current_ma,request_mv,predicted_ma,peak_ma;
    uint32_t resistance_mohm,steps,trips,sample_sequence;
    uint8_t phase,error,running,model_valid,probe_used;
} charge_status_t;
void charge_init(void);
#if EL_CHARGE_GUARD
charge_error_t charge_preflight(uint32_t now);
charge_error_t charge_start_local(uint32_t now);
#endif
bool charge_guard_tick(uint32_t now);
bool charge_expired(void);
bool charge_configure(const charge_config_t *config);
/* Cutoff determines the internal 2/3/4S admission range. */
bool charge_set_cutoff(uint16_t mv);
bool charge_set_current(uint16_t ma,uint32_t now);
charge_error_t charge_start(uint32_t now);
void charge_stop(void);
bool charge_allow_startup_probe(bool allow);
void charge_poll(uint32_t now);
/* Called immediately after each current ADC conversion, before slow filtering. */
void charge_sample(const measurement_t *sample,uint32_t now);
void charge_sample_invalid(void);
uint32_t charge_sample_time(void);
const charge_status_t *charge_get(void);
void charge_diagnostics(uint8_t *out);
#endif
