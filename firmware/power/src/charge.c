/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "charge.h"
#include "power_service.h"
#include "usbpd_sink.h"
#include "binary_codec.h"
#include <string.h>

#if EL_CHARGE_GUARD
#include "settings_store.h"
#include "measurement_port.h"
static uint32_t session_start,ramp_at,generation,source_errors;
static int16_t signed_ma;
static uint16_t initial_bat;
#endif
#define SETTLE_MS 100u
#define CONTROL_MS 200u
#define REQUEST_TIMEOUT_MS 3000u
#define RETRY_MS 500u
#define MAX_TRIPS 5u
static charge_status_t charge_state;
static volatile uint32_t sampled_at;
static volatile bool guarding,expired;
bool charge_expired(void){return expired;}
bool charge_guard_tick(uint32_t now){
 if(guarding && (uint32_t)(now-sampled_at)>CHARGE_SAMPLE_TIMEOUT_MS)expired=true;
 return expired;
}
static uint32_t phase_at,control_at,last_sequence,last_check;
static uint16_t previous_pd,previous_bat,last_guard,noise_ma,step_ma,step_before_ma;
static bool step_measure_pending;
static uint8_t stable,align_attempts;
static bool sample_valid;

const charge_status_t *charge_get(void){return &charge_state;}
uint32_t charge_sample_time(void){return sampled_at;}
static bool config_valid(const charge_config_t *c){
    return c->cells>=2&&c->cells<=4&&c->limit_ma>=CHARGE_MIN_MA&&c->limit_ma<=CHARGE_MAX_MA&&c->limit_ma%50==0&&
        c->cutoff_mv>c->cells*3000u&&c->cutoff_mv<=c->cells*CHARGE_MAX_CELL_MV&&c->cutoff_mv%CHARGE_STEP_MV==0;
}
static bool battery_valid(void){return charge_state.bat_mv>=charge_state.config.cells*3000u&&charge_state.bat_mv<=charge_state.config.cells*4200u;}
static void finish(uint8_t phase,uint8_t error){
    power_charge_gate(false);power_charge_end();guarding=false;expired=false;charge_state.running=0;charge_state.phase=phase;charge_state.error=error;
}
static void phase(uint8_t value,uint32_t now){charge_state.phase=value;phase_at=now;stable=0;last_sequence=charge_state.sample_sequence;last_check=now;}
void charge_init(void){guarding=expired=false;memset(&charge_state,0,sizeof(charge_state));charge_state.config=(charge_config_t){500,2*CHARGE_MAX_CELL_MV,2};
#if EL_CHARGE_GUARD
    charge_state.config=(charge_config_t){500,12300,3};
#endif
    sample_valid=false;}
/* Compatibility only: current feedback no longer needs an impedance probe. */
bool charge_allow_startup_probe(bool allow){(void)allow;return !charge_state.running;}
bool charge_configure(const charge_config_t *c){
    if(charge_state.running||!config_valid(c))return false;
#if EL_CHARGE_GUARD
    if(c->cutoff_mv<c->cells*3600u)return false;
#ifdef EL_TRIAL_3S
    if(c->cells!=3)return false;
#endif
#endif
    charge_state.config=*c;charge_state.phase=CHARGE_IDLE;charge_state.error=CHARGE_OK;return true;
}
bool charge_set_cutoff(uint16_t mv){
    charge_config_t c=charge_state.config;
    c.cutoff_mv=mv;c.cells=(mv+4199u)/4200u;
    return charge_configure(&c);
}
void charge_stop(void){
    if(charge_state.running||power_charge_owned())power_charge_end();
    guarding=expired=false;charge_state.running=0;charge_state.phase=CHARGE_IDLE;charge_state.error=CHARGE_OK;

}
static bool request(uint16_t mv,uint8_t next,uint32_t now){
    if(mv<charge_state.config.cells*3000u||mv>charge_state.config.cutoff_mv||
       !power_available(true,mv,charge_state.live_limit_ma)||!power_charge_request(mv,charge_state.live_limit_ma)){
        finish(CHARGE_FAULT,CHARGE_NO_PPS);return false;
    }
    charge_state.request_mv=mv;phase(next,now);return true;
}
static uint16_t align_voltage(void){return (uint16_t)((charge_state.bat_mv/20u+1u)*20u);}
bool charge_set_current(uint16_t ma,uint32_t now){
    (void)now;
    charge_config_t c=charge_state.config;c.limit_ma=ma;
    return charge_configure(&c); /* Running parameters are immutable. */
}
#if EL_CHARGE_GUARD
/* The normal current_limit API intentionally clips to board current. Check
 * the raw advertised fixed PDO and one APDO spanning the whole pack range. */
static bool qualified_source(void){
    const usbpd_sink_status_t *s=usbpd_sink_get_status();
    if(!s->connected||s->revision<2||s->fallback_5v)return false;
    bool fixed=false,pps=false;
    for(unsigned i=1;i<=s->source_pdo_count;i++){
        uint32_t p=usbpd_sink_get_source_pdo(i);
        if(!(p>>30)&&((p>>10)&1023)==400&&(p&1023)==500)fixed=true;
        if((p&0xf8000000u)==0xc0000000u&&(p&127)==100&&
           ((p>>8)&255)*100u<=charge_state.config.cells*3200u&&
           ((p>>17)&255)*100u>=charge_state.config.cutoff_mv)pps=true;
    }
    return fixed&&pps;
}
static bool calibrated(void){
    const calibration_t *c=measurement_calibration();
    if(c->points_valid!=3||!calibration_valid(c)||
       (settings_store_status()!=0&&settings_store_status()!=2)||
       memcmp(c,settings_store_calibration(),sizeof *c))return false;
    if(c->current_reference[0]>300||c->current_reference[2]<(int)CHARGE_MAX_MA)return false;
    for(unsigned i=0;i<4;i++){
        int d=c->voltage_reference[i]-5000*(int)(i+1);
        int drift=c->voltage_input[i]/1000-c->voltage_reference[i];
        if(drift< -500||drift>500)return false;
        if(d < -300 || d>300)return false;
    }
    for(unsigned i=1;i<3;i++){
        int dx=c->current_input[i]-c->current_input[i-1];
        int dy=c->current_reference[i]-c->current_reference[i-1];
        if(dx<dy*700||dx>dy*1300)return false;
    }
    return true;
}
charge_error_t charge_preflight(uint32_t now){
#if defined(EL_TRIAL_3S) && defined(CH32X035)
    if(!measurement_port_sane())return CHARGE_SENSOR;
#endif
    if(!calibrated())return CHARGE_CAL;
    if(!settings_bus_ratio())return CHARGE_MATCH;
    if(!qualified_source())return CHARGE_SOURCE;
    if(!sample_valid||(uint32_t)(now-sampled_at)>CHARGE_SAMPLE_TIMEOUT_MS)return CHARGE_ADC;
    if(signed_ma< -60||signed_ma>60||last_guard>100)return CHARGE_ZERO;
    if(!battery_valid()||charge_state.bat_mv<charge_state.config.cells*3200u||
       (charge_state.config.cells==3&&charge_state.bat_mv>=12000u))return CHARGE_BAT_RANGE;
    if(charge_state.bat_mv+40u>=charge_state.config.cutoff_mv)return CHARGE_CUTOFF;
    return CHARGE_OK;
}
/* Historical bench and remote callers cannot start the guarded board. */
charge_error_t charge_start(uint32_t now){(void)now;return CHARGE_CONFIRM;}
charge_error_t charge_start_local(uint32_t now){
    if(charge_state.running)return CHARGE_BUSY;
    uint8_t error=charge_preflight(now);
    if(!error&&!config_valid(&charge_state.config))error=CHARGE_CONFIG;
    if(!error){
        session_start=ramp_at=now;generation=usbpd_sink_capabilities_generation();
        source_errors=usbpd_sink_get_status()->errors;
        initial_bat=charge_state.bat_mv;
        charge_state.live_limit_ma=CHARGE_MIN_MA;
    }
#else
charge_error_t charge_start(uint32_t now){
    if(charge_state.running)return CHARGE_BUSY;
    charge_state.live_limit_ma=charge_state.config.limit_ma;
    uint8_t error=!config_valid(&charge_state.config)?CHARGE_CONFIG:
        !sample_valid||(uint32_t)(now-sampled_at)>CHARGE_SAMPLE_TIMEOUT_MS?CHARGE_ADC:
        !battery_valid()?CHARGE_BAT_RANGE:charge_state.bat_mv>=charge_state.config.cutoff_mv?CHARGE_CUTOFF:
        !power_available(true,align_voltage(),charge_state.config.limit_ma)?CHARGE_NO_PPS:CHARGE_OK;
#endif
    if(error){charge_state.error=error;charge_state.phase=CHARGE_FAULT;return (charge_error_t)error;}
    expired=false;guarding=true;charge_state.running=1;charge_state.error=CHARGE_OK;charge_state.model_valid=0;charge_state.resistance_mohm=0;
    charge_state.steps=charge_state.trips=0;charge_state.predicted_ma=charge_state.peak_ma=0;align_attempts=0;
    charge_state.probe_used=0;noise_ma=0;step_ma=100;step_measure_pending=false;
    power_charge_begin();request(align_voltage(),CHARGE_WAIT_ALIGN,now);
    return (charge_error_t)charge_state.error;
}
#if !EL_CHARGE_GUARD
static void retry(uint8_t error,uint32_t now){
    /* The gate is latched off before changing state; the PD service cannot reopen it. */
    power_charge_gate(false);charge_state.error=error;charge_state.model_valid=0;charge_state.resistance_mohm=0;
    charge_state.predicted_ma=0;align_attempts=0;step_measure_pending=false;phase(CHARGE_RETRY,now);
    if(error==CHARGE_OVERCURRENT&&++charge_state.trips>=MAX_TRIPS)finish(CHARGE_FAULT,CHARGE_OVERCURRENT);
}
#endif
void charge_sample_invalid(void){sample_valid=false;if(charge_state.running)finish(CHARGE_FAULT,CHARGE_ADC);}
void charge_sample(const measurement_t *m,uint32_t now){
    if(charge_state.running&&(expired||(uint32_t)(now-sampled_at)>CHARGE_SAMPLE_TIMEOUT_MS)){
        charge_sample_invalid();return;
    }
    sampled_at=now;++charge_state.sample_sequence;charge_state.pd_mv=m->vbus_mv;charge_state.bat_mv=m->vbat_mv;charge_state.current_ma=m->current_ma;
    sample_valid=m->voltage_valid&&m->current_valid&&!m->zero_busy;
    uint16_t guard=m->current_peak_ma>m->current_ma?m->current_peak_ma:m->current_ma;
    last_guard=guard;
#if EL_CHARGE_GUARD
    signed_ma=m->signed_ma;
#endif
    if(!charge_state.running)return;
    if(guard>charge_state.peak_ma)charge_state.peak_ma=guard;
    if(!sample_valid||expired||m->vbat_mv<charge_state.config.cells*3000u||!m->vbus_mv){
        charge_sample_invalid();return;
    }
    if(m->vbat_mv>=charge_state.config.cutoff_mv){finish(CHARGE_DONE,CHARGE_CUTOFF);return;}
    /* No averaging, UI timer, or PD command is allowed before this cutoff. */
    /* A zero clamped forward-current reading cannot rule out
     * reverse flow. Fail closed if the source trails BAT by more than a
     * PPS step with no measured forward current. */
    if(power_output_active()&&!m->current_ma&&m->vbus_mv+CHARGE_STEP_MV<m->vbat_mv){
        finish(CHARGE_FAULT,CHARGE_REVERSE);return;
    }
#if EL_CHARGE_GUARD
    if(power_output_active()&&m->vbat_mv+100u<m->vbus_mv&&m->current_ma<30){
        finish(CHARGE_FAULT,CHARGE_MODEL);return;
    }
    if(power_output_active()&&signed_ma< -100){finish(CHARGE_FAULT,CHARGE_REVERSE);return;}
    if(power_output_active()&&guard>charge_state.live_limit_ma){
        ++charge_state.trips;finish(CHARGE_FAULT,CHARGE_OVERCURRENT);return;
    }
    if(!power_output_active()&&(m->vbat_mv+80u<initial_bat||m->vbat_mv>initial_bat+80u)){
        finish(CHARGE_FAULT,CHARGE_BAT_RANGE);return;
    }
#else
    if(power_output_active()&&guard>charge_state.config.limit_ma){retry(CHARGE_OVERCURRENT,now);return;}
#endif
    if(power_output_active()&&guard>m->current_ma&&guard-m->current_ma>noise_ma)noise_ma=guard-m->current_ma;
}
static bool settled(uint32_t now){
    if((uint32_t)(now-phase_at)<SETTLE_MS||last_sequence==charge_state.sample_sequence||(uint32_t)(now-last_check)<20u)return false;
    last_sequence=charge_state.sample_sequence;last_check=now;
    int pd=(int)charge_state.pd_mv-previous_pd,bat=(int)charge_state.bat_mv-previous_bat;
    stable=(pd>=-10&&pd<=10&&bat>=-10&&bat<=10)?stable+1u:0u;
    previous_pd=charge_state.pd_mv;previous_bat=charge_state.bat_mv;
    return stable>=3;
}
static bool close_gate(uint32_t now){
#if EL_CHARGE_GUARD
    if(last_guard>100||signed_ma< -60||signed_ma>60){finish(CHARGE_FAULT,CHARGE_ZERO);return false;}
    ramp_at=now;
#endif
    if(last_guard>charge_state.live_limit_ma){finish(CHARGE_FAULT,CHARGE_OVERCURRENT);return false;}
    if(!power_charge_gate(true)){finish(CHARGE_FAULT,CHARGE_PD_LOST);return false;}
    charge_state.error=CHARGE_OK;phase(CHARGE_MEASURE,now);return true;
}
static void regulate(uint32_t now){
    uint16_t current=charge_state.current_ma;
    /* Reserve measured guard noise, without filtering or raising the trip
     * threshold. No loaded voltage or resistance enters this control law. */
    uint32_t reserve=(uint32_t)noise_ma+25u;if(reserve<50u)reserve=50u;
#if EL_CHARGE_GUARD
    if(charge_state.live_limit_ma<charge_state.config.limit_ma&&now-ramp_at>=1000u){
        if(power_charge_raise()){
            ramp_at=now;phase(CHARGE_WAIT_STEP,now);
        }
        return;
    }
#endif
    uint16_t ceiling=reserve<charge_state.live_limit_ma?charge_state.live_limit_ma-reserve:0;
    uint32_t predicted=(uint32_t)current+step_ma;
    charge_state.predicted_ma=predicted>65535u?65535u:predicted;
    int direction=current>ceiling?-1:predicted<=ceiling?1:0;
    if(!direction)return;
    int next=(int)charge_state.request_mv+direction*(int)CHARGE_STEP_MV;
    if(next<(int)BOARD_PD_MIN_MV||next>charge_state.config.cutoff_mv)return;
    if(power_charge_step((uint16_t)next)){
        step_before_ma=current;step_measure_pending=true;
        charge_state.request_mv=next;phase(CHARGE_WAIT_STEP,now);
    }else charge_state.error=CHARGE_BUSY;
}
void charge_poll(uint32_t now){
    if(!charge_state.running)return;
    if(expired||!sample_valid||(uint32_t)(now-sampled_at)>CHARGE_SAMPLE_TIMEOUT_MS){finish(CHARGE_FAULT,CHARGE_ADC);return;}
    const usbpd_sink_status_t *pd=usbpd_sink_get_status();
    if(!power_charge_owned()||!pd->connected||pd->fallback_5v){finish(CHARGE_FAULT,CHARGE_PD_LOST);return;}
#if EL_CHARGE_GUARD
    if(now-session_start>=CHARGE_SESSION_MS){finish(CHARGE_FAULT,CHARGE_LIMIT_TIME);return;}
    if(generation!=usbpd_sink_capabilities_generation()||pd->errors!=source_errors||!qualified_source()){
        finish(CHARGE_FAULT,CHARGE_PD_LOST);return;
    }
#endif
    switch(charge_state.phase){
    case CHARGE_RETRY:
        if((uint32_t)(now-phase_at)>=RETRY_MS)request(align_voltage(),CHARGE_WAIT_ALIGN,now);
        break;
    case CHARGE_WAIT_ALIGN:
        if(power_charge_ready())phase(CHARGE_ALIGN,now);
        else if((uint32_t)(now-phase_at)>=REQUEST_TIMEOUT_MS)finish(CHARGE_FAULT,CHARGE_TIMEOUT);
        break;
    case CHARGE_WAIT_STEP:
        if(!power_output_active()){finish(CHARGE_FAULT,CHARGE_PD_LOST);break;}
        if(power_charge_ready()){
#if EL_CHARGE_GUARD
            if(pd->contract_ma>charge_state.config.limit_ma){finish(CHARGE_FAULT,CHARGE_PD_LOST);return;}
            charge_state.live_limit_ma=pd->contract_ma;
#endif
            ++charge_state.steps;phase(CHARGE_STEP_SETTLE,now);}
        else if((uint32_t)(now-phase_at)>=REQUEST_TIMEOUT_MS)finish(CHARGE_FAULT,CHARGE_TIMEOUT);
        break;
    case CHARGE_ALIGN:
        if(!power_charge_ready()){finish(CHARGE_FAULT,CHARGE_PD_LOST);break;}
        if((uint32_t)(now-phase_at)>=REQUEST_TIMEOUT_MS){finish(CHARGE_FAULT,CHARGE_TIMEOUT);break;}
        {
            int gap=(int)charge_state.pd_mv-charge_state.bat_mv;
            /* Stability is required to CONNECT, not to move an isolated PPS
             * source toward the battery. Noise must not freeze correction of
             * a persistent out-of-window voltage while MOS is already off. */
            if(gap>=0&&gap<=(int)CHARGE_STEP_MV){if(settled(now))close_gate(now);break;}
            if((uint32_t)(now-phase_at)<SETTLE_MS+60u)break;
            if(++align_attempts>25u){finish(CHARGE_FAULT,CHARGE_TIMEOUT);break;}
            int mv=(int)charge_state.request_mv+(gap<0?20:-20);
            request((uint16_t)mv,CHARGE_WAIT_ALIGN,now);
        }
        break;
    case CHARGE_MEASURE:case CHARGE_STEP_SETTLE:case CHARGE_REGULATE:
        if(!power_charge_ready()||!power_output_active()){finish(CHARGE_FAULT,CHARGE_PD_LOST);break;}
        if(charge_state.phase==CHARGE_MEASURE||charge_state.phase==CHARGE_STEP_SETTLE){
            if((uint32_t)(now-phase_at)<SETTLE_MS)break;
            if(step_measure_pending){
                int delta=(int)charge_state.current_ma-step_before_ma;
                uint16_t observed=(delta<0?-delta:delta)+25u;
                if(observed>step_ma)step_ma=observed;
                step_measure_pending=false;
            }
            charge_state.phase=CHARGE_REGULATE;control_at=now;
        }
        if((uint32_t)(now-control_at)<CONTROL_MS)break;
        control_at=now;charge_state.error=CHARGE_OK;regulate(now);
        break;
    default:finish(CHARGE_FAULT,CHARGE_CONFIG);break;
    }
}
void charge_diagnostics(uint8_t *out){
    memset(out,0,64);out[0]=0x80;out[2]=1;out[3]=charge_state.phase;out[4]=charge_state.error;out[5]=charge_state.running;
    out[6]=charge_state.config.cells;out[7]=charge_state.model_valid;
    put16(out+8,charge_state.config.limit_ma);put16(out+10,charge_state.config.cutoff_mv);
    put16(out+12,charge_state.pd_mv);put16(out+14,charge_state.bat_mv);put16(out+16,charge_state.current_ma);
    put16(out+18,charge_state.request_mv);put16(out+20,charge_state.predicted_ma);put32(out+24,charge_state.resistance_mohm);
    put32(out+28,charge_state.steps);put32(out+32,charge_state.trips);put32(out+36,charge_state.sample_sequence);
    put32(out+40,sampled_at);out[44]=power_output_active();out[45]=charge_state.probe_used;
    put16(out+46,charge_state.peak_ma);
#if EL_CHARGE_GUARD
    out[48]=1;out[49]=measurement_calibration()->points_valid;
    put32(out+50,settings_bus_ratio());put16(out+54,charge_state.live_limit_ma);
    out[56]=charge_state.running?0:charge_preflight(sampled_at);
    put16(out+57,(uint16_t)signed_ma);
#if defined(EL_TRIAL_3S) && defined(CH32X035)
    measurement_bias_report(out+59);
#endif
#endif
}
