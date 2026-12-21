/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "measurement.h"
#include "calibration_store.h"
#include "feature_config.h"
#include "protocol_api.h"
#include "usb_transport.h"
#include "system_port.h"
#include "binary_codec.h"
#include "measurement_port.h"
#if FEATURE_POWER
#include "charge.h"
static uint32_t fast_raw[4];
/* Short control filter for PPS alignment/model; protection stays unfiltered.
 * A 5V ADC count is 13.4mV after the 11:1 divider, already above the
 * controller's 10mV stability tolerance. Never use the slow UI IIR here. */
static uint32_t fast_voltage[4];
static uint8_t fast_seen;
static uint32_t clear_at;
static bool output_clear;
bool measurement_output_clear(uint32_t now){
    return output_clear && (uint32_t)(now-clear_at)<=CHARGE_SAMPLE_TIMEOUT_MS;
}
void measurement_fast_raw(uint16_t out[4]){
    for(unsigned i=0;i<4;i++)out[i]=fast_raw[i]>>8;
}
#endif
static measurement_t reading;
static calibration_t calibration;
static uint32_t sums[4],filtered[4],started,last_publish;
#if FEATURE_CALIBRATION
static uint16_t capture_count;
static uint32_t capture_sum[4],capture_raw[4],capture_started;
static uint32_t capture_min[4],capture_max[4];
static uint8_t capture_state,capture_discard;
void measurement_capture_cancel(void){capture_state=0;}
bool measurement_capture_start(void){
    if(capture_state==3||!reading.voltage_valid||!reading.current_valid)return false;
    capture_state=3;capture_count=0;capture_discard=4;capture_started=milliseconds;
    memset(capture_sum,0,sizeof(capture_sum));memset(capture_max,0,sizeof(capture_max));memset(capture_min,255,sizeof(capture_min));return true;
}
uint8_t measurement_capture_result(uint32_t q[4]){
    if(capture_state==1)memcpy(q,capture_raw,sizeof(capture_raw));
    return capture_state==3?0:capture_state;
}
#endif
static uint16_t samples;
static uint8_t channel;
static bool waiting,filter_ready;
const measurement_t *measurement_get(void){return &reading;}
const calibration_t *measurement_calibration(void){return &calibration;}
void measurement_set_calibration(const calibration_t *c){if(calibration_valid(c))calibration=*c;}
void measurement_init(void){
    calibration_store_load(&calibration);
    measurement_port_init();
}
void measurement_poll(uint32_t ms){
#if FEATURE_CALIBRATION
    if(capture_state==3&&(uint32_t)(ms-capture_started)>=2500u)capture_state=2;
#endif
    if(waiting){
        if(!measurement_port_ready()){
            if((uint32_t)(ms-started)<3u)return;
            ++reading.errors;reading.voltage_valid=reading.current_valid=reading.zero_busy=0;
#if FEATURE_CALIBRATION
            if(capture_state==3)capture_state=2;
#endif
#if FEATURE_POWER
            output_clear=false;charge_sample_invalid();
#endif
            measurement_port_restart();waiting=false;
            channel=0;samples=0;memset(sums,0,sizeof(sums));return;
        }
        uint16_t value=measurement_port_read();waiting=false;sums[channel]+=value;
#if FEATURE_POWER
        fast_raw[channel]=(uint32_t)value*256u;
        {
            fast_voltage[channel]=(fast_seen&(1u<<channel))?
                (fast_voltage[channel]*15u+fast_raw[channel]+8u)/16u:fast_raw[channel];
            fast_seen|=1u<<channel;
        }
        if(channel==2){
            measurement_t raw={0},fast={0};measurement_convert(fast_raw,&calibration,&raw);
            measurement_convert(fast_voltage,&calibration,&fast);
            clear_at=ms;
            output_clear=raw.voltage_valid&&fast.voltage_valid&&raw.vbat_mv<500u&&fast.vbat_mv<500u;
            /* Raw saturation/supply faults still stop charging immediately. */
            fast.voltage_valid&=raw.voltage_valid && fast_raw[1]!=0 && fast_raw[0]!=0;fast.current_valid&=raw.current_valid;
            /* Separate raw protection from control. Averaging before clamping
             * avoids turning zero-centred ADC noise into fictitious current. */
            uint16_t guard=measurement_current(fast_raw[2],fast.vdd_mv,&calibration);
            fast.current_peak_ma=raw.current_ma>guard?raw.current_ma:guard;
#if EL_CHARGE_GUARD
            if(charge_get()->running&&raw.vbat_mv>=charge_get()->config.cutoff_mv)
                fast.vbat_mv=raw.vbat_mv;
#endif
            if(raw.signed_ma<fast.signed_ma)fast.signed_ma=raw.signed_ma;
            fast.zero_busy=reading.zero_busy;charge_sample(&fast,ms);
        }
#endif
        if(++channel==4){channel=0;++samples;}
        if(samples==64){
#if FEATURE_CALIBRATION
            uint32_t block[4];
#endif
            for(unsigned i=0;i<4;i++){
                uint32_t q=sums[i]*4u;
#if FEATURE_CALIBRATION
                block[i]=q;
#endif
                filtered[i]=filter_ready?(filtered[i]*3u+q+2u)/4u:q;sums[i]=0;
            }
            samples=0;filter_ready=true;++reading.samples;
#if FEATURE_CALIBRATION
            if(capture_state==3){
                if(capture_discard)--capture_discard;
                else{
                    measurement_t m={0};measurement_convert(block,&calibration,&m);
                    if(!m.voltage_valid||!m.current_valid)capture_state=2;
                    else{
                        for(unsigned i=0;i<4;i++){
                            capture_sum[i]+=block[i];
                            if(block[i]<capture_min[i])capture_min[i]=block[i];
                            if(block[i]>capture_max[i])capture_max[i]=block[i];
                        }
                        ++capture_count;
                        if((uint32_t)(ms-capture_started)>=600u&&capture_count>=8){
                            capture_state=1;
                            for(unsigned i=0;i<4;i++){
                                capture_raw[i]=capture_sum[i]/capture_count;
                                if(capture_max[i]-capture_min[i]>16u*256u)capture_state=2;
                            }
                        }else if(capture_count>=512)capture_state=2;
                    }
                }
            }
#endif
            if((uint32_t)(ms-last_publish)>=100u){measurement_convert(filtered,&calibration,&reading);last_publish=ms;}
        }
    }
    measurement_port_start(channel);
    waiting=true;started=ms;
}
void measurement_diagnostics(uint8_t *out){
    memset(out,0,64);out[0]=0x33;out[2]=3;
    out[3]=reading.voltage_valid|(reading.current_valid<<1)|(reading.zero_busy<<2);
    put16(out+4,reading.raw_vbus);put16(out+6,reading.raw_vbat);
    put16(out+8,reading.raw_current);put16(out+10,reading.raw_reference);
    put16(out+12,reading.vbus_mv);put16(out+14,reading.vbat_mv);
    put16(out+16,reading.output_mv);put16(out+18,reading.current_ma);put16(out+20,reading.vdd_mv);
    out[22]=calibration_store_status();put32(out+24,calibration.voltage_gain);
    put32(out+28,calibration.current_gain);put32(out+32,(uint32_t)calibration.zero_q8);
    put32(out+36,reading.samples);put32(out+40,reading.errors);
    measurement_port_diagnostics(out+44);put32(out+60,milliseconds);
}
