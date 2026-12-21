/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "demo.h"
#include "ch32x035.h"
#include "PIOC_SFR.h"
#include "ch32x035_iwdg.h"
#include "board_config.h"
#include "charge_bench.h"
volatile uint32_t milliseconds;
uint32_t board_chip_id(void){return *(const volatile uint32_t *)0x1ffff704;}
bool recovery_lock;
extern uint32_t _susrstack, _eusrstack;
uint32_t stack_used(void) {
    const volatile uint32_t *p=&_susrstack;
    while(p<&_eusrstack && *p==0xa5a5a5a5) ++p;
    return (const uint8_t *)&_eusrstack-(const uint8_t *)p;
}
#ifdef EL_STD_GCC_ISR
void SysTick_Handler_impl(void) { SysTick->SR=0; ++milliseconds; charge_bench_tick(milliseconds); }
void HardFault_Handler_impl(void) {
#else
void SysTick_Handler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void HardFault_Handler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void SysTick_Handler(void) { SysTick->SR=0; ++milliseconds; charge_bench_tick(milliseconds); }
void HardFault_Handler(void) {
#endif
 R8_SYS_CFG=RB_MST_RESET;GPIOB->BCR=BOARD_POWER_PIN;
 while(1) {}
}

uint32_t now_us(void) {
    /* TIM3 is the 1 MHz monotonic short-wait timer; TIM2 drives backlight. */
    return TIM3->CNT;
}
void delay_us(uint32_t us) { uint16_t start=now_us(); while((uint16_t)(now_us()-start)<us) {} }
void board_init(void) {
    GPIO_InitTypeDef pin={0};
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA|RCC_APB2Periph_GPIOB|RCC_APB2Periph_GPIOC|RCC_APB2Periph_AFIO,ENABLE);
    GPIOB->BCR=BOARD_POWER_PIN; /* Boot with output off; power_service owns enabling. */
    pin.GPIO_Pin=BOARD_POWER_PIN; pin.GPIO_Mode=GPIO_Mode_Out_PP; pin.GPIO_Speed=GPIO_Speed_50MHz;
    GPIO_Init(GPIOB,&pin);
    pin.GPIO_Pin=BOARD_KEY_LEFT_PIN; pin.GPIO_Mode=GPIO_Mode_IPU; GPIO_Init(GPIOB,&pin);
    recovery_lock=!(GPIOB->INDR & BOARD_KEY_LEFT_PIN); /* KEY1 / SW3 / PB6 */
    RCC->APB1PCENR |= RCC_APB1Periph_TIM3;
    TIM3->PSC=47; TIM3->ATRLR=65535; TIM3->SWEVGR=1; TIM3->CTLR1=1;
    SysTick->CTLR=0; SysTick->CNT=0; SysTick->CMP=47999; SysTick->SR=0;
    SysTick->CTLR=0x0f; /* HCLK, interrupt, auto reload. */
    NVIC_EnableIRQ(SysTicK_IRQn);
}
void board_runtime_init(void){
    __asm volatile("fence.i" ::: "memory");
    NVIC_PriorityGroupConfig(NVIC_PriorityGroup_1);
    SystemCoreClockUpdate();
    board_init();
    /* Only a completed main-loop iteration feeds IWDG. An interrupt storm,
     * stuck DAP transaction or HardFault must not keep it alive. */
    IWDG_WriteAccessCmd(IWDG_WriteAccess_Enable);
    /* ~2s at the nominal 48kHz LSI; startup is <500ms, DAP budget 100ms. */
    IWDG_SetPrescaler(IWDG_Prescaler_64);
    IWDG_SetReload(1499);
    IWDG_ReloadCounter();
    IWDG_Enable();
}
void board_watchdog_feed(void){IWDG_ReloadCounter();}
