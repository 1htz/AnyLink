/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef APP_H
#define APP_H

#include <stdint.h>
#include "feature_config.h"
#if FEATURE_POWER
#include "charge.h"
#endif

enum {
    APP_MENU_DAP = 0,
    APP_MENU_SERIAL,
    APP_MENU_POWER,
    APP_MENU_SCAN,
    APP_MENU_IIC,
    APP_MENU_DSHOT,
    APP_MENU_SETTINGS = 7,
    APP_MENU_WCH,
    APP_MENU_SERVO = 10,
    APP_MENU_WS2812,
    APP_MENU_COUNT
};

typedef enum {
    APP_SCREEN_MENU = 0,
    APP_SCREEN_DAP,
    APP_SCREEN_SERIAL,
    APP_SCREEN_POWER,
    APP_SCREEN_SCAN,
    APP_SCREEN_IIC,
    APP_SCREEN_RESERVED,
    APP_SCREEN_SETTINGS,
    APP_SCREEN_DSHOT,
    APP_SCREEN_CALIBRATION,
    APP_SCREEN_PROGRAMMER,
    APP_SCREEN_SERVO,
    APP_SCREEN_BATTERY,
    APP_SCREEN_SUPPLY,
    APP_SCREEN_WS2812,
    APP_SCREEN_FILE_CRYPTO = 15,
    APP_SCREEN_LOGIC_CAPTURE = 16,
    APP_SCREEN_SMD_RESISTOR = 17,
    APP_SCREEN_CUE_LOG = 18
} app_screen_t;

typedef struct {
    app_screen_t screen;
    uint8_t menu_index;
    uint8_t menu_from;
    int8_t slide_direction;
    uint8_t slide_pixels;
    uint8_t power_protocol;
    uint8_t power_field;
    uint8_t power_running;
    uint8_t output_enabled;
    uint8_t scan_running;
    uint8_t scan_done;
    uint8_t mode_result;
    uint8_t pd_connected;
    uint8_t pd_ready;
    uint8_t pd_pps;
    uint8_t pd_revision;
    uint8_t pd_pdo_count;
    uint8_t pd_has_pps;
    uint16_t requested_mv;
    uint16_t requested_ma;
    uint16_t contract_mv;
    uint16_t contract_ma;
    uint16_t iic_rate_khz;
    uint32_t baud;
    uint8_t usb_ready;
    uint8_t cdc_open;
    uint8_t active_mode;
    uint8_t pins_swapped;
    uint8_t fallback_5v;
    uint8_t scan_has_pd;
    uint8_t scan_has_pps;
    uint8_t scan_revision;
    uint8_t scan_count;
    uint8_t from_screen;
    uint8_t from_menu;
    uint8_t from_power_field;
    uint8_t from_power_protocol;
    uint8_t power_available;
    uint8_t request_settled;
    uint32_t revision;
    uint32_t swd_hz;
    uint8_t rotation,brightness,settings_field,iic_mode;
    uint8_t settings_editing,theme;
    uint8_t programmer_state,programmer_error,programmer_wire;uint32_t programmer_bytes,programmer_id;
    uint32_t iic_events,iic_overruns;
    uint8_t dshot_tx,dshot_sending,dshot_signal,dshot_tbit;
    uint16_t dshot_rate_kbps,dshot_current;
    uint32_t dshot_count,dshot_errors;
    uint16_t measured_mv,measured_ma,calibration_gain;
    uint16_t calibration_request,calibration_reference,calibration_adc;
    uint8_t calibration_point;
    uint8_t voltage_valid,current_valid,calibration_kind,calibration_stage,calibration_result,save_status;
#if FEATURE_POWER
    charge_status_t charge;
    uint8_t charge_field;
#endif
} app_view_t;

void app_parameter_command(const uint8_t *in,uint8_t length,uint8_t *out);
void app_settings_command(const uint8_t *in,uint8_t length,uint8_t *out);
void app_init(void);
void app_poll(void);
void app_get_view(app_view_t *view);
void app_get_display_view(app_view_t *view);
void app_web_text(const uint8_t *in,unsigned length,uint8_t *out);
void app_web_navigation(const uint8_t *in,unsigned length,uint8_t *out);
void app_event(uint8_t event);
uint8_t app_external_mode(uint8_t mode);
void app_usb_reset(void);
void app_diagnostics(uint8_t *out);
void app_charge_bench_view(void);
uint8_t app_dap_connect(void);

#endif
