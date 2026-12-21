/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/* Crowdfunding board: U2 (78L33) supplies the MCU's CC PHY.
 * This selects AFIO USBPD_PHY_V33 only. VBUS starts at 5 V.
 * The old 5 V bench assembly needs -DAPP_PD_PHY_VDD_MV=5000u. */
#ifndef APP_PD_PHY_VDD_MV
#define APP_PD_PHY_VDD_MV 3300u
#endif
/* Current V2 USB supply class verified on both bench devices. */
#ifndef APP_USB_PHY_VDD_MV
#define APP_USB_PHY_VDD_MV 3300u
#endif
#ifndef APP_UART_MAX_BAUD
#define APP_UART_MAX_BAUD 576000u /* Current complete-profile/display validated ceiling. */
#endif
#define APP_PD_DEFAULT_MV 5000u
#define APP_PD_CURRENT_MA 1000u
#define APP_PD_ENABLE_PPS 1

#endif
