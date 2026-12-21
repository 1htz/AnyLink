/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
/* WCH PHY adaptation: original WCH copyright and restrictions in usbpd_sink.c. */
#include "usbpd_phy.h"
#include "ch32x035.h"
#include "ch32x035_usbpd.h"
#include "board_power.h"
#include "system_port.h"
#include "app_config.h"
#include <string.h>
static uint8_t rx_buffer[34] __attribute__((aligned(4))),tx_buffer[30] __attribute__((aligned(4))),ack_buffer[4] __attribute__((aligned(4))),packet[30];
static volatile uint8_t packet_pending,reset_pending,ack_in_progress,rx_armed;
static volatile uint32_t ack_started_ms;
static uint32_t current_ms;
volatile uint32_t g_pd_irqs,g_pd_rx,g_pd_bad_rx;
static void rx_mode(void);static void ack_turnaround(void);static void begin_tx(const uint8_t *,uint8_t,uint8_t);
static void poll_phy_events(void)
{
    if (USBPD->STATUS & BUF_ERR) {
        board_power_disable();
        USBPD->STATUS |= BUF_ERR;
        reset_pending = 1;
        return;
    }
    if (USBPD->STATUS & IF_RX_RESET) {
        board_power_disable();
        USBPD->STATUS |= IF_RX_RESET;
        reset_pending = 1;
        return;
    }
    if (ack_in_progress) {
        if (USBPD->STATUS & IF_TX_END) {
            USBPD->STATUS |= IF_TX_END;
            USBPD->PORT_CC1 &= ~CC_LVE;
            USBPD->PORT_CC2 &= ~CC_LVE;
            ack_in_progress = 0;
            packet_pending = 1;
        }
        return;
    }
    if (USBPD->STATUS & IF_RX_ACT) {
        uint8_t sop = USBPD->STATUS & MASK_PD_STAT;
        uint8_t count = (rx_buffer[1] >> 4) & 7u;
        uint8_t length = (uint8_t)(6u + 4u * count);
        USBPD->STATUS |= IF_RX_ACT;
        if (sop != PD_RX_SOP0 || USBPD->BMC_BYTE_CNT != length || length > sizeof(rx_buffer)) {
            rx_mode();
            return;
        }
        if (count == 0 && (rx_buffer[0] & 0x1fu) == DEF_TYPE_GOODCRC) {
            rx_mode();
            return;
        }
        memcpy(packet, rx_buffer, length - 4u);
        ack_buffer[0] = (uint8_t)(DEF_TYPE_GOODCRC | (rx_buffer[0] & 0xc0u));
        ack_buffer[1] = rx_buffer[1] & 0x0eu;
        ack_turnaround();
        ack_in_progress = 1;
        ack_started_ms = current_ms;
        USBPD->CONFIG |= IE_TX_END;
        begin_tx(ack_buffer, 2, UPD_SOP0);
    }
}
static void ack_turnaround(void)
{
    uint32_t loops = 480u;
    __asm volatile ("1: addi %0, %0, -1\n\tbnez %0, 1b" : "+r"(loops) : : "memory");
}
static void rx_mode(void)
{
    USBPD->CONFIG |= PD_ALL_CLR;
    USBPD->CONFIG &= ~PD_ALL_CLR;
    USBPD->CONFIG &= ~IE_TX_END;
    USBPD->CONFIG |= IE_RX_ACT | IE_RX_RESET | PD_DMA_EN;
    USBPD->DMA = (uint32_t)rx_buffer;
    USBPD->CONTROL &= ~PD_TX_EN;
    USBPD->BMC_CLK_CNT = UPD_TMR_RX_48M;
    USBPD->CONTROL |= BMC_START;
    rx_armed = 1;
    NVIC_EnableIRQ(USBPD_IRQn);
}
static void begin_tx(const uint8_t *buffer, uint8_t length, uint8_t sop)
{
    rx_armed = 0;
    /* IF_TX_END is write-one-to-clear; stale completion would make a new
     * bounded TX look complete before any bits leave the PHY. */
    USBPD->STATUS |= IF_TX_END;
    if (USBPD->CONFIG & CC_SEL) USBPD->PORT_CC2 |= CC_LVE;
    else USBPD->PORT_CC1 |= CC_LVE;
    USBPD->BMC_CLK_CNT = UPD_TMR_TX_48M;
    USBPD->DMA = (uint32_t)buffer;
    USBPD->TX_SEL = sop;
    USBPD->BMC_TX_SZ = length;
    USBPD->CONTROL |= PD_TX_EN;
    USBPD->STATUS &= BMC_AUX_INVALID;
    USBPD->CONTROL |= BMC_START;
}
static uint8_t tx_complete(void)
{
    uint16_t timeout = 1000u;
    while (!(USBPD->STATUS & IF_TX_END) && --timeout) delay_us(3);
    USBPD->STATUS |= IF_TX_END;
    USBPD->PORT_CC1 &= ~CC_LVE;
    USBPD->PORT_CC2 &= ~CC_LVE;
    return timeout != 0;
}
uint8_t usbpd_phy_send(uint8_t type,const uint32_t *objects,uint8_t count,uint8_t revision,uint8_t id)
{
    uint8_t attempt, i;
    if (count > 7 || (count != 0 && objects == NULL)) return 0;
    /* Exclude a receive/ACK interrupt between the busy check and TX start.
     * Preserve the EVT pause when a packet is waiting for main to consume it. */
    NVIC_DisableIRQ(USBPD_IRQn);
    if (packet_pending || reset_pending || ack_in_progress ||
        (rx_armed && (USBPD->STATUS & (IF_RX_ACT | IF_RX_RESET | BUF_ERR)))) {
        if (ack_in_progress || rx_armed) NVIC_EnableIRQ(USBPD_IRQn);
        return 2;
    }
    tx_buffer[0] = (uint8_t)(type | (revision << 6));
    tx_buffer[1] = (uint8_t)((count << 4) | (id << 1));
    for (i = 0; i < count; ++i) memcpy(tx_buffer+2u+4u*i,objects+i,4);
    USBPD->CONFIG &= ~IE_TX_END;
    for (attempt = 0; attempt < 3u; ++attempt) {
        uint16_t remaining = 250u;
        begin_tx(tx_buffer, (uint8_t)(2u + 4u * count), UPD_SOP0);
        if (!tx_complete()) continue;
        USBPD->CONFIG |= PD_ALL_CLR;
        USBPD->CONFIG &= ~PD_ALL_CLR;
        USBPD->CONTROL &= ~PD_TX_EN;
        USBPD->DMA = (uint32_t)rx_buffer;
        USBPD->BMC_CLK_CNT = UPD_TMR_RX_48M;
        USBPD->CONTROL |= BMC_START;
        while (--remaining) {
            if (USBPD->STATUS & IF_RX_RESET) {
                reset_pending = 1;
                rx_mode();
                return 0;
            }
            if (USBPD->STATUS & IF_RX_ACT) {
                uint8_t sop = USBPD->STATUS & MASK_PD_STAT;
                USBPD->STATUS |= IF_RX_ACT;
                if (sop == PD_RX_SOP0 && USBPD->BMC_BYTE_CNT == 6u &&
                    (rx_buffer[0] & 0x1fu) == DEF_TYPE_GOODCRC &&
                    (rx_buffer[1] & 0xf0u) == 0 &&
                    ((rx_buffer[1] >> 1) & 7u) == id) {
                    rx_mode();
                    return 1;
                }
            }
            delay_us(3);
        }
    }
    rx_mode();
    return 0;
}
void USBPD_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void USBPD_IRQHandler(void)
{
    ++g_pd_irqs;
    if (USBPD->STATUS & BUF_ERR) {
        board_power_disable();
        USBPD->STATUS |= BUF_ERR;
        reset_pending = 1;
        ack_in_progress = rx_armed = 0;
        NVIC_DisableIRQ(USBPD_IRQn);
        return;
    }
    if (USBPD->STATUS & IF_RX_RESET) {
        board_power_disable();
        USBPD->STATUS |= IF_RX_RESET;
        reset_pending = 1;
        ack_in_progress = rx_armed = 0;
        NVIC_DisableIRQ(USBPD_IRQn);
        return;
    }
    if (USBPD->STATUS & IF_RX_ACT) {
        ++g_pd_rx;
        uint8_t sop = USBPD->STATUS & MASK_PD_STAT;
        uint8_t count = (rx_buffer[1] >> 4) & 7u;
        uint8_t length = (uint8_t)(6u + 4u * count);
        USBPD->STATUS |= IF_RX_ACT;
        if (sop != PD_RX_SOP0 || USBPD->BMC_BYTE_CNT != length || length > sizeof(rx_buffer)) {
            ++g_pd_bad_rx;
            rx_mode();
            return;
        }
        if (count == 0 && (rx_buffer[0] & 0x1fu) == DEF_TYPE_GOODCRC) {
            rx_mode();
            return;
        }
        memcpy(packet, rx_buffer, length - 4u);
        ack_buffer[0] = (uint8_t)(DEF_TYPE_GOODCRC | (rx_buffer[0] & 0xc0u));
        ack_buffer[1] = rx_buffer[1] & 0x0eu;
        ack_turnaround();
        ack_in_progress = 1;
        ack_started_ms = current_ms;
        USBPD->CONFIG |= IE_TX_END;
        begin_tx(ack_buffer, 2, UPD_SOP0);
    }
    if ((USBPD->STATUS & IF_TX_END) && ack_in_progress) {
        USBPD->STATUS |= IF_TX_END;
        USBPD->PORT_CC1 &= ~CC_LVE;
        USBPD->PORT_CC2 &= ~CC_LVE;
        ack_in_progress = 0;
        packet_pending = 1;
        NVIC_DisableIRQ(USBPD_IRQn); /* EVT pattern: main consumes the packet. */
    }
}

void usbpd_phy_reset(bool detached){
 NVIC_DisableIRQ(USBPD_IRQn);packet_pending=reset_pending=ack_in_progress=rx_armed=0;
 if(detached){USBPD->PORT_CC1=CC_CMP_22|CC_PD;USBPD->PORT_CC2=CC_CMP_22|CC_PD;USBPD->CONFIG=PD_DMA_EN;}
 else rx_mode();
}
bool usbpd_phy_init(void){
 if(SystemCoreClock!=48000000u)return false;
 GPIO_InitTypeDef gpio={0};RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC|RCC_APB2Periph_AFIO,ENABLE);RCC_AHBPeriphClockCmd(RCC_AHBPeriph_USBPD,ENABLE);
 gpio.GPIO_Pin=GPIO_Pin_14|GPIO_Pin_15;gpio.GPIO_Mode=GPIO_Mode_IN_FLOATING;gpio.GPIO_Speed=GPIO_Speed_50MHz;GPIO_Init(GPIOC,&gpio);
 AFIO->CTLR|=USBPD_IN_HVT;
#if APP_PD_PHY_VDD_MV == 5000
 AFIO->CTLR&=~USBPD_PHY_V33;
#else
 AFIO->CTLR|=USBPD_PHY_V33;
#endif
 USBPD->CONFIG=PD_DMA_EN;
 USBPD->STATUS=BUF_ERR|IF_RX_BIT|IF_RX_BYTE|IF_RX_ACT|IF_RX_RESET|IF_TX_END;NVIC_SetPriority(USBPD_IRQn,0);usbpd_phy_reset(true);return true;
}
uint8_t usbpd_phy_poll(uint32_t now,uint8_t out[30]){
 current_ms=now;NVIC_DisableIRQ(USBPD_IRQn);poll_phy_events();if(rx_armed||ack_in_progress)NVIC_EnableIRQ(USBPD_IRQn);
 if(ack_in_progress&&(uint32_t)(now-ack_started_ms)>=5u){NVIC_DisableIRQ(USBPD_IRQn);USBPD->PORT_CC1&=~CC_LVE;USBPD->PORT_CC2&=~CC_LVE;reset_pending=1;}
 if(reset_pending)return 2;
 if(packet_pending){memcpy(out,packet,30);packet_pending=0;return 1;}
 return 0;
}
void usbpd_phy_receive(void){if(!rx_armed&&!packet_pending&&!reset_pending&&!ack_in_progress)rx_mode();}
bool usbpd_phy_busy(void){return packet_pending||reset_pending||ack_in_progress;}
uint8_t usbpd_phy_cc(bool connected){
 if(!connected){USBPD->PORT_CC1&=~(CC_CMP_Mask|PA_CC_AI);USBPD->PORT_CC1|=CC_CMP_22|CC_PD;USBPD->PORT_CC2&=~(CC_CMP_Mask|PA_CC_AI);USBPD->PORT_CC2|=CC_CMP_22|CC_PD;volatile unsigned settle=100;while(settle--)__asm volatile("nop");}
 return ((USBPD->PORT_CC1&PA_CC_AI)?1:0)|((USBPD->PORT_CC2&PA_CC_AI)?2:0);
}
void usbpd_phy_select(uint8_t cc){if(cc==1)USBPD->CONFIG&=~CC_SEL;else USBPD->CONFIG|=CC_SEL;rx_mode();}
