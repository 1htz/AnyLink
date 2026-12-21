/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
/* Synthetic PPS and ADC inputs only. No USB hardware access. */
#include "charge.h"
#include "power_service.h"
#include "usbpd_sink.h"
#include "usbpd_phy.h"
#include "pd_messages.h"
#include "settings_store.h"
#include "key_filter.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>
#if !EL_CHARGE_GUARD
#error Must exercise the guarded policy
#endif
static uint32_t now,due;
static uint8_t stage,id;
static bool mos,caps_sent,clear,missing_fixed,missing_pps,small_range;
static unsigned closes;
static uint16_t physical_pd=5000,pending_mv,bat=11101,first_request;
static uint32_t ratio=1043903;
static uint8_t store;
static calibration_t cal={.voltage_gain=10000,.current_gain=10000,.zero_q8=MEAS_ZERO_DEFAULT,
 .voltage_input={5000000,10000000,15000000,20000000},.voltage_reference={5000,10000,15000,20000},
 .current_input={0,1200000,2400000},.current_reference={0,1200,2400},.points_valid=3};
const calibration_t *measurement_calibration(void){return &cal;}
const calibration_t *settings_store_calibration(void){return &cal;}
uint32_t settings_bus_ratio(void){return ratio;}
uint8_t settings_store_status(void){return store;}
bool measurement_output_clear(uint32_t ms){return clear;}
void board_power_disable(void){mos=false;}
void board_power_enable(void){if(!mos)++closes;mos=true;}
bool usbpd_phy_init(void){return true;}
void usbpd_phy_reset(bool detached){stage=0;}
void usbpd_phy_receive(void){}
bool usbpd_phy_busy(void){return false;}
uint8_t usbpd_phy_cc(bool connected){return 1;}
void usbpd_phy_select(uint8_t cc){}
uint8_t usbpd_phy_send(uint8_t type,const uint32_t *objects,uint8_t count,uint8_t revision,uint8_t tx_id){
 if(type==DEF_TYPE_REQUEST){
  uint32_t r=objects[0];pending_mv=(r>>28)==1?5000:(uint16_t)(((r>>9)&0x7ff)*20);
  if((r>>28)==3){
   if(!first_request)first_request=(r&127)*50;
   assert((r&127)*50<=1000);
   if(mos)assert(pending_mv==physical_pd+20||pending_mv+20==physical_pd||pending_mv==physical_pd);
  }
  stage=1;due=now+2;
 }
 return 1;
}
uint8_t usbpd_phy_poll(uint32_t time,uint8_t out[30]){
 memset(out,0,30);
 if(!caps_sent&&time>=30){
  uint32_t caps[]={(100u<<10)|300u,(400u<<10)|(missing_fixed?300:500),
    0xc0000000u|((small_range?110u:210u)<<17)|(33u<<8)|(missing_pps?60u:100u)};
  out[0]=DEF_TYPE_SRC_CAP|0x80;out[1]=(3u<<4)|((id++&7u)<<1);memcpy(out+2,caps,sizeof(caps));caps_sent=true;return 1;
 }
 if(!stage||time<due)return 0;
 out[0]=(stage==1?DEF_TYPE_ACCEPT:DEF_TYPE_PS_RDY)|0x80;out[1]=(id++&7u)<<1;
 if(stage==1){stage=2;due=time+2;}else{stage=0;physical_pd=pending_mv;}
 return 1;
}
static void sample(int ma){
 measurement_t m={.vbus_mv=physical_pd,.vbat_mv=bat,.current_ma=ma>0?ma:0,.signed_ma=ma,.voltage_valid=1,.current_valid=1};
 charge_sample(&m,now);
}
static void tick(unsigned n){
 while(n--){++now;sample(mos&&physical_pd>bat?(physical_pd-bat)*1000/300:0);power_service_poll(now);charge_poll(now);}
}
static void reset(void){
 charge_init();caps_sent=false;now=0;physical_pd=5000;first_request=0;bat=11101;power_service_init();tick(150);
 assert(!mos&&usbpd_sink_get_status()->ready);
}
static void live(void){
 reset();assert(charge_set_current(1000,now));assert(charge_start_local(now)==CHARGE_OK);
 tick(500);assert(first_request==500&&mos&&charge_get()->live_limit_ma==500);
}
int main(void){
 key_filter_init(0,0);key_charge_prompt(1);
 assert(!key_filter_update(5,1));assert(!key_filter_update(5,21));assert(!key_filter_update(5,3020));
 assert(key_filter_update(5,3021)==KEY_EVENT_CONFIRM_LOCAL);assert(!key_filter_update(0,3022));assert(!key_filter_update(0,3042));
 key_charge_prompt(1);key_filter_update(5,4000);key_filter_update(5,4020);
 assert(key_filter_update(0,4800)==KEY_EVENT_BACK);assert(!key_filter_update(0,4820));
 reset();assert(!power_request(false,5000,500));assert(charge_start(now)==CHARGE_CONFIRM);
 assert(!charge_set_cutoff(16400));assert(!charge_set_cutoff(12600));assert(!charge_set_current(1050,now));
 for(int i=0;i<3;i++){cal.points_valid=i;assert(charge_start_local(now)==CHARGE_CAL&&!mos);}
 cal.points_valid=3;store=1;assert(charge_start_local(now)==CHARGE_CAL);store=3;assert(charge_start_local(now)==CHARGE_CAL);store=0;
 ratio=0;assert(charge_start_local(now)==CHARGE_MATCH);ratio=1043903;
 missing_fixed=true;reset();assert(charge_start_local(now)==CHARGE_SOURCE);missing_fixed=false;
 missing_pps=true;reset();assert(charge_start_local(now)==CHARGE_SOURCE);missing_pps=false;
 small_range=true;reset();assert(charge_start_local(now)==CHARGE_SOURCE);small_range=false;
 reset();bat=12200;sample(0);assert(charge_start_local(now)==CHARGE_BAT_RANGE);
 bat=11101;sample(-91);assert(charge_start_local(now)==CHARGE_ZERO);
 live();tick(1300);assert(mos&&charge_get()->live_limit_ma==550);
 tick(14000);assert(mos&&charge_get()->live_limit_ma==1000);
 unsigned n=closes;sample(1001);assert(!mos&&charge_get()->error==CHARGE_OVERCURRENT);
 tick(5000);assert(!mos&&!charge_get()->running&&n==closes);
 live();sample(-110);assert(!mos&&charge_get()->error==CHARGE_REVERSE);
 live();bat=12301;sample(1);assert(!mos&&charge_get()->phase==CHARGE_DONE);
 live();assert(charge_guard_tick(now+26));now+=26;charge_poll(now);assert(!mos&&charge_get()->error==CHARGE_ADC);
 live();caps_sent=false;tick(1);assert(!mos&&charge_get()->error==CHARGE_PD_LOST);
 live();tick(CHARGE_SESSION_MS);assert(!mos&&charge_get()->error==CHARGE_LIMIT_TIME);
 puts("PASS: 3S physical hold, source ratings, calibration, lockout, 500-1000mA PPS ramp, OCP latch, reverse, cutoff, stale samples, renegotiation and session timer");
}
