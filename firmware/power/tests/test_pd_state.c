/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "usbpd_sink.h"
#include "usbpd_phy.h"
#include "pd_messages.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t packet[30],event,last_type,send_result=1,tx_id;static uint32_t sent_rdo;static unsigned sends,off;static bool cc=true;
void board_power_disable(void){++off;}void board_power_enable(void){}
bool usbpd_phy_init(void){return true;}void usbpd_phy_reset(bool detached){event=0;}
uint8_t usbpd_phy_send(uint8_t type,const uint32_t *objects,uint8_t count,uint8_t revision,uint8_t id){last_type=type;tx_id=id;++sends;if(count)sent_rdo=objects[0];return send_result;}
uint8_t usbpd_phy_poll(uint32_t now,uint8_t out[30]){uint8_t result=event;event=0;memcpy(out,packet,30);return result;}
void usbpd_phy_receive(void){}bool usbpd_phy_busy(void){return false;}
uint8_t usbpd_phy_cc(bool connected){return cc;}void usbpd_phy_select(uint8_t pin){}
static void inject(unsigned type,unsigned count,unsigned id,uint32_t now){packet[0]=type|0x80;packet[1]=(count<<4)|(id<<1);event=1;usbpd_sink_process(now);}
int main(void){
 usbpd_sink_init();for(unsigned t=5;t<=25;t+=5)usbpd_sink_process(t);assert(usbpd_sink_get_status()->connected);
 uint32_t pdo=(100u<<10)|300;memcpy(packet+2,&pdo,4);inject(1,1,0,30);assert(last_type==2&&usbpd_sink_get_status()->state==USBPD_WAIT_ACCEPT);
 inject(3,0,1,31);inject(6,0,2,32);assert(usbpd_sink_get_status()->ready&&usbpd_sink_get_status()->contract_mv==5000);
 unsigned before=sends;usbpd_sink_shutdown();usbpd_sink_process(40);assert(sends==before&&usbpd_sink_get_status()->ready);
 inject(13,0,3,50);assert(last_type==3&&usbpd_sink_get_status()->state==USBPD_WAIT_CAPABILITIES);
 event=2;usbpd_sink_process(60);assert(!usbpd_sink_get_status()->ready&&off>0);
 cc=false;for(unsigned t=65;t<170;t+=5)usbpd_sink_process(t);assert(!usbpd_sink_get_status()->connected);
 /* Real sink transitions: approved charging steps keep MOS through Request,
  * Accept, and PS_RDY; ordinary voltage changes and protocol errors do not. */
 cc=true;usbpd_sink_init();for(unsigned t=5;t<=25;t+=5)usbpd_sink_process(t);
 uint32_t caps[]={pdo,0xc0000000u|(200u<<17)|(33u<<8)|60u};memcpy(packet+2,caps,sizeof(caps));
 inject(1,2,0,30);inject(3,0,1,31);inject(6,0,2,32);
 /* Even a source offering PPS down to 3.3 V must stay at or above 5 V. */
 assert(!usbpd_sink_set_pps(3300,500));
 assert(!usbpd_sink_set_pps(4980,500));
 assert(usbpd_sink_get_status()->requested_mv==5000);
 assert(usbpd_sink_set_pps(7400,500));usbpd_sink_process(40);inject(3,0,3,41);inject(6,0,4,42);
 assert(usbpd_sink_get_status()->is_pps&&usbpd_sink_get_status()->contract_mv==7400);
 unsigned off_before=off;
 assert(!usbpd_sink_set_pps_step(7440,500));assert(!usbpd_sink_set_pps_step(7420,550));
 assert(usbpd_sink_set_pps_step(7420,500));usbpd_sink_process(50);
 assert(off==off_before&&usbpd_sink_get_status()->ready&&usbpd_sink_get_status()->contract_mv==7400);
 inject(3,0,5,51);assert(off==off_before);inject(6,0,6,52);
 assert(off==off_before&&usbpd_sink_get_status()->contract_mv==7420);
 assert(usbpd_sink_set_pps_step(7400,500));usbpd_sink_process(54);
 inject(3,0,7,55);inject(6,0,0,56);
 assert(off==off_before&&usbpd_sink_get_status()->contract_mv==7400);
 assert(usbpd_sink_set_pps_step(7420,500));usbpd_sink_process(60);inject(4,0,1,61);
 assert(off>off_before&&!usbpd_sink_get_status()->ready);
 puts("PASS: portable PD attach/capability/accept/ready, background 5V, soft-reset and detach");return 0;
}
