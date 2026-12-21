/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "board_input.h"
#include "key_filter.h"
#include "ch32x035.h"
#include "demo.h"
#include "board_config.h"
#define LEFT BOARD_KEY_LEFT_PIN
#define RIGHT BOARD_KEY_RIGHT_PIN
uint8_t board_input_raw(void){
    uint16_t r=(uint16_t)~GPIOB->INDR;
    return ((r&LEFT)?1u:0u)|((r&RIGHT)?4u:0u);
}
void board_input_init(void){
    GPIO_InitTypeDef p={0};RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOB,ENABLE);
    p.GPIO_Pin=LEFT|RIGHT;p.GPIO_Mode=GPIO_Mode_IPU;GPIO_Init(GPIOB,&p);
    /* Unconnected PB1/PB5 bonded pad: OPA1 OUT1 -> ADC9. */
    p.GPIO_Pin=GPIO_Pin_1|GPIO_Pin_5;p.GPIO_Mode=GPIO_Mode_AIN;GPIO_Init(GPIOB,&p);
    key_filter_init(board_input_raw(),milliseconds);
}
key_event_t board_input_poll(uint32_t ms){return key_filter_update(board_input_raw(),ms);}
