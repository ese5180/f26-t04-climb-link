/* FOTA diagnostics. No automatic confirmation: test images must prove healthy
 * before the operator confirms them, allowing a rollback demonstration. */
#include <zephyr/kernel.h>
#include <zephyr/dfu/mcuboot.h>
#include <zephyr/storage/flash_map.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/mgmt/mcumgr/transport/smp_bt.h>
#include <string.h>
#include "fota_support.h"
#ifdef CONFIG_CLIMBLINK_FLEET
#include <bluetooth/services/mds.h>
#endif

/* Catch unmet Kconfig dependencies even if a local SDK tolerates warnings. */
BUILD_ASSERT(IS_ENABLED(CONFIG_MCUMGR_TRANSPORT_BT) && IS_ENABLED(CONFIG_MCUMGR_GRP_IMG),
             "FOTA requires an active BLE SMP transport and image management group");

static void count_bond(const struct bt_bond_info *info, void *user_data)
{
    ARG_UNUSED(info);
    (*(unsigned int *)user_data)++;
}

void fota_status(void)
{
    struct mcuboot_img_header header;
    int err = boot_read_bank_header(PARTITION_ID(slot0_partition), &header, sizeof(header));
    if (!err) {
        printk("Firmware version: %u.%u.%u\n", header.h.v1.sem_ver.major,
               header.h.v1.sem_ver.minor, header.h.v1.sem_ver.revision);
        if (boot_is_img_confirmed()) {
            printk("Status: Confirmed. This version will be kept after restart.\n");
        } else {
            printk("Status: Trial. Restarting before confirmation will roll back to the previous version.\n");
            printk("After checking that the device works, send /confirm to keep this version.\n");
        }
    } else { printk("Unable to read firmware version (error %d).\n", err); }
}

static void fota_diagnostics(void)
{
    /* Keep technical details out of /version. Counts do not expose bond keys
     * and enabling persistence is not itself proof of successful reconnection. */
    unsigned int bonds = 0;
    bt_foreach_bond(BT_ID_DEFAULT, count_bond, &bonds);
    printk("Remembered Bluetooth devices: %u\n", bonds);
    printk("Pairing storage across restarts: %s\n",
           IS_ENABLED(CONFIG_BT_SETTINGS) ? "Enabled" : "Disabled");
    const struct flash_area *area;
    int err = flash_area_open(PARTITION_ID(slot1_partition), &area);
    if (!err) {
        printk("External update storage: %s (%s)\n", area->fa_dev->name,
               flash_area_device_is_ready(area) ? "Ready" : "Not ready");
        printk("Update slot capacity: %lu KiB; offset: 0x%lx\n",
               (unsigned long)area->fa_size / 1024, (unsigned long)area->fa_off);
        flash_area_close(area);
    } else { printk("Unable to open external update storage (error %d).\n", err); }
}

bool fota_command(const char *line)
{
    if (!strcmp(line, "/version")) { fota_status(); return true; }
    if (!strcmp(line, "/diag")) { fota_diagnostics(); return true; }
    if (!strcmp(line, "/confirm")) {
        /* Explicit human decision after health/business checks, not boot-time. */
        int err = boot_write_img_confirmed();
        if (!err) {
            printk("Firmware confirmed successfully. This version will be kept after restart.\n");
        } else {
            printk("Firmware confirmation failed (error %d). Check /version before restarting.\n", err);
        }
        return true;
    }
    return false;
}

void fota_poll(void)
{
    /* BELAYER adds the SMP discovery UUID to its existing scan response.
     * CLIMBER's explicit /ota mode owns its separate SMP-only advertisement
     * in ble_transport.c; never rewrite that as a business advertisement. */
    static int64_t next_attempt;
    if (IS_ENABLED(CONFIG_DEMO_CENTRAL) || k_uptime_get() < next_attempt) { return; }
    next_attempt = k_uptime_get() + 1000;
    const struct bt_data ad[] = {
        BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
        BT_DATA_BYTES(BT_DATA_UUID128_ALL,
            BT_UUID_128_ENCODE(0xe5180001, 0x2026, 0x4000, 0x8000, 0x00000000d004ULL)),
    };
    const struct bt_data sd[] = {
#ifdef CONFIG_CLIMBLINK_FLEET
        /* Legacy scan response fits one 128-bit UUID plus BELAYER's name.
         * MDS advertises diagnostic forwarding; SMP remains discoverable by
         * GATT service discovery when this optional fleet profile is used. */
        BT_DATA_BYTES(BT_DATA_UUID128_ALL, BT_UUID_MDS_VAL),
#else
        BT_DATA_BYTES(BT_DATA_UUID128_ALL, SMP_BT_SVC_UUID_VAL),
#endif
        BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME)-1),
    };
    /* A stopped advertiser returns an error; retry after the next disconnect. */
    (void)bt_le_adv_update_data(ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
}
