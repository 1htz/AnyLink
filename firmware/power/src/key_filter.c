/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "key_filter.h"
#include <stdbool.h>
static uint8_t raw_state,stable,single;
static uint32_t changed,repeat,chord_started;
static bool suppressed,chord,long_sent,repeated;
static bool confirm_page,confirm_hold;
void key_charge_prompt(uint8_t enabled){
    confirm_page=enabled;
    if(!enabled)confirm_hold=false;
}
void key_filter_init(uint8_t raw,uint32_t ms){
    confirm_page=confirm_hold=false;
    raw_state=stable=raw&5u;single=0;changed=ms;
    suppressed=stable!=0;chord=long_sent=repeated=false;
}
key_event_t key_filter_update(uint8_t raw,uint32_t ms){
    raw&=5u;
    if(raw!=raw_state){raw_state=raw;changed=ms;}
    if(raw_state!=stable&&(uint32_t)(ms-changed)>=20u){
        uint8_t previous=stable;stable=raw_state;
        if(suppressed){if(!stable)suppressed=false;return KEY_EVENT_NONE;}
        if(stable==5u&&!chord){chord=true;confirm_hold=confirm_page;chord_started=ms;single=0;long_sent=false;}
        else if(chord){
            /* Latch the chord until BOTH keys release, without a trailing click. */
            if(!stable){chord=false;single=0;return long_sent?KEY_EVENT_NONE:KEY_EVENT_OK;}
        }else if(!previous&&stable){single=stable;repeat=ms+450u;repeated=false;}
        else if(!stable){
            uint8_t released=single;single=0;
            if(released&&!repeated)return released==1u?KEY_EVENT_LEFT:KEY_EVENT_RIGHT;
        }else if(stable!=single){single=stable;repeat=ms+450u;repeated=false;}
    }
    if(suppressed)return KEY_EVENT_NONE;
    if(chord){
        if(confirm_hold&&!long_sent){
            if(raw_state!=5u){
                if(ms-chord_started>=700u){long_sent=true;return KEY_EVENT_BACK;}
                confirm_hold=false;
            }else if(ms-chord_started>=3000u){long_sent=true;return KEY_EVENT_CONFIRM_LOCAL;}
            return KEY_EVENT_NONE;
        }
        if(stable==5u&&raw_state==5u&&!long_sent&&(uint32_t)(ms-chord_started)>=700u){
            long_sent=true;return KEY_EVENT_BACK;
        }
    }else if(single&&stable==single&&raw_state==single&&(int32_t)(ms-repeat)>=0){
        repeat=ms+110u;repeated=true;
        return single==1u?KEY_EVENT_LEFT_REPEAT:KEY_EVENT_RIGHT_REPEAT;
    }
    return KEY_EVENT_NONE;
}
