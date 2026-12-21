/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
/* Full controller + power gate + PD policy/sink with a simulated PPS source
 * and battery. This is not an electrical transient or battery safety test. */
#include "charge.h"
#include "power_service.h"
#include "usbpd_sink.h"
#include "usbpd_phy.h"
#include "pd_messages.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint32_t now,due;
static uint8_t stage,id;
static bool mos,caps_sent;
static unsigned interrupted,steps;
static uint16_t physical_pd=5000,pending_mv,path_mohm=300,peak_ma;
void board_power_disable(void){if(mos)++interrupted;mos=false;}
void board_power_enable(void){mos=true;}
bool usbpd_phy_init(void){return true;}
void usbpd_phy_reset(bool detached){stage=0;}
void usbpd_phy_receive(void){}
bool usbpd_phy_busy(void){return false;}
uint8_t usbpd_phy_cc(bool connected){return 1;}
void usbpd_phy_select(uint8_t cc){}
uint8_t usbpd_phy_send(uint8_t type,const uint32_t *objects,uint8_t count,uint8_t revision,uint8_t tx_id){
 if(type==DEF_TYPE_REQUEST){
  assert(count==1);uint32_t r=objects[0];
  pending_mv=(r>>28)==1?5000:(uint16_t)(((r>>9)&0x7ff)*20);
  if(mos){assert(pending_mv==physical_pd+20||pending_mv+20==physical_pd);++steps;}
  stage=1;due=now+2;
 }
 return 1;
}
uint8_t usbpd_phy_poll(uint32_t time,uint8_t out[30]){
 memset(out,0,30);
 if(!caps_sent&&time>=30){
  uint32_t caps[]={(100u<<10)|300u,0xc0000000u|(200u<<17)|(50u<<8)|60u};
  out[0]=DEF_TYPE_SRC_CAP|0x80;out[1]=(2u<<4)|((id++&7u)<<1);memcpy(out+2,caps,sizeof(caps));caps_sent=true;return 1;
 }
 if(!stage||time<due)return 0;
 out[0]=(stage==1?DEF_TYPE_ACCEPT:DEF_TYPE_PS_RDY)|0x80;out[1]=(id++&7u)<<1;
 if(stage==1){stage=2;due=time+2;}else{stage=0;physical_pd=pending_mv;}
 return 1;
}
static void sample(void){
 uint16_t current=mos&&physical_pd>7401?(physical_pd-7401u)*1000u/path_mohm:0;
 if(current>peak_ma)peak_ma=current;
 measurement_t m={.vbus_mv=physical_pd,.vbat_mv=(uint16_t)(7401u+current/10u),.current_ma=current,.voltage_valid=1,.current_valid=1};
 charge_sample(&m,now);
}
static void tick(void){++now;sample();power_service_poll(now);charge_poll(now);}
int main(void){
 power_service_init();charge_init();for(unsigned i=0;i<100;i++)tick();
 assert(usbpd_sink_get_status()->ready&&!mos);assert(charge_start(now)==CHARGE_OK);
 for(unsigned i=0;i<3500;i++)tick();
 assert(charge_get()->running&&mos&&steps>=2&&interrupted==0);
 assert(peak_ma<=500&&charge_get()->steps==steps&&charge_get()->phase==CHARGE_REGULATE);
 /* A sudden resistance change beats the prediction; fast measured current
  * must open the switch before PD polling can continue. */
 path_mohm=50;++now;sample();assert(!mos&&interrupted==1&&charge_get()->phase==CHARGE_RETRY);
 power_service_poll(now);assert(!mos);
 for(unsigned i=0;i<1000;i++)tick();
 assert(mos&&charge_get()->running&&charge_get()->trips==1&&interrupted==1);
 assert(physical_pd==7420);charge_stop();assert(!mos&&!charge_get()->running);
 for(unsigned i=0;i<1000;i++)tick();path_mohm=300;
 assert(charge_start(now)==CHARGE_OK);for(unsigned i=0;i<2000;i++)tick();
 assert(!charge_get()->model_valid&&mos);
 unsigned before=interrupted;
 assert(!charge_set_current(1000,now)&&mos&&interrupted==before);
 for(unsigned i=0;i<2000;i++)tick();
 assert(charge_get()->running&&mos&&charge_get()->config.limit_ma==500);
 assert(usbpd_sink_get_status()->contract_ma==500&&charge_get()->current_ma<=500);
 charge_stop();assert(!mos);
 puts("PASS: full PPS charge loop keeps MOS continuously on across steps, holds below limit, and realigns only after overcurrent");
}
