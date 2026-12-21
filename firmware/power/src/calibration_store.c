/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
/* Compatibility facade: calibration and display preferences share one atomic record. */
#include "calibration_store.h"
#include "settings_store.h"
extern volatile uint32_t milliseconds;
void calibration_store_load(calibration_t *c){*c=*settings_store_calibration();}
void calibration_store_request(const calibration_t *c){settings_store_request_calibration(c,milliseconds);}
void calibration_store_poll(bool safe){settings_store_poll(milliseconds,safe);}
uint8_t calibration_store_status(void){return settings_store_status();}
