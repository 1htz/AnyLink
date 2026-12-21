/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "board_power.h"
#include "ch32x035.h"
#include "board_config.h"
#include "charge_bench.h"
#include "charge.h"
void board_power_enable(void){
#if FEATURE_POWER
    /* Serialize the latch check and GPIO write with the SysTick guard. */
    NVIC_DisableIRQ(SysTicK_IRQn);
    if(!charge_expired()
#if FEATURE_DIAGNOSTICS
       && !g_charge_bench_latched
#endif
    )GPIOB->BSHR=BOARD_POWER_PIN;
    NVIC_EnableIRQ(SysTicK_IRQn);
#else
    GPIOB->BSHR=BOARD_POWER_PIN;
#endif
}
void board_power_disable(void){GPIOB->BCR=BOARD_POWER_PIN;}
