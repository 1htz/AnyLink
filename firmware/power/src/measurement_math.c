/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "measurement.h"
#include "board_config.h"
#if EL_CHARGE_GUARD
#include "settings_store.h"
#endif
static uint16_t voltage_trim[2]={MEAS_GAIN_ONE,MEAS_GAIN_ONE};
bool measurement_set_voltage_trim(uint16_t bus,uint16_t bat){
    if(bus<8000||bus>12000||bat<8000||bat>12000)return false;
    voltage_trim[0]=bus;voltage_trim[1]=bat;return true;
}
uint16_t measurement_voltage_trim(bool battery){return voltage_trim[battery?1:0];}
static bool knots_valid(const int32_t *x,const int32_t *y,unsigned n,bool current){
    for(unsigned i=0;i<n;i++){
        if(x[i]<(current?-1000000:4000000)||x[i]>(current?10000000:25000000)||
           y[i]<(current?0:4000)||y[i]>(current?3000:21000))return false;
        if(i&&(x[i]-x[i-1]<(500000)||y[i]-y[i-1]<(current?1001:500)))return false;
    }
    return true;
}
bool calibration_valid(const calibration_t *c){
    return c->voltage_gain>=5000u&&c->voltage_gain<=15000u&&
        c->current_gain>=5000u&&c->current_gain<=15000u&&
        c->zero_q8>=BOARD_CURRENT_ZERO_MIN_Q8&&c->zero_q8<=BOARD_CURRENT_ZERO_MAX_Q8&&
        !(c->points_valid&~3u)&&
        (!(c->points_valid&1u)||knots_valid(c->voltage_input,c->voltage_reference,4,false))&&
        (!(c->points_valid&2u)||knots_valid(c->current_input,c->current_reference,3,true));
}
static int64_t interpolate(int32_t value,const int32_t *x,const int32_t *y,unsigned n){
    unsigned i=0;while(i+2<n&&value>x[i+1])++i;
    return (int64_t)y[i]*1000+(int64_t)(value-x[i])*(y[i+1]-y[i])*1000/(x[i+1]-x[i]);
}
int32_t measurement_base_voltage(uint32_t q,uint16_t supply){
    /* Report four-point model, microvolts; VDD in volts in the report. */
    return q<5u*256u?0:(int64_t)q*8613119/(256*1000)-(int64_t)supply*54354/1000+211259;
}
int32_t measurement_base_current(uint32_t q,uint16_t supply,int32_t zero){
    int64_t ua=((int64_t)q-zero)*supply*BOARD_CURRENT_BIAS_NUMERATOR*1000000;
    ua/=(int64_t)BOARD_ADC_FULL_SCALE*256*BOARD_CURRENT_AMPLIFIER_GAIN*BOARD_CURRENT_BIAS_DENOMINATOR*BOARD_SHUNT_MILLIOHM;
    return ua*801151915/1000000000-386208;
}
bool measurement_calibration_point(calibration_t *c,bool current,unsigned point,const uint32_t q[4],uint16_t reference){
    if(point>=(current?3u:4u))return false;
    calibration_t base=MEAS_CALIBRATION_DEFAULT;measurement_t m={0};measurement_convert(q,&base,&m);
    if(!m.voltage_valid||!m.current_valid||(!current&&m.current_ma>50))return false;
    calibration_t candidate=*c;
    int32_t *x=current?candidate.current_input:candidate.voltage_input,*y=current?candidate.current_reference:candidate.voltage_reference;
    int32_t input=current?measurement_base_current(q[2],m.vdd_mv,MEAS_ZERO_DEFAULT):measurement_base_voltage(q[1],m.vdd_mv);
    x[point]=input;y[point]=reference;
    if(current)for(unsigned i=point;i&&x[i]<x[i-1];--i){
        int32_t t=x[i];x[i]=x[i-1];x[i-1]=t;t=y[i];y[i]=y[i-1];y[i-1]=t;
    }
    if(!knots_valid(x,y,point+1,current))return false;
    *c=candidate;
    if(current){c->zero_q8=MEAS_ZERO_DEFAULT;c->current_gain=MEAS_GAIN_ONE;}else c->voltage_gain=MEAS_GAIN_ONE;
    if(point==(current?2u:3u))c->points_valid|=current?2u:1u;
    return true;
}
static int64_t calibrated_voltage(uint32_t q,uint16_t supply,const calibration_t *c){
    int64_t v=measurement_base_voltage(q,supply);
    if((c->points_valid&1u)&&q>=5u*256u)v=interpolate(v,c->voltage_input,c->voltage_reference,4);
    return v<0?0:v*c->voltage_gain/MEAS_GAIN_ONE;
}
static int32_t signed_current(uint32_t q,uint16_t supply,const calibration_t *c){
    int64_t current=measurement_base_current(q,supply,c->zero_q8);
    if(c->points_valid&2u)current=interpolate(current,c->current_input,c->current_reference,3);
    current=current*c->current_gain/MEAS_GAIN_ONE;
    return (int32_t)((current+(current<0?-500:500))/1000);
}
uint16_t measurement_current(uint32_t q,uint16_t supply,const calibration_t *c){
    int32_t current=signed_current(q,supply,c);
    return (uint16_t)(current<0?0:current>10000?10000:current);
}
void measurement_convert(const uint32_t q[4],const calibration_t *c,measurement_t *o){
    o->raw_vbus=(q[0]+128u)>>8;o->raw_vbat=(q[1]+128u)>>8;
    o->raw_current=(q[2]+128u)>>8;o->raw_reference=(q[3]+128u)>>8;
    /* Vrefint measures VDD; PA0/PA1 measure VBUS/VBAT through equal dividers. */
    bool reference=q[3]>=800u*256u&&q[3]<=2000u*256u;
    uint32_t supply=reference?(BOARD_ADC_REFERENCE_MV*BOARD_ADC_FULL_SCALE*256u+q[3]/2u)/q[3]:0u;
    reference=reference&&supply>=BOARD_ADC_VDD_MIN_MV&&supply<=BOARD_ADC_VDD_MAX_MV;
    o->vdd_mv=(uint16_t)supply;
    o->voltage_valid=reference&&q[0]<4090u*256u&&q[1]<4090u*256u;
    o->current_valid=reference&&q[2]>5u*256u&&q[2]<4090u*256u;
#if EL_CHARGE_GUARD
    /* A missing divider can look like zero after the unsigned clamp. */
    if(q[2]<1000u*256u||q[2]>2600u*256u)o->current_valid=0;
#endif
    /* PA0 is USB PD input; PA1 is the switched output positive terminal. */
    /* VBAT is the voltage reference for BOTH channels. Match the VBUS ADC
     * scale to VBAT from unloaded, closed-MOS raw pairs, then use the same
     * base model and the same user's four calibration points. Ratio error
     * checked on 128 separate windows: max 5.51mV equivalent delta.
     * VBUS = calibrated VBAT + calibrated matched-code voltage difference. */
    uint32_t ratio=1043903u;
#if EL_CHARGE_GUARD
    if(settings_bus_ratio())ratio=settings_bus_ratio();
#endif
    uint32_t bus_q=(uint32_t)(((uint64_t)q[0]*ratio+524288u)>>20);
    int64_t bat=calibrated_voltage(q[1],supply,c);
    int64_t pos=calibrated_voltage(bus_q,supply,c);
    pos=pos*voltage_trim[0]/MEAS_GAIN_ONE;
    bat=bat*voltage_trim[1]/MEAS_GAIN_ONE;
    pos=(pos+500)/1000;
    o->vbus_mv=(uint16_t)(pos>30000?30000:pos);
    bat=(bat+500)/1000;o->vbat_mv=(uint16_t)(bat>30000?30000:bat);
    int32_t ma=signed_current(q[2],supply,c);
    o->signed_ma=ma< -10000?-10000:ma>10000?10000:ma;
    o->current_ma=ma<0?0:o->signed_ma;
    o->current_peak_ma=o->current_ma;
    /* CN1 voltage is VBAT minus IOPA (the low-side shunt drop).
     * Never substitute upstream VBUS when the high-side switch is open. */
    /* Correct physical terminal voltage after calibrating VBAT. The shunt
     * drop uses calibrated current exactly once; voltage gain must not scale
     * that drop again. Valid for both fixed PD and PPS under load. */
    int64_t shunt_mv=o->current_valid?(uint32_t)o->current_ma*BOARD_SHUNT_MILLIOHM/1000:0;
    int64_t voltage=(int64_t)o->vbat_mv-shunt_mv;
    o->output_mv=(uint16_t)(voltage<0?0:voltage>30000?30000:voltage);
    o->voltage_valid=o->voltage_valid&&o->current_valid;
}

/* Convert an observed zero back through the frozen affine offset. Otherwise
 * pressing ZERO would subtract the 386mA intercept for a second time. */
int32_t measurement_zero_bias(uint32_t raw_q8,uint16_t vdd_mv){
    if(vdd_mv<BOARD_ADC_VDD_MIN_MV||vdd_mv>BOARD_ADC_VDD_MAX_MV)return -1;
    int64_t offset=386208LL*1000000000/801151915;
    offset=offset*(BOARD_ADC_FULL_SCALE*256LL*BOARD_CURRENT_AMPLIFIER_GAIN*
        BOARD_CURRENT_BIAS_DENOMINATOR*BOARD_SHUNT_MILLIOHM)/
        ((int64_t)vdd_mv*BOARD_CURRENT_BIAS_NUMERATOR*1000000);
    return (int32_t)((int64_t)raw_q8-offset);
}
