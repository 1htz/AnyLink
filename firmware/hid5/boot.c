/* Copyright (c) 2026 1htz. See ../../LICENSE. */
#ifndef HID5_HOST_TEST
#include "demo.h"
#include "usb_identity.h"
#include "ch32x035.h"
#include "ch32x035_usb.h"
#include "board_config.h"
#include "layout.h"
#include <string.h>
void *memcpy(void *d,const void *s,size_t n){uint8_t *a=d;const uint8_t *b=s;while(n--)*a++=*b++;return d;}
void *memset(void *d,int v,size_t n){uint8_t *a=d;while(n--)*a++=(uint8_t)v;return d;}
int memcmp(const void *d,const void *s,size_t n){const uint8_t *a=d,*b=s;while(n--){if(*a!=*b)return (int)*a-(int)*b;++a;++b;}return 0;}
#endif
#define APP_AT (FLASH_BASE+HID5_BASE)
#define APP_MAX (0xf300u-HID5_BASE)
#define META_AT (FLASH_BASE+0xf300u)
#define META_MAGIC 0x414e494du
#define MAGIC 0x48494442u
typedef struct {uint32_t magic;uint32_t bytes;uint8_t digest[32];} app_meta_t;
void hash_image(const uint8_t *,unsigned,uint8_t *);
#ifndef HID5_HOST_TEST
volatile uint8_t demo_mode;
bool uart_line_valid(const uint8_t *p){return p!=0;}
void uart_reconfigure(void){}
bool uart_get(uint8_t *p){(void)p;return false;}
bool transport_cdc_accept(uint8_t b){(void)b;return true;}
uint8_t transport_cdc_packet(uint8_t *p){(void)p;return 0;}
uint32_t now_us(void){return TIM3->CNT;}
#endif
static uint8_t active;
static unsigned expected_bytes,received;
static uint8_t expected_digest[32];
static uint32_t page[64];
static int reset_pending;
static uint16_t reset_start;
static __attribute__((noinline)) int matches_digest(unsigned bytes,const uint8_t *digest){
 uint8_t calc[32];hash_image((const uint8_t *)APP_AT,bytes,calc);
 return !memcmp(calc,digest,32);
}
static __attribute__((noinline)) int flash_page(uintptr_t addr,const void *buf){
 return FLASH_ROM_ERASE(addr,256)==FLASH_COMPLETE &&
        FLASH_ROM_WRITE(addr,(uint32_t *)(uintptr_t)buf,256)==FLASH_COMPLETE &&
        !memcmp((const void *)addr,buf,256);
}
/* HID.5, explicit layout tag and SHA-256 integrity (not a signature) within
 * [HID5_BASE, 0xF2FF] while hard-protecting [0xF400, 0xF7FF] calibration/settings. */
void transport_hid_request(const uint8_t *in,uint8_t length,uint8_t *out){
 memset(out,0,64);out[0]=0x80;out[1]=1;
 if(length!=64||in[0]!=0x80||in[1]!=0x48)return;
 if(in[2]==0){out[1]=0;out[2]=1;out[3]=1;out[4]=EL_USB_DEVICE_INDEX;
   out[5]=5;out[6]=HID5_BASE>>8;out[7]=0x53;
   return;}
 if(in[2]==1){
   active=0;
   unsigned len=(unsigned)in[35]|((unsigned)in[36]<<8);
   if(in[37]!=(HID5_BASE>>8)||in[38]!=0x53||len<256u||len>APP_MAX)return;
   if(FLASH_ROM_ERASE(META_AT,256)!=FLASH_COMPLETE){active=0;out[1]=7;return;}
   expected_bytes=len;memcpy(expected_digest,in+3,32);
   active=1;received=0;memset(page,255,sizeof(page));out[1]=0;return;
 }
 if(!active)return;
 if(in[2]==2){
   unsigned at=in[3]|(in[4]<<8),n=in[5],used=received%256u;
   if(at!=received||!n||n>56||n>256u-used||n>expected_bytes-received)return;
   memcpy(((uint8_t*)page)+used,in+6,n);received+=n;
   if(n+used==256u||received==expected_bytes){
     uintptr_t addr=APP_AT+at-used;
     if(addr<APP_AT||addr+256u>META_AT||!flash_page(addr,page)){
       active=0;out[1]=7;return;
     }
     memset(page,255,sizeof(page));
   }
   out[1]=0;out[2]=received;out[3]=received>>8;return;
 }
 if(in[2]==3 && received==expected_bytes && matches_digest(expected_bytes,expected_digest)){
   memset(page,255,sizeof(page));
   app_meta_t *m=(app_meta_t *)page;
   m->magic=META_MAGIC;m->bytes=expected_bytes;memcpy(m->digest,expected_digest,32);
   if(!flash_page(META_AT,page)){active=0;out[1]=7;return;}
   out[1]=0;reset_pending=1;reset_start=now_us();active=0;
 }
}
#ifndef HID5_HOST_TEST
int main(void){
 volatile uint32_t *flag=(uint32_t*)0x20000000;
 int stay=*flag==MAGIC;*flag=0;
 RCC->APB2PCENR|=RCC_APB2Periph_GPIOB|RCC_APB2Periph_GPIOC|RCC_APB2Periph_AFIO;
 GPIOB->CFGLR=(GPIOB->CFGLR&~0x0f0f0000u)|0x08080000u; /* PB6, PB4 IPU */
 GPIOB->BSHR=BOARD_KEY_LEFT_PIN|BOARD_KEY_RIGHT_PIN;
 for(volatile int d=0;d<200;d++){}
 if((~GPIOB->INDR&(BOARD_KEY_LEFT_PIN|BOARD_KEY_RIGHT_PIN))==(BOARD_KEY_LEFT_PIN|BOARD_KEY_RIGHT_PIN))stay=1;
 if(!stay){
   const app_meta_t *meta=(const app_meta_t *)META_AT;
   if(meta->magic==META_MAGIC && meta->bytes>=256u && meta->bytes<=APP_MAX &&
      matches_digest(meta->bytes,meta->digest)){
     __asm volatile("fence.i\njr %0"::"r"((uintptr_t)HID5_BASE):"memory");__builtin_unreachable();
   }
 }
 GPIOB->BCR=BOARD_POWER_PIN;
 GPIOB->CFGLR=(GPIOB->CFGLR&~0x0000f000u)|0x00003000u; /* PB3 Out_PP 50MHz */
 RCC->APB1PCENR|=RCC_APB1Periph_TIM3;TIM3->PSC=47;TIM3->ATRLR=65535;TIM3->SWEVGR=1;TIM3->CTLR1=1;
 usb_init();for(;;){if(usb_reset_pending){usb_reset_pending=false;active=0;}usb_poll();IWDG->CTLR=0xaaaa;
 if(reset_pending&&(uint16_t)(now_us()-reset_start)>40000){USBFSD->BASE_CTRL=0;NVIC_SystemReset();}}
}
#endif
