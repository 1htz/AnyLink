/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
/* Both general-purpose signals remain unassigned in the power profile. */
#include "protocol_api.h"
bool dap_host_active;
bool pins_swapped(uint8_t mode){return false;}
uint8_t pins_configure(uint8_t mode,uint8_t op){return ERR_UNSUPPORTED;}
