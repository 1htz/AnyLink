/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "measurement.h"
#include "measurement_port.h"
#include "charge.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
volatile uint32_t milliseconds;
static unsigned channel,fast_calls,invalid_calls;
static bool ready=true;
static uint16_t values[4]={930,850,1590,1489};
static measurement_t last;
void calibration_store_load(calibration_t *c){*c=(calibration_t){10000,10000,MEAS_ZERO_DEFAULT};}
uint8_t calibration_store_status(void){return 0;}
void measurement_port_init(void){}
bool measurement_port_ready(void){return ready;}
uint16_t measurement_port_read(void){return values[channel];}
void measurement_port_start(uint8_t n){channel=n;}
void measurement_port_restart(void){}
void measurement_port_diagnostics(uint8_t *out){memset(out,0,16);}
void charge_sample(const measurement_t *m,uint32_t now){last=*m;++fast_calls;}
void charge_sample_invalid(void){++invalid_calls;}
int main(void){
 measurement_init();
 for(unsigned n=0;n<9;n++)measurement_poll(milliseconds);
 assert(fast_calls==2&&last.voltage_valid&&last.current_valid);
 assert(measurement_get()->samples==0); /* No 64-sample or 100ms display publication yet. */
 values[2]=2100;
 for(unsigned n=0;n<4;n++)measurement_poll(milliseconds);
 assert(fast_calls==3&&last.current_peak_ma>2000&&last.current_ma<2000&&measurement_get()->current_ma==0);
 values[2]=4095;for(unsigned n=0;n<4;n++)measurement_poll(milliseconds);
 assert(!last.current_valid); /* Saturation is delivered directly to the guard. */
 /* Vref quantization/noise must not defeat 20mV PPS alignment at 5V. */
 values[0]=800;values[1]=805;values[2]=1590;
 unsigned lo=65535,hi=0;
 for(unsigned frame=0;frame<240;frame++){
  values[3]=(frame&1)?970:990;
  for(unsigned n=0;n<4;n++)measurement_poll(milliseconds);
  if(frame>160){if(last.vbat_mv<lo)lo=last.vbat_mv;if(last.vbat_mv>hi)hi=last.vbat_mv;}
 }
 assert(last.voltage_valid&&hi-lo<30);
 values[3]=0;for(unsigned n=0;n<8;n++)measurement_poll(milliseconds);
 assert(!last.voltage_valid); /* Filtering never conceals invalid raw reference. */
 ready=false;milliseconds=4;measurement_poll(milliseconds);assert(invalid_calls==1);
 ready=true;values[0]=930;values[1]=580;values[2]=1635;values[3]=1489;
 for(unsigned frame=0;frame<800;frame++){++milliseconds;for(unsigned n=0;n<4;n++)measurement_poll(milliseconds);}
 assert(measurement_capture_start());
 values[1]=1150; /* Old display filter and partial block must not contaminate the capture. */
 for(unsigned frame=0;frame<1400;frame++){++milliseconds;for(unsigned n=0;n<4;n++)measurement_poll(milliseconds);}
 uint32_t raw[4];assert(measurement_capture_result(raw)==1&&raw[1]==1150*256u);
 measurement_capture_cancel();assert(measurement_capture_result(raw)==0);
 assert(measurement_capture_start());
 for(unsigned frame=0;frame<1400;frame++){
  ++milliseconds;values[2]=frame<500?1635:1835;for(unsigned n=0;n<4;n++)measurement_poll(milliseconds);
 }
 assert(measurement_capture_result(raw)==2); /* A load transition fails stability. */
 assert(measurement_capture_start());ready=false;milliseconds+=4;measurement_poll(milliseconds);
 assert(measurement_capture_result(raw)==2); /* ADC timeout cannot commit a stale point. */
 puts("PASS: current guard sees each ADC cycle, raw overload and invalid ADC before display filtering");
}
