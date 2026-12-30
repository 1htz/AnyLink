/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef BOARD_CONFIG_H
#define BOARD_CONFIG_H

/* EL_V2: hardware/NEW_NET.tel and NEW_PDF.pdf, received 2026-11-10. */
#define BOARD_REVISION 2u
/* GPIO masks, kept free of vendor headers for host-side policy tests. */
#define BOARD_LCD_CS_PIN (1u<<3)
#define BOARD_LCD_RESET_PIN (1u<<4)
#define BOARD_KEY_LEFT_PIN (1u<<6)
#define BOARD_KEY_RIGHT_PIN (1u<<4)
/* V2 key placement is reversed relative to the default LCD reading direction. */
#define BOARD_KEYS_REVERSED 1u
#define BOARD_POWER_PIN (1u<<3) /* PB3, high enables Q1/Q4/Q6. */
#define LCD_WIDTH 160u
#define BOARD_ADC_FULL_SCALE 4095u
#define BOARD_ADC_REFERENCE_MV 1200u
/* Temporary 5 V LDO assembly; both ADC channels still track measured VDD. */
#define BOARD_ADC_VDD_MIN_MV 2700u
#define BOARD_ADC_VDD_MAX_MV 5500u
#define BOARD_DIVIDER_NUMERATOR 11u
#define BOARD_DIVIDER_DENOMINATOR 1u
/* R2 from IOPA, R3 to VDD. The early 510R / 10k board uses the
 * same transfer ratio as 5100 / 100000. R010 is a separate shunt. */
#ifndef BOARD_CURRENT_INPUT_OHM
#define BOARD_CURRENT_INPUT_OHM 4700u
#endif
#if BOARD_CURRENT_INPUT_OHM != 4700u && BOARD_CURRENT_INPUT_OHM != 5100u
#error Unsupported R2, select 4700 or 5100 ohms
#endif
#define BOARD_CURRENT_PULLUP_OHM 100000u
/* Reduce by 100 before Q8 and uA calculations to keep intermediates in range. */
#define BOARD_CURRENT_BIAS_PULLUP (BOARD_CURRENT_INPUT_OHM/100u)
#define BOARD_CURRENT_BIAS_DENOMINATOR (BOARD_CURRENT_PULLUP_OHM/100u)
#define BOARD_CURRENT_BIAS_NUMERATOR (BOARD_CURRENT_BIAS_DENOMINATOR+BOARD_CURRENT_BIAS_PULLUP)
#define BOARD_CURRENT_AMPLIFIER_GAIN 8u
#define BOARD_SHUNT_MILLIOHM 10u /* Owner-confirmed fitted R010, 2026-11-11. */
#define BOARD_CURRENT_ZERO_Q8 ((BOARD_ADC_FULL_SCALE*BOARD_CURRENT_AMPLIFIER_GAIN*256u*BOARD_CURRENT_BIAS_PULLUP+BOARD_CURRENT_BIAS_NUMERATOR/2u)/BOARD_CURRENT_BIAS_NUMERATOR)
#define BOARD_CURRENT_ZERO_MIN_Q8 (1000*256)
#define BOARD_CURRENT_ZERO_MAX_Q8 (2200*256)
#define BOARD_SETTINGS_BASE 0x0800f400u
#define LCD_HEIGHT 80u
#define LCD_X_OFFSET 0u
#define LCD_Y_OFFSET 24u
#ifndef LCD_MADCTL
#define LCD_MADCTL 0xA8u
#endif
#define LCD_INVERT 0u
/* Guard all target builds. Host fixtures opt into the guarded path explicitly
 * when simulating the complete PD, calibration and physical key interface. */
#if defined(CH32X035) || defined(EL_CHARGE_GUARD_TEST)
#define EL_CHARGE_GUARD 1
#else
#define EL_CHARGE_GUARD 0
#endif
#define APP_VERSION "V2.0.0"
/* 4.5 A is a qualification build, not a continuous hardware rating. */
#define BOARD_PD_MIN_MV 5000u
#define BOARD_PD_MAX_MV 20000u
#ifndef BOARD_PD_MAX_MA
#define BOARD_PD_MAX_MA 3000u
#endif
#if BOARD_PD_MAX_MA > 4500u || (BOARD_PD_MAX_MA > 3000u && !defined(EL_QUALIFY_4500MA) && !(defined(EL_CHARGE_BENCH_4A) && BOARD_PD_MAX_MA == 4000u))
#error Higher current requires the explicit isolated bench build
#endif

#endif
