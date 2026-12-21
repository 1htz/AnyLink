/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef UI_CONTENT_H
#define UI_CONTENT_H
#include "app.h"
typedef struct {
 const char *title,*subtitle,*hint;
 char label[4][40],value[4][40];
 uint8_t count,selected,editing,error,menu,menu_id,settings,power,position,total;
} ui_content_t;
void ui_content_build(const app_view_t *view,ui_content_t *content);
#endif
