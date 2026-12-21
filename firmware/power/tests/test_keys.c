/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "key_filter.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    for(unsigned rotation=0;rotation<2;rotation++){
        assert(board_input_orient(KEY_EVENT_LEFT,rotation)==(rotation?KEY_EVENT_LEFT:KEY_EVENT_RIGHT));
        assert(board_input_orient(KEY_EVENT_RIGHT,rotation)==(rotation?KEY_EVENT_RIGHT:KEY_EVENT_LEFT));
        assert(board_input_orient(KEY_EVENT_LEFT_REPEAT,rotation)==(rotation?KEY_EVENT_LEFT_REPEAT:KEY_EVENT_RIGHT_REPEAT));
        assert(board_input_orient(KEY_EVENT_RIGHT_REPEAT,rotation)==(rotation?KEY_EVENT_RIGHT_REPEAT:KEY_EVENT_LEFT_REPEAT));
        assert(board_input_orient(KEY_EVENT_OK,rotation)==KEY_EVENT_OK);
        assert(board_input_orient(KEY_EVENT_BACK,rotation)==KEY_EVENT_BACK);
    }
    key_filter_init(0,0);
    assert(!key_filter_update(1,1));assert(!key_filter_update(0,6));assert(!key_filter_update(1,8));
    assert(!key_filter_update(1,28));assert(!key_filter_update(0,100));
    assert(key_filter_update(0,120)==KEY_EVENT_LEFT);
    key_filter_init(0,0);key_filter_update(4,1);key_filter_update(4,21);
    assert(!key_filter_update(4,470));assert(key_filter_update(4,471)==KEY_EVENT_RIGHT_REPEAT);
    assert(key_filter_update(4,581)==KEY_EVENT_RIGHT_REPEAT);
    assert(!key_filter_update(0,590));assert(!key_filter_update(0,610));
    /* Second key joins after the first debounces: no stray left/right event. */
    key_filter_init(0,0);key_filter_update(1,1);assert(!key_filter_update(1,21));
    assert(!key_filter_update(5,30));assert(!key_filter_update(5,50));
    assert(!key_filter_update(4,100));assert(!key_filter_update(4,120));
    assert(!key_filter_update(0,200));assert(key_filter_update(0,220)==KEY_EVENT_OK);
    key_filter_init(0,0);key_filter_update(5,1);key_filter_update(5,21);
    assert(!key_filter_update(5,720));assert(key_filter_update(5,721)==KEY_EVENT_BACK);
    assert(!key_filter_update(5,2000));key_filter_update(1,2001);assert(!key_filter_update(1,2021));
    key_filter_update(0,2030);assert(!key_filter_update(0,2050));
    key_filter_init(0,0xfffffff0u);key_filter_update(4,0xfffffff1u);assert(!key_filter_update(4,5));
    key_filter_update(0,10);assert(key_filter_update(0,30)==KEY_EVENT_RIGHT);
    key_filter_init(5,0);assert(!key_filter_update(5,800));key_filter_update(0,900);assert(!key_filter_update(0,920));
    puts("PASS: two-key debounce, repeat, staggered chord, long-back exclusivity, wrap and boot-held suppression");
    return 0;
}
