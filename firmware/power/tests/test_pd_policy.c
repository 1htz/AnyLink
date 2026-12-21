/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
/* Build separately with -DUSBPD_POLICY_TEST and usbpd_policy.c.
 * Without that define this file contributes no code to the MCU firmware. */
#ifdef USBPD_POLICY_TEST
#include "usbpd_policy.h"
#include <stdio.h>
#include <stdlib.h>
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); exit(1); } } while (0)
int main(void)
{
    usbpd_selection_t out;
    /* 5V3A, 9V3A, 15V3A, 20V3A. Deliberately no 12V. */
    const uint32_t fixed[] = {0x0001912cu, 0x0002d12cu, 0x0004b12cu, 0x0006412cu};
    /* Original object positions include battery, variable and AVS entries. */
    const uint32_t mixed[] = {0x0001912cu, 0x40000000u, 0x80000000u,
        0xd0000000u, 0x0006412cu, 0xc0dc213cu, 0xc1a4213cu};
    const uint32_t weak[] = {0x0001905au}; /* 5V, 900mA */
    const uint32_t no5[] = {0x0006412cu};
    const uint32_t invalid[] = {0x00019000u}; /* 5V, zero current */
    CHECK(usbpd_policy_select(fixed, 4, 0, 1, 20000, 1000, &out) == 1);
    CHECK(out.index == 4 && out.rdo == 0x41019064u && out.mv == 20000 && out.ma == 1000);
    CHECK(usbpd_policy_select(fixed, 4, 0, 1, 12000, 1000, &out) == 0);
    CHECK(out.fallback_5v && out.index == 1 && out.rdo == 0x11019064u && out.mv == 5000);
    CHECK(usbpd_policy_select(mixed, 7, 0, 1, 20000, 1000, &out) == 1);
    CHECK(out.index == 5 && out.rdo == 0x51019064u);
    CHECK(usbpd_policy_select(mixed, 7, 1, 1, 9000, 1000, &out) == 1);
    CHECK(out.index == 6 && out.is_pps && out.rdo == 0x61038414u);
    CHECK(usbpd_policy_select(mixed, 7, 1, 1, 20000, 1000, &out) == 1);
    CHECK(out.index == 7 && out.rdo == 0x7107d014u && out.mv == 20000);
    CHECK(usbpd_policy_select(mixed, 7, 1, 0, 9000, 1000, &out) == 0);
    CHECK(out.index == 1 && !out.is_pps && out.fallback_5v);
    CHECK(usbpd_policy_select(mixed, 7, 1, 1, 21000, 1000, &out) == 1);
    CHECK(usbpd_policy_select(mixed, 7, 1, 1, 21020, 1000, &out) == 0);
    CHECK(out.mv == 5000);
    CHECK(usbpd_policy_select(weak, 1, 0, 1, 5000, 3000, &out) == 1);
    CHECK(out.ma == 900 && out.rdo == 0x1101685au);
    CHECK(usbpd_policy_select(fixed, 4, 0, 1, 5000, 5000, &out) == 1);
    CHECK(out.ma == 3000); /* No cable discovery => absolute 3A ceiling. */
    CHECK(usbpd_policy_select(mixed, 7, 1, 1, 9000, 999, &out) == 1);
    CHECK(out.ma == 950 && (out.rdo & 0x7fu) == 19u);
    {
        const uint32_t overlap[]={0x0001912cu,0xc1a42114u,0xc1a4213cu};
        CHECK(usbpd_policy_select(overlap,3,1,1,9000,2000,&out)==1);
        CHECK(out.index==3&&out.ma==2000);
    }
    CHECK(usbpd_policy_select(no5, 1, 0, 1, 12000, 1000, &out) == -1);
    CHECK(out.rdo == 0 && out.index == 0);
    CHECK(usbpd_policy_select(invalid, 1, 0, 1, 5000, 1000, &out) == -1);
    CHECK(usbpd_policy_select(fixed, 0, 0, 1, 5000, 1000, &out) == -1);
    CHECK(usbpd_policy_select(fixed, 8, 0, 1, 5000, 1000, &out) == -1);
    CHECK(usbpd_policy_select(NULL, 7, 0, 1, 5000, 1000, &out) == -1);
    CHECK(usbpd_policy_select(fixed, 4, 0, 1, 5000, 0, &out) == -1);
    CHECK(usbpd_policy_select(fixed, 4, 0, 1, 5000, 1000, NULL) == -1);
    puts("PASS: fixed/PPS selection, golden RDOs, fallback, current clamp and bounds");
    return 0;
}
#endif
