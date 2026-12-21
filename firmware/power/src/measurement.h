/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef MEASUREMENT_H
#define MEASUREMENT_H
#include <stdint.h>
#include <stdbool.h>
#include "board_config.h"
#define MEAS_GAIN_ONE 10000u
#define MEAS_ZERO_DEFAULT BOARD_CURRENT_ZERO_Q8
/* Format 4: frozen base model plus four voltage / three current knots.
 * Inputs are base-model microvolts/microamps; references are mV/mA.
 * Legacy trims remain unity for the wizard; model input bias is not raw zero. */
typedef struct {
    uint32_t voltage_gain,current_gain;int32_t zero_q8;
    int32_t voltage_input[4],voltage_reference[4];
    int32_t current_input[3],current_reference[3];
    uint32_t points_valid; /* bit 0: voltage; bit 1: current */
} calibration_t;
#define MEAS_CALIBRATION_DEFAULT { .voltage_gain=MEAS_GAIN_ONE, .current_gain=MEAS_GAIN_ONE, .zero_q8=MEAS_ZERO_DEFAULT }
int32_t measurement_base_voltage(uint32_t raw_q8,uint16_t vdd);
int32_t measurement_base_current(uint32_t raw_q8,uint16_t vdd,int32_t zero);
bool measurement_calibration_point(calibration_t *c,bool current,unsigned point,const uint32_t raw_q8[4],uint16_t reference);
bool measurement_capture_start(void);
/* 0 idle/pending, 1 complete, 2 invalid; result remains until next start/cancel. */
uint8_t measurement_capture_result(uint32_t raw_q8[4]);
void measurement_capture_cancel(void);
typedef struct {
    uint16_t raw_vbus,raw_vbat,raw_current,raw_reference;
    uint16_t vbus_mv,vbat_mv,output_mv,current_ma,vdd_mv;
    uint16_t current_peak_ma;
    int16_t signed_ma; /* Negative current must remain visible to the guard. */
    uint8_t voltage_valid,current_valid,zero_busy;
    uint32_t samples,errors;
} measurement_t;
void measurement_init(void);
bool measurement_output_clear(uint32_t now);
void measurement_poll(uint32_t ms);
const measurement_t *measurement_get(void);
const calibration_t *measurement_calibration(void);
bool calibration_valid(const calibration_t *c);
void measurement_set_calibration(const calibration_t *c);
int32_t measurement_zero_bias(uint32_t raw_q8,uint16_t vdd_mv);
void measurement_convert(const uint32_t raw_q8[4],const calibration_t *c,measurement_t *out);
uint16_t measurement_current(uint32_t raw_q8,uint16_t supply,const calibration_t *c);
/* Volatile per-channel bench trims; persistent calibration format is unchanged. */
bool measurement_set_voltage_trim(uint16_t vbus_gain,uint16_t vbat_gain);
uint16_t measurement_voltage_trim(bool battery);
void measurement_diagnostics(uint8_t *out);
void measurement_fast_raw(uint16_t out[4]);
#endif
