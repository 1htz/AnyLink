/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef FEATURE_REGISTRY_H
#define FEATURE_REGISTRY_H
#include "core_types.h"
uint8_t feature_menu_count(void);
uint8_t feature_menu_at(uint8_t position);
uint8_t feature_menu_position(uint8_t id);
bool feature_menu_installed(uint8_t id);
bool feature_mode_installed(uint8_t mode);
void feature_diagnostics(uint8_t *out);
#endif
