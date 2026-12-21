/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef STORAGE_PORT_H
#define STORAGE_PORT_H
#include <stdint.h>
#include <stdbool.h>
enum { STORAGE_PAGE_BYTES=256, STORAGE_SLOT_BYTES=512, STORAGE_SLOT_COUNT=2 };
bool storage_read(unsigned slot,unsigned offset,void *data,unsigned bytes);
bool storage_erase(unsigned slot);
bool storage_write_page(unsigned slot,unsigned page,const uint32_t *data);
#endif
