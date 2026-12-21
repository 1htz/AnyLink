/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "measurement_port.h"
#include "ch32x035.h"
#include "ch32x035_opa.h"
#include "demo.h"
static const uint8_t channels[]={ADC_Channel_0,ADC_Channel_1,ADC_Channel_9,ADC_Channel_Vrefint};
static bool discard_first;
#if defined(EL_TRIAL_3S)
/* Boot-only observations with the power switch off. No extra conversions
 * in the charging loop. A timeout is a sensor fault, never a valid zero. */
static uint16_t bias,amplified;
static uint16_t boot_sample(uint8_t channel){
    uint32_t sum=0;
    ADC_RegularChannelConfig(ADC1,channel,1,ADC_SampleTime_11Cycles);
    for(unsigned i=0;i<18;i++){
        ADC_ClearFlag(ADC1,ADC_FLAG_EOC);ADC_SoftwareStartConvCmd(ADC1,ENABLE);
        uint16_t start=now_us();
        while(!(ADC1->STATR&ADC_FLAG_EOC))if((uint16_t)(now_us()-start)>150u)return 65535;
        uint16_t v=ADC_GetConversionValue(ADC1);
        if(i>=2)sum+=v;
    }
    return (sum+8)/16;
}
bool measurement_port_sane(void){
    return bias>=150&&bias<=250&&amplified>=1200&&amplified<=2000&&
           amplified+180>=bias*8&&amplified<=bias*8+180;
}
void measurement_bias_report(uint8_t *out){
    put16(out,bias);put16(out+2,amplified);out[4]=measurement_port_sane();
}
#endif
void measurement_port_init(void){
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_ADC1,ENABLE);
    GPIO_InitTypeDef pin={0};pin.GPIO_Mode=GPIO_Mode_AIN;
    pin.GPIO_Pin=GPIO_Pin_0|GPIO_Pin_1;GPIO_Init(GPIOA,&pin);
    pin.GPIO_Pin=GPIO_Pin_0|GPIO_Pin_1|GPIO_Pin_5;GPIO_Init(GPIOB,&pin);
    OPA_InitTypeDef opa;OPA_StructInit(&opa);OPA_Unlock();
    opa.OPA_NUM=OPA1;opa.PSEL=CHP0;opa.NSEL=CHN_PGA_8xIN;
    opa.Mode=OUT_IO_OUT1;opa.FB=FB_ON;OPA_Init(&opa);OPA_Cmd(OPA1,ENABLE);
    /* OUT1 is PB5, internally bonded to PB1/ADC9; PA3 is LCD CS on V2. */
    ADC_DeInit(ADC1);ADC_CLKConfig(ADC1,ADC_CLK_Div16);
    ADC_InitTypeDef adc={0};adc.ADC_Mode=ADC_Mode_Independent;
    adc.ADC_ExternalTrigConv=ADC_ExternalTrigConv_None;
    adc.ADC_DataAlign=ADC_DataAlign_Right;adc.ADC_NbrOfChannel=1;
    ADC_Init(ADC1,&adc);ADC_Cmd(ADC1,ENABLE);delay_us(20);
#ifdef EL_TRIAL_3S
    delay_us(1000);
    bias=boot_sample(ADC_Channel_8);
    amplified=boot_sample(ADC_Channel_9);
#endif
}
void measurement_port_restart(void){ADC_Cmd(ADC1,DISABLE);ADC_Cmd(ADC1,ENABLE);}
bool measurement_port_ready(void){
    if(!(ADC1->STATR&ADC_FLAG_EOC))return false;
    if(discard_first){
        (void)ADC_GetConversionValue(ADC1);discard_first=false;
        ADC_ClearFlag(ADC1,ADC_FLAG_EOC);ADC_SoftwareStartConvCmd(ADC1,ENABLE);
        /* The replacement conversion is about 8us. Keep the caller's 3ms
         * watchdog attached to the original transaction, without falsely
         * timing out just because a main-loop delay preceded this discard. */
        uint16_t start=(uint16_t)now_us();
        while(!(ADC1->STATR&ADC_FLAG_EOC)&&(uint16_t)(now_us()-start)<100u){}
        return (ADC1->STATR&ADC_FLAG_EOC)!=0;
    }
    return true;
}
uint16_t measurement_port_read(void){return ADC_GetConversionValue(ADC1);}
void measurement_port_start(uint8_t channel){
 if(channel>=4)return;
 /* Discard the first voltage/Vref result after changing the analog mux.
  * The current channel is low-impedance OPA output and remains immediate. */
 discard_first=channel!=2;
 ADC_RegularChannelConfig(ADC1,channels[channel],1,ADC_SampleTime_11Cycles);
 ADC_ClearFlag(ADC1,ADC_FLAG_EOC);ADC_SoftwareStartConvCmd(ADC1,ENABLE);
}
void measurement_port_diagnostics(uint8_t *out){
 put32(out,OPA->CTLR1);put32(out+4,GPIOB->CFGLR);put32(out+8,GPIOA->CFGLR);put32(out+12,GPIOB->OUTDR);
}
