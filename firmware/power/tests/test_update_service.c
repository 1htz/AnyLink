/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "demo.h"
#include "update_service.h"
#include "usbpd_sink.h"
#include <assert.h>
#include <stdio.h>
volatile uint32_t milliseconds;volatile uint8_t demo_mode;
static usbpd_sink_status_t pd;static bool output;static unsigned entries,stops;
const usbpd_sink_status_t *usbpd_sink_get_status(void){return &pd;}
bool power_output_active(void){return output;}
uint8_t app_external_mode(uint8_t m){demo_mode=m;return 0;}
void protocols_stop(void){++stops;demo_mode=0;}void power_stop(void){output=false;}
void board_enter_rom_isp(void){++entries;}
bool storage_read(unsigned slot,unsigned offset,void *data,unsigned bytes){assert(slot<2&&offset+bytes<=512);memset(data,(slot*512+offset)&255,bytes);return true;}
int main(void){
 uint8_t in[64]={0x80,0x38,0xf8,1,16},out[64]={0};update_command(in,5,out);assert(!out[1]&&out[3]==16&&out[4]==248&&out[12]==0);
 in[2]=0xff;in[3]=3;in[4]=2;update_command(in,5,out);assert(out[1]==ERR_ARGUMENT);
 in[1]=0x37;memcpy(in+2,"ELUP",4);demo_mode=1;update_command(in,6,out);assert(out[1]==ERR_BUSY);
 demo_mode=0;output=true;update_command(in,6,out);assert(out[1]==ERR_BUSY);output=false;
 pd.connected=1;pd.state=USBPD_READY;update_command(in,6,out);assert(out[1]==ERR_BUSY);
 pd.state=USBPD_NO_CAPABILITIES;update_command(in,6,out);assert(!out[1]);milliseconds=149;update_poll();assert(!entries);milliseconds=150;update_poll();assert(entries==1&&stops==1&&!output);
 puts("PASS: bounded settings export and deferred ROM entry only from safe PC state");return 0;
}
