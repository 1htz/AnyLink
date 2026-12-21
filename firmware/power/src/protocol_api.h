/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef PROTOCOL_API_H
#define PROTOCOL_API_H
#include "core_types.h"
#include "feature_config.h"
enum { MODE_SAFE, MODE_UART, MODE_DAP, MODE_DSHOT, MODE_LOOPBACK, MODE_IIC, MODE_REMOVED_CUSTOM, MODE_IIC_MONITOR, MODE_DSHOT_RX, MODE_WCH_PROGRAMMER, MODE_RESERVED_10, MODE_SERVO, MODE_WS2812, MODE_FILE_CRYPTO = 13,
       MODE_LOGIC_CAPTURE = 14, MODE_SMD_RESISTOR = 15, MODE_CUE_LOG = 16 };
/* Preserve the legacy mode range in builds without the optional USB tool. */
#define MODE_LAST_SUPPORTED (FEATURE_CUE_LOG ? MODE_CUE_LOG : FEATURE_SMD_RESISTOR ? MODE_SMD_RESISTOR : \
    FEATURE_LOGIC_CAPTURE ? MODE_LOGIC_CAPTURE : FEATURE_FILE_CRYPTO ? MODE_FILE_CRYPTO : MODE_WS2812)
enum { ERR_OK, ERR_ARGUMENT, ERR_MODE, ERR_TIMEOUT, ERR_LOCKED, ERR_BUSY, ERR_UNSUPPORTED, ERR_VERIFY, ERR_TARGET };
extern volatile uint8_t demo_mode;
extern uint32_t swd_requested_hz;
extern uint32_t pio_timeouts, uart_tx_bytes, uart_rx_bytes, uart_dropped;
extern uint32_t dshot_frames;
extern uint16_t dshot_value, dshot_rate, dshot_hz;
extern bool dshot_active, recovery_lock;
uint8_t mode_set(uint8_t mode);
bool pins_swapped(uint8_t mode);
uint8_t pins_configure(uint8_t mode,uint8_t operation);
extern bool dap_host_active;
void protocols_poll(void);
void protocols_stop(void);
bool uart_line_valid(const uint8_t *coding);
void uart_reconfigure(void);
void uart_host_reset(void);
bool uart_is_swapped(void);
uint8_t uart_set_swapped(bool swapped);
bool uart_put(uint8_t b);
bool uart_get(uint8_t *b);
uint8_t dshot_config(uint16_t rate, uint16_t hz);
uint8_t dshot_set(uint16_t value);
uint8_t dshot_set_telemetry(uint16_t value,bool telemetry);
void dshot_stop(void);
void dshot_internal_test(uint32_t out[8]);
uint8_t pio_selftest(uint8_t *out);
bool swd_sequence(uint8_t bits, bool input, uint8_t *data);
uint8_t swd_pins(uint8_t output, uint8_t select);
void swd_clock(uint32_t hz);
void dap_process(const uint8_t *request, uint8_t length, uint8_t *response);
#endif
