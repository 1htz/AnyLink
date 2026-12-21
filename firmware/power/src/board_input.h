/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef BOARD_INPUT_H
#define BOARD_INPUT_H

#include <stdint.h>
#include "board_config.h"

typedef enum {
    KEY_EVENT_NONE = 0,
    KEY_EVENT_LEFT,
    KEY_EVENT_OK,
    KEY_EVENT_RIGHT,
    KEY_EVENT_BACK,
    KEY_EVENT_LEFT_REPEAT,
    KEY_EVENT_RIGHT_REPEAT,
    KEY_EVENT_CONFIRM_LOCAL
} key_event_t;

/* Apply only to physical keys; USB/debug events already use screen directions. */
static inline key_event_t board_input_orient(key_event_t key,uint8_t rotation){
    if((rotation!=0)^BOARD_KEYS_REVERSED){
        if(key==KEY_EVENT_LEFT)return KEY_EVENT_RIGHT;
        if(key==KEY_EVENT_RIGHT)return KEY_EVENT_LEFT;
        if(key==KEY_EVENT_LEFT_REPEAT)return KEY_EVENT_RIGHT_REPEAT;
        if(key==KEY_EVENT_RIGHT_REPEAT)return KEY_EVENT_LEFT_REPEAT;
    }
    return key;
}
void board_input_init(void);
key_event_t board_input_poll(uint32_t now_ms);
uint8_t board_input_raw(void);

#endif
