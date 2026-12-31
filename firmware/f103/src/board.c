/* STM32F103CxT6, 8 MHz HSE. No STM32 SWD or JTAG remap. */
#include "stm32f1xx.h"
#include "probe.h"
#include "tusb.h"
extern uint32_t _load, _data, _edata, _bss, _end, _stack;
static volatile uint32_t time_ms;
static void tick(void){time_ms++;}
uint32_t millis(void){return time_ms;}
uint32_t tusb_time_millis_api(void){return millis();}
static void usb_irq(void){tud_int_handler(0);}
void reset(void);
void run_usb(void);
static void fault(void){for(;;){}}
__attribute__((section(".vectors"),used))
void (*const vectors[16+43])(void)={
    [0]=(void (*)(void))&_stack,[1]=reset,[2 ... 14]=fault,[15]=tick,
    [16+USB_HP_CAN1_TX_IRQn]=usb_irq,[16+USB_LP_CAN1_RX0_IRQn]=usb_irq,
    [16+USBWakeUp_IRQn]=usb_irq
};
void programmer_wait_us(uint16_t us){
    uint32_t start=DWT->CYCCNT;
    while((uint32_t)(DWT->CYCCNT-start)<72u*us){}
}
void reset(void){
    uint32_t *p=&_data,*s=&_load;
    while(p<&_edata)*p++=*s++;
    for(p=&_bss;p<&_end;) *p++=0;
    SCB->VTOR=0x08000000;
    RCC->CR|=RCC_CR_HSEON;
    while(!(RCC->CR&RCC_CR_HSERDY)){}
    FLASH->ACR=FLASH_ACR_PRFTBE|FLASH_ACR_LATENCY_2;
    RCC->CFGR=RCC_CFGR_PLLSRC|RCC_CFGR_PLLMULL9|RCC_CFGR_PPRE1_DIV2|RCC_CFGR_ADCPRE_DIV6;
    RCC->CR|=RCC_CR_PLLON;
    while(!(RCC->CR&RCC_CR_PLLRDY)){}
    RCC->CFGR|=RCC_CFGR_SW_PLL;
    while((RCC->CFGR&RCC_CFGR_SWS)!=RCC_CFGR_SWS_PLL){}
    RCC->APB2ENR|=RCC_APB2ENR_IOPAEN|RCC_APB2ENR_IOPBEN;
    CoreDebug->DEMCR|=CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT=0; DWT->CTRL|=DWT_CTRL_CYCCNTENA_Msk;
    SysTick_Config(72000);
    pins(false);
    /* Force a disconnect on boards with a permanent D+ pull-up. */
    GPIOA->BRR=1<<12;
    GPIOA->CRH=(GPIOA->CRH&~(15u<<16))|(2u<<16);
    programmer_wait_us(20000);
    GPIOA->CRH=(GPIOA->CRH&~(255u<<12))|(0x44u<<12);
    RCC->APB1ENR|=RCC_APB1ENR_USBEN;
    run_usb();
    fault();
}

/* Two-wire SDI framing from ANILINK programmer_port.c. PB6 data, PB7 clock. */
#define IO (1u<<6)
#define CK (1u<<7)
void pins(bool active){
    GPIOB->BSRR=IO|CK;
    GPIOB->CRL=(GPIOB->CRL&0x00ffffffu)|(active?0x11000000u:0x44000000u);
    programmer_wait_us(10);
}
static inline void mode(unsigned n){GPIOB->CRL=(GPIOB->CRL&~(15u<<24))|(n<<24);}
static inline void half(void){__asm volatile(".rept 18\n nop\n .endr":::"memory");}
static void send_bit(bool bit){
    GPIOB->BRR=CK;
    GPIOB->BSRR=bit?IO:IO<<16;
    mode(1); half(); GPIOB->BSRR=CK; half();
}
static bool read_bit(void){
    GPIOB->BSRR=IO; mode(8); GPIOB->BRR=CK; half();
    bool b=(GPIOB->IDR&IO)!=0;
    GPIOB->BSRR=CK; half(); return b;
}
static void turnaround(void){for(unsigned i=0;i<3;i++)(void)read_bit();}
bool programmer_dmi(uint8_t reg,bool write,uint32_t *v){
    uint32_t mask=__get_PRIMASK(); __disable_irq();
    mode(1); GPIOB->BRR=IO; programmer_wait_us(1);
    bool parity=write;
    for(int i=6;i>=0;i--){bool b=(reg>>i)&1; parity^=b; send_bit(b);}
    send_bit(write); send_bit(parity); turnaround();
    send_bit(false); send_bit(false);
    uint32_t result=0; parity=false;
    for(int i=31;i>=0;i--){
        bool b=write?((*v>>i)&1):read_bit();
        if(write)send_bit(b); else result=(result<<1)|b;
        parity^=b;
    }
    bool ok=true;
    if(write)send_bit(parity); else {ok=read_bit()==parity; *v=result;}
    turnaround(); send_bit(true); send_bit(false);
    GPIOB->BRR=CK; programmer_wait_us(1); GPIOB->BRR=IO; programmer_wait_us(1);
    GPIOB->BSRR=CK; programmer_wait_us(1); GPIOB->BSRR=IO;
    __set_PRIMASK(mask); programmer_wait_us(5);
    return ok;
}
