/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
/* CH32X035 USBFS CDC + CMSIS-DAP HID, based on WCH register definitions.
 * Exactly one HID request outstanding: OUT NAK until its IN is acknowledged.
 * CDC OUT holds its DMA packet until the UART queue accepts every byte.
 */
#include "demo.h"
#include "ch32x035.h"
#include "usb_desc.h"
#include "transport_router.h"
#include "ch32x035_usb.h"
#include "app_config.h"
#define EP0_SIZE 64
static uint8_t ep04[192] __attribute__((aligned(4)));
#define EP_BUFFER_SIZE 64
static uint8_t ep1[EP_BUFFER_SIZE] __attribute__((aligned(4)));
static uint8_t ep2[EP_BUFFER_SIZE] __attribute__((aligned(4)));
static uint8_t ep3[128] __attribute__((aligned(4)));
static uint8_t hid_request[64], hid_response[64];
static volatile bool hid_pending, hid_busy, cdc_pending, cdc_busy;
static volatile uint8_t hid_length, cdc_length, cdc_offset;
static volatile uint32_t usb_generation;
static bool cdc_zlp;
static volatile uint8_t cdc_staged;
static volatile uint8_t cdc_fill_slot;
static volatile bool cdc_ready;
static uint16_t cdc_staged_at,cdc_serviced_at;
static volatile uint16_t cdc_sent_at;
static bool cdc_serviced;
static const uint8_t *control_data;
static uint16_t control_left;
static uint8_t setup_request, setup_type, pending_address;
static uint16_t setup_value, setup_index, setup_length;
static bool address_pending, control_zlp;
static uint8_t reply[8], hid_idle;
static void cdc_submit(void);
volatile bool usb_configured, usb_suspended, usb_reset_pending;
volatile bool usb_cdc_dtr;
uint8_t line_coding[7]={0x00,0xc2,0x01,0x00,0,0,8};
#ifdef EL_STD_GCC_ISR
void USBFS_IRQHandler_impl(void);
#else
void USBFS_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
#endif

static void control_stall(void) {
    USBFSD->UEP0_CTRL_H=USBFS_UEP_T_RES_STALL|USBFS_UEP_R_RES_STALL;
}
static void control_packet(void) {
    uint16_t count=control_left>64?64:control_left;
    if(count) { memcpy(ep04,control_data,count); control_data+=count; control_left-=count; }
    USBFSD->UEP0_TX_LEN=count;
    USBFSD->UEP0_CTRL_H=(USBFSD->UEP0_CTRL_H & ~USBFS_UEP_T_RES_MASK)|USBFS_UEP_T_RES_ACK;
}
static void control_in(const uint8_t *data,uint16_t count) {
    control_data=data; control_left=count<setup_length?count:setup_length;
    control_zlp=(count<setup_length && (count%64)==0);
    USBFSD->UEP0_CTRL_H=USBFS_UEP_T_TOG|USBFS_UEP_R_TOG|USBFS_UEP_R_RES_ACK|USBFS_UEP_T_RES_NAK;
    control_packet();
}
static void control_status(void) {
    control_left=0; control_zlp=false;
    USBFSD->UEP0_TX_LEN=0;
    USBFSD->UEP0_CTRL_H=USBFS_UEP_T_TOG|USBFS_UEP_R_TOG|USBFS_UEP_T_RES_ACK|USBFS_UEP_R_RES_ACK;
}
static void endpoints_init(void) {
    ++usb_generation;
    USBFSD->UEP4_1_MOD=USBFS_UEP1_TX_EN|USBFS_UEP4_TX_EN|USBFS_UEP4_RX_EN;
    USBFSD->UEP2_3_MOD=USBFS_UEP2_RX_EN|USBFS_UEP3_TX_EN;
    USBFSD->UEP0_DMA=(uint32_t)ep04;
    USBFSD->UEP1_DMA=(uint32_t)ep1;
    USBFSD->UEP2_DMA=(uint32_t)ep2;
    USBFSD->UEP3_DMA=(uint32_t)ep3;
    USBFSD->UEP0_CTRL_H=USBFS_UEP_R_RES_ACK|USBFS_UEP_T_RES_NAK;
    USBFSD->UEP1_CTRL_H=USBFS_UEP_T_RES_NAK;
    USBFSD->UEP2_CTRL_H=USBFS_UEP_R_RES_ACK;
    USBFSD->UEP3_CTRL_H=USBFS_UEP_T_RES_NAK;
    USBFSD->UEP4_CTRL_H=USBFS_UEP_R_RES_ACK|USBFS_UEP_T_RES_NAK;
    USBFSD->UEP0_TX_LEN=USBFSD->UEP1_TX_LEN=USBFSD->UEP3_TX_LEN=USBFSD->UEP4_TX_LEN=0;
    hid_pending=hid_busy=cdc_pending=cdc_busy=false; cdc_zlp=false;cdc_staged=0;cdc_serviced=false;cdc_fill_slot=0;cdc_ready=false;
}
void usb_init(void) {
#ifdef EL_HID_LOADER
    RCC->AHBPCENR|=RCC_AHBPeriph_USBFS;
    GPIOC->CFGXR=(GPIOC->CFGXR&~0xffu)|0x84u; /* PC16 IN_FLOATING, PC17 IPU */
    GPIOC->BSXR=2u;
#else
    GPIO_InitTypeDef pin={0};
    RCC_AHBPeriphClockCmd(RCC_AHBPeriph_USBFS,ENABLE);
    pin.GPIO_Pin=GPIO_Pin_16; pin.GPIO_Mode=GPIO_Mode_IN_FLOATING; GPIO_Init(GPIOC,&pin);
    pin.GPIO_Pin=GPIO_Pin_17; pin.GPIO_Mode=GPIO_Mode_IPU; GPIO_Init(GPIOC,&pin);
#endif
#if APP_USB_PHY_VDD_MV == 5000
    AFIO->CTLR=(AFIO->CTLR & ~0x4fu)|0x80|0x08; /* 5V PHY, 10k D+; 0x04 is 35uA, not 10k. */
#elif APP_USB_PHY_VDD_MV == 3300
    AFIO->CTLR=(AFIO->CTLR & ~0x4fu)|0xc0|0x0c; /* 3.3V PHY, 1.5k D+. */
#else
#error Unsupported USB PHY supply
#endif
    USBFSD->BASE_CTRL=0;
    endpoints_init();
    USBFSD->DEV_ADDR=0;
    USBFSD->BASE_CTRL=USBFS_UC_DEV_PU_EN|USBFS_UC_INT_BUSY|USBFS_UC_DMA_EN;
    USBFSD->INT_FG=0xff;
    USBFSD->UDEV_CTRL=USBFS_UD_PD_DIS|USBFS_UD_PORT_EN;
    USBFSD->INT_EN=USBFS_UIE_SUSPEND|USBFS_UIE_BUS_RST|USBFS_UIE_TRANSFER;
    NVIC_SetPriority(USBFS_IRQn,0x40);
    NVIC_EnableIRQ(USBFS_IRQn);
}
static volatile uint16_t *endpoint_control(uint8_t address) {
    switch(address) {
        case 0x81: return &USBFSD->UEP1_CTRL_H;
        case 0x02: return &USBFSD->UEP2_CTRL_H;
        case 0x83: return &USBFSD->UEP3_CTRL_H;
        case 0x04: case 0x84: return &USBFSD->UEP4_CTRL_H;
        default: return 0;
    }
}
static void setup(void) {
    const uint8_t *descriptor=0; uint16_t size=0;
    setup_type=ep04[0]; setup_request=ep04[1]; setup_value=get16(ep04+2);
    setup_index=get16(ep04+4); setup_length=get16(ep04+6);
    control_left=0; control_zlp=false; address_pending=false;
    if((setup_type&0x60)==0) {
        switch(setup_request) {
        case USB_GET_DESCRIPTOR:
            switch(setup_value>>8) {
            case 1: descriptor=MyDevDescr; size=18; break;
            case 2: descriptor=MyCfgDescr; size=DEF_USBD_CONFIG_DESC_LEN; break;
            case 3:
                switch(setup_value&255) {
                case 0: descriptor=MyLangDescr; break;
                case 1: descriptor=MyManuInfo; break;
                case 2: descriptor=MyProdInfo; break;
                case 3: descriptor=MySerNumInfo; break;
                case 4: descriptor=MyHidName; break;
                }
                if(descriptor) size=descriptor[0];
                break;
            case 0x21: if(setup_index==2) { descriptor=MyCfgDescr+84; size=9; } break;
            case 0x22: if(setup_index==2) { descriptor=MyHIDReportDesc; size=DEF_USBD_REPORT_DESC_LEN; } break;
            }
            if(!descriptor || !(setup_type&0x80)) { control_stall(); return; }
            control_in(descriptor,size); return;
        case USB_SET_ADDRESS:
            if(setup_value>127 || setup_length) break;
            pending_address=setup_value; address_pending=true; control_status(); return;
        case USB_SET_CONFIGURATION:
            if(setup_value>1 || setup_length) break;
            endpoints_init(); usb_configured=setup_value!=0;
            if(!usb_configured){usb_cdc_dtr=false;usb_reset_pending=true;}
            control_status(); return;
        case USB_GET_CONFIGURATION:
            reply[0]=usb_configured; control_in(reply,1); return;
        case USB_GET_INTERFACE:
            if(setup_index>2) break;
            reply[0]=0; control_in(reply,1); return;
        case USB_SET_INTERFACE:
            if(setup_index>2 || setup_value) break;
            control_status(); return;
        case USB_GET_STATUS: {
            reply[0]=reply[1]=0;
            if((setup_type&31)==2) {
                volatile uint16_t *ctrl=endpoint_control(setup_index);
                if(!ctrl) break;
                reply[0]=(setup_index&128)?((*ctrl&3)==3):((*ctrl&12)==12);
            }
            control_in(reply,2); return;
        }
        case USB_CLEAR_FEATURE: case USB_SET_FEATURE: {
            if((setup_type&31)!=2 || setup_value!=0) break;
            volatile uint16_t *ctrl=endpoint_control(setup_index);
            if(!ctrl) break;
            uint8_t mask=(setup_index&128)?USBFS_UEP_T_RES_MASK:USBFS_UEP_R_RES_MASK;
            uint8_t toggle=(setup_index&128)?USBFS_UEP_T_TOG:USBFS_UEP_R_TOG;
            uint8_t response=setup_request==USB_SET_FEATURE?mask:
                ((setup_index&128)?USBFS_UEP_T_RES_NAK:USBFS_UEP_R_RES_ACK);
            *ctrl=(*ctrl&~(mask|toggle))|response;
            control_status(); return;
        }
        }
    } else if((setup_type&0x60)==0x20) {
        if(setup_index==0) {
            if(setup_request==0x21 && setup_type==0xa1) { control_in(line_coding,7); return; }
            if(setup_request==0x20 && setup_type==0x21 && setup_length==7) {
                USBFSD->UEP0_CTRL_H=USBFS_UEP_R_TOG|USBFS_UEP_R_RES_ACK|USBFS_UEP_T_RES_NAK; return;
            }
            if(setup_request==0x22 && setup_type==0x21 && !setup_length) { usb_cdc_dtr=(setup_value&1)!=0; control_status(); return; }
        } else if(setup_index==2) {
            if(setup_request==0x0a && setup_type==0x21) { hid_idle=setup_value>>8; control_status(); return; }
            if(setup_request==0x02 && setup_type==0xa1) { reply[0]=hid_idle; control_in(reply,1); return; }
            if(setup_request==0x09 && setup_type==0x21 && setup_length==64 && !hid_pending && !hid_busy) {
                USBFSD->UEP0_CTRL_H=USBFS_UEP_R_TOG|USBFS_UEP_R_RES_ACK|USBFS_UEP_T_RES_NAK; return;
            }
            if(setup_request==0x01 && setup_type==0xa1) { control_in(hid_response,64); return; }
        }
    }
    control_stall();
}
#ifdef EL_STD_GCC_ISR
void USBFS_IRQHandler_impl(void) {
#else
void USBFS_IRQHandler(void) {
#endif
    uint8_t flags=USBFSD->INT_FG, status=USBFSD->INT_ST;
    /* Reset wins over a coalesced transfer flag: old DMA contents are stale. */
    if(flags&USBFS_UIF_BUS_RST) {
        usb_configured=usb_suspended=usb_cdc_dtr=false;usb_reset_pending=true;
        USBFSD->DEV_ADDR=0;address_pending=false;endpoints_init();
        USBFSD->INT_FG=flags;return;
    }
    if(flags&USBFS_UIF_TRANSFER) {
        uint8_t endpoint=status&USBFS_UIS_ENDP_MASK;
        switch(status&USBFS_UIS_TOKEN_MASK) {
        case USBFS_UIS_TOKEN_SETUP: setup(); break;
        case USBFS_UIS_TOKEN_IN:
            if(endpoint==0) {
                if(address_pending) { USBFSD->DEV_ADDR=pending_address; address_pending=false; }
                USBFSD->UEP0_CTRL_H^=USBFS_UEP_T_TOG;
                if(control_left) control_packet();
                else if(control_zlp) { control_zlp=false; control_packet(); }
                else USBFSD->UEP0_CTRL_H=(USBFSD->UEP0_CTRL_H&~USBFS_UEP_T_RES_MASK)|USBFS_UEP_T_RES_NAK;
            } else if(endpoint==3) {
                USBFSD->UEP3_CTRL_H^=USBFS_UEP_T_TOG;
                USBFSD->UEP3_CTRL_H=(USBFSD->UEP3_CTRL_H&~3)|USBFS_UEP_T_RES_NAK;
                cdc_busy=false;
                /* The next DMA buffer was prepared while this packet was in
                 * flight. Rearm before clearing TRANSFER, so a second IN in
                 * the same USB frame does not meet a foreground-delay NAK. */
#ifndef EL_HID_LOADER
                if(cdc_ready)cdc_submit();
#endif
            } else if(endpoint==4) {
                USBFSD->UEP4_CTRL_H^=USBFS_UEP_T_TOG;
                USBFSD->UEP4_CTRL_H=(USBFSD->UEP4_CTRL_H&~15)|USBFS_UEP_T_RES_NAK|USBFS_UEP_R_RES_ACK;
                hid_busy=false;
            }
            break;
        case USBFS_UIS_TOKEN_OUT:
            if(!(status&USBFS_UIS_TOG_OK)) break;
            if(endpoint==0 && USBFSD->RX_LEN) {
                if(setup_type==0x21 && setup_index==0 && setup_request==0x20 && USBFSD->RX_LEN==7) {
                    if(!uart_line_valid(ep04)) { control_stall(); break; }
                    if(memcmp(line_coding,ep04,7)){
                        memcpy(line_coding,ep04,7);uart_reconfigure();
                    }
                    control_status();
                } else if(setup_type==0x21 && setup_index==2 && setup_request==0x09 && USBFSD->RX_LEN==64 && !hid_pending && !hid_busy) {
                    memcpy(hid_request,ep04,64); hid_length=64; hid_pending=true;
                    USBFSD->UEP4_CTRL_H=(USBFSD->UEP4_CTRL_H&~12)|USBFS_UEP_R_RES_NAK;
                    control_status();
                } else control_stall();
            } else if(endpoint==2) {
                USBFSD->UEP2_CTRL_H^=USBFS_UEP_R_TOG;
                USBFSD->UEP2_CTRL_H=(USBFSD->UEP2_CTRL_H&~12)|USBFS_UEP_R_RES_NAK;
                cdc_length=USBFSD->RX_LEN; cdc_offset=0; cdc_pending=true;
            } else if(endpoint==4) {
                USBFSD->UEP4_CTRL_H^=USBFS_UEP_R_TOG;
                USBFSD->UEP4_CTRL_H=(USBFSD->UEP4_CTRL_H&~12)|USBFS_UEP_R_RES_NAK;
                hid_length=USBFSD->RX_LEN;
                memset(hid_request,0,64); memcpy(hid_request,ep04+64,hid_length);
                hid_pending=true;
            }
            break;
        }
        USBFSD->INT_FG=USBFS_UIF_TRANSFER;
    }
    if(flags&USBFS_UIF_SUSPEND) {
        usb_suspended=(USBFSD->MIS_ST&USBFS_UMS_SUSPEND)!=0;
        USBFSD->INT_FG=USBFS_UIF_SUSPEND;
    }
}
void usb_uart_flush(void) {
    NVIC_DisableIRQ(USBFS_IRQn);
    cdc_pending=false; cdc_busy=false; cdc_zlp=false;cdc_staged=0;cdc_serviced=false;cdc_fill_slot=0;cdc_ready=false;
    USBFSD->UEP2_CTRL_H=(USBFSD->UEP2_CTRL_H&~12)|USBFS_UEP_R_RES_ACK;
    USBFSD->UEP3_CTRL_H=(USBFSD->UEP3_CTRL_H&~3)|USBFS_UEP_T_RES_NAK;
    NVIC_EnableIRQ(USBFS_IRQn);
}
void usb_poll(void) {
    if(!usb_configured || usb_suspended) return;
    if(hid_pending && !hid_busy) {
        /* Freeze the request: reset/re-enumeration can reuse the ISR buffer
         * while a slow target is still answering the previous transaction. */
        uint8_t request[64],length;uint32_t generation;
        NVIC_DisableIRQ(USBFS_IRQn);
        length=hid_length;generation=usb_generation;memcpy(request,hid_request,64);
        uint8_t *answer=hid_response;
        NVIC_EnableIRQ(USBFS_IRQn);
        transport_hid_request(request,length,answer);
        NVIC_DisableIRQ(USBFS_IRQn);
        if(!usb_reset_pending && usb_configured && generation==usb_generation && hid_pending) {
            memcpy(ep04+128,answer,64);
            USBFSD->UEP4_TX_LEN=64; hid_busy=true; hid_pending=false;
            USBFSD->UEP4_CTRL_H=(USBFSD->UEP4_CTRL_H&~3)|USBFS_UEP_T_RES_ACK;
        }
        NVIC_EnableIRQ(USBFS_IRQn);
    }
#ifndef EL_HID_LOADER
    usb_cdc_poll();
#endif
}
/* Only CDC queue work runs from rendering callbacks; HID commands remain in
 * usb_poll(), avoiding reentrant command execution while a frame is prepared.
 * USBFS already moves packets by endpoint DMA. This fills its next IN packet
 * and releases OUT ownership only after every byte reaches the software FIFO. */
void usb_cdc_poll(void){
    if(!usb_configured||usb_suspended)return;
    uint16_t service=(uint16_t)now_us();
    if(cdc_serviced&&(uint16_t)(service-cdc_serviced_at)<50u)return;
    cdc_serviced=true;cdc_serviced_at=service;
    NVIC_DisableIRQ(USBFS_IRQn);
    if(cdc_pending){
        while(cdc_offset<cdc_length&&transport_cdc_accept(ep2[cdc_offset]))++cdc_offset;
        if(cdc_offset==cdc_length){
            cdc_pending=false;
            USBFSD->UEP2_CTRL_H=(USBFSD->UEP2_CTRL_H&~12)|USBFS_UEP_R_RES_ACK;
        }
    }
    if(!cdc_ready){
        uint8_t *free_buffer=ep3+(unsigned)cdc_fill_slot*64u;
        bool uart=demo_mode==MODE_UART||demo_mode==MODE_LOOPBACK;
        if(uart){
            unsigned before=cdc_staged;
            while(cdc_staged<64&&uart_get(free_buffer+cdc_staged))++cdc_staged;
            if(!before&&cdc_staged)cdc_staged_at=service;
            cdc_ready=cdc_staged==64||(cdc_staged&&(uint16_t)(service-cdc_staged_at)>=2000u);
        }else{
            cdc_staged=transport_cdc_packet(free_buffer);cdc_ready=cdc_staged!=0;
        }
    }
    if(!cdc_busy){
        if(cdc_ready)cdc_submit();
        else if(cdc_zlp&&!cdc_staged&&(uint16_t)(service-cdc_sent_at)>=2000u)cdc_submit();
    }
    NVIC_EnableIRQ(USBFS_IRQn);
}

/* Called with USB IRQ masked or from its completion handler. The fill slot is
 * always different from the currently active DMA slot. No queue copying or
 * application callbacks execute inside the interrupt handler. */
static void cdc_submit(void){
    uint8_t count=cdc_staged;
    USBFSD->UEP3_DMA=(uint32_t)(ep3+(unsigned)cdc_fill_slot*64u);
    USBFSD->UEP3_TX_LEN=count;cdc_busy=true;cdc_zlp=count==64;
    cdc_fill_slot^=1u;cdc_staged=0;cdc_ready=false;cdc_sent_at=(uint16_t)now_us();
    USBFSD->UEP3_CTRL_H=(USBFSD->UEP3_CTRL_H&~3)|USBFS_UEP_T_RES_ACK;
}

void usb_uart_diagnostics(const uint8_t *in,unsigned length,uint8_t *out){
    (void)in;(void)length;out[1]=ERR_UNSUPPORTED;
}
