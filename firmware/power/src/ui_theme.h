/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef UI_THEME_H
#define UI_THEME_H
#include <stdint.h>
#include <stdbool.h>
#include "theme_config.h"
/* Stable IDs, independent of the subset packaged in a firmware. */
enum { UI_LONESTAR, UI_VOLCANO, UI_DOSSOLES, UI_IDEAL_CITY, UI_EVA01, UI_EVA02, UI_THEME_COUNT };

typedef struct {
    uint16_t paper,white,ink,muted,accent,secondary,line,error;
    const char *name;
} ui_theme_t;
bool ui_theme_available(uint8_t id);
uint8_t ui_theme_default(void);
uint8_t ui_theme_next(uint8_t id,int direction);
const ui_theme_t *ui_theme_get(uint8_t id);
#endif
