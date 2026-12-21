/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "charge.h"
#include "charge_bench.h"
#include "power_service.h"
#include "usbpd_sink.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static usbpd_sink_status_t pd;
static bool mos,owned,ready,pps_available;
static unsigned requests,closes;
static uint16_t target,current_request,source_min,source_max;
static uint32_t now;
void board_power_disable(void){mos=false;}
void app_charge_bench_view(void){}
void measurement_fast_raw(uint16_t out[4]){for(unsigned i=0;i<4;i++)out[i]=1000+i;}
const measurement_t *measurement_get(void){static measurement_t m={.vdd_mv=5000};return &m;}
static calibration_t calibration={10000,10000,419149};
const calibration_t *measurement_calibration(void){return &calibration;}
void measurement_set_calibration(const calibration_t *c){calibration=*c;}
bool calibration_valid(const calibration_t *c){return c->zero_q8>=1000*256&&c->zero_q8<=2200*256;}
static uint16_t trims[2]={10000,10000};
bool measurement_set_voltage_trim(uint16_t bus,uint16_t bat){trims[0]=bus;trims[1]=bat;return true;}
uint16_t measurement_voltage_trim(bool battery){return trims[battery?1:0];}
void power_charge_begin(void){owned=true;mos=false;}
bool power_available(bool p,uint16_t v,uint16_t i){return pps_available&&p&&v>=source_min&&v<=source_max&&i<=BOARD_PD_MAX_MA;}
bool power_charge_request(uint16_t v,uint16_t i){assert(owned);mos=ready=false;target=v;current_request=i;++requests;return true;}
bool power_charge_step(uint16_t v){assert(owned&&mos&&ready&&(v==target+20||v+20==target));ready=false;target=v;++requests;return true;}
bool power_charge_ready(void){return owned&&ready;}
bool power_charge_owned(void){return owned;}
bool power_output_active(void){return mos;}
bool power_charge_gate(bool on){if(on){assert(owned&&ready);++closes;}mos=on;return true;}
void power_charge_end(void){owned=mos=ready=false;}
const usbpd_sink_status_t *usbpd_sink_get_status(void){return &pd;}
static void reset(void){charge_init();pd=(usbpd_sink_status_t){.connected=1};mos=owned=ready=false;pps_available=true;requests=closes=0;now=100;source_min=5000;source_max=20000;}
static void sample(uint16_t vpd,uint16_t vbat,uint16_t ma){
 measurement_t m={.vbus_mv=vpd,.vbat_mv=vbat,.current_ma=ma,.voltage_valid=1,.current_valid=1};
 charge_sample(&m,now);
}
static void tick(uint16_t vpd,uint16_t vbat,uint16_t ma){now+=20;sample(vpd,vbat,ma);charge_poll(now);}
static void align(void){
 sample(5000,7401,0);assert(charge_start(now)==CHARGE_OK);assert(target==7420&&!mos&&current_request==500);
 for(unsigned i=0;i<3;i++)tick(7420,7401,0);assert(!mos); /* No contract. */
 ready=true;
 for(unsigned i=0;i<10&&!mos;i++)tick(7420,7401,0);
 assert(mos&&charge_get()->phase==CHARGE_MEASURE);
}
int main(void){
 reset();charge_config_t c={450,8400,2};assert(!charge_configure(&c));
 c.limit_ma=500;assert(charge_configure(&c));c.cells=1;assert(!charge_configure(&c));
 for(unsigned cells=2;cells<=4;cells++){
  reset();c=(charge_config_t){500,(uint16_t)(cells*4200),(uint8_t)cells};assert(charge_configure(&c));
  sample(5000,cells*3000-1,0);assert(charge_start(now)==CHARGE_BAT_RANGE&&!mos);
  sample(5000,c.cutoff_mv,0);assert(charge_start(now)==CHARGE_CUTOFF&&!mos);
  sample(5000,cells*3700,0);assert(charge_start(now)==CHARGE_OK&&!mos);charge_stop();
 }
 reset();sample(5000,7401,0);pps_available=false;assert(charge_start(now)==CHARGE_NO_PPS);
 pps_available=true;now+=26;assert(charge_start(now)==CHARGE_ADC);
 reset();align();unsigned before=requests;
 assert(!charge_set_current(1000,now)&&mos&&requests==before);
 /* Current feedback ramps up even when the loaded PD/BAT readings disagree.
  * The voltage delta is only used before connecting the gate. */
 for(unsigned i=0;i<25&&requests==before;i++)tick(6900,7408,50);
 assert(requests==before+1&&target==7440&&mos&&!charge_get()->model_valid);
 ready=true;for(unsigned i=0;i<20;i++)tick(6900,7410,430);
 assert(charge_get()->running&&mos&&requests==before+1);
 /* Reduce one PPS step when current approaches the raw protection ceiling. */
 for(unsigned i=0;i<20&&requests==before+1;i++)tick(6900,7410,480);
 assert(requests==before+2&&target==7420&&mos);
 ready=true;tick(6900,7410,400);
 now++;sample(6900,7410,500);assert(mos);
 now++;sample(6900,7410,501);assert(!mos&&charge_get()->trips==1);
 before=requests;for(unsigned i=0;i<26;i++)tick(7420,7401,0);
 assert(requests==before+1&&!mos);charge_stop();
 reset();align();tick(6900,7401,0);assert(!mos&&!charge_get()->running&&charge_get()->error==CHARGE_REVERSE);
 for(unsigned n=0;n<200;n++)tick(6900,7401,0);assert(!mos&&!charge_get()->running);
 reset();align();sample(7420,0,0);assert(!mos&&!charge_get()->running&&charge_get()->error==CHARGE_ADC);
 reset();align();now+=26;sample(7420,7400,0);assert(!mos&&!charge_get()->running&&charge_get()->error==CHARGE_ADC);
 reset();align();charge_bench_tick(now+25);assert(mos);charge_bench_tick(now+26);assert(!mos&&charge_expired());charge_poll(now+26);assert(!charge_get()->running);
 reset();align();sample(8420,8400,501);assert(!mos&&charge_get()->phase==CHARGE_DONE);
 reset();align();charge_sample_invalid();assert(!mos&&charge_get()->error==CHARGE_ADC);
 reset();align();now+=26;charge_poll(now);assert(!mos&&charge_get()->error==CHARGE_ADC);
 reset();align();now++;sample(8420,8400,10);assert(!mos&&charge_get()->phase==CHARGE_DONE);
 reset();align();pd.fallback_5v=1;charge_poll(now);assert(!mos&&charge_get()->error==CHARGE_PD_LOST);
 reset();sample(5000,7401,0);assert(charge_start(now)==0);for(unsigned i=0;i<151;i++)tick(5000,7401,0);
 assert(!mos&&charge_get()->error==CHARGE_TIMEOUT);
 /* Noise may delay connection, but cannot freeze isolated-source adjustment. */
 reset();sample(5000,7401,0);assert(charge_start(now)==0);ready=true;before=requests;
 for(unsigned i=0;i<12&&requests==before;i++)tick(i&1?7620:7580,7401,0);
 assert(requests==before+1&&target==7400&&!mos);
 reset();align();
 measurement_t spike={.vbus_mv=7420,.vbat_mv=7401,.current_ma=40,.current_peak_ma=501,.voltage_valid=1,.current_valid=1};
 charge_sample(&spike,++now);assert(!mos&&charge_get()->trips==1&&charge_get()->peak_ma==501);
 reset();align();
 for(unsigned trip=1;trip<=5;trip++){
  now++;sample(7420,7408,501);assert(!mos&&charge_get()->trips==trip);
  if(trip==5)break;
  for(unsigned i=0;i<26;i++)tick(7420,7401,0);
  ready=true;for(unsigned i=0;i<10&&!mos;i++)tick(7420,7401,0);assert(mos);
 }
 assert(!charge_get()->running);
 reset();now=0xfffffff0u;sample(5000,7401,0);now+=5; /* next tick spans wrap at exactly 25ms */assert(charge_start(now)==0);ready=true;
 for(unsigned i=0;i<10&&!mos;i++)tick(7420,7401,0);assert(mos);
 charge_stop();assert(!charge_set_current(450,now)&&charge_set_current(500,now));
 assert(charge_set_cutoff(12600)&&charge_get()->config.cells==3);assert(!charge_set_cutoff(8500));
 /* A bounded run is stopped by the tick even if the main loop stops polling. */
 reset();sample(5000,11000,0);
 g_charge_bench_command[1]=3;g_charge_bench_command[2]=12600;
 g_charge_bench_command[3]=1500;g_charge_bench_command[4]=1000;
 g_charge_bench_command[5]=415744;
 g_charge_bench_command[6]=9868;g_charge_bench_command[7]=9887;
 g_charge_bench_command[0]=CHARGE_BENCH_MAGIC;charge_bench_poll(now);
 assert(charge_get()->running&&current_request==1500&&calibration.zero_q8==415744);
 assert(trims[0]==9868&&trims[1]==9887);
 charge_bench_tick(now+26);assert(g_charge_bench_latched==2&&!mos);
 charge_bench_poll(now+26);assert(!charge_get()->running&&g_charge_bench_result[0]==3);
 assert(calibration.zero_q8==419149);g_charge_bench_command[5]=0;
 assert(trims[0]==10000&&trims[1]==10000);g_charge_bench_command[6]=g_charge_bench_command[7]=0;
 reset();now=0xffffff00u;sample(5000,11000,0);
 g_charge_bench_command[0]=CHARGE_BENCH_MAGIC;charge_bench_poll(now);
 for(unsigned i=0;i<49;i++){now+=20;sample(11020,11000,100);charge_bench_poll(now);}
 charge_bench_tick(now+20);assert(g_charge_bench_latched==1&&!mos);
 charge_bench_poll(now+20);assert(!charge_get()->running&&g_charge_bench_result[0]==2);
 charge_bench_poll(now+40);assert(!charge_get()->running); /* No automatic restart. */
 reset();sample(5000,11000,0);g_charge_bench_command[1]=0;
 g_charge_bench_command[0]=CHARGE_BENCH_MAGIC;charge_bench_poll(now);
 assert(owned&&!mos&&target==9000&&!charge_get()->running);
 for(unsigned i=0;i<50;i++){now+=20;sample(9000,11000,0);charge_bench_poll(now);assert(!mos);}
 assert(!owned&&g_charge_bench_result[0]==2&&closes==0);
 reset();sample(5000,11000,0);g_charge_bench_command[1]=1;
 g_charge_bench_command[0]=CHARGE_BENCH_MAGIC;charge_bench_poll(now);
 for(unsigned i=0;i<50;i++){now+=20;sample(9000,11000,0);charge_bench_poll(now);}
 assert(owned&&!mos&&g_charge_bench_latched==1&&g_charge_bench_result[0]==2);
 /* A later bounded non-holding probe cleans up the retained 9V contract. */
 g_charge_bench_command[1]=0;g_charge_bench_command[0]=CHARGE_BENCH_MAGIC;charge_bench_poll(now);
 for(unsigned i=0;i<50;i++){now+=20;sample(9000,11000,0);charge_bench_poll(now);}
 assert(!owned&&!mos&&g_charge_bench_result[0]==2);
 reset();sample(5000,11000,0);g_charge_bench_command[1]=3;
 g_charge_bench_command[3]=500;g_charge_bench_command[9]=400;g_charge_bench_command[10]=1000;
 g_charge_bench_command[0]=CHARGE_BENCH_MAGIC;charge_bench_poll(now);
 assert(!charge_get()->running&&!mos&&g_charge_bench_result[0]==4);
 g_charge_bench_command[9]=g_charge_bench_command[10]=0;
 /* A display refresh can defer the bench poll while ADC callbacks continue.
  * The tick must use actual ADC time, not the age of the last main-loop poll. */
 reset();sample(5000,11000,0);g_charge_bench_command[1]=3;g_charge_bench_command[3]=500;
 g_charge_bench_command[4]=1000;g_charge_bench_command[0]=CHARGE_BENCH_MAGIC;charge_bench_poll(now);
 for(unsigned i=0;i<20;i++){now+=10;sample(11020,11000,0);charge_bench_tick(now);}
 assert(!g_charge_bench_latched&&charge_get()->running);
 now+=800;sample(11020,11000,0);charge_bench_tick(now);charge_bench_poll(now);
 assert(g_charge_bench_latched==1&&!mos&&!charge_get()->running);
 puts("PASS: charging policy, raw current peak, bounded bench timer, independent stale cutoff and timer wrap");
}
