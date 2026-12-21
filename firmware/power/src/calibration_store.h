/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef CALIBRATION_STORE_H
#define CALIBRATION_STORE_H
#include "measurement.h"
void calibration_store_load(calibration_t *c);
void calibration_store_request(const calibration_t *c);
void calibration_store_poll(bool safe);
uint8_t calibration_store_status(void); /* 0 unchanged, 1 pending, 2 saved, 3 error */
#endif
