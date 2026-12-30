/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "measurement.h"
#include <assert.h>
#include <stdio.h>
#define RATIO (BOARD_CURRENT_INPUT_OHM==4700u ? 1.047 : 1.051)

static unsigned count(unsigned mv,unsigned vdd){return (unsigned)((uint64_t)mv*4095u*256u/vdd);}
static int close_to(unsigned actual,unsigned expected,unsigned tolerance){return actual+tolerance>=expected&&actual<=expected+tolerance;}
int main(int argc,char **argv){
    (void)argv;
    if(argc>1){uint32_t q[4];calibration_t c=MEAS_CALIBRATION_DEFAULT;measurement_t o={0};
        while(scanf("%u %u %u %u",q,q+1,q+2,q+3)==4){measurement_convert(q,&c,&o);if(argc>2)printf("%u ",o.vbus_mv);printf("%u %u %u %u\n",o.vbat_mv,o.current_ma,o.output_mv,o.vdd_mv);}return 0;}
    calibration_t c={10000,10000,MEAS_ZERO_DEFAULT};measurement_t o={0};
    assert(MEAS_ZERO_DEFAULT==(unsigned)(4095.0*8*256*BOARD_CURRENT_INPUT_OHM/(100000+BOARD_CURRENT_INPUT_OHM)+.5));
    /* Independent double-precision report equations over raw Q8 inputs. */
    for(unsigned vdd=2800;vdd<=5500;vdd+=100)for(unsigned adc=580;adc<=2400;adc+=65){
        uint32_t q[4]={1400u*256u,adc*256+123,1800*256+71,count(1200,vdd)};
        measurement_convert(q,&c,&o);
        double v=0.008613118791*(q[1]/256.0)-0.054353911051*(o.vdd_mv/1000.0)+0.211259498790;
        double theory=(q[2]/256.0-c.zero_q8/256.0)/4095*(o.vdd_mv/1000.0)*RATIO/(8*.010);
        double i=.8011519148824402*theory-.38620836690671334;
        assert(o.voltage_valid&&o.current_valid&&close_to(o.vdd_mv,vdd,1));
        double bus=.008613118791*(q[0]/256.0*1043903.0/1048576)-.054353911051*(o.vdd_mv/1000.0)+.211259498790;
        assert(close_to(o.vbus_mv,(unsigned)(bus*1000+.5),1));
        assert(close_to(o.vbat_mv,(unsigned)(v*1000+.5),1));
        assert(close_to(o.current_ma,(unsigned)(i*1000+.5),1));
        assert(o.output_mv==o.vbat_mv-o.current_ma*BOARD_SHUNT_MILLIOHM/1000u);
        unsigned old_bat=o.vbat_mv,old_bus=o.vbus_mv,old_i=o.current_ma;
        c.voltage_gain=11000;c.current_gain=12000;measurement_convert(q,&c,&o);
        assert(close_to(o.vbat_mv,old_bat*11u/10u,2)&&close_to(o.vbus_mv,old_bus*11u/10u,2));
        assert(close_to(o.current_ma,old_i*12u/10u,2));
        c=(calibration_t){10000,10000,MEAS_ZERO_DEFAULT};
        /* Grounded output is zero, even when the affine intercept is positive. */
        q[1]=0;q[2]=MEAS_ZERO_DEFAULT;measurement_convert(q,&c,&o);
        assert(o.output_mv==0&&o.current_ma==0&&o.vbus_mv>11900);
        /* Zero retains the factory intercept: capture, then add a known 1A. */
        q[2]=1650*256;c.zero_q8=measurement_zero_bias(q[2],vdd);
        measurement_convert(q,&c,&o);assert(o.current_ma<=1);
        q[2]+=(uint32_t)(4095.0*256*8*.010/(vdd/1000.0*RATIO*.8011519148824402));
        measurement_convert(q,&c,&o);assert(close_to(o.current_ma,1000,2));
        c=(calibration_t){10000,10000,MEAS_ZERO_DEFAULT};
    }
    uint32_t q[4]={930*256,1050*256,1800*256,1489*256};measurement_convert(q,&c,&o);
    unsigned old_current=o.current_ma,old_bus=o.vbus_mv,old_bat=o.vbat_mv;
    assert(!measurement_set_voltage_trim(7999,10000));
    assert(measurement_set_voltage_trim(9868,9887));measurement_convert(q,&c,&o);
    assert(close_to(o.vbus_mv,old_bus*9868u/10000u,3));
    assert(close_to(o.vbat_mv,old_bat*9887u/10000u,3)&&o.current_ma==old_current);
    assert(measurement_set_voltage_trim(10000,10000));
    q[2]=MEAS_ZERO_DEFAULT-256;measurement_convert(q,&c,&o);assert(o.current_ma==0);
    q[1]=4095u*256;measurement_convert(q,&c,&o);assert(!o.voltage_valid);
    q[2]=4095u*256;measurement_convert(q,&c,&o);assert(!o.current_valid&&!o.voltage_valid);
    q[3]=count(1200,5600);measurement_convert(q,&c,&o);assert(!o.current_valid&&!o.voltage_valid);
    q[3]=count(1200,2600);measurement_convert(q,&c,&o);assert(!o.current_valid&&!o.voltage_valid);
    q[3]=0;measurement_convert(q,&c,&o);assert(!o.current_valid&&!o.voltage_valid);
    assert(calibration_valid(&c));c.zero_q8=750000;assert(!calibration_valid(&c));
    c.zero_q8=MEAS_ZERO_DEFAULT;c.current_gain=0;assert(!calibration_valid(&c));
    puts("PASS: frozen raw ADC models, independent VBUS, residual gains, offset-aware zero, shunt and invalid ADC");
    return 0;
}
