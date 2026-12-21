/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "ui.h"
#include "ui_scene.h"
#include "display_port.h"
#include "system_port.h"
#include "scheduler.h"
#include "binary_codec.h"
#include "protocol_api.h"
#include <string.h>
/* Ping-pong strips: next four rows rasterize while SPI sends the prior.
 * Additional RAM vs the old strip is 1280 bytes; no full framebuffer. */
static uint16_t wire[2][LCD_WIDTH*DISPLAY_BATCH_LINES] __attribute__((aligned(4)));
static app_view_t frame,last;
static uint8_t row,produced,slot,frame_end;
static bool painting,have_last;
static uint32_t frame_started;
static uint32_t cpu_at_start,last_cpu_us,prepare_us,polls,last_polls;
uint32_t ui_frames,ui_frame_ms,ui_row_us_max;
uint32_t ui_cpu_us_total;
uint32_t ui_errors(void){return display_port_errors();}
void ui_diagnostics(uint8_t *out){
 out[1]=0;out[2]=1;put32(out+4,ui_frames);put32(out+8,ui_frame_ms);
 put32(out+12,last_cpu_us);put32(out+16,prepare_us);put32(out+20,ui_row_us_max);
 put32(out+24,ui_errors());put32(out+28,last_polls);put32(out+32,ui_cpu_us_total);
}
void ui_init(void){display_port_init();frame_started=milliseconds-16u;}
void ui_poll(void){
    bool ready=display_port_ready();
    if(!painting){
        if(!ready||(uint32_t)(milliseconds-frame_started)<16u)return;
        app_get_display_view(&frame);display_port_settings(frame.rotation,frame.brightness);
#if defined(UART_STRESS_REFRESH) && UART_STRESS_REFRESH
        /* Opt-in test load: repaint the unchanged serial page continuously.
         * No settings writes or theme switching; normal builds omit this. */
        if(demo_mode==MODE_UART||demo_mode==MODE_LOOPBACK)frame.revision=milliseconds/16u;
#endif
        if(have_last&&!memcmp(&frame,&last,sizeof(frame)))return;
        frame_started=milliseconds;row=produced=slot=0;frame_end=LCD_HEIGHT;painting=true;
        /* Menu footers are invariant. Lonestar also has a fixed title bar.
         * Repaint them on first entry, rotation/theme changes and page slides. */
        if(have_last&&frame.screen==APP_SCREEN_MENU&&last.screen==APP_SCREEN_MENU&&
           frame.theme==last.theme&&frame.rotation==last.rotation&&
           (!frame.slide_direction||frame.from_screen==APP_SCREEN_MENU)&&
           (!last.slide_direction||last.from_screen==APP_SCREEN_MENU)){
            row=frame.theme==0?16u:0u;frame_end=63u;
        }
        cpu_at_start=ui_cpu_us_total;polls=0;
        uint16_t begin=(uint16_t)now_us();ui_scene_prepare(&frame);
        prepare_us=(uint16_t)(now_us()-begin);ui_cpu_us_total+=prepare_us;
    }
    ++polls;
    if(produced==DISPLAY_BATCH_LINES||(row==frame_end&&produced)){
        if(!ready||!display_port_rect(row-produced,produced,(const uint8_t *)wire[slot]))return;
        produced=0;slot^=1u;return;
    }
    if(row==frame_end){
        /* Completion includes the last DMA, rather than only submitting it. */
        if(!ready)return;
        painting=false;last=frame;have_last=true;++ui_frames;ui_frame_ms=milliseconds-frame_started;
        last_cpu_us=ui_cpu_us_total-cpu_at_start;last_polls=polls;return;
    }
    uint16_t start=(uint16_t)now_us();
    ui_scene_line_wire(&frame,row,wire[slot]+produced*LCD_WIDTH);app_service_realtime();
    uint16_t elapsed=(uint16_t)(now_us()-start);if(elapsed>ui_row_us_max)ui_row_us_max=elapsed;
    ui_cpu_us_total+=elapsed;++produced;++row;
}
