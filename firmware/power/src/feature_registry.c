/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "feature_registry.h"
#include "demo.h"
#include "app.h"
#include "ui_theme.h"
#include "board_config.h"
static const uint8_t menus[]={
#ifdef EL_MENU_ORDER
 EL_MENU_ORDER
#else
#if FEATURE_POWER
 APP_MENU_POWER,
#endif
#if FEATURE_SCAN
 APP_MENU_SCAN,
#endif
 APP_MENU_SETTINGS
#endif
};
uint8_t feature_menu_count(void){return sizeof(menus);}
uint8_t feature_menu_at(uint8_t n){return n<sizeof(menus)?menus[n]:APP_MENU_SETTINGS;}
uint8_t feature_menu_position(uint8_t id){for(unsigned i=0;i<sizeof(menus);i++)if(menus[i]==id)return i;return 255;}
bool feature_menu_installed(uint8_t id){return feature_menu_position(id)!=255;}
bool feature_mode_installed(uint8_t m){return m==MODE_SAFE;}
void feature_diagnostics(uint8_t *out){
 out[1]=0;out[2]=1;out[3]=sizeof(menus);put32(out+4,FEATURE_MASK);
 out[8]=UI_THEME_MASK;out[9]=ui_theme_default();out[10]=1;out[11]=BOARD_REVISION;
 for(unsigned i=0;i<sizeof(menus);i++)out[16+i]=menus[i];
}
