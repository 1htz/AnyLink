/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "ui_theme.h"
#define RGB(r,g,b) (uint16_t)((((r)&248u)<<8)|(((g)&252u)<<3)|((b)>>3))
static const ui_theme_t themes[]={
#if UI_SKIN_VOLCANO
 /* Golden logo sample from the event key visual: #F9B526 (RGB565 quantized). */
 {RGB(255,244,249),RGB(255,255,255),RGB(76,47,63),RGB(125,83,104),RGB(249,181,38),RGB(150,54,94),RGB(247,218,228),RGB(183,32,67),"火山旅梦"},
#endif
};
bool ui_theme_available(uint8_t id){return id<UI_THEME_COUNT&&(UI_THEME_MASK&(1u<<id));}
uint8_t ui_theme_default(void){for(uint8_t i=0;i<UI_THEME_COUNT;i++)if(ui_theme_available(i))return i;return 0;}
uint8_t ui_theme_next(uint8_t id,int direction){
    if(!ui_theme_available(id))return ui_theme_default();
    do{id=(id+(direction<0?UI_THEME_COUNT-1:1))%UI_THEME_COUNT;}while(!ui_theme_available(id));
    return id;
}
const ui_theme_t *ui_theme_get(uint8_t id){
    if(!ui_theme_available(id))id=ui_theme_default();
    unsigned index=0;for(uint8_t i=0;i<id;i++)if(ui_theme_available(i))++index;
    return &themes[index];
}
