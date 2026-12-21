/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef UI_SCENE_H
#define UI_SCENE_H
#include "app.h"
#include "board_config.h"
void ui_scene_line(const app_view_t *view, unsigned y, uint16_t pixels[LCD_WIDTH]);
void ui_scene_line_wire(const app_view_t *view,unsigned y,uint16_t pixels[LCD_WIDTH]);
void ui_scene_prepare(const app_view_t *view);
void ui_scene_set_service(void (*service)(void));
unsigned ui_scene_item_count(void);
#endif
