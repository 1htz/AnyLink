/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef POWER_SERVICE_H
#define POWER_SERVICE_H
#include <stdint.h>
#include <stdbool.h>
void power_service_init(void);
void power_prepare(void);
void power_service_poll(uint32_t ms);
bool power_request(bool pps,uint16_t mv,uint16_t ma);
void power_stop(void);
uint16_t power_voltage_step(bool pps,uint16_t mv,int direction);
uint16_t power_voltage_step_size(bool pps,uint16_t mv,int direction,uint16_t step_mv);
uint16_t power_current_step(bool pps,uint16_t mv,uint16_t ma,int direction,bool fast);
bool power_output_active(void);
uint16_t power_current_limit(bool pps,uint16_t mv);
bool power_available(bool pps,uint16_t mv,uint16_t ma);
bool power_request_settled(void);
bool power_ready_for_io(void);
/* Charging owns a separate gate. Negotiating PPS never closes this gate. */
void power_charge_begin(void);
bool power_charge_request(uint16_t mv,uint16_t ma);
bool power_charge_step(uint16_t mv);
bool power_charge_raise(void);
bool power_charge_gate(bool on);
bool power_charge_ready(void);
bool power_charge_owned(void);
void power_charge_end(void);
#endif
