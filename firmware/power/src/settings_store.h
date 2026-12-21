/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef SETTINGS_STORE_H
#define SETTINGS_STORE_H
#include "measurement.h"
typedef struct {uint8_t rotation,brightness,theme,reserved;} display_settings_t;
display_settings_t display_settings_default(void);
bool display_settings_valid(const display_settings_t *value);
/* Init once before measurement_init. Requests never change live measurements. */
#define SETTINGS_PRESET_BYTES 156u
const uint8_t *settings_store_preset(void);
bool settings_store_request_preset(const uint8_t *data,uint32_t now);
void settings_store_init(void);
const display_settings_t *settings_store_display(void);
void settings_store_request_display(const display_settings_t *value,uint32_t now);
void settings_store_request_calibration(const calibration_t *value,uint32_t now);
void settings_store_poll(uint32_t now,bool safe);
const calibration_t *settings_store_calibration(void);
uint8_t settings_store_status(void);
uint32_t settings_store_sequence(void);
uint32_t settings_bus_ratio(void);
void settings_request_bus_ratio(uint32_t ratio,uint32_t now);
#endif
