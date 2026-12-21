/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "scheduler.h"
#include "charge.h"
#include <assert.h>
#include <stdio.h>
volatile uint32_t milliseconds;
static charge_status_t state;
static unsigned protocols,samples;
void protocols_poll(void){++protocols;}
void usb_cdc_poll(void){}
uint32_t now_us(void){return milliseconds*1000u;}
volatile uint8_t demo_mode;
const charge_status_t *charge_get(void){return &state;}
void measurement_poll(uint32_t now){assert(now==milliseconds);++samples;}
int main(void){
 for(unsigned i=0;i<500;i++)app_service_realtime();
 assert(protocols==500&&samples==0);
 state.running=1;
 for(unsigned i=0;i<500;i++){++milliseconds;app_service_realtime();}
 assert(protocols==1000&&samples==500);
 state.running=0;app_service_realtime();assert(samples==500);
 puts("PASS: protocol realtime service always runs; extra ADC guard service runs on every active-charge callback");
 return 0;
}
