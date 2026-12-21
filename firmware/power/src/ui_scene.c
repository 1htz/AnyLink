/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "ui_scene.h"
#include "ui_draw.h"
#include "ui_theme.h"
#include <ui_glyphs.h>
#include <string.h>
#include "ui_scale20.h"
#include "ui_small_ascii.h"
#define UI_SETUP

typedef struct {int16_t x,y;uint16_t color;const ui_glyph_t *glyph;uint8_t w,h,left,right;} draw_item_t;
static draw_item_t items[192];static unsigned item_count;static int origin,clip_left,clip_right;
static uint8_t current_skin;static void (*service_hook)(void);
static bool covered_background,menu_slide,debug_text;
static unsigned fixed_first;static int fixed_offset;
typedef uint32_t alias32_t __attribute__((may_alias));
static void fill_span(uint16_t *p,unsigned n,uint16_t color){
 if(n&&((uintptr_t)p&3u)){*p++=color;--n;}
 uint32_t pair=color|((uint32_t)color<<16);
 while(n>=2){*(alias32_t *)p=pair;p+=2;n-=2;}
 if(n)*p=color;
}
void ui_scene_set_service(void (*f)(void)){service_hook=f;}
unsigned ui_scene_item_count(void){return item_count;}
static void add(int x,int y,int w,int h,uint16_t color,const ui_glyph_t *glyph){
 if(item_count>=192||w<=0||h<=0)return;
 items[item_count++]=(draw_item_t){x+origin,y,color,glyph,w,h,clip_left,clip_right};
}
void ui_rect(int x,int y,int w,int h,uint16_t color){add(x,y,w,h,color,0);}
static unsigned native_advance(const ui_glyph_t *g,unsigned size){
 return size==8&&g->code>=32&&g->code<=126?6u:(glyph_w(g)*size+glyph_h(g)-1)/glyph_h(g);
}
static uint32_t decode(const char **s){const unsigned char *p=(const unsigned char *)*s;uint32_t c=*p++;
 if(c>=0xe0){c=((c&15)<<12)|((p[0]&63)<<6)|(p[1]&63);p+=2;}else if(c>=0xc0){c=((c&31)<<6)|(p[0]&63);++p;}*s=(const char *)p;return c;}
static const ui_glyph_t *glyph(uint32_t c){const ui_glyph_t *g=ui_fonts[current_skin];unsigned lo=0,hi=UI_FONT_COUNT;
 while(lo<hi){unsigned m=(lo+hi)/2;if(g[m].code<c)lo=m+1;else hi=m;}return lo<UI_FONT_COUNT&&g[lo].code==c?g+lo:0;}
UI_SETUP void ui_text(int x,int y,const char *s,uint16_t color,unsigned size){
 const char *p=s;unsigned width=0;while(*p){const ui_glyph_t *g=glyph(decode(&p));if(g)width+=native_advance(g,size);}
 if(width>(unsigned)(160-x)&&x<160)size=size*(160-x)/width;
 if(debug_text&&size<16)size=8;
 if(!size)return;
 while(*s){const ui_glyph_t *g=glyph(decode(&s));if(!g)continue;unsigned w=native_advance(g,size);
 add(x,y,w,size,color,g);x+=w;if(service_hook)service_hook();}
}
UI_SETUP void ui_text_right(int right,int y,const char *s,uint16_t color,unsigned size){
 const char *p=s;unsigned w=0;while(*p){const ui_glyph_t *g=glyph(decode(&p));if(g)w+=native_advance(g,size);}
 ui_text(right-(int)w,y,s,color,size);
}
UI_SETUP void ui_number(int x,int y,unsigned value,uint16_t color,unsigned size){char s[11],r[11];unsigned n=0,j=0;
 do{r[n++]='0'+value%10;value/=10;}while(value);while(n)s[j++]=r[--n];s[j]=0;ui_text(x,y,s,color,size);}
void ui_icon(int x,int y,uint8_t id,uint16_t color){if(id<APP_MENU_COUNT&&glyph_w(&ui_icons[id]))add(x,y,32,32,color,&ui_icons[id]);}
static UI_SETUP void render(const app_view_t *v){ui_content_t c;ui_content_build(v,&c);
 debug_text=v->screen==APP_SCREEN_DAP||v->screen==APP_SCREEN_PROGRAMMER;
 switch(current_skin){
#if UI_SKIN_VOLCANO
 case 1:ui_skin_volcano(&c);break;
#endif
 }
}
UI_SETUP void ui_scene_prepare(const app_view_t *v){
 current_skin=ui_theme_available(v->theme)?v->theme:ui_theme_default();item_count=0;origin=0;clip_left=0;clip_right=LCD_WIDTH;
 menu_slide=v->slide_direction&&v->screen==APP_SCREEN_MENU&&v->from_screen==APP_SCREEN_MENU;
 if(v->slide_direction){app_view_t from=*v;from.screen=(app_screen_t)v->from_screen;from.menu_index=v->from_menu;from.power_field=v->from_power_field;from.power_protocol=v->from_power_protocol;from.slide_direction=0;
 int shift=v->slide_pixels;
 if(v->slide_direction>0){origin=-shift;clip_right=LCD_WIDTH-shift;render(&from);fixed_first=item_count;origin=LCD_WIDTH-shift;clip_left=clip_right;clip_right=LCD_WIDTH;render(v);}
 else{origin=shift;clip_left=shift;render(&from);fixed_first=item_count;origin=shift-LCD_WIDTH;clip_right=shift;clip_left=0;render(v);}
 }else render(v);
 fixed_offset=-origin;
 /* Every installed skin begins with an opaque full-height background.
  * Prove horizontal coverage (including the two clipped slide panels) before
  * avoiding the redundant clear. Overflow/unknown layouts retain clearing. */
 int covered=0;
 for(unsigned pass=0;pass<2;pass++)for(unsigned i=0;i<item_count;i++){
  const draw_item_t *p=&items[i];if(p->glyph||p->y>0||p->y+p->h<(int)LCD_HEIGHT)continue;
  int lo=p->x>p->left?p->x:p->left,hi=p->x+p->w<p->right?p->x+p->w:p->right;
  if(lo<=covered&&hi>covered)covered=hi;
 }
 covered_background=covered>=(int)LCD_WIDTH&&item_count<192;
}
static uint16_t blend(uint16_t b,uint16_t f,unsigned a){if(a>=256)return f;
 unsigned r=(((b>>11)&31)*(256-a)+((f>>11)&31)*a+128)>>8,g=(((b>>5)&63)*(256-a)+((f>>5)&63)*a+128)>>8,blue=((b&31)*(256-a)+(f&31)*a+128)>>8;return (r<<11)|(g<<5)|blue;}
static unsigned coverage_scalar(const ui_glyph_t *g,unsigned dx,unsigned dy,unsigned w,unsigned h){
 if(h==8&&w==6&&g->code>=32&&g->code<=126)return dx<5&&dy<7&&((small_ascii[g->code-32][dx]>>dy)&1u)?256u:0;
 if(glyph_bpp(g)==2){unsigned gx=dx*glyph_w(g)/w,gy=dy*glyph_h(g)/h;const uint8_t *p=ui_bitmap_data+glyph_offset(g)+gy*((glyph_w(g)+3)/4);unsigned a=(p[gx/4]>>(6-2*(gx%4)))&3;
 return a*256/3;}
 unsigned x0=dx*glyph_w(g)*256/w,x1=(dx+1)*glyph_w(g)*256/w,y0=dy*glyph_h(g)*256/h,y1=(dy+1)*glyph_h(g)*256/h,sum=0;
 for(unsigned sy=y0/256;sy<(y1+255)/256;sy++)for(unsigned sx=x0/256;sx<(x1+255)/256;sx++){
  const uint8_t *p=ui_bitmap_data+glyph_offset(g)+sy*((glyph_w(g)+7)/8);
  if(p[sx/8]&(128>>(sx%8))){unsigned left=x0>sx*256?x0:sx*256,right=x1<(sx+1)*256?x1:(sx+1)*256;
   unsigned top=y0>sy*256?y0:sy*256,bottom=y1<(sy+1)*256?y1:(sy+1)*256;sum+=(right-left)*(bottom-top);}
 }
 unsigned area=(x1-x0)*(y1-y0);return area?(sum*256+area/2)/area:0;
}
static unsigned coverage(const ui_glyph_t *g,unsigned dx,unsigned dy,unsigned w,unsigned h){
 if(glyph_bpp(g)==1&&h==20&&(w==10||w==20)&&glyph_h(g)==16&&glyph_w(g)*5u==w*4u){
  unsigned sx=dx*4u/5u,sy=dy*4u/5u,stride=(glyph_w(g)+7u)/8u,mask=0;
  const uint8_t *p=ui_bitmap_data+glyph_offset(g)+sy*stride;
  if(p[sx/8]&(128u>>(sx%8)))mask|=1u;
  if(sx+1<glyph_w(g)&&(p[(sx+1)/8]&(128u>>((sx+1)%8))))mask|=2u;
  if(sy+1<glyph_h(g)){p+=stride;
   if(p[sx/8]&(128u>>(sx%8)))mask|=4u;
   if(sx+1<glyph_w(g)&&(p[(sx+1)/8]&(128u>>((sx+1)%8))))mask|=8u;
  }
  return scale20_alpha[(dy%5u)&3u][(dx%5u)&3u][mask];
 }
 return coverage_scalar(g,dx,dy,w,h);
}

static uint16_t swap_color(uint16_t c){return (c<<8)|(c>>8);}
static uint16_t pixel_blend(uint16_t b,uint16_t f,unsigned a,bool wire){
 if(wire)return swap_color(blend(swap_color(b),f,a));
 return blend(b,f,a);
}
static void raster(const app_view_t *v,unsigned y,uint16_t pixels[LCD_WIDTH],bool wire){
 (void)v;if(!covered_background)fill_span(pixels,LCD_WIDTH,0);
 bool fixed=menu_slide&&(y>=63u||(current_skin==0&&y<16u));
 int offset=fixed?fixed_offset:0;
 if(service_hook)service_hook();
 for(unsigned n=fixed?fixed_first:0;n<item_count;n++){
  const draw_item_t *p=&items[n];int dy=(int)y-p->y;if(dy<0||dy>=p->h)continue;
  int px=p->x+offset,left=fixed?0:p->left,right=fixed?LCD_WIDTH:p->right;
  int lo=px,hi=lo+p->w;if(lo<left)lo=left;if(hi>right)hi=right;
  if(hi<=lo)continue;
  uint16_t color=wire?swap_color(p->color):p->color;
  if(p->glyph){
   const ui_glyph_t *g=p->glyph;
   /* Native 6x8 ASCII: expand a row directly, like the existing 8x16 path.
    * Avoid invoking generic coverage and realtime hooks for each tiny glyph. */
   if(p->w==6&&p->h==8&&g->code>=32&&g->code<=126){
    if(dy<7)for(int x=lo;x<hi;x++){
     unsigned dx=x-px;
     if(dx<5&&((small_ascii[g->code-32][dx]>>dy)&1u))pixels[x]=color;
    }
    continue;
   }
   if(p->w==glyph_w(g)&&p->h==glyph_h(g)){
    const uint8_t *bits=ui_bitmap_data+glyph_offset(g)+dy*((glyph_w(g)*(unsigned)glyph_bpp(g)+7u)/8u);
    if(glyph_bpp(g)==1&&lo==px&&hi==px+p->w&&(p->w==8||p->w==16)){
     for(unsigned byte=0;byte<p->w/8u;byte++){
      uint8_t b=bits[byte];uint16_t *out=pixels+lo+byte*8u;
      if(b==255){fill_span(out,8,color);continue;}
      if(b&128)out[0]=color;
      if(b&64)out[1]=color;
      if(b&32)out[2]=color;
      if(b&16)out[3]=color;
      if(b&8)out[4]=color;
      if(b&4)out[5]=color;
      if(b&2)out[6]=color;
      if(b&1)out[7]=color;
     }
     if(service_hook)service_hook();
     continue;
    }
    for(int x=lo;x<hi;x++){
     if(service_hook&&!((x-lo)&15))service_hook();
     unsigned dx=x-px;
     if(glyph_bpp(g)==1){if(bits[dx/8u]&(128u>>(dx%8u)))pixels[x]=color;}
     else{unsigned a=(bits[dx/4u]>>(6u-2u*(dx%4u)))&3u;
      if(a==3)pixels[x]=color;else if(a)pixels[x]=pixel_blend(pixels[x],p->color,a==1?85u:170u,wire);}
    }
    continue;
   }
   for(int x=lo;x<hi;x++){if(service_hook&&!((x-lo)&7))service_hook();unsigned a=coverage(p->glyph,x-px,dy,p->w,p->h);if(a)pixels[x]=a>=256?color:pixel_blend(pixels[x],p->color,a,wire);}
  }else fill_span(pixels+lo,hi-lo,color);
 }
}
void ui_scene_line(const app_view_t *v,unsigned y,uint16_t *pixels){raster(v,y,pixels,false);}
void ui_scene_line_wire(const app_view_t *v,unsigned y,uint16_t *pixels){raster(v,y,pixels,true);}

#ifdef UI_LAYOUT_TEST
#include <assert.h>
/* Host-only layout audit: check actual lit text pixels for clipping, overlap,
 * fractional scaling and later decoration that would erase a label. */
void ui_scene_check_text(void){
 uint8_t occupied[80][160]={{0}};
 for(unsigned n=0;n<item_count;n++){
  const draw_item_t *p=&items[n];const ui_glyph_t *g=p->glyph;
  if(!g||glyph_bpp(g)!=1)continue;
  for(unsigned dy=0;dy<p->h;dy++)for(unsigned dx=0;dx<p->w;dx++){
   unsigned a=coverage(g,dx,dy,p->w,p->h);assert(a==0||a==256);if(!a)continue;
   int x=p->x+dx,y=p->y+dy;assert(x>=0&&x<160&&y>=0&&y<80);
   assert(!occupied[y][x]);occupied[y][x]=1;
   for(unsigned later=n+1;later<item_count;later++){
    const draw_item_t *q=&items[later];
    if(q->glyph&&glyph_bpp(q->glyph)==1)continue;
    int qx=x-q->x,qy=y-q->y;
    if(qx>=0&&qx<q->w&&qy>=0&&qy<q->h)
     assert(q->glyph&&!coverage(q->glyph,qx,qy,q->w,q->h));
   }
  }
 }
}
#endif

#ifdef UI_RASTER_TEST
void ui_scene_line_reference(const app_view_t *v,unsigned y,uint16_t pixels[LCD_WIDTH]){
 (void)v;for(unsigned x=0;x<LCD_WIDTH;x++)pixels[x]=0;
 for(unsigned n=0;n<item_count;n++){
  if(service_hook&&!(n&3))service_hook();
  const draw_item_t *p=&items[n];int dy=(int)y-p->y;if(dy<0||dy>=p->h)continue;
  int lo=p->x,hi=lo+p->w;if(lo<p->left)lo=p->left;if(hi>p->right)hi=p->right;
  if(p->glyph){
   for(int x=lo;x<hi;x++){if(service_hook&&!((x-lo)&7))service_hook();unsigned a=coverage_scalar(p->glyph,x-p->x,dy,p->w,p->h);if(a)pixels[x]=blend(pixels[x],p->color,a);}
  }else for(int x=lo;x<hi;x++)pixels[x]=p->color;
 }
}

#endif
