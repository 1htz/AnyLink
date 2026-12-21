/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef DEBUG_MAILBOX_H
#define DEBUG_MAILBOX_H
#include <stdint.h>
typedef struct { uint32_t sequence,done,event;uint8_t snapshot[64]; } debug_mailbox_t;
extern volatile debug_mailbox_t g_debug_mailbox;
void debug_mailbox_poll(void);
extern volatile uint32_t g_debug_io_test,g_debug_io_result[8];
extern volatile uint32_t g_debug_ui_benchmark,g_debug_ui_result[5];
extern volatile uint32_t g_debug_dshot_test,g_debug_dshot_result[24];
extern volatile uint8_t g_debug_dshot_status[64];
#endif
