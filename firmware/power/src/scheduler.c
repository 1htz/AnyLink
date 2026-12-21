/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "scheduler.h"
#include "demo.h"
#if FEATURE_POWER
#include "measurement.h"
#include "charge.h"
#endif
void app_service_realtime(void){
    protocols_poll();
#if FEATURE_POWER
    /* The main loop samples ADC even in menus. Only an active charge needs
     * additional sub-row sampling for immediate overcurrent protection. */
    if(charge_get()->running)measurement_poll(milliseconds);
#endif
}
