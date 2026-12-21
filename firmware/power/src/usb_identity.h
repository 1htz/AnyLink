/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
#ifndef EL_USB_IDENTITY_H
#define EL_USB_IDENTITY_H
/* Set a distinct index when building firmware for simultaneous USB devices. */
#ifndef EL_USB_DEVICE_INDEX
#define EL_USB_DEVICE_INDEX 1
#endif
#if EL_USB_DEVICE_INDEX < 1 || EL_USB_DEVICE_INDEX > 9
#error EL_USB_DEVICE_INDEX must be 1..9
#endif
#define EL_USB_STRINGIFY_(x) #x
#define EL_USB_STRINGIFY(x) EL_USB_STRINGIFY_(x)
#define EL_USB_SERIAL "ELPIOC000" EL_USB_STRINGIFY(EL_USB_DEVICE_INDEX)
#endif
