/* ANILINK 电源台仅限研究和学习，仅提供实现思路。作者不提供任何保证或技术支持，使用风险及后果由使用者自行承担。 */
/********************************** (C) COPYRIGHT *******************************
 * PHY derived from WCH EVT/EXAM/USBPD/USBPD_SNK/PD_Process.c,
 * upstream c6253942b29ff2a3f5e2829182a874afffa45881.
 * Copyright (c) 2023 Nanjing Qinheng Microelectronics Co., Ltd.
 * This software (modified or not) and binary are used for microcontrollers
 * manufactured by Nanjing Qinheng Microelectronics.
 * Added: bounded fixed/PPS test policy, status API, finite timeouts.
 *******************************************************************************/
#include "usbpd_sink.h"
#include "app_config.h"
#include "board_config.h"
#include "board_power.h"
#include "feature_config.h"
#include "protocol_api.h"
#include "usb_transport.h"
#include "system_port.h"
#include "binary_codec.h"
#include "usbpd_phy.h"
#include "pd_messages.h"
#include <string.h>

#if APP_PD_PHY_VDD_MV != 3300 && APP_PD_PHY_VDD_MV != 5000
#error APP_PD_PHY_VDD_MV_must_be_3300_or_5000
#endif

static usbpd_sink_status_t status;
static usbpd_selection_t pending_selection;
static uint32_t source_pdos[USBPD_MAX_PDOS];
static uint8_t tx_id, last_rx_id, last_rx_valid, want_pps, dirty, force_5v;
static uint8_t attach_cc, attach_samples, detach_samples, cap_attempts, wait_attempts;
static uint8_t initialized;
static uint8_t send_deferred;
static uint8_t refresh_pending;
static uint8_t attach_soft_reset_sent;
static uint8_t keep_output_step;
static uint32_t capabilities_generation;
static uint32_t state_since, last_cc_check, last_pps_request, current_ms;
static uint8_t send_message(uint8_t type,const uint32_t *objects,uint8_t count){
 uint8_t result=usbpd_phy_send(type,objects,count,status.revision,tx_id);send_deferred=result==2;
 if(result==1){tx_id=(tx_id+1)&7;return 1;}return 0;
}
static uint32_t read_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void set_state(usbpd_sink_state_t next)
{
    status.state = next;
    state_since = current_ms;
}
static void clear_contract(void)
{
    keep_output_step=0;
    board_power_disable();
    status.ready = status.is_pps = status.selected_pdo = 0;
    status.contract_mv = status.contract_ma = 0;
}

/* IRQ-local turnaround, independent of SysTick/Delay_Us. The 48 MHz core is
 * required below. Assembly loop keeps timing independent of optimization.
 * Nominal ~30 us including branch/IRQ overhead; verify with a PD analyzer. */

/* Official synchronous PHY handshake, bounded TX and matching GoodCRC waits.
 * On failure at most three attempts, each <=3ms TX + 750us GoodCRC. */

static void reset_protocol(uint8_t detached)
{
    usbpd_phy_reset(detached!=0);
    tx_id = last_rx_valid = 0;
    status.revision = DEF_PD_REVISION_30;
    status.source_pdo_count = status.fallback_5v = 0;
    memset(source_pdos, 0, sizeof(source_pdos));
    clear_contract();
    cap_attempts = wait_attempts = force_5v = 0;
    dirty = 1;
    if (detached) {
        attach_soft_reset_sent=0;
        status.connected = status.cc = 0;
        attach_cc = attach_samples = detach_samples = 0;
        /* CC_PD is a role marker only; external 5.1k Rd is REQUIRED. */

        set_state(USBPD_DETACHED);
    } else {
        set_state(USBPD_WAIT_CAPABILITIES);
        usbpd_phy_receive();
    }
}
/* No transmitted Hard Reset: the MCU is powered from this same VBUS.
 * A reset would deliberately interrupt its own power. Recovery stays local;
 * the already-enabled PHY keeps acknowledging the attached source. */
static void local_recovery(void){reset_protocol(0);state_since=current_ms;}
static void recover(void)
{
    if (usbpd_phy_busy()) return;
    ++status.errors;
    clear_contract();
    tx_id = 0;
    last_rx_valid = 0;
    if (send_message(DEF_TYPE_SOFT_RESET, NULL, 0)) set_state(USBPD_WAIT_SOFT_RESET);
    else if (!send_deferred) local_recovery();
}
/* A live PPS change updates exactly one coordinate, never V and I together. */
static bool small_step(uint16_t mv,uint16_t ma){
    return ((mv==status.contract_mv+20u||mv+20u==status.contract_mv)&&ma==status.contract_ma)
#if EL_CHARGE_GUARD
        ||(mv==status.contract_mv&&ma==status.contract_ma+50u)
#endif
        ;
}
static void request_power(void)
{
    int matched = usbpd_policy_select(source_pdos, status.source_pdo_count,
        force_5v ? 0 : want_pps,
        APP_PD_ENABLE_PPS && status.revision == DEF_PD_REVISION_30,
        force_5v ? 5000u : status.requested_mv, status.requested_ma, &pending_selection);
    dirty = 0;
    if (matched < 0) { recover(); return; }
    status.fallback_5v = (uint8_t)(force_5v || pending_selection.fallback_5v);
    /* A PPS keepalive renews the same valid contract without pulsing MOS off. */
    bool continuous_step=keep_output_step&&status.ready&&status.is_pps&&pending_selection.is_pps&&
        !pending_selection.fallback_5v&&small_step(pending_selection.mv,pending_selection.ma);
    if ((!status.ready || pending_selection.mv != status.contract_mv ||
        pending_selection.ma != status.contract_ma || pending_selection.is_pps != status.is_pps)&&!continuous_step)
        clear_contract();
    if (send_message(DEF_TYPE_REQUEST, &pending_selection.rdo, 1)) {
        last_pps_request = current_ms;
        set_state(USBPD_WAIT_ACCEPT);
    } else if (send_deferred) dirty = 1;
    else recover();
}
static void receive_packet(const uint8_t *data)
{
    uint8_t type = data[0] & 0x1fu;
    uint8_t count = (data[1] >> 4) & 7u;
    uint8_t revision = (data[0] >> 6) & 3u;
    uint8_t id = (data[1] >> 1) & 7u;
    uint8_t i;
    if (last_rx_valid && id == last_rx_id && !(count == 0 && type == DEF_TYPE_SOFT_RESET)) return;
    last_rx_id = id;
    last_rx_valid = 1;
    status.revision = revision >= DEF_PD_REVISION_30 ? DEF_PD_REVISION_30 : DEF_PD_REVISION_20;
    if (data[1] & 0x80u) {
        (void)send_message(status.revision == DEF_PD_REVISION_30 ? DEF_TYPE_NOT_SUPPORT : DEF_TYPE_REJECT, NULL, 0);
        return;
    }
    if (count) { /* Data messages; IDs overlap control messages. */
        if (type == DEF_TYPE_SRC_CAP) {
            for (i = 0; i < count; ++i) source_pdos[i] = read_u32(data + 2u + 4u * i);
            status.source_pdo_count = count;
            ++capabilities_generation;
            cap_attempts = wait_attempts = 0;
            request_power();
        } else if (type == DEF_TYPE_VENDOR_DEFINED) {
            uint32_t vdm = read_u32(data + 2);
            if ((vdm & (1u << 15)) && (vdm & (3u << 6)) == 0) {
                vdm = (vdm & ~(3u << 6)) | (2u << 6); /* Structured VDM NAK. */
                (void)send_message(DEF_TYPE_VENDOR_DEFINED, &vdm, 1);
            }
        }
        return;
    }
    switch (type) {
    case DEF_TYPE_ACCEPT:
        if (status.state == USBPD_WAIT_SOFT_RESET) {
            status.source_pdo_count = 0;
            set_state(USBPD_WAIT_CAPABILITIES);
        } else if (status.state == USBPD_WAIT_ACCEPT) set_state(USBPD_WAIT_PS_RDY);
        break;
    case DEF_TYPE_PS_RDY:
        if (status.state == USBPD_WAIT_PS_RDY) {
            status.contract_mv = pending_selection.mv;
            status.contract_ma = pending_selection.ma;
            status.selected_pdo = pending_selection.index;
            status.is_pps = pending_selection.is_pps;
            status.ready = 1;
            keep_output_step=0;
            ++status.contracts;
            wait_attempts = 0;
            set_state(USBPD_READY);
        }
        break;
    case DEF_TYPE_REJECT:
    case DEF_TYPE_NOT_SUPPORT:
        if (status.state == USBPD_WAIT_ACCEPT) {
            ++status.errors;
            if(keep_output_step)clear_contract();
            if (pending_selection.mv != 5000u || pending_selection.is_pps) {
                force_5v = 1;
                set_state(USBPD_RETRY_WAIT);
            } else recover();
        }
        break;
    case DEF_TYPE_WAIT:
        if (status.state == USBPD_WAIT_ACCEPT) {
            if (++wait_attempts > 2u) {
                if(keep_output_step)clear_contract();
                if (pending_selection.mv == 5000u && !pending_selection.is_pps) { recover(); break; }
                force_5v = 1;
            }
            set_state(USBPD_RETRY_WAIT);
        }
        break;
    case DEF_TYPE_SOFT_RESET:
        tx_id = 0;
        last_rx_valid = 0;
        clear_contract();
        status.source_pdo_count = 0;
        if (send_message(DEF_TYPE_ACCEPT, NULL, 0)) set_state(USBPD_WAIT_CAPABILITIES);
        else local_recovery();
        break;
    case DEF_TYPE_GET_SNK_CAP: {
        uint32_t sink = (5000u / 50u) << 10;
        uint16_t ma = status.requested_ma;
        if (ma > USBPD_MAX_REQUEST_MA) ma = USBPD_MAX_REQUEST_MA;
        sink |= ma / 10u;
        (void)send_message(DEF_TYPE_SNK_CAP, &sink, 1);
        break;
    }
    case DEF_TYPE_PR_SWAP:
    case DEF_TYPE_DR_SWAP:
    case DEF_TYPE_VCONN_SWAP:
        (void)send_message(DEF_TYPE_REJECT, NULL, 0);
        break;
    case DEF_TYPE_GOODCRC:
    case DEF_TYPE_PING: break;
    default:
        (void)send_message(status.revision == DEF_PD_REVISION_30 ? DEF_TYPE_NOT_SUPPORT : DEF_TYPE_REJECT, NULL, 0);
        break;
    }
}

void usbpd_sink_init(void)
{
    memset(&status, 0, sizeof(status));
    memset(&pending_selection,0,sizeof(pending_selection));
    refresh_pending=0;
    initialized = 0;
    current_ms = last_cc_check = 0;
    want_pps = 0;
    status.requested_mv = APP_PD_DEFAULT_MV;
    status.requested_ma = APP_PD_CURRENT_MA;
    if(!usbpd_phy_init()){status.state=USBPD_CLOCK_ERROR;++status.errors;return;}
    reset_protocol(1);
    initialized = 1;
}
void usbpd_sink_process(uint32_t now_ms)
{
    current_ms = now_ms;
    if (!initialized) return;
    uint8_t local_packet[30];uint8_t event=usbpd_phy_poll(now_ms,local_packet);
    if(event==2){++status.errors;reset_protocol(0);}
    else if(event==1){receive_packet(local_packet);usbpd_phy_receive();}
    if ((uint32_t)(now_ms - last_cc_check) >= 5u && !usbpd_phy_busy()) {
        uint8_t bits=usbpd_phy_cc(status.connected!=0);
        uint8_t cc1=bits&1u,cc2=bits&2u;
        uint8_t cc = cc1 ? 1u : (cc2 ? 2u : 0u);
        last_cc_check = now_ms;
        if (!status.connected) {
            if (cc == 0 || cc != attach_cc) attach_samples = 0;
            attach_cc = cc;
            if (cc && ++attach_samples >= 5u) {
                status.connected = 1;
                status.cc = cc;
                usbpd_phy_select(cc);
                set_state(USBPD_WAIT_CAPABILITIES);
                usbpd_phy_receive();
            }
        } else {
            /* Bench fallback: low selected CC for 100ms. Also use calibrated
             * VBUS detection via notify_vbus() on a complete hardware board. */
            if ((status.cc == 1u && !cc1) || (status.cc == 2u && !cc2)) {
                if (++detach_samples >= 20u) { reset_protocol(1); return; }
            } else detach_samples = 0;
        }
    }
    if (usbpd_phy_busy() || !status.connected) return;
    if (refresh_pending && (status.state == USBPD_READY || status.state == USBPD_WAIT_CAPABILITIES)) {
        if(send_message(DEF_TYPE_GET_SRC_CAP, NULL, 0)) refresh_pending=0;
        else if(!send_deferred) {refresh_pending=0;++status.errors;}
    }
    switch (status.state) {
    case USBPD_WAIT_CAPABILITIES:
        if ((uint32_t)(now_ms - state_since) >= 600u) {
            if(cap_attempts==2u&&!attach_soft_reset_sent){
                attach_soft_reset_sent=1;tx_id=0;last_rx_valid=0;
                if(send_message(DEF_TYPE_SOFT_RESET,NULL,0)){set_state(USBPD_WAIT_SOFT_RESET);break;}
            }
            if (++cap_attempts > 3u) set_state(USBPD_NO_CAPABILITIES);
            else {
                if (!send_message(DEF_TYPE_GET_SRC_CAP, NULL, 0)) ++status.errors;
                state_since = now_ms;
            }
        }
        break;
    case USBPD_WAIT_ACCEPT:
    case USBPD_WAIT_SOFT_RESET:
        if ((uint32_t)(now_ms - state_since) >= 100u) {
            if (status.state == USBPD_WAIT_SOFT_RESET) local_recovery();
            else recover();
        }
        break;
    case USBPD_WAIT_PS_RDY:
        if ((uint32_t)(now_ms - state_since) >= 550u) recover();
        break;
    case USBPD_RETRY_WAIT:
        if ((uint32_t)(now_ms - state_since) >= 120u) request_power();
        break;
    case USBPD_READY:
        if (dirty || (status.is_pps && (uint32_t)(now_ms - last_pps_request) >= 5000u)) request_power();
        break;
    default: break;
    }
}
uint8_t usbpd_sink_set_fixed(uint16_t mv, uint16_t ma)
{
    if (mv < BOARD_PD_MIN_MV || mv > BOARD_PD_MAX_MV || mv % 50u || ma < 10u || ma > USBPD_MAX_REQUEST_MA) return 0;
    keep_output_step=0;
    status.requested_mv = mv;
    status.requested_ma = ma;
    want_pps = force_5v = 0;
    dirty = 1;
    return 1;
}
uint8_t usbpd_sink_set_pps(uint16_t mv, uint16_t ma)
{
    if (!APP_PD_ENABLE_PPS || mv < BOARD_PD_MIN_MV || mv > BOARD_PD_MAX_MV || mv % 20u || ma < 50u || ma > USBPD_MAX_REQUEST_MA) return 0;
    keep_output_step=0;
    status.requested_mv = mv;
    status.requested_ma = ma;
    want_pps = 1;
    force_5v = 0;
    dirty = 1;
    return 1;
}
uint8_t usbpd_sink_set_pps_step(uint16_t mv,uint16_t ma){
    if(!status.connected||!status.ready||!status.is_pps||status.fallback_5v||
       status.state!=USBPD_READY||dirty||!small_step(mv,ma))return 0;
    if(!usbpd_sink_set_pps(mv,ma))return 0;
    keep_output_step=1;return 1;
}
const usbpd_sink_status_t *usbpd_sink_get_status(void) { return &status; }
uint32_t usbpd_sink_get_source_pdo(uint8_t position)
{
    if (position == 0 || position > status.source_pdo_count) return 0;
    return source_pdos[position - 1u];
}
void usbpd_sink_notify_vbus(uint16_t mv)
{
    if (initialized && mv < 800u && status.connected) reset_protocol(1);
}
void usbpd_sink_refresh_capabilities(void){
    refresh_pending=1;
    if(status.state==USBPD_NO_CAPABILITIES){cap_attempts=0;set_state(USBPD_WAIT_CAPABILITIES);}
}
uint32_t usbpd_sink_capabilities_generation(void){return capabilities_generation;}
void usbpd_sink_shutdown(void) {
    if(!initialized)return;
    /* End feature activity, not the PD responder. Preserve the 5V contract
     * and ACK source messages after returning to the menu. */
    refresh_pending=0;
    if(status.requested_mv!=5000u||want_pps)(void)usbpd_sink_set_fixed(5000u,1000u);
}
