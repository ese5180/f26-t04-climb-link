/* Assignment 3.6 diagnostics. BLE transport/export is provided by Nordic MDS. */
#include <zephyr/kernel.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/reboot.h>
#include <hal/nrf_power.h>
#include <memfault/core/platform/device_info.h>
#include <memfault/core/reboot_tracking.h>
#include <memfault/metrics/metrics.h>
#include <memfault/panics/assert.h>
#include <memfault/panics/coredump.h>
#include <memfault_ncs.h>
#include <string.h>
#include "ble_transport.h"
#include "fleet_support.h"

static atomic_t events[FLEET_EVENT_COUNT];
static atomic_t business_link_ready;

BUILD_ASSERT(IS_ENABLED(CONFIG_BT_MDS), "Fleet diagnostics require MDS export");
BUILD_ASSERT(IS_ENABLED(CONFIG_MEMFAULT_METRICS_DEFAULT_SET_ENABLE),
             "Assignment requires Zephyr default metrics");
#ifdef CONFIG_CLIMBLINK_CLOUD_OTA
BUILD_ASSERT(IS_ENABLED(CONFIG_MEMFAULT_MCUMGR_GRP) &&
             IS_ENABLED(CONFIG_MCUMGR_TRANSPORT_BT_PERM_RW_ENCRYPT),
             "Cloud metadata requires the official group over encrypted BLE SMP");
#endif

void fleet_record(enum fleet_event event)
{
    if ((unsigned int)event < FLEET_EVENT_COUNT) { atomic_inc(&events[event]); }
}

static bool usb_vbus_present(void)
{
    /* VBUS detection is a physical supply-status measurement, NOT battery SoC.
     * Do not infer battery presence, remaining capacity or charging from it. */
    return nrf_power_usbregstatus_vbusdet_get(NRF_POWER);
}

/* Called by the SDK heartbeat work item. atomic_set() returns the old value,
 * so an event arriving during collection belongs to exactly one interval.
 * Zephyr default metrics are collected separately by the SDK's own hook. */
void memfault_metrics_heartbeat_collect_data(void)
{
    memfault_ncs_metrics_collect_data();
    MEMFAULT_METRIC_SET_UNSIGNED(climb_commands_sent,
                                atomic_set(&events[FLEET_COMMAND_SENT], 0));
    MEMFAULT_METRIC_SET_UNSIGNED(climb_commands_received,
                                atomic_set(&events[FLEET_COMMAND_RECEIVED], 0));
    MEMFAULT_METRIC_SET_UNSIGNED(climb_commands_acked,
                                atomic_set(&events[FLEET_COMMAND_ACKED], 0));
    MEMFAULT_METRIC_SET_UNSIGNED(climb_ack_timeouts,
                                atomic_set(&events[FLEET_COMMAND_ACK_TIMEOUT], 0));
    MEMFAULT_METRIC_SET_UNSIGNED(climb_delivery_unknown,
                                atomic_set(&events[FLEET_COMMAND_DELIVERY_UNKNOWN], 0));
    MEMFAULT_METRIC_SET_UNSIGNED(climb_send_failures,
                                atomic_set(&events[FLEET_COMMAND_SEND_FAILED], 0));
    MEMFAULT_METRIC_SET_UNSIGNED(climb_usb_vbus_present, usb_vbus_present());
    MEMFAULT_METRIC_SET_UNSIGNED(climb_business_link_ready,
                                atomic_get(&business_link_ready));
#ifdef CONFIG_CLIMBLINK_THROAT
    MEMFAULT_METRIC_SET_UNSIGNED(climb_voice_recognized,
                                atomic_set(&events[FLEET_VOICE_RECOGNIZED], 0));
    MEMFAULT_METRIC_SET_UNSIGNED(climb_voice_unknown,
                                atomic_set(&events[FLEET_VOICE_UNKNOWN], 0));
#ifndef CONFIG_CLIMBLINK_VOICE_DIRECT
    MEMFAULT_METRIC_SET_UNSIGNED(climb_voice_nod_confirmed,
                                atomic_set(&events[FLEET_VOICE_NOD_CONFIRMED], 0));
    MEMFAULT_METRIC_SET_UNSIGNED(climb_voice_confirm_timeouts,
                                atomic_set(&events[FLEET_VOICE_CONFIRM_TIMEOUT], 0));
    MEMFAULT_METRIC_SET_UNSIGNED(climb_preview_nod_confirmed,
                                atomic_set(&events[FLEET_PREVIEW_NOD_CONFIRMED], 0));
    MEMFAULT_METRIC_SET_UNSIGNED(climb_preview_confirm_timeouts,
                                atomic_set(&events[FLEET_PREVIEW_CONFIRM_TIMEOUT], 0));
#endif
#endif
}

static void status(void)
{
    sMemfaultDeviceInfo info;
    memfault_platform_get_device_info(&info);
    printk("FLEET serial=%s hardware=%s software=%s version=%s\n",
           info.device_serial, info.hardware_version, info.software_type, info.software_version);
    printk("FLEET cloud OTA metadata=%s; cloud release availability is checked by phone\n",
           IS_ENABLED(CONFIG_CLIMBLINK_CLOUD_OTA) ? "enabled (MCUmgr group 128)" : "disabled");
    printk("FLEET USB VBUS=%s (battery SoC/charging not measured)\n",
           usb_vbus_present() ? "present" : "absent");
    sMfltRebootReason reason;
    /* Memfault captures and clears hardware RESETREAS during system init.
     * Read its saved reason instead of reading an already-cleared register. */
    if (!memfault_reboot_tracking_get_reboot_reason(&reason)) {
        printk("FLEET reboot hardware=0x%x prior=0x%x\n",
               (unsigned int)reason.reboot_reg_reason,
               (unsigned int)reason.prior_stored_reason);
    } else { printk("FLEET reboot reason unavailable\n"); }
    size_t size = 0;
    bool valid = memfault_coredump_has_valid_coredump(&size);
    printk("FLEET coredump=%s bytes=%u storage=noinit-RAM\n",
           valid ? "pending" : "none", (unsigned int)size);
    printk("FLEET export=MDS heartbeat=%us; forwarding requires phone + Internet\n",
           CONFIG_MEMFAULT_METRICS_HEARTBEAT_INTERVAL_SECS);
    printk("FLEET current interval: sent=%ld received=%ld acked=%ld timeouts=%ld unknown=%ld failed=%ld\n",
           (long)atomic_get(&events[FLEET_COMMAND_SENT]),
           (long)atomic_get(&events[FLEET_COMMAND_RECEIVED]),
           (long)atomic_get(&events[FLEET_COMMAND_ACKED]),
           (long)atomic_get(&events[FLEET_COMMAND_ACK_TIMEOUT]),
           (long)atomic_get(&events[FLEET_COMMAND_DELIVERY_UNKNOWN]),
           (long)atomic_get(&events[FLEET_COMMAND_SEND_FAILED]));
}

void fleet_init(void)
{
    /* SDK SYS_INIT already initialized reboot tracking, metrics and coredumps.
     * Do not initialize them a second time or discard pending diagnostics. */
    status();
}

void fleet_poll(void)
{
    /* Transport's ready flag is sampled in main; the heartbeat callback only
     * reads this atomic snapshot and never accesses transport session state. */
    atomic_set(&business_link_ready, ble_transport_ready());
}

bool fleet_command(const char *line)
{
    if (!strcmp(line, "/fleet")) { status(); return true; }
    if (!strcmp(line, "/fleet heartbeat")) {
        /* Serializes a real heartbeat; never sends fake counters. */
        memfault_metrics_heartbeat_debug_trigger();
        printk("FLEET heartbeat requested; check cloud after MDS forwarding\n");
        return true;
    }
    if (!strcmp(line, "/fleet crash ASSERT") || !strcmp(line, "/fleet reboot CONFIRM")) {
#ifdef CONFIG_CLIMBLINK_FLEET_DEMO_COMMANDS
        size_t size;
        if (memfault_coredump_has_valid_coredump(&size)) {
            printk("FLEET export pending coredump before another demo reset\n");
            return true;
        }
        if (ble_transport_ready()) {
            printk("FLEET disconnect business partner before demo reset\n");
            return true;
        }
        if (!strcmp(line, "/fleet crash ASSERT")) {
            printk("FLEET deliberate assertion for coredump demonstration\n");
            MEMFAULT_ASSERT(0);
        } else {
            printk("FLEET deliberate user-requested reboot\n");
            MEMFAULT_REBOOT_MARK_RESET_IMMINENT(kMfltRebootReason_UserReset);
            sys_reboot(SYS_REBOOT_COLD);
        }
#else
        printk("FLEET demo resets disabled; build with -FleetDemo to enable\n");
#endif
        return true;
    }
    if (!strncmp(line, "/fleet", 6)) {
        printk("FLEET commands: /fleet | /fleet heartbeat | /fleet crash ASSERT | /fleet reboot CONFIRM\n");
        return true;
    }
    return false;
}
