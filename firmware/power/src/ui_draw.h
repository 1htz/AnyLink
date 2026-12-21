/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef UI_DRAW_H
#define UI_DRAW_H
#include "core_types.h"
#include "ui_content.h"
void ui_rect(int x,int y,int w,int h,uint16_t color);
void ui_text(int x,int y,const char *s,uint16_t color,unsigned size);
void ui_icon(int x,int y,uint8_t id,uint16_t color);
void ui_text_right(int right,int y,const char *s,uint16_t color,unsigned size);
void ui_number(int x,int y,unsigned value,uint16_t color,unsigned size);
void ui_skin_lonestar(const ui_content_t *c);
void ui_skin_volcano(const ui_content_t *c);
void ui_skin_dossoles(const ui_content_t *c);
void ui_skin_ideal_city(const ui_content_t *c);
void ui_skin_eva(const ui_content_t *c,uint8_t id);
void ui_eva_title(int x,int y,const char *s,uint16_t color,unsigned scale);
void ui_hatch(int x,int y,int w,int h,uint16_t color);
#endif
