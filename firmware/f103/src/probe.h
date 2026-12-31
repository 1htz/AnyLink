#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
enum { OK, PROTOCOL, NO_TARGET, WRONG_CHIP, PROTECTED, OCCUPIED, LINK, IMAGE, PROGRAM, VERIFY, RELEASE, BUSY };
enum { INFO=1, CHECK, BEGIN, DATA, FINISH, STOP };
void handle(const uint8_t *in, uint8_t *out);
void abort_session(void);
bool programmer_dmi(uint8_t reg,bool write,uint32_t *data);
void programmer_wait_us(uint16_t us);
void pins(bool active);
uint32_t millis(void);
