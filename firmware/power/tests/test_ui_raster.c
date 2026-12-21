/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "ui_theme.h"
#include "ui_scene.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
void ui_scene_line_reference(const app_view_t *,unsigned,uint16_t *);
static unsigned calls;
static void service(void){++calls;}
int main(void){
 app_view_t v={0};uint16_t fast[160],reference[160],wire[160];unsigned lines=0;
 ui_scene_set_service(service);
 for(unsigned skin=0;skin<UI_THEME_COUNT;skin++)for(unsigned scene=0;scene<12;scene++)for(unsigned shift=0;shift<=160;shift+=8){
  if(!ui_theme_available(skin))continue;
  v.theme=skin;v.screen=scene;v.menu_index=scene%APP_MENU_COUNT;v.from_menu=(v.menu_index+1)%APP_MENU_COUNT;
  v.from_screen=0;v.slide_direction=shift?(shift%16?1:-1):0;v.slide_pixels=shift;
  v.baud=460800;v.swd_hz=1000000;v.requested_mv=19999;v.requested_ma=3000;v.measured_mv=12345;v.measured_ma=2345;
  v.power_field=1;v.power_running=scene%2;v.calibration_gain=10000;v.settings_field=scene%7;
  v.dshot_rate_kbps=600;v.dshot_current=2047;v.programmer_id=0x035e0611;v.programmer_bytes=63488;
  ui_scene_prepare(&v);
  for(unsigned y=0;y<80;y++){
   ui_scene_line(&v,y,fast);ui_scene_line_wire(&v,y,wire);
   if(v.slide_direction&&v.screen==APP_SCREEN_MENU&&(y>=63u||(skin==0&&y<16u))){
    app_view_t fixed=v;fixed.slide_direction=0;ui_scene_prepare(&fixed);
    ui_scene_line_reference(&fixed,y,reference);ui_scene_prepare(&v);
   }else ui_scene_line_reference(&v,y,reference);
   for(unsigned x=0;x<160;x++)assert(wire[x]==(uint16_t)((reference[x]<<8)|(reference[x]>>8)));
   if(memcmp(fast,reference,sizeof(fast))){printf("DIFF skin=%u scene=%u shift=%u y=%u\n",skin,scene,shift,y);return 1;}
   ++lines;
  }
 }
 assert(calls>lines);printf("PASS: %u raster lines bit-identical, realtime callbacks retained\n",lines);return 0;
}
