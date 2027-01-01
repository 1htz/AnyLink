/* Copyright (c) 2026 1htz. See ../../LICENSE. */
/* Only CH32X035G8U6. GPIO masks follow WCH GPIO_IPD_Unused, case 0x03560600. */
#include "ch32x035.h"
uint32_t SystemCoreClock=HSI_VALUE;
static void pull(GPIO_TypeDef *p,unsigned pins){
    p->BSHR=pins&65535u;
    p->BSXR=pins>>16;
    for(unsigned i=0;i<24;i++,pins>>=1){
        if(!(pins&1))continue;
        volatile uint32_t *reg=i<8?&p->CFGLR:i<16?&p->CFGHR:&p->CFGXR;
        unsigned shift=(i&7u)*4u;
        *reg=(*reg&~(15u<<shift))|(8u<<shift);
    }
}
void SystemInit(void){
    RCC->CTLR |= 1;
    RCC->CFGR0 |= 0x50;
    RCC->CFGR0 &= 0xF8FFFF5F;
    RCC->APB2PCENR |= RCC_APB2Periph_GPIOA|RCC_APB2Periph_GPIOB|RCC_APB2Periph_GPIOC;
    if((*(volatile uint32_t*)0x1FFFF704 & ~0xf1u)==0x03560600u){
        pull(GPIOA,0xffff00);pull(GPIOB,0xffe004);pull(GPIOC,0x1033f6);
    }
    FLASH->ACTLR &= ~FLASH_ACTLR_LATENCY;
    FLASH->ACTLR |= FLASH_ACTLR_LATENCY_2;
    RCC->CFGR0 &= 0xffffff0f;
    RCC->CFGR0 |= RCC_HPRE_DIV1;
}
void SystemCoreClockUpdate(void){SystemCoreClock=HSI_VALUE;}
