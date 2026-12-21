/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "charge_bench.h"
#if FEATURE_POWER && FEATURE_DIAGNOSTICS
#include "charge.h"
#include "board_power.h"
#include "power_service.h"
#include "app.h"
#include <string.h>
volatile uint32_t g_charge_bench_command[11];
volatile uint32_t g_charge_bench_result[16];
volatile uint32_t g_charge_bench_trace[CHARGE_BENCH_ROWS][8];
volatile uint32_t g_charge_bench_adc[CHARGE_BENCH_ROWS][2];
volatile uint32_t g_charge_bench_latched;
static volatile uint32_t armed,started,duration;
static uint32_t active,last_record,last_poll,last_flags;
static bool probe_only,probe_hold;

static calibration_t saved_calibration;
static bool temporary_zero;
static uint16_t saved_bus_trim,saved_bat_trim;
static bool temporary_voltage;
static void record(uint32_t now){
    const charge_status_t *c=charge_get();
    uint32_t flags=c->phase|((uint32_t)c->error<<8)|((uint32_t)power_output_active()<<16)|((uint32_t)c->running<<17)|((uint32_t)c->probe_used<<18)|((uint32_t)c->config.limit_ma<<19);
    /* 500ms samples plus gate/error/probe changes retain a complete 30s run.
     * Routine WAIT/SETTLE/REGULATE transitions do not consume extra rows. */
    if(probe_only&&now-started<1000u)return;
    if(now-last_record<(probe_only?20u:500u)&&(flags&0xffffff00u)==(last_flags&0xffffff00u))return;
    uint32_t row=g_charge_bench_result[3];
    if(row>=CHARGE_BENCH_ROWS){row=CHARGE_BENCH_ROWS-1u;++g_charge_bench_result[15];}
    else ++g_charge_bench_result[3];
    g_charge_bench_trace[row][0]=now-started;
    g_charge_bench_trace[row][1]=c->pd_mv;g_charge_bench_trace[row][2]=c->bat_mv;
    g_charge_bench_trace[row][3]=c->current_ma;
    g_charge_bench_trace[row][4]=measurement_get()->vdd_mv;
    g_charge_bench_trace[row][5]=c->request_mv;g_charge_bench_trace[row][6]=c->predicted_ma;
    g_charge_bench_trace[row][7]=flags;last_record=now;last_flags=flags;
    uint16_t raw[4];measurement_fast_raw(raw);
    g_charge_bench_adc[row][0]=raw[2]|((uint32_t)raw[3]<<16);
    g_charge_bench_adc[row][1]=raw[0]|((uint32_t)raw[1]<<16);
}
void charge_bench_tick(uint32_t now){
    if(charge_guard_tick(now))board_power_disable();
    if(!armed)return;
    uint32_t reason=(uint32_t)(now-started)>=duration?1u:
        (uint32_t)(now-charge_sample_time())>CHARGE_SAMPLE_TIMEOUT_MS?2u:0u;
    if(reason){g_charge_bench_latched=reason;board_power_disable();armed=0;}
}
void charge_bench_poll(uint32_t now){
    const charge_status_t *c=charge_get();
    if(g_charge_bench_command[0]==CHARGE_BENCH_MAGIC){
        g_charge_bench_command[0]=0;
        if(active||c->running||power_output_active())return;
        memset((void *)g_charge_bench_result,0,sizeof(g_charge_bench_result));
        uint32_t cells=g_charge_bench_command[1],cutoff=g_charge_bench_command[2];
        uint32_t limit=g_charge_bench_command[3],ms=g_charge_bench_command[4];

        /* Bounded manual bench run only. No boot or reset auto-start. */
        probe_only=cells<=1;probe_hold=cells==1;
        if((!probe_only&&(cells<2||cells>4))||cutoff>16800||limit<CHARGE_MIN_MA||limit>BOARD_PD_MAX_MA||ms<1000||ms>30000||
           g_charge_bench_command[9]||g_charge_bench_command[10]){
            g_charge_bench_result[0]=4;return;
        }
        charge_config_t cfg={(uint16_t)limit,(uint16_t)cutoff,(uint8_t)cells};
        if(!probe_only&&!charge_configure(&cfg)){g_charge_bench_result[0]=4;return;}
        saved_calibration=*measurement_calibration();temporary_zero=false;
        temporary_voltage=false;saved_bus_trim=measurement_voltage_trim(false);saved_bat_trim=measurement_voltage_trim(true);
        uint32_t bus_trim=g_charge_bench_command[6],bat_trim=g_charge_bench_command[7];
        if((bus_trim||bat_trim)&&(bus_trim<8000||bus_trim>12000||bat_trim<8000||bat_trim>12000)){
            g_charge_bench_result[0]=4;return;
        }
        uint32_t zero=g_charge_bench_command[5];
        if(zero){
            calibration_t candidate=saved_calibration;candidate.zero_q8=(int32_t)zero;
            if(probe_only||!calibration_valid(&candidate)||zero>(uint32_t)saved_calibration.zero_q8||
               (uint32_t)saved_calibration.zero_q8-zero>64u*256u){g_charge_bench_result[0]=4;return;}
            measurement_set_calibration(&candidate);temporary_zero=true;
        }
        if(bus_trim){measurement_set_voltage_trim((uint16_t)bus_trim,(uint16_t)bat_trim);temporary_voltage=true;}
        started=last_poll=now;duration=ms;
        last_record=now-500u;last_flags=0xffffffffu;g_charge_bench_latched=0;
        g_charge_bench_result[1]=now;g_charge_bench_result[14]=ms;
        armed=1;active=1;g_charge_bench_result[0]=1;
        if(probe_only){
            /* Supply/zero inspection: PPS 9V, with the battery gate kept off. */
            power_charge_begin();
            g_charge_bench_result[9]=power_charge_request(9000u,1500u)?0u:CHARGE_NO_PPS;
        }else{
            app_charge_bench_view();
            charge_allow_startup_probe(g_charge_bench_command[8]==1u);
            g_charge_bench_result[9]=charge_start(now);
        }
    }
    if(!active)return;
    g_charge_bench_result[4]=c->peak_ma;
    if(power_output_active())g_charge_bench_result[8]+=now-last_poll;
    last_poll=now;g_charge_bench_result[2]=now-started;
    g_charge_bench_result[5]=c->trips;g_charge_bench_result[6]=c->steps;
    g_charge_bench_result[7]=c->resistance_mohm;
    record(now);
    charge_bench_tick(now);
    if(g_charge_bench_latched||g_charge_bench_result[9]||(!probe_only&&!c->running)){
        /* Preserve the stop reason before charge_stop clears the controller. */
        g_charge_bench_result[10]=c->phase;g_charge_bench_result[11]=c->error;
        g_charge_bench_result[12]=c->current_ma;g_charge_bench_result[13]=g_charge_bench_latched;
        armed=0;
        if(probe_hold)power_charge_gate(false);else charge_stop();
        record(now);
        if(temporary_zero){measurement_set_calibration(&saved_calibration);temporary_zero=false;}
        if(temporary_voltage){measurement_set_voltage_trim(saved_bus_trim,saved_bat_trim);temporary_voltage=false;}
        g_charge_bench_result[0]=g_charge_bench_latched==1u?2u:3u;active=0;
    }
}
#endif
