/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "power_service.h"
#include "usbpd_sink.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static usbpd_sink_status_t s;
static uint32_t pdos[7];
static unsigned stopped,disabled,polls;
static bool mos;
void board_power_disable(void){++stopped;mos=false;}
void board_power_enable(void){mos=true;}
void usbpd_sink_init(void){s.connected=1;}
void usbpd_sink_process(uint32_t ms){(void)ms;++polls;}
void usbpd_sink_shutdown(void){++disabled;s.requested_mv=5000;}
const usbpd_sink_status_t *usbpd_sink_get_status(void){return &s;}
uint32_t usbpd_sink_get_source_pdo(uint8_t p){return p&&p<=s.source_pdo_count?pdos[p-1]:0;}
uint8_t usbpd_sink_set_fixed(uint16_t v,uint16_t a){s.requested_mv=v;s.requested_ma=a;return 1;}
uint8_t usbpd_sink_set_pps(uint16_t v,uint16_t a){return usbpd_sink_set_fixed(v,a);}
uint8_t usbpd_sink_set_pps_step(uint16_t v,uint16_t a){return usbpd_sink_set_fixed(v,a);}
int main(void){
    power_service_init();assert(power_ready_for_io());power_prepare();
    s.revision=2;s.source_pdo_count=5;
    pdos[0]=0x0001912c;pdos[1]=0x0002d12c;pdos[2]=0x0004b12c;pdos[3]=0x0006412c;pdos[4]=0xc1a42164;
    assert(power_current_limit(0,9000)==3000);
    assert(power_current_limit(1,20000)==3000);
    assert(power_current_limit(1,20020)==0);
    assert(power_current_limit(1,15000)==3000);
    assert(power_voltage_step(0,9000,1)==15000);
    assert(power_voltage_step(0,15000,1)==20000);
    assert(power_voltage_step(0,20000,1)==20000);
    assert(power_voltage_step(1,5000,-1)==5000);
    assert(power_voltage_step(1,20000,1)==20000);
    assert(power_voltage_step(1,5000,1)==5020);
    assert(!power_request(1,20020,1000));
    assert(!power_request(1,9000,3050));
    assert(power_request(1,9000,1500));
    assert(!power_ready_for_io());
    /* The I/O handover cancels the high request and queues a safe 5V return. */
    assert(s.requested_mv==5000);
    power_prepare();assert(power_request(1,9000,1500));
    assert(s.requested_mv==9000&&s.requested_ma==1500);
    assert(!power_request_settled());++s.contracts;assert(power_request_settled());
    power_stop();assert(stopped>=2&&s.requested_mv==5000&&!mos);
    s.ready=1;s.contract_mv=5000;s.is_pps=0;power_service_poll(1);assert(disabled>=1);
    unsigned before=polls;power_service_poll(2);assert(polls==before+1&&s.connected);
    assert(!mos&&!power_output_active()); /* Background 5V does not enable output. */
    assert(power_request(0,20000,1000));power_service_poll(3);assert(!mos);
    s.contract_mv=20000;s.contract_ma=1000;s.is_pps=0;s.ready=1;++s.contracts;
    power_service_poll(4);assert(mos&&power_output_active());
    power_stop();assert(!mos);
    power_prepare();assert(power_request(1,9000,1500));assert(!mos);
    s.contract_mv=9000;s.contract_ma=1500;s.is_pps=1;s.ready=1;++s.contracts;
    power_service_poll(5);assert(mos);
    s.state=USBPD_WAIT_ACCEPT;power_service_poll(5005);assert(mos); /* Same PPS renewal. */
    s.fallback_5v=1;power_service_poll(5006);assert(!mos);
    s.fallback_5v=0;s.ready=0;power_service_poll(5007);assert(!mos);
    s.ready=1;s.connected=0;power_service_poll(5008);assert(!mos);
    s.connected=1;s.contract_mv=5000;power_service_poll(5009);assert(!mos);
    s.contract_mv=9000;s.contract_ma=1000;power_service_poll(5010);assert(!mos);
    s.contract_ma=1500;power_service_poll(5011);assert(mos);
    power_stop();assert(!mos&&!power_output_active());
    assert(power_voltage_step_size(1,5020,1,100)==5120);
    assert(power_voltage_step_size(1,5120,-1,100)==5020);
    assert(power_voltage_step_size(1,19980,1,100)==20000);
    assert(power_voltage_step_size(1,5020,-1,100)==5000);
    assert(power_voltage_step_size(1,5000,1,1000)==6000);
    assert(power_voltage_step_size(1,6000,-1,1000)==5000);
    assert(power_voltage_step_size(1,19900,1,1000)==20000);
    assert(power_current_step(1,9000,1050,1,true)==1150);
    assert(power_current_step(1,9000,1050,-1,true)==950);
    assert(power_current_step(1,9000,2950,1,true)==3000);
    assert(power_current_step(1,9000,100,-1,true)==50);
    assert(power_current_step(1,9000,1000,1,false)==1050);
    /* A source whose PPS range starts at 5.5V remains reachable. */
    pdos[4]=(0xc1a42164&~0xff00u)|(55u<<8);
    assert(power_voltage_step(1,5000,1)==5500);
    s.revision=1;assert(power_current_limit(1,9000)==0);
    s.revision=2;s.connected=1;power_charge_begin();assert(power_charge_owned()&&!mos);
    assert(!power_request(false,9000,1000)); /* Normal output cannot bypass charge ownership. */
    assert(power_charge_request(9000,500));s.ready=1;s.contract_mv=9000;s.contract_ma=500;s.is_pps=1;++s.contracts;
    power_service_poll(6000);assert(power_charge_ready()&&!mos); /* PS_RDY alone cannot close MOS. */
    assert(power_charge_gate(true)&&mos);power_charge_gate(false);
    power_service_poll(6001);assert(!mos); /* A fast trip remains off on the next PD poll. */
    assert(power_charge_gate(true));unsigned stop_count=stopped;
    assert(!power_charge_step(9040));assert(power_charge_step(9020)&&mos&&stopped==stop_count);
    power_service_poll(6002);assert(mos&&stopped==stop_count&&!power_charge_ready());
    s.contract_mv=9020;++s.contracts;power_service_poll(6003);assert(mos&&power_charge_ready()&&stopped==stop_count);
    assert(power_charge_step(9000));power_service_poll(6004);assert(mos&&stopped==stop_count);
    s.contract_mv=9000;++s.contracts;power_service_poll(6005);assert(mos&&power_charge_ready());
    assert(power_charge_step(9020));power_charge_gate(false);power_service_poll(6006);assert(!mos);
    s.contract_mv=9020;++s.contracts;power_service_poll(6007);assert(!mos); /* Late PS_RDY cannot undo an overcurrent trip. */
    power_charge_end();assert(!mos&&!power_charge_owned());
    puts("PASS: 20V/source bounds, PPS fast steps, MOS contract/renewal/fault/stop, PD2 rejection");
    return 0;
}
