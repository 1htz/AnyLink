/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "demo.h"
#include "ui.h"
#include "app.h"
#include "ui_scene.h"
#include "scheduler.h"
#include "debug_mailbox.h"
#include "board_runtime.h"
#include "update_service.h"
int main(void) {
    board_runtime_init();
    protocols_stop();
    ui_init();
    ui_scene_set_service(app_service_realtime);
    app_init();
    usb_init();
    while(1) {
        if(usb_reset_pending) { usb_reset_pending=false; app_usb_reset(); }
        protocols_poll();
        usb_poll();
        app_poll();
        update_poll();
        debug_mailbox_poll();
        ui_poll();
        board_watchdog_feed();
    }
}
