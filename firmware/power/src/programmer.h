/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef PROGRAMMER_H
#define PROGRAMMER_H
#include "core_types.h"
enum { PROGRAMMER_WCH=1 };
enum { PROGRAMMER_IDLE,PROGRAMMER_CONNECTED,PROGRAMMER_STAGING,PROGRAMMER_VERIFIED,PROGRAMMER_ERROR };
typedef struct {uint32_t chip_id,address,completed;uint8_t kind,state,error,connected;} programmer_status_t;
void programmer_stop(void);
void programmer_poll(void);
void programmer_command(const uint8_t *in,uint8_t length,uint8_t *out);
const programmer_status_t *programmer_get(void);
uint8_t wch_connect(uint32_t *id);
uint8_t wch_read(uint32_t offset,uint8_t *data,unsigned bytes);
uint8_t wch_program_row(uint32_t offset,const uint8_t *data);
uint8_t wch_finish(void);
void wch_set_wire(uint8_t wire);uint8_t wch_get_wire(void);void wch_diagnostics(uint8_t *out);
uint8_t wch_debug(const uint8_t *in,uint8_t length,uint8_t *out);
uint32_t wch_capacity(void);uint16_t wch_row_bytes(void);
#endif
