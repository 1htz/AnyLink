/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#include "storage_port.h"
#include "board_config.h"
#include "ch32x035.h"
#include <string.h>
bool storage_read(unsigned slot,unsigned offset,void *data,unsigned bytes){
    if(slot>=STORAGE_SLOT_COUNT||offset>STORAGE_SLOT_BYTES||bytes>STORAGE_SLOT_BYTES-offset)return false;
    memcpy(data,(const void *)(BOARD_SETTINGS_BASE+slot*STORAGE_SLOT_BYTES+offset),bytes);return true;
}
bool storage_erase(unsigned slot){
    return slot<STORAGE_SLOT_COUNT&&FLASH_ROM_ERASE(BOARD_SETTINGS_BASE+slot*STORAGE_SLOT_BYTES,STORAGE_SLOT_BYTES)==FLASH_COMPLETE;
}
bool storage_write_page(unsigned slot,unsigned page,const uint32_t *data){
    if(slot>=STORAGE_SLOT_COUNT||page>=STORAGE_SLOT_BYTES/STORAGE_PAGE_BYTES)return false;
    return FLASH_ROM_WRITE(BOARD_SETTINGS_BASE+slot*STORAGE_SLOT_BYTES+page*STORAGE_PAGE_BYTES,(uint32_t *)data,STORAGE_PAGE_BYTES)==FLASH_COMPLETE;
}
