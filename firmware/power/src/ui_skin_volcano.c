/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "ui_draw.h"
#include "ui_theme.h"
#include "feature_config.h"
#if UI_SKIN_VOLCANO
static unsigned text_width(const char *s){
 unsigned w=0;while(*s){unsigned ch=(unsigned char)*s++;if(ch<128)w+=8;else if(ch>=192)w+=16;}return w;
}
static unsigned ascii_length(const char *s){
 unsigned n=0;while(*s){if((unsigned char)*s++>=128)return 0;++n;}return n;
}
static void note_row(int y,const char *label,const char *value,uint16_t muted,uint16_t ink){
 /* Long ASCII calibration lists use the real 6x8 font, never a fractional
  * shrink of 8x16 pixels. Chinese labels retain their native 16px grid. */
 unsigned size=16;
 if(text_width(label)+text_width(value)+8>144&&ascii_length(value))size=8;
 ui_text(8,y,label,muted,16);ui_text_right(152,y+(size==8?4:0),value,ink,size);
}
void ui_skin_volcano(const ui_content_t *c){
 const ui_theme_t *t=ui_theme_get(UI_VOLCANO);ui_rect(0,0,160,80,t->paper);
 /* Pink stationery, white note cards and native pixel text (no rescaling).
  * Golden focal text sits on deep rose for contrast on the 160x80 LCD.
  * Keep the footer at y=63 for the shared stationary menu-slide strip. */
 if(c->menu){
  ui_text(6,5,"ANILINK",t->secondary,8);
  ui_rect(6,20,148,40,t->white);ui_rect(6,20,38,40,t->line);
  ui_rect(11,18,17,3,t->secondary);ui_icon(9,24,c->menu_id,t->secondary);
  ui_rect(48,22,104,22,t->secondary);ui_text(52,25,c->title,t->accent,16);
  ui_number(138,46,c->position,t->muted,16);
 }else{
  ui_rect(0,0,160,16,t->secondary);ui_rect(4,4,2,8,t->accent);
  ui_text(10,0,c->title,t->accent,16);
  ui_rect(6,16,148,48,t->white);
 if(c->settings){
  ui_text(10,20,c->subtitle,t->muted,16);
  ui_rect(8,40,144,20,c->editing&&!c->error?t->secondary:t->paper);
  ui_text(12,42,c->value[0],c->error?t->error:c->editing?t->accent:t->ink,16);
 }
 else if(c->power){
  if(c->selected<2)ui_rect(c->selected?91:26,41,c->selected?61:62,19,t->secondary);
  ui_text(8,21,"测",t->muted,16);ui_text(8,43,"设",t->muted,16);
  ui_text(28,21,c->value[2],t->ink,16);ui_text_right(152,21,c->value[3],t->ink,16);
  ui_text(28,43,c->value[0],c->selected==0?t->accent:t->muted,16);ui_text_right(152,43,c->value[1],c->selected==1?t->accent:t->muted,16);
 }else for(unsigned i=0;i<c->count;i++){unsigned y=c->count==3?16+i*16:22+i*21;
 note_row(y,c->label[i],c->value[i],t->muted,c->error?t->error:t->ink);}
 }
 ui_rect(0,c->menu?63:64,160,c->menu?17:16,t->line);ui_text(4,64,c->hint,t->ink,16);
}
#endif
