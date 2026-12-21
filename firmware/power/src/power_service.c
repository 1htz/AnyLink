/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "power_service.h"
#include "usbpd_sink.h"
#include "board_config.h"
#include "board_power.h"
#include "feature_config.h"
#if EL_CHARGE_GUARD && FEATURE_POWER
#include "measurement.h"
#include "charge.h"
#endif
static uint32_t requested_at,contracts_before;
static bool running,enabled,stopping,elevated,output_on,requested_pps;
static uint16_t requested_mv,requested_ma;
static uint32_t stop_started;
static uint32_t current_ms;
static bool charge_owned,charge_gate;
static bool charge_step_pending;
static uint16_t step_previous_mv,step_previous_ma;
static uint32_t step_errors;
static bool contract_matches(void){
    const usbpd_sink_status_t *s=usbpd_sink_get_status();
    return running&&!stopping&&s->connected&&s->ready&&!s->fallback_5v&&
        s->contracts!=contracts_before&&s->contract_mv==requested_mv&&
        s->contract_ma==requested_ma&&!!s->is_pps==requested_pps;
}
void power_service_init(void){charge_step_pending=charge_owned=charge_gate=false;running=stopping=elevated=output_on=false;board_power_disable();usbpd_sink_init();enabled=true;}
void power_prepare(void){if(!enabled){usbpd_sink_init();enabled=true;elevated=false;}stopping=false;}
void power_service_poll(uint32_t ms){
    current_ms=ms;
    if(!enabled)return;
    usbpd_sink_process(ms);
    const usbpd_sink_status_t *s=usbpd_sink_get_status();
    /* The output belongs to an explicit user request, never background 5V. */
    bool matched=contract_matches();
#if EL_CHARGE_GUARD && FEATURE_POWER
    /* Do not energise an already driven port through supply or calibration. */
    if(!charge_owned&&running&&!output_on&&!measurement_output_clear(ms)){
        board_power_disable();
        if(ms-requested_at>250u)power_stop();
        return;
    }
#endif
    bool hold=charge_owned&&charge_gate&&charge_step_pending&&running&&!stopping&&
        s->connected&&s->ready&&!s->fallback_5v&&s->is_pps&&s->contract_mv==step_previous_mv&&
        s->contract_ma==step_previous_ma&&s->errors==step_errors;
    output_on=(matched||hold)&&(!charge_owned||charge_gate);
    if(matched)charge_step_pending=false;
    if(!output_on&&charge_owned&&charge_gate)charge_gate=false;
    if(output_on)board_power_enable();else board_power_disable();
    if(stopping&&(!s->connected||(s->ready&&s->contract_mv==5000u&&!s->is_pps)||(uint32_t)(ms-stop_started)>=3000u)){
        usbpd_sink_shutdown();stopping=elevated=false;
    }
}
uint16_t power_current_limit(bool pps,uint16_t mv) {
    const usbpd_sink_status_t *s=usbpd_sink_get_status();uint16_t limit=0;
    if(mv<BOARD_PD_MIN_MV||mv>BOARD_PD_MAX_MV)return 0;
    for(uint8_t i=1;i<=s->source_pdo_count;i++){
        uint32_t p=usbpd_sink_get_source_pdo(i);uint16_t ma=0;
        if(!pps&&(p>>30)==0&&((p>>10)&1023u)*50u==mv)ma=(p&1023u)*10u;
        if(pps&&s->revision>=2&&(p&0xf0000000u)==0xc0000000u&&
           mv>=((p>>8)&255u)*100u&&mv<=((p>>17)&255u)*100u)ma=(p&127u)*50u;
        if(ma>limit)limit=ma;
    }
    return limit>BOARD_PD_MAX_MA?BOARD_PD_MAX_MA:limit;
}
bool power_available(bool pps,uint16_t mv,uint16_t ma) {
    uint16_t limit=power_current_limit(pps,mv);
    return limit&&ma>=50u&&ma<=limit&&(!pps||(!(mv%20u)&&!(ma%50u)));
}
bool power_output_active(void){return output_on;}
uint16_t power_voltage_step(bool pps,uint16_t mv,int direction){return power_voltage_step_size(pps,mv,direction,20u);}
uint16_t power_current_step(bool pps,uint16_t mv,uint16_t ma,int direction,bool fast){
    int limit=(power_current_limit(pps,mv)/50u)*50u;
    if(limit<50)return ma;
    int next=(int)ma+(direction<0?-1:1)*(fast?100:50);
    return (uint16_t)(next<50?50:next>limit?limit:next);
}
uint16_t power_voltage_step_size(bool pps,uint16_t mv,int direction,uint16_t step_mv) {
    if(pps){
        int step=step_mv==1000u?1000:step_mv==100u?100:20;
        int next=(int)mv+(direction<0?-step:step),best=direction<0?0:65535;
        const usbpd_sink_status_t *s=usbpd_sink_get_status();
        if(s->revision<2)return mv;
        for(uint8_t i=1;i<=s->source_pdo_count;i++){
            uint32_t p=usbpd_sink_get_source_pdo(i);if((p&0xf0000000u)!=0xc0000000u)continue;
            int lo=(int)(((p>>8)&255u)*100u),hi=(int)(((p>>17)&255u)*100u);
            if(lo<(int)BOARD_PD_MIN_MV)lo=BOARD_PD_MIN_MV;
            if(hi>(int)BOARD_PD_MAX_MV)hi=BOARD_PD_MAX_MV;
            if(lo>hi)continue;
            int candidate=next<lo?lo:next>hi?hi:next;
            if(direction<0&&candidate<mv&&candidate>best)best=candidate;
            if(direction>0&&candidate>mv&&candidate<best)best=candidate;
        }
        return best==0||best==65535?mv:(uint16_t)best;
    }
    uint16_t best=direction<0?0:65535;
    const usbpd_sink_status_t *s=usbpd_sink_get_status();
    for(uint8_t i=1;i<=s->source_pdo_count;i++){
        uint32_t p=usbpd_sink_get_source_pdo(i);if(p>>30)continue;
        uint16_t v=((p>>10)&1023u)*50u;
        if(v<BOARD_PD_MIN_MV||v>BOARD_PD_MAX_MV)continue;
        if(direction<0&&v<mv&&v>best)best=v;
        if(direction>0&&v>mv&&v<best)best=v;
    }
    return best==0||best==65535?mv:best;
}
static bool request(bool pps,uint16_t mv,uint16_t ma) {
    if(!power_available(pps,mv,ma))return false;
    board_power_disable();output_on=false;stopping=false;
    requested_pps=pps;requested_mv=mv;requested_ma=ma;
    contracts_before=usbpd_sink_get_status()->contracts;requested_at=current_ms;
    running=pps?usbpd_sink_set_pps(mv,ma):usbpd_sink_set_fixed(mv,ma);
    if(running&&(pps||mv!=5000u))elevated=true;
    return running;
}
bool power_request(bool pps,uint16_t mv,uint16_t ma){
#if EL_CHARGE_GUARD && FEATURE_POWER
    if(!output_on&&!measurement_output_clear(current_ms))return false;
#endif
    return !charge_owned&&request(pps,mv,ma);
}
void power_charge_begin(void){
    board_power_disable();charge_step_pending=running=output_on=charge_gate=false;charge_owned=true;power_prepare();
}
bool power_charge_request(uint16_t mv,uint16_t ma){
    if(!charge_owned)return false;
    charge_step_pending=charge_gate=output_on=false;board_power_disable();return request(true,mv,ma);
}
static bool charge_adjust(uint16_t mv,uint16_t ma){
    if(!charge_owned||!charge_gate||!output_on||charge_step_pending||!contract_matches()||
       !power_available(true,mv,ma))return false;
    if(!usbpd_sink_set_pps_step(mv,ma))return false;
    const usbpd_sink_status_t *s=usbpd_sink_get_status();
    step_previous_ma=requested_ma;step_previous_mv=requested_mv;step_errors=s->errors;contracts_before=s->contracts;
    requested_mv=mv;requested_ma=ma;requested_at=current_ms;charge_step_pending=true;return true;
}
bool power_charge_step(uint16_t mv){
    return (mv==requested_mv+20u||mv+20u==requested_mv)&&charge_adjust(mv,requested_ma);
}
#if EL_CHARGE_GUARD && FEATURE_POWER
bool power_charge_raise(void){
    return requested_ma+50u<=charge_get()->config.limit_ma&&charge_adjust(requested_mv,requested_ma+50u);
}
#else
bool power_charge_raise(void){return false;}
#endif
bool power_charge_ready(void){return charge_owned&&contract_matches();}
bool power_charge_owned(void){return charge_owned;}
bool power_charge_gate(bool on){
    if(!on){charge_step_pending=charge_gate=output_on=false;board_power_disable();return true;}
    if(!power_charge_ready())return false;
    charge_gate=output_on=true;board_power_enable();return true;
}
void power_charge_end(void){if(charge_owned)power_stop();}
void power_stop(void){
    charge_step_pending=charge_owned=charge_gate=false;running=output_on=false;board_power_disable();
    if(!enabled)return;
    if(!elevated){usbpd_sink_shutdown();stopping=false;return;}
    if(!stopping){(void)usbpd_sink_set_fixed(5000u,1000u);stopping=true;stop_started=current_ms;}
}
bool power_request_settled(void){return running&&(usbpd_sink_get_status()->contracts!=contracts_before||(uint32_t)(current_ms-requested_at)>=3000u);}
bool power_ready_for_io(void){
    if(charge_owned){power_stop();return false;}
    if(!enabled)return true;
    const usbpd_sink_status_t *s=usbpd_sink_get_status();
    if(!elevated||!s->connected||(s->ready&&s->contract_mv==5000u&&!s->is_pps)){
        board_power_disable();output_on=false;
        usbpd_sink_shutdown();stopping=running=elevated=false;return true;
    }
    if(!stopping)power_stop();
    return false;
}
