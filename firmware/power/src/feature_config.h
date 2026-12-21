/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef FEATURE_CONFIG_H
#define FEATURE_CONFIG_H
#include <stdint.h>

/* V2 HID feature IDs. Retain zero flags used by the shared protocol ABI. */
#ifndef FEATURE_MASK
#define FEATURE_MASK 0xC60u
#endif
#if FEATURE_MASK != 0xC60u && FEATURE_MASK != 0x420u
#error Select power or trial-3s
#endif
#define FEATURE_SETTINGS 1
#define FEATURE_USB_UPDATE 1
#define FEATURE_POWER 1
#define FEATURE_PD 1
#define FEATURE_MEASUREMENT 1
#define FEATURE_CALIBRATION 1
#define FEATURE_SCAN ((FEATURE_MASK & 0x40u) != 0)
#define FEATURE_DIAGNOSTICS ((FEATURE_MASK & 0x800u) != 0)
#define FEATURE_CUE_LOG 0
#define FEATURE_DAP 0
#define FEATURE_DAP_PRO 0
#define FEATURE_DSHOT 0
#define FEATURE_FILE_CRYPTO 0
#define FEATURE_IIC 0
#define FEATURE_LOCAL_TOOLS 0
#define FEATURE_LOGIC_CAPTURE 0
#define FEATURE_PROGRAMMER 0
#define FEATURE_PRO_WATCH 0
#define FEATURE_PWM_SERVO 0
#define FEATURE_SMD_RESISTOR 0
#define FEATURE_TTLPRO 0
#define FEATURE_UART 0
#define FEATURE_WCH_LINK_1 0
#define FEATURE_WCH_PRO 0
#define FEATURE_WCH_RISCV_PROGRAMMER 0
#define FEATURE_WCH_SDI 0
#define FEATURE_WS2812 0
#endif
