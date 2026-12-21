/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "display_port.h"
#include "board_config.h"
#include "demo.h"
#include "ch32x035.h"

static bool active, pending;
static uint32_t errors, dma_started;
static uint8_t rotation_applied=255;
static const uint8_t init_commands[] = {
    0xb1,3,0x01,0x2c,0x2d, 0xb2,3,0x01,0x2c,0x2d,
    0xb3,6,0x01,0x2c,0x2d,0x01,0x2c,0x2d, 0xb4,1,0x07,
    0xc0,3,0xa2,0x02,0x84, 0xc1,1,0xc5, 0xc2,2,0x0a,0,
    0xc3,2,0x8a,0x2a, 0xc4,2,0x8a,0xee, 0xc5,1,0x0e,
    0xe0,16,0x02,0x1c,0x07,0x12,0x37,0x32,0x29,0x2d,0x29,0x25,0x2b,0x39,0,1,3,0x10,
    0xe1,16,0x03,0x1d,0x07,6,0x2e,0x2c,0x29,0x2d,0x2e,0x2e,0x37,0x3f,0,0,2,0x10,
    0x3a,1,5, 0x36,1,LCD_MADCTL,
    LCD_INVERT ? 0x21 : 0x20,0, 0x13,0, 0x29,0
};
static bool send(uint8_t b) {
    uint16_t start=(uint16_t)now_us();
    while(!(SPI1->STATR & SPI_STATR_TXE)) {
        if((uint16_t)(now_us()-start)>200u) {active=false;++errors;return false;}
    }
    SPI1->DATAR=b; return true;
}
static bool finish(void) {
    uint16_t start=(uint16_t)now_us();
    while(SPI1->STATR & SPI_STATR_BSY) {
        if((uint16_t)(now_us()-start)>200u) {active=false;++errors;return false;}
    }
    return true;
}
static void command(uint8_t cmd,const uint8_t *data,unsigned size) {
    if(!active)return;
    GPIOA->BCR=BOARD_LCD_CS_PIN|GPIO_Pin_6;
    if(!send(cmd)||!finish())return;
    GPIOA->BSHR=GPIO_Pin_6;
    for(unsigned i=0;i<size;i++)if(!send(data[i]))break;
    finish();GPIOA->BSHR=BOARD_LCD_CS_PIN;
}
static void wait_ms(unsigned ms) {uint32_t start=milliseconds;while(milliseconds-start<ms){}}
void display_port_init(void) {
    GPIO_InitTypeDef pin={0};
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA|RCC_APB2Periph_SPI1,ENABLE);
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_DMA1,ENABLE);
    /* PA2 drives LED-, so high turns the backlight off. */
    GPIOA->BSHR=GPIO_Pin_2|BOARD_LCD_RESET_PIN|BOARD_LCD_CS_PIN|GPIO_Pin_6;
    pin.GPIO_Pin=GPIO_Pin_2|BOARD_LCD_RESET_PIN|BOARD_LCD_CS_PIN|GPIO_Pin_6;
    pin.GPIO_Mode=GPIO_Mode_Out_PP;pin.GPIO_Speed=GPIO_Speed_50MHz;GPIO_Init(GPIOA,&pin);
    pin.GPIO_Pin=GPIO_Pin_5|GPIO_Pin_7;pin.GPIO_Mode=GPIO_Mode_AF_PP;GPIO_Init(GPIOA,&pin);
    SPI1->CTLR1=SPI_Direction_1Line_Tx|SPI_Mode_Master|SPI_NSS_Soft|SPI_BaudRatePrescaler_4|SPI_CTLR1_SPE;
    SPI1->CTLR2=0;
    DMA1_Channel3->CFGR=0;DMA1->INTFCR=0x0f00;
    GPIOA->BCR=BOARD_LCD_RESET_PIN;wait_ms(20);GPIOA->BSHR=BOARD_LCD_RESET_PIN;wait_ms(120);
    active=true;command(1,0,0);wait_ms(120);command(0x11,0,0);wait_ms(120);
    for(unsigned i=0;i<sizeof(init_commands);) {
        uint8_t cmd=init_commands[i++],n=init_commands[i++];command(cmd,init_commands+i,n);i+=n;
    }
    /* Use the proven CASET span for every row, including guard rows.
     * Avoid assumptions about extended-GRAM window limits and wrapping. */
    for(unsigned y=0;y<132u;y++){
        uint8_t bounds[4]={0,LCD_X_OFFSET,0,LCD_X_OFFSET+LCD_WIDTH-1};command(0x2a,bounds,4);
        bounds[1]=bounds[3]=(uint8_t)y;command(0x2b,bounds,4);
        GPIOA->BCR=BOARD_LCD_CS_PIN|GPIO_Pin_6;send(0x2c);finish();GPIOA->BSHR=GPIO_Pin_6;
        for(unsigned x=0;x<LCD_WIDTH;x++){send(0x19);send(0x04);}
        finish();GPIOA->BSHR=BOARD_LCD_CS_PIN;
    }
    GPIOA->BCR=GPIO_Pin_2;
    /* 20 kHz cathode PWM. PWM2: output low below CCR, LED on. */
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2,ENABLE);
    TIM2->PSC=0;TIM2->ATRLR=2399;TIM2->CH3CVR=1920;
    TIM2->CHCTLR2=(7u<<4)|(1u<<3);TIM2->CCER=1u<<8;
    TIM2->BDTR=TIM_MOE;
    TIM2->SWEVGR=1;TIM2->CTLR1=(1u<<7)|1u;
    pin.GPIO_Pin=GPIO_Pin_2;pin.GPIO_Mode=GPIO_Mode_AF_PP;GPIO_Init(GPIOA,&pin);
    rotation_applied=0;
}
void display_port_settings(uint8_t rotation,uint8_t brightness){
    if(!display_port_ready())return;
    if(brightness<10)brightness=10;
    if(brightness>100)brightness=100;
    TIM2->CH3CVR=(uint16_t)(24u*brightness);
    if(rotation_applied!=rotation){
        uint8_t mode=rotation?0x68u:LCD_MADCTL;command(0x36,&mode,1);rotation_applied=rotation;
    }
}
bool display_port_ready(void) {
    if(!active)return false;
    if(!pending)return true;
    if((DMA1->INTFR&0x800u)||((DMA1_Channel3->CNTR||(SPI1->STATR&SPI_STATR_BSY))&&(uint32_t)(milliseconds-dma_started)>10u)) {
        DMA1_Channel3->CFGR=0;SPI1->CTLR2=0;GPIOA->BSHR=BOARD_LCD_CS_PIN;
        ++errors;pending=false;active=false;return false;
    }
    if(DMA1_Channel3->CNTR || (SPI1->STATR&SPI_STATR_BSY))return false;
    DMA1_Channel3->CFGR=0;SPI1->CTLR2=0;DMA1->INTFCR=0x0f00;
    GPIOA->BSHR=BOARD_LCD_CS_PIN;pending=false;return true;
}
bool display_port_rect(uint8_t y,uint8_t rows,const uint8_t *data) {
    if(!rows||rows>DISPLAY_BATCH_LINES||y>=LCD_HEIGHT||rows>LCD_HEIGHT-y||!display_port_ready())return false;
    uint8_t b[4]={0,LCD_X_OFFSET,0,LCD_X_OFFSET+LCD_WIDTH-1};command(0x2a,b,4);
    b[1]=LCD_Y_OFFSET+y;b[3]=LCD_Y_OFFSET+y+rows-1;command(0x2b,b,4);
    GPIOA->BCR=BOARD_LCD_CS_PIN|GPIO_Pin_6;
    if(!send(0x2c)||!finish())return false;
    GPIOA->BSHR=GPIO_Pin_6;
    DMA1_Channel3->PADDR=(uint32_t)&SPI1->DATAR;
    DMA1_Channel3->MADDR=(uint32_t)data;
    DMA1_Channel3->CNTR=LCD_WIDTH*2u*rows;
    /* Byte transfers, memory increment, peripheral destination, high priority. */
    DMA1_Channel3->CFGR=DMA_CFGR1_DIR|DMA_CFGR1_MINC|DMA_CFGR1_PL_1;
    SPI1->CTLR2=SPI_CTLR2_TXDMAEN;
    dma_started=milliseconds;pending=true;DMA1_Channel3->CFGR|=DMA_CFGR1_EN;
    return true;
}
uint32_t display_port_errors(void){return errors;}
