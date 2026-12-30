/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
/* Simulated input, power and storage for the calibration wizard. */
#include "app.h"
#include "demo.h"
#include "board_input.h"
#include "measurement.h"
#include "settings_store.h"
#include "ui_theme.h"
#include "programmer.h"
#include "usbpd_sink.h"
#include <assert.h>
#include <stdio.h>
uint32_t SystemCoreClock=48000000,swd_requested_hz=100000;
volatile uint32_t milliseconds;
volatile uint8_t demo_mode;
volatile bool usb_configured,usb_suspended,usb_reset_pending,usb_cdc_dtr;
uint8_t line_coding[7]={0,0xc2,1,0,0,0,8};
uint32_t iic_monitor_events,iic_monitor_overruns,dshot_rx_frames,dshot_rx_last_ms,dshot_rx_crc_errors,dshot_rx_timing_errors,dshot_rx_overruns,dshot_frames,ui_frames,ui_frame_ms,ui_row_us_max;
uint16_t iic_khz=100,dshot_rate=600,dshot_hz=1000,dshot_value,dshot_rx_value;
uint8_t dshot_rx_telemetry;bool dshot_active;
static display_settings_t display={0,80,0,0};static unsigned display_saves;static bool allowed_save;
static bool output;static unsigned requests,stops,saves;
static uint16_t requested_v,requested_i;
static measurement_t measured={.output_mv=4988,.current_ma=123,.voltage_valid=1,.current_valid=1};
static calibration_t cal={10000,10000,MEAS_ZERO_DEFAULT};
static usbpd_sink_status_t pd={.state=USBPD_READY,.connected=1,.ready=1,.contract_mv=5000};
void board_input_init(void){}void power_service_init(void){}
static key_event_t physical_event;
key_event_t board_input_poll(uint32_t n){key_event_t e=physical_event;physical_event=KEY_EVENT_NONE;return e;}uint8_t board_input_raw(void){return 0;}
uint8_t mode_set(uint8_t m){
 demo_mode=m;return 0;
}bool power_ready_for_io(void){return !output;}
static bool uart_swap_mock;
bool uart_is_swapped(void){return uart_swap_mock;}
uint8_t uart_set_swapped(bool swapped){
 if(demo_mode!=MODE_UART)return ERR_MODE;
 if(swapped!=uart_swap_mock&&usb_cdc_dtr)return ERR_BUSY;
 uart_swap_mock=swapped;return ERR_OK;
}
void protocols_stop(void){
 demo_mode=0;
}void power_prepare(void){}
void power_service_poll(uint32_t n){}bool power_request_settled(void){return true;}
void power_stop(void){++stops;output=false;}bool power_output_active(void){return output;}
bool power_request(bool p,uint16_t v,uint16_t i){++requests;requested_v=v;requested_i=i;output=true;return true;}
bool power_available(bool p,uint16_t v,uint16_t i){return i<=3000;}
uint16_t power_current_limit(bool p,uint16_t v){return 3000;}
uint16_t power_voltage_step_size(bool p,uint16_t v,int d,uint16_t step){return v+d*(p?step:4000);}
uint16_t power_current_step(bool p,uint16_t v,uint16_t i,int d,bool fast){return i+d*(fast?100:50);}
const usbpd_sink_status_t *usbpd_sink_get_status(void){return &pd;}
uint32_t usbpd_sink_get_source_pdo(uint8_t n){
#if EL_CHARGE_GUARD
return n==1?(400u<<10)|500u:0xc1a42164u;
#else
return 0;
#endif
}uint32_t usbpd_sink_capabilities_generation(void){return 0;}
void usbpd_sink_refresh_capabilities(void){}
void dshot_stop(void){}uint8_t dshot_config(uint16_t r,uint16_t h){return 0;}
uint32_t ui_errors(void){return 0;}
void measurement_init(void){}void measurement_poll(uint32_t n){
 charge_sample(&measured,n);
}
const measurement_t *measurement_get(void){return &measured;}
const calibration_t *measurement_calibration(void){return &cal;}
void measurement_set_calibration(const calibration_t *c){cal=*c;}
void measurement_adjust(bool i,int d,bool f){if(i)cal.current_gain+=d*(f?100:10);else cal.voltage_gain+=d*(f?100:10);}
bool measurement_zero_start(void){measured.zero_busy=1;return true;}
void measurement_zero_cancel(void){measured.zero_busy=0;}
static uint8_t capture_done;static bool capture_pending;static uint32_t captured[4];
bool measurement_capture_start(void){capture_done=0;capture_pending=true;return true;}
void measurement_capture_cancel(void){capture_pending=false;}
uint8_t measurement_capture_result(uint32_t q[4]){for(unsigned i=0;i<4;i++)q[i]=captured[i];return capture_pending?capture_done:0;}

void calibration_store_request(const calibration_t *c){++saves;}
void settings_store_init(void){}const display_settings_t *settings_store_display(void){return &display;}
display_settings_t display_settings_default(void){return (display_settings_t){0,80,ui_theme_default(),0};}
bool display_settings_valid(const display_settings_t *v){return v->rotation<=1&&v->brightness>=10&&v->brightness<=100&&v->brightness%10==0&&ui_theme_available(v->theme);}
void settings_store_request_display(const display_settings_t *v,uint32_t now){display=*v;++display_saves;}
uint8_t settings_store_status(void){return display_saves?2:0;}uint32_t settings_store_sequence(void){return display_saves;}
void calibration_store_poll(bool safe){allowed_save=safe;}uint8_t calibration_store_status(void){return saves?2:0;}
static app_view_t view(void){app_view_t v;app_get_view(&v);return v;}
/* Keep the ADC polling while waiting for key animations. */
static void half_second(void){for(int i=0;i<50;++i){milliseconds+=10;app_poll();}}
static void key(unsigned e){half_second();app_event(e);app_poll();half_second();}
static programmer_status_t programmer_mock;
const programmer_status_t *programmer_get(void){return &programmer_mock;}

static uint8_t wch_wire_choice=1;void wch_set_wire(uint8_t w){wch_wire_choice=w;}uint8_t wch_get_wire(void){return wch_wire_choice;}

#include "ui_content.h"
#include "feature_registry.h"
#include <string.h>
static uint32_t ratio;
uint32_t settings_bus_ratio(void){return ratio;}
void settings_request_bus_ratio(uint32_t r,uint32_t t){ratio=r;}
const calibration_t *settings_store_calibration(void){return &cal;}
static bool owned;
void power_charge_begin(void){owned=true;output=false;}
bool power_charge_request(uint16_t v,uint16_t i){requested_v=v;requested_i=i;return true;}
bool power_charge_step(uint16_t v){return false;}
bool power_charge_raise(void){return false;}
bool power_charge_ready(void){return owned;}
bool power_charge_owned(void){return owned;}
bool power_charge_gate(bool on){output=on;return true;}
void power_charge_end(void){owned=output=false;}
static void tap(unsigned e){half_second();physical_event=board_input_orient(e,view().rotation);app_poll();half_second();}
static void title(void){app_view_t v=view();ui_content_t c;ui_content_build(&v,&c);printf("%s - %s\n",c.title,c.hint);}

#define RATIO (BOARD_CURRENT_INPUT_OHM==4700u ? 1.047 : 1.051)
int main(void){
 pd.source_pdo_count=2;pd.revision=2;measured.vbat_mv=11101;measured.vbus_mv=5000;
 app_init();assert(view().menu_index==7);
 tap(3);tap(2);assert(view().screen==APP_SCREEN_BATTERY&&view().charge.error==CHARGE_CAL);title();
 key(2);assert(!view().charge_field);tap(4);tap(3);tap(2);tap(3);tap(3);tap(2);
 assert(view().screen==APP_SCREEN_CALIBRATION&&!output);title();
 key(2);assert(!output);tap(2);assert(output);
 for(int i=0;i<4;i++){
  assert(view().calibration_request==5000*(i+1));tap(2);tap(2);
  captured[1]=(uint32_t)((5000*(i+1)*1000.0-211259+3300*.054354*1000)*256/8613.119);
  captured[0]=captured[1]*1.0045;captured[2]=MEAS_ZERO_DEFAULT+45*256;captured[3]=(uint32_t)(1200.0*4095*256/3300);
  if(i==3){
   captured[0]+=10000;capture_done=1;app_poll();assert(!saves&&!ratio&&view().calibration_result==3);
   tap(2);captured[0]-=10000;
  }
  capture_done=1;app_poll();
 }
 assert(!output&&saves==1&&cal.points_valid==1&&ratio>1043800&&ratio<1044000);
 tap(3);tap(2);title();tap(2);
 for(unsigned i=0;i<3;i++){
  unsigned ma=i*1200;measured.current_ma=ma;tap(2);tap(2);assert(capture_pending);
  captured[2]=(uint32_t)((MEAS_ZERO_DEFAULT/256.0+(ma/1000.0+.386208366907)/.801151914882*4095*.08/(3.3*RATIO))*256);
  capture_done=1;app_poll();
 }
 assert(!output&&cal.points_valid==3&&saves==2);
 measured.current_ma=0;tap(4);tap(3);tap(2);assert(view().screen==APP_SCREEN_BATTERY&&view().charge.error==0);
 tap(2);tap(2);title();tap(2);title();assert(view().charge_field==3);
 key(KEY_EVENT_OK);key(KEY_EVENT_CONFIRM_LOCAL);assert(!owned&&!output);
 physical_event=KEY_EVENT_CONFIRM_LOCAL;app_poll();assert(owned&&!output&&requested_i==500);
 physical_event=KEY_EVENT_OK;app_poll();assert(!owned&&!output);
 puts("PASS: physical-only wizard, mismatched capture rejected, ratio derived, 4V/3I, review screens, USB lock, local start/stop");
}
