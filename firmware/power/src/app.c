/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "core_types.h"
#include "feature_config.h"
#include "app.h"
#include "app_config.h"
#include "board_input.h"
#include "key_filter.h"
#include "board_config.h"
#include "feature_config.h"
#include "protocol_api.h"
#include "usb_transport.h"
#include "system_port.h"
#include "binary_codec.h"
#include "extended.h"
#include "usbpd_sink.h"
#include "power_service.h"
#include "ui.h"
#include "ui_content.h"
#include "usb_identity.h"
#include "iic_monitor.h"
#include "dshot_rx.h"
#include "measurement.h"
#include "measurement_port.h"
#include "calibration_store.h"
#include "settings_store.h"
#include "ui_theme.h"
#include "feature_registry.h"
#include "programmer.h"
#include <string.h>

#define SLIDE_DURATION_MS 240u
static app_view_t state;
/* Zero follows the live UI. Values 1..APP_MENU_COUNT select a display-only
 * view. The selected card never owns PC18/19 or changes protocol state. */
static uint8_t browse_menu_plus_one;
static const uint8_t menu_screen[APP_MENU_COUNT]={
    APP_SCREEN_DAP, APP_SCREEN_SERIAL, APP_SCREEN_SUPPLY, APP_SCREEN_SCAN,
    APP_SCREEN_IIC, APP_SCREEN_DSHOT, APP_SCREEN_RESERVED, APP_SCREEN_SETTINGS,
    APP_SCREEN_PROGRAMMER, APP_SCREEN_RESERVED, APP_SCREEN_SERVO, APP_SCREEN_WS2812
};
static uint8_t display_menu(void){return browse_menu_plus_one ? browse_menu_plus_one-1u : state.menu_index;}
static uint32_t browse_started;
static int8_t browse_direction;
static uint8_t browse_from_menu, browse_from_screen;
static uint8_t slide_offset(uint32_t elapsed){
    uint32_t t=elapsed*256u/SLIDE_DURATION_MS;
    return (uint8_t)(((t*t*(768u-2u*t))>>16)*LCD_WIDTH/256u);
}
static void browse(uint8_t id,int direction){
    uint8_t next=(id==state.menu_index && state.screen!=APP_SCREEN_MENU) ? 0u : id+1u;
    if(next==browse_menu_plus_one)return;
    browse_from_menu=display_menu();
    browse_from_screen=browse_menu_plus_one?menu_screen[browse_from_menu]:state.screen;
    if(!direction){
        unsigned n=feature_menu_count();
        unsigned forward=(feature_menu_position(id)+n-feature_menu_position(browse_from_menu))%n;
        direction=2*forward<=n?1:-1;
    }
    browse_started=milliseconds;browse_direction=(int8_t)direction;
    browse_menu_plus_one=next;++state.revision;
}
static uint32_t slide_started,scan_started,scan_generation;
static uint8_t event_queue[8],event_head,event_tail;
#if FEATURE_CALIBRATION
static calibration_t calibration_before,calibration_work;
#if EL_CHARGE_GUARD
/* Four unloaded captures, verify the ratio fitted at the highest point. */
static uint32_t match_bus[4],match_bat[4],match_ratio;
static bool match_channel(unsigned i,const uint32_t *q){
    if(i>=4||q[0]<25600||q[1]<25600)return false;
    match_bus[i]=q[0];match_bat[i]=q[1];
    if(i<3)return true;
    match_ratio=(((uint64_t)q[1]<<20)+q[0]/2)/q[0];
    if(match_ratio<1000000u||match_ratio>1100000u)return false;
    for(i=0;i<4;i++){
        int diff=(int)(((uint64_t)match_bus[i]*match_ratio+524288)>>20)-(int)match_bat[i];
        if(diff< -256||diff>256)return false;
    }
    return true;
}
#endif
#endif
static uint8_t setting_before;
static void display_apply(const display_settings_t *v,bool save){
    state.rotation=v->rotation;state.brightness=v->brightness;state.theme=v->theme;
    if(save)settings_store_request_display(v,milliseconds);
    ++state.revision;
}
static void display_save(void){
    display_settings_t v={state.rotation,state.brightness,state.theme,0};display_apply(&v,true);
}
static void settings_cancel(void){
    if(!state.settings_editing)return;
    if(state.settings_field==0)state.rotation=setting_before;
    else if(state.settings_field==1)state.brightness=setting_before;
    else if(state.settings_field==5)state.theme=setting_before;
    state.settings_editing=0;++state.revision;
}
#if FEATURE_CALIBRATION
static bool calibration_request_voltage(uint16_t mv){
    bool pps=power_available(true,mv,1000);
    if(!pps&&!power_available(false,mv,1000))return false;
    if(!power_request(pps,mv,1000))return false;
    state.calibration_request=mv;state.calibration_reference=mv;return true;
}
static void calibration_next(void){
    static const uint16_t volts[]={5000,10000,15000,20000};
    state.calibration_result=0;
#if defined(EL_TRIAL_3S) && defined(CH32X035)
    if(!measurement_port_sane()){state.calibration_result=4;power_stop();return;}
#endif
    if(state.calibration_kind){
        state.calibration_stage=1;
        if(!state.calibration_point){
            state.calibration_request=3000;
            if(!power_request(false,5000,state.calibration_request))state.calibration_result=1;
        }
        state.calibration_reference=measurement_get()->current_ma;
    }else{
        uint16_t mv=volts[state.calibration_point];
        if(state.calibration_point&&mv<=state.calibration_request)mv=state.calibration_request+1000u;
        if(!power_available(true,mv,1000)&&!power_available(false,mv,1000))mv=power_voltage_step_size(false,mv+1,-1,20);
        state.calibration_stage=1;state.calibration_request=mv;state.calibration_reference=mv;
        if(!calibration_request_voltage(mv))state.calibration_result=1;
    }
}
static void calibration_exit(bool save){
    measurement_capture_cancel();
    power_stop();
#if EL_CHARGE_GUARD
    if(save&&!state.calibration_kind)settings_request_bus_ratio(match_ratio,milliseconds);
#endif
    if(save){measurement_set_calibration(&calibration_work);calibration_store_request(&calibration_work);}
    else measurement_set_calibration(&calibration_before);
    state.screen=APP_SCREEN_SETTINGS;state.power_running=0;state.calibration_stage=0;state.settings_editing=0;
}
#else
static void calibration_exit(bool save){(void)save;}
#endif
static void animate_from(const app_view_t *from,int direction) {
    state.from_screen=from->screen;state.from_menu=from->menu_index;
    state.from_power_field=from->power_field;state.from_power_protocol=from->power_protocol;
    state.slide_direction=(int8_t)direction;state.slide_pixels=0;slide_started=milliseconds;
    ++state.revision;
}
static void return_to_menu(void) {
#if FEATURE_POWER
    charge_stop();
#endif
    settings_cancel();
    if(state.screen==APP_SCREEN_CALIBRATION)calibration_exit(false);
    app_view_t before=state;
    (void)mode_set(MODE_SAFE);power_stop();
    state.screen=APP_SCREEN_MENU;state.power_running=0;state.scan_running=0;state.mode_result=ERR_OK;
    animate_from(&before,-1);
}
#if FEATURE_POWER && FEATURE_DIAGNOSTICS
void app_charge_bench_view(void){
    return_to_menu();state.menu_index=APP_MENU_POWER;state.screen=APP_SCREEN_BATTERY;
    state.charge_field=2;state.slide_direction=0;++state.revision;
}
#endif
static void enter_feature(void) {
#if FEATURE_POWER
    charge_stop();
#endif
    app_view_t before=state;state.mode_result=ERR_OK;
    state.power_running=0;state.scan_running=0;state.scan_done=0;
    switch(state.menu_index) {
#if FEATURE_POWER
    case APP_MENU_POWER:protocols_stop();power_prepare();state.screen=APP_SCREEN_POWER;state.power_field=0;break;
#endif
#if FEATURE_SCAN
    case APP_MENU_SCAN:protocols_stop();state.screen=APP_SCREEN_SCAN;break;
#endif
    case APP_MENU_SETTINGS:protocols_stop();state.screen=APP_SCREEN_SETTINGS;state.settings_field=0;state.settings_editing=0;break;
    default:
        protocols_stop();state.screen=APP_SCREEN_RESERVED;break;
    }
#if FEATURE_POWER
#ifdef EL_TRIAL_3S
    /* No general-purpose voltage-output path on this battery test board. */
    if(state.menu_index==APP_MENU_POWER){power_stop();power_prepare();state.screen=APP_SCREEN_BATTERY;state.charge_field=0;}
#else
    if(state.menu_index==APP_MENU_POWER){power_stop();state.screen=APP_SCREEN_SUPPLY;}
#endif
#endif
    animate_from(&before,1);
}
static void move_menu(int direction) {
    app_view_t before=state;
    state.menu_index=feature_menu_at((feature_menu_position(state.menu_index)+feature_menu_count()+direction)%feature_menu_count());
    animate_from(&before,direction);
}
static void power_key(key_event_t key) {
    bool fast=key==KEY_EVENT_LEFT_REPEAT||key==KEY_EVENT_RIGHT_REPEAT;
    if(key==KEY_EVENT_LEFT_REPEAT)key=KEY_EVENT_LEFT;
    if(key==KEY_EVENT_RIGHT_REPEAT)key=KEY_EVENT_RIGHT;
    if(key==KEY_EVENT_LEFT||key==KEY_EVENT_RIGHT){
        uint16_t mv=power_voltage_step_size(state.power_protocol,state.requested_mv,key==KEY_EVENT_LEFT?-1:1,fast?100u:20u);
        uint16_t ma=power_current_limit(state.power_protocol,mv);
        if(ma>state.requested_ma)ma=state.requested_ma;
        if(ma<50u)return;
        if(mv!=state.requested_mv&&(!state.power_running||power_request(state.power_protocol,mv,ma))){
            state.requested_mv=mv;state.requested_ma=ma;state.mode_result=ERR_OK;
        }
    }else if(key==KEY_EVENT_OK){
        if(state.power_running){power_stop();power_prepare();state.power_running=0;state.power_field=1;}
        else if(state.power_field==1)state.power_field=3;
        else{
            state.power_running=power_request(state.power_protocol,state.requested_mv,state.requested_ma);
            state.mode_result=state.power_running?ERR_OK:ERR_ARGUMENT;
        }
    }
}
static void handle(key_event_t key) {
    if(browse_menu_plus_one){
        int dir=(key==KEY_EVENT_RIGHT || key==KEY_EVENT_RIGHT_REPEAT) ? 1 : -1;
        if(key==KEY_EVENT_LEFT || key==KEY_EVENT_RIGHT || key==KEY_EVENT_LEFT_REPEAT || key==KEY_EVENT_RIGHT_REPEAT){
            unsigned n=feature_menu_count();
            browse(feature_menu_at((feature_menu_position(display_menu())+n+dir)%n),dir);
        }else{
            /* First OK/BACK restores the real controls without operating them. */
            browse_direction=0;browse_menu_plus_one=0;++state.revision;
        }
        return;
    }
    bool fast=key==KEY_EVENT_LEFT_REPEAT||key==KEY_EVENT_RIGHT_REPEAT;(void)fast;
    if(state.screen!=APP_SCREEN_POWER){
        if(key==KEY_EVENT_LEFT_REPEAT)key=KEY_EVENT_LEFT;
        if(key==KEY_EVENT_RIGHT_REPEAT)key=KEY_EVENT_RIGHT;
    }
    if(key==KEY_EVENT_BACK) {
        if(state.screen==APP_SCREEN_CALIBRATION)calibration_exit(false);
        else if(state.screen==APP_SCREEN_SETTINGS&&state.settings_editing){
            settings_cancel();
        }
#if FEATURE_POWER
        else if(state.screen==APP_SCREEN_POWER||state.screen==APP_SCREEN_BATTERY){
            app_view_t before=state;
            charge_stop();power_stop();state.power_running=0;
            state.power_field=state.screen==APP_SCREEN_BATTERY;
#ifdef EL_TRIAL_3S
            state.screen=APP_SCREEN_MENU;
#else
            state.screen=APP_SCREEN_SUPPLY;
#endif
            animate_from(&before,-1);
        }
#endif
        else return_to_menu();
        return;
    }
    if(state.slide_direction)return;
#if FEATURE_POWER
    if(state.screen==APP_SCREEN_SUPPLY){
        if(key==KEY_EVENT_LEFT||key==KEY_EVENT_RIGHT)state.power_field^=1u;
        else if(key==KEY_EVENT_OK){
            app_view_t before=state;
            charge_stop();power_stop();power_prepare();
            state.screen=state.power_field?APP_SCREEN_BATTERY:APP_SCREEN_POWER;
            state.power_field=1;state.charge_field=0;state.mode_result=ERR_OK;
            if(state.screen==APP_SCREEN_POWER){
                state.power_protocol=power_available(true,5000,1000);
                state.requested_mv=5000;state.requested_ma=1000;
            }
            animate_from(&before,1);
        }
        ++state.revision;return;
    }
#endif
#if FEATURE_POWER
    if(state.screen==APP_SCREEN_BATTERY){
        const charge_status_t *s=charge_get();
#if EL_CHARGE_GUARD
        if(s->running){
            if(key==KEY_EVENT_OK){charge_stop();state.charge_field=0;}
        }else if(key==KEY_EVENT_CONFIRM_LOCAL&&state.charge_field==3&&!s->error){
            state.mode_result=charge_start_local(milliseconds);
        }else if(key==KEY_EVENT_OK){
            if(state.charge_field==2&&!s->error&&charge_preflight(milliseconds)!=CHARGE_OK)return;
            if(state.charge_field<3&&!s->error)++state.charge_field;
            else {charge_stop();power_prepare();state.charge_field=0;}
        }else if(key==KEY_EVENT_LEFT||key==KEY_EVENT_RIGHT){
            int d=key==KEY_EVENT_LEFT?-1:1;
            if(state.charge_field==0){
                (void)charge_set_current(s->config.limit_ma+d*50,milliseconds);
            }else if(state.charge_field==1){
                int mv=s->config.cutoff_mv+d*(fast?100:20);
#ifndef EL_TRIAL_3S
                if(mv>s->config.cells*4100)mv=(s->config.cells+1)*3600;
                else if(mv<s->config.cells*3600)mv=(s->config.cells-1)*4100;
#endif
                (void)charge_set_cutoff(mv);
            }else{charge_stop();power_prepare();state.charge_field=0;}
        }
#else
        if(s->running){
            if(key==KEY_EVENT_OK)charge_stop();
        }else if(key==KEY_EVENT_OK){
            if(state.charge_field<2)++state.charge_field;
            else {charge_allow_startup_probe(true);state.mode_result=charge_start(milliseconds);}
        }else if(key==KEY_EVENT_LEFT||key==KEY_EVENT_RIGHT){
            int d=key==KEY_EVENT_LEFT?-1:1;
            if(state.charge_field==0){
                int ma=(int)s->config.limit_ma+d*(fast?100:50);
                (void)charge_set_current(ma<(int)CHARGE_MIN_MA?(int)CHARGE_MIN_MA:ma>(int)BOARD_PD_MAX_MA?(int)BOARD_PD_MAX_MA:ma,milliseconds);
            }else if(state.charge_field==1){
                int mv=(int)s->config.cutoff_mv+d*(fast?100:20);
                if(mv>8400&&mv<9020)mv=d>0?9020:8400;
                (void)charge_set_cutoff(mv<6020?6020:mv>16800?16800:mv);
            }else state.charge_field=0;
        }
#endif
        ++state.revision;return;
    }
#endif
    if(state.screen==APP_SCREEN_MENU){
        if(key==KEY_EVENT_LEFT)move_menu(-1);
        else if(key==KEY_EVENT_RIGHT)move_menu(1);
        else if(key==KEY_EVENT_OK)enter_feature();
    }
    else if(FEATURE_POWER&&state.screen==APP_SCREEN_POWER)power_key(key);
    else if(FEATURE_SCAN&&state.screen==APP_SCREEN_SCAN&&key==KEY_EVENT_OK&&!state.scan_running){
        state.scan_running=1;state.scan_done=0;state.scan_has_pd=state.scan_has_pps=state.scan_count=0;
        scan_generation=usbpd_sink_capabilities_generation();scan_started=milliseconds;
        power_prepare();usbpd_sink_refresh_capabilities();
    }
#if FEATURE_CALIBRATION
    else if(state.screen==APP_SCREEN_CALIBRATION){
        if(key==KEY_EVENT_OK){
            if(!state.calibration_stage)calibration_next();
            else if(state.calibration_stage==1){
                if(power_output_active()&&power_request_settled()){
                    if(state.calibration_kind)state.calibration_reference=measurement_get()->current_ma;
                    state.calibration_stage=2;state.calibration_result=0;
                }
                else state.calibration_result=1;
            }else if(state.calibration_stage==2){
                if(power_output_active()&&power_request_settled()&&measurement_capture_start()){
                    state.calibration_stage=3;state.calibration_result=0;
                }else state.calibration_result=1;
            }
        }else if(key==KEY_EVENT_LEFT||key==KEY_EVENT_RIGHT){
            int d=key==KEY_EVENT_LEFT?-1:1;
            if(state.calibration_stage==1){
                if(state.calibration_kind){
                    uint16_t ma=power_current_step(false,5000,state.calibration_request,d,fast);
                    if(ma!=state.calibration_request){
                        state.calibration_result=!power_request(false,5000,ma);
                        if(!state.calibration_result)state.calibration_request=ma;
                    }
                }else{
                    bool pps=power_available(true,state.calibration_request,1000);
                    uint16_t mv=power_voltage_step_size(pps,state.calibration_request,d,fast?1000:100);
                    state.calibration_result=!calibration_request_voltage(mv);
                }
            }else if(state.calibration_stage==2){
                int value=state.calibration_reference+d*(fast?10:1);
                int lo=state.calibration_kind?0:4000,hi=state.calibration_kind?3000:21000;
                state.calibration_reference=value<lo?lo:value>hi?hi:value;
            }
        }
    }
#endif
    else if(state.screen==APP_SCREEN_SETTINGS){
        if(key==KEY_EVENT_OK){
            if(state.settings_editing){
                if(state.settings_field==6){display_settings_t defaults=display_settings_default();display_apply(&defaults,true);}
                else display_save();
                state.settings_editing=0;
            }
            else if(state.settings_field<2||state.settings_field>=5){
                setting_before=state.settings_field==0?state.rotation:state.settings_field==1?state.brightness:state.theme;state.settings_editing=1;
            }
#if FEATURE_CALIBRATION
            else{
                calibration_before=*measurement_calibration();state.calibration_kind=state.settings_field-2u;
                state.calibration_stage=state.calibration_result=state.calibration_point=0;state.screen=APP_SCREEN_CALIBRATION;
                calibration_work=calibration_before;calibration_work.points_valid&=~(state.calibration_kind?2u:1u);
                power_stop();power_prepare();
            }
#endif
        }else if(key==KEY_EVENT_LEFT||key==KEY_EVENT_RIGHT){
            if(!state.settings_editing){
                state.settings_field=(state.settings_field+(key==KEY_EVENT_LEFT?6u:1u))%7u;
#if FEATURE_CALIBRATION
                if(state.settings_field==4)state.settings_field=key==KEY_EVENT_LEFT?3:5;
#else
                if(state.settings_field>=2&&state.settings_field<=4)state.settings_field=key==KEY_EVENT_LEFT?1:5;
#endif
            }
            else if(state.settings_field==0)state.rotation=key==KEY_EVENT_RIGHT;
            else if(state.settings_field==5)state.theme=ui_theme_next(state.theme,key==KEY_EVENT_LEFT?-1:1);
            else if(state.settings_field==6){}
            else if(key==KEY_EVENT_LEFT&&state.brightness>10)state.brightness-=10;
            else if(key==KEY_EVENT_RIGHT&&state.brightness<100)state.brightness+=10;
        }
    }
    ++state.revision;
}
void app_event(uint8_t event){
    if(event<KEY_EVENT_LEFT||event>KEY_EVENT_RIGHT_REPEAT)return;
    uint8_t next=(event_head+1u)&7u;if(next!=event_tail){event_queue[event_head]=event;event_head=next;}
}
void app_init(void) {
    browse_direction=0;browse_menu_plus_one=0;
    memset(&state,0,sizeof(state));state.requested_mv=5000;state.requested_ma=1000;state.menu_index=feature_menu_at(0);
    state.iic_mode=!FEATURE_IIC;
    settings_store_init();display_apply(settings_store_display(),false);
    event_head=event_tail=0;
    board_input_init();measurement_init();power_service_init();
#if FEATURE_POWER
    charge_init();
#endif
}
void app_poll(void) {
    uint32_t now=milliseconds;measurement_poll(now);power_service_poll(now);
#if FEATURE_POWER
    charge_poll(now);
#endif
    const usbpd_sink_status_t *safe_pd=usbpd_sink_get_status();
    /* Flash ROM calls stall CPU service. Do not write during a protocol mode,
     * preview, animation, scan, PPS or negotiation. Retain the existing
     * calibration save window at a settled fixed 5V contract with output off.
     * A PC without PD is allowed after capability discovery has ended. */
    calibration_store_poll(demo_mode==MODE_SAFE&&!dshot_active&&!power_output_active()&&
#if FEATURE_POWER
        !charge_get()->running&&
#endif
        !state.power_running&&!state.scan_running&&!state.settings_editing&&!state.slide_direction&&
        state.screen!=APP_SCREEN_CALIBRATION&&(!safe_pd->connected||
        (safe_pd->state==USBPD_READY&&safe_pd->contract_mv==5000u&&!safe_pd->is_pps)||
        (safe_pd->state==USBPD_NO_CAPABILITIES&&!safe_pd->ready&&!safe_pd->source_pdo_count)));
#if FEATURE_CALIBRATION
    if(state.screen==APP_SCREEN_CALIBRATION&&state.calibration_stage==3){
        uint32_t q[4];uint8_t result=measurement_capture_result(q);
        if(!power_output_active()){
            measurement_capture_cancel();power_stop();state.calibration_stage=2;state.calibration_result=1;
        }else if(result){
            measurement_capture_cancel();
            bool spacing=true;
            if(state.calibration_kind)for(unsigned i=0;i<state.calibration_point;i++){
                int32_t gap=(int32_t)state.calibration_reference-calibration_work.current_reference[i];
                if(gap>=-1000&&gap<=1000)spacing=false;
            }
#if EL_CHARGE_GUARD
            if(result==1&&!state.calibration_kind&&!match_channel(state.calibration_point,q)){
                state.calibration_result=3;state.calibration_stage=2;
            }else
#endif
            if(spacing&&result==1&&measurement_calibration_point(&calibration_work,state.calibration_kind!=0,state.calibration_point,q,state.calibration_reference)){
                if(++state.calibration_point==(state.calibration_kind?3:4))calibration_exit(true);
                else calibration_next();
            }else{state.calibration_stage=2;state.calibration_result=spacing?1:2;}
        }
    }
#endif
    if(state.slide_direction){
        uint32_t elapsed=now-slide_started;
        if(elapsed>=SLIDE_DURATION_MS){state.slide_direction=0;state.slide_pixels=0;}
        else {
            /* Smoothstep, fixed point. Zero velocity at each end. */
            state.slide_pixels=slide_offset(elapsed);
        }
    }
    const usbpd_sink_status_t *pd=usbpd_sink_get_status();
    if(FEATURE_SCAN&&state.scan_running) {
        bool fresh=usbpd_sink_capabilities_generation()!=scan_generation;
        if((fresh&&now-scan_started>=300u)||now-scan_started>=4000u){
            state.scan_running=0;state.scan_done=1;
            bool usable=fresh||(pd->connected&&pd->ready&&!pd->fallback_5v);
            state.scan_count=usable?pd->source_pdo_count:0;state.scan_has_pd=state.scan_count!=0;
            state.scan_revision=pd->revision;state.scan_has_pps=0;
            for(uint8_t i=1;i<=state.scan_count;i++)if((usbpd_sink_get_source_pdo(i)&0xf0000000u)==0xc0000000u)state.scan_has_pps=1;
            power_stop();
        }
    }
#if EL_CHARGE_GUARD && FEATURE_POWER
    key_charge_prompt(state.screen==APP_SCREEN_BATTERY&&state.charge_field==3&&
        !browse_menu_plus_one&&!charge_get()->running&&!charge_get()->error&&
        charge_preflight(now)==CHARGE_OK);
#endif
    key_event_t key=board_input_poll(now);
    if(key)handle(board_input_orient(key,state.rotation));
    if(event_head!=event_tail){
        key=(key_event_t)event_queue[event_tail];event_tail=(event_tail+1u)&7u;
#if EL_CHARGE_GUARD && FEATURE_POWER
        /* Remote keys cannot commit calibration or energise a port. */
        if((state.screen==APP_SCREEN_BATTERY||state.screen==APP_SCREEN_CALIBRATION||
            state.screen==APP_SCREEN_POWER)&&key!=KEY_EVENT_BACK)return;
#endif
        handle(key);
    }
}
void app_get_view(app_view_t *view) {
    const usbpd_sink_status_t *pd=usbpd_sink_get_status();
    state.usb_ready=usb_configured&&!usb_suspended;state.cdc_open=usb_cdc_dtr&&state.usb_ready;
    state.baud=get32(line_coding);state.iic_rate_khz=iic_khz;state.active_mode=demo_mode;state.swd_hz=swd_requested_hz;
    state.pd_connected=pd->connected;state.pd_ready=pd->ready;state.pd_pps=pd->is_pps;
    state.pd_revision=pd->revision;state.pd_pdo_count=pd->source_pdo_count;state.fallback_5v=pd->fallback_5v;
    state.contract_mv=pd->contract_mv;state.contract_ma=pd->contract_ma;
    state.output_enabled=power_output_active();
    const programmer_status_t *pg=programmer_get();state.programmer_state=pg->state;state.programmer_error=pg->error;state.programmer_bytes=pg->completed;state.programmer_id=pg->chip_id;state.programmer_wire=wch_get_wire();
    const measurement_t *m=measurement_get();
    bool show_measurement=state.screen==APP_SCREEN_CALIBRATION||(state.screen==APP_SCREEN_POWER&&state.power_running);
    state.measured_mv=show_measurement?m->output_mv:0;state.measured_ma=show_measurement?m->current_ma:0;
    state.voltage_valid=show_measurement&&m->voltage_valid;state.current_valid=show_measurement&&m->current_valid;
    if(state.screen==APP_SCREEN_CALIBRATION&&state.calibration_kind&&state.calibration_stage==1)state.calibration_reference=m->current_ma;
    state.calibration_adc=state.calibration_kind?m->raw_current:m->raw_vbat;
    state.save_status=calibration_store_status();
#if FEATURE_POWER
    memset(&state.charge,0,sizeof(state.charge));
    if(state.screen==APP_SCREEN_BATTERY){state.charge=*charge_get();state.charge.sample_sequence=0;
#if EL_CHARGE_GUARD
        if(!state.charge.running&&!state.charge.error){
            uint8_t why=charge_preflight(milliseconds);
            if(state.charge_field>=2||why==CHARGE_CAL||why==CHARGE_MATCH||why==CHARGE_SOURCE||why==CHARGE_SENSOR)state.charge.error=why;
        }
#endif
    }
#endif
    state.power_available=power_available(state.power_protocol,state.requested_mv,state.requested_ma);
    state.request_settled=power_request_settled();*view=state;
    view->iic_events=iic_monitor_events;view->iic_overruns=iic_monitor_overruns;
    view->dshot_rate_kbps=dshot_rate;view->dshot_current=state.dshot_tx?dshot_value:dshot_rx_value;
    view->dshot_sending=dshot_active;view->dshot_tbit=dshot_rx_telemetry;
    view->dshot_signal=dshot_rx_frames&&(uint32_t)(milliseconds-dshot_rx_last_ms)<500u;
    view->dshot_count=state.dshot_tx?dshot_frames:dshot_rx_frames;
    view->dshot_errors=dshot_rx_crc_errors+dshot_rx_timing_errors+dshot_rx_overruns;
}
void app_get_display_view(app_view_t *v){
    app_get_view(v);
    if(browse_menu_plus_one){
        v->menu_index=display_menu();v->screen=(app_screen_t)menu_screen[v->menu_index];
        v->slide_direction=0;v->slide_pixels=0;
    }
    if(browse_direction){
        uint32_t elapsed=milliseconds-browse_started;
        if(elapsed<SLIDE_DURATION_MS){
            v->from_menu=browse_from_menu;v->from_screen=browse_from_screen;
            v->from_power_field=v->power_field;v->from_power_protocol=v->power_protocol;
            v->slide_direction=browse_direction;v->slide_pixels=slide_offset(elapsed);
        }else browse_direction=0;
    }
}
/* Vendor 0x3c, ABI 1: snapshot / select installed menu / follow live UI. */
void app_web_navigation(const uint8_t *in,unsigned length,uint8_t *out){
    out[1]=ERR_ARGUMENT;
    if(length<3 || in[2]>2)return;
    if(in[2]==1){
        if(length<4 || in[3]>=APP_MENU_COUNT || !feature_menu_installed(in[3]))return;
#if EL_CHARGE_GUARD && FEATURE_POWER
        if(state.screen==APP_SCREEN_BATTERY){out[1]=ERR_BUSY;return;}
#endif
        if(state.screen==APP_SCREEN_CALIBRATION || state.settings_editing){out[1]=ERR_BUSY;return;}
        browse(in[3],length>4 && in[4]==1 ? 1 : length>4 && in[4]==2 ? -1 : 0);
    }else if(in[2]==2 && browse_menu_plus_one){browse_direction=0;browse_menu_plus_one=0;++state.revision;}
    out[1]=ERR_OK;out[2]=1;out[3]=display_menu();
    out[4]=browse_menu_plus_one?menu_screen[out[3]]:(uint8_t)state.screen;
    out[5]=state.theme;out[6]=demo_mode;out[7]=!!browse_menu_plus_one;
    out[8]=state.menu_index;out[9]=(uint8_t)state.screen;out[10]=0;
    out[11]=state.settings_field;put32(out+12,state.revision);
    out[16]=EL_USB_DEVICE_INDEX;
}
/* Return the exact device-renderer string. Index: title, subtitle, hint,
 * then four label/value pairs. Host checks view identity before accepting. */
void app_web_text(const uint8_t *in,unsigned length,uint8_t *out){
#ifdef DEMO_UI
    out[1]=ERR_ARGUMENT;
    if(length<3 || in[2]>10)return;
    app_view_t v;ui_content_t c;app_get_display_view(&v);ui_content_build(&v,&c);
    const uint8_t index=in[2];
    const char *text=index==0?c.title:index==1?c.subtitle:index==2?c.hint:
        (index&1)?c.label[(index-3)/2]:c.value[(index-3)/2];
    unsigned len=text?strlen(text):0;
    if(len>52){len=52;while(len && ((uint8_t)text[len]&0xc0)==0x80)--len;}
    out[1]=ERR_OK;out[2]=1;out[3]=v.menu_index;out[4]=v.screen;out[5]=v.theme;
    out[6]=c.count;out[7]=len;put32(out+8,v.revision);if(len)memcpy(out+12,text,len);
#else
    (void)in;(void)length;out[1]=ERR_UNSUPPORTED;
#endif
}
uint8_t app_external_mode(uint8_t mode) {
    if(mode>MODE_LAST_SUPPORTED||mode==MODE_REMOVED_CUSTOM||mode==MODE_RESERVED_10)return ERR_ARGUMENT;
    if(!feature_mode_installed(mode))return ERR_UNSUPPORTED;
    browse_direction=0;browse_menu_plus_one=0;
    return_to_menu();
    return ERR_OK;
}
void app_usb_reset(void) {
    browse_direction=0;browse_menu_plus_one=0;
    (void)mode_set(MODE_SAFE);
#if EL_CHARGE_GUARD && FEATURE_POWER
    if(charge_get()->running){charge_stop();state.charge_field=0;}
#endif
    ++state.revision;
}
uint8_t app_dap_connect(void) {return 0;}
void app_diagnostics(uint8_t *out) {
    app_view_t v;app_get_view(&v);const usbpd_sink_status_t *pd=usbpd_sink_get_status();
    out[1]=0;out[2]=2;out[3]=v.screen;out[4]=v.menu_index;out[5]=v.active_mode;
    out[6]=v.power_field;out[7]=v.power_protocol;out[8]=v.power_running;out[9]=v.usb_ready;
    out[10]=v.cdc_open;out[11]=v.scan_running;out[12]=v.scan_done;out[13]=v.scan_has_pd;out[14]=v.scan_has_pps;
    out[15]=board_input_raw();put32(out+16,v.baud);put16(out+20,v.iic_rate_khz);
    put16(out+22,v.requested_mv);put16(out+24,v.requested_ma);put16(out+26,v.contract_mv);put16(out+28,v.contract_ma);
    out[30]=pd->state;out[31]=pd->source_pdo_count;out[32]=pd->ready;out[33]=pd->fallback_5v;out[34]=pd->cc;
    out[35]=v.slide_direction!=0;put32(out+36,pd->errors);put32(out+40,pd->contracts);
    put32(out+44,ui_frames);put32(out+48,ui_frame_ms);put32(out+52,ui_row_us_max);put32(out+56,ui_errors());
    out[60]=v.rotation;out[61]=v.brightness;out[62]=v.iic_mode;out[63]=v.settings_field;
}

/* Stable parameter tuple v1: rotation, brightness, theme. Both device keys and
 * USB use display_apply; writes are atomic and do not initiate any business. */
void app_settings_command(const uint8_t *in,uint8_t length,uint8_t *out){
    out[1]=ERR_ARGUMENT;
    if(length<3||in[2]>2)return;
    if(in[2]){
        if(demo_mode!=MODE_SAFE||state.settings_editing||state.slide_direction||
           (state.screen!=APP_SCREEN_MENU&&state.screen!=APP_SCREEN_SETTINGS)){out[1]=ERR_BUSY;return;}
        display_settings_t v=display_settings_default();
        if(in[2]==1){if(length<6)return;v=(display_settings_t){in[3],in[4],in[5],0};}
        if(!display_settings_valid(&v))return;
        display_apply(&v,true);
    }
    out[1]=ERR_OK;out[2]=1;out[3]=state.rotation;out[4]=state.brightness;out[5]=state.theme;
    out[6]=UI_THEME_MASK;out[7]=ui_theme_default();out[8]=settings_store_status();
    out[9]=state.settings_editing;out[10]=5;out[11]=1; /* Maximum supported settings format, theme format v1. */
    put32(out+12,settings_store_sequence());
}

/* Stable parameter IDs, independent of skin and menu ordering. Operation 0
 * reads; 1 writes; 2 returns descriptor bounds. Output actions are separate. */
void app_parameter_command(const uint8_t *in,uint8_t length,uint8_t *out){
 out[1]=ERR_ARGUMENT;if(length<4||in[2]>2)return;
 uint8_t op=in[2],id=in[3];uint32_t value=0,lo=0,hi=0,step=1;bool writable=true,available=true;
 app_view_t v;app_get_view(&v);
 switch(id){
 case 1:value=v.rotation;hi=1;break;
 case 2:value=v.brightness;lo=10;hi=100;step=10;break;
 case 3:value=v.theme;hi=UI_THEME_COUNT-1;break;
 case 16:case 32:case 33:case 48:case 49:case 50:case 96:case 97:
    out[1]=ERR_UNSUPPORTED;return;
 case 64:value=v.power_protocol;hi=1;available=FEATURE_POWER;break;
 case 65:value=v.requested_mv;lo=BOARD_PD_MIN_MV;hi=BOARD_PD_MAX_MV;step=v.power_protocol?20:50;available=FEATURE_POWER;break;
 case 66:value=v.requested_ma;lo=50;hi=power_current_limit(v.power_protocol,v.requested_mv);step=50;available=FEATURE_POWER;break;
 case 67:value=v.output_enabled;hi=1;available=FEATURE_POWER;writable=false;break;
 case 80:value=v.measured_mv;hi=30000;available=FEATURE_MEASUREMENT;writable=false;break;
 case 81:value=v.measured_ma;hi=10000;available=FEATURE_MEASUREMENT;writable=false;break;
#if FEATURE_POWER
 case 112:value=charge_get()->config.cells;lo=2;hi=4;writable=false;break;
 case 113:value=charge_get()->config.cutoff_mv;lo=6020;hi=16800;step=20;break;
 case 114:value=charge_get()->config.limit_ma;lo=CHARGE_MIN_MA;hi=CHARGE_MAX_MA;step=50;break;
 case 115:value=charge_get()->running;hi=1;writable=false;break;
#endif
 default:return;
 }
 if(!available){out[1]=ERR_UNSUPPORTED;return;}
 if(op==1){
  if(length<8||!writable)return;
  uint32_t requested=get32(in+4);
  if(requested<lo||requested>hi||(requested-lo)%step)return;
  if(state.settings_editing||state.slide_direction){out[1]=ERR_BUSY;return;}
#if FEATURE_POWER
  if(id>=112&&id<=114){
#if EL_CHARGE_GUARD
   out[1]=ERR_LOCKED;return;
#endif
   if(state.screen!=APP_SCREEN_BATTERY){out[1]=ERR_MODE;return;}
   if(charge_get()->running){out[1]=ERR_BUSY;return;}
   if(!(id==113?charge_set_cutoff(requested):charge_set_current(requested,milliseconds)))return;
   ++state.revision;out[1]=0;out[2]=1;out[3]=id;put32(out+4,requested);return;
  }
#endif
  if(id<=3){
   uint8_t req[6]={0,0,1,state.rotation,state.brightness,state.theme};req[id+2]=requested;
   app_settings_command(req,sizeof(req),out);return;
  }
  if(state.screen!=APP_SCREEN_POWER){out[1]=ERR_MODE;return;}
  if(id==64){if(state.power_running){out[1]=ERR_BUSY;return;}state.power_protocol=requested;state.requested_mv=5000;state.requested_ma=1000;}
  else{
   uint16_t mv=id==65?requested:state.requested_mv,ma=id==66?requested:state.requested_ma;
   if(!power_available(state.power_protocol,mv,ma))return;
   if(state.power_running&&!power_request(state.power_protocol,mv,ma)){out[1]=ERR_BUSY;return;}
   state.requested_mv=mv;state.requested_ma=ma;
  }
  ++state.revision;value=requested;
 }
 out[1]=0;out[2]=1;out[3]=id;put32(out+4,value);put32(out+8,lo);put32(out+12,hi);put32(out+16,step);out[20]=writable;
}
