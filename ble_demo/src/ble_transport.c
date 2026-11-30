/* SPDX-License-Identifier: Apache-2.0
 * Two-board transport prototype. No sensor recognition or human ACK is simulated.
 * API patterns: Zephyr samples/bluetooth/central_hr and peripheral.
 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/atomic.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "ble_transport.h"
#include "app_commands.h"
#ifdef CONFIG_CLIMBLINK_THROAT
#include <bluetooth/services/nus.h>
#include "throat_input.h"
#endif
#include "peer_identity.h"
#include "fleet_support.h"
#if defined(CONFIG_CLIMBLINK_FOTA) && defined(CONFIG_DEMO_CENTRAL)
#include <zephyr/mgmt/mcumgr/transport/smp_bt.h>
#endif
#ifdef CONFIG_CLIMBLINK_FLEET
#include <bluetooth/services/mds.h>
#endif
#ifdef CONFIG_BT_SETTINGS
#include <zephyr/settings/settings.h>
#endif

#define SERVICE_VAL BT_UUID_128_ENCODE(0xe5180001, 0x2026, 0x4000, 0x8000, 0x00000000d004ULL)
#define RX_VAL BT_UUID_128_ENCODE(0xe5180002, 0x2026, 0x4000, 0x8000, 0x00000000d004ULL)
#define TX_VAL BT_UUID_128_ENCODE(0xe5180003, 0x2026, 0x4000, 0x8000, 0x00000000d004ULL)
static struct bt_uuid_128 service_uuid = BT_UUID_INIT_128(SERVICE_VAL);
static struct bt_uuid_128 rx_uuid = BT_UUID_INIT_128(RX_VAL);
static struct bt_uuid_128 tx_uuid = BT_UUID_INIT_128(TX_VAL);
/* Async discovery must not retain BT_UUID_DECLARE compound literals on the stack. */
static struct bt_uuid_16 ccc_uuid = BT_UUID_INIT_16(0x2902);
static struct bt_conn *peer;
static atomic_t ready;
static atomic_t channel_ready;
static bool peer_hello_seen, peer_ack_seen;
static int64_t identity_started, identity_last_sent;
#define FRAME_ID_HELLO 4
#define FRAME_ID_CONFIRM 5
static uint16_t rx_handle, service_end;
static struct bt_gatt_discover_params discovery;
static struct bt_gatt_subscribe_params subscription;
#define LINE_MAX BLE_TEXT_MAX
#define FRAME_MAX 20
#define HEADER_SIZE 6
#define CHUNK_SIZE (FRAME_MAX - HEADER_SIZE)
#define FRAME_DATA 1
#define FRAME_ACK 2
struct packet { uint8_t data[FRAME_MAX]; uint16_t len; };
static char incoming[LINE_MAX + 1];
static enum ble_message_type incoming_type;
static ble_receive_cb receive_callback;
static size_t incoming_len;
static uint32_t incoming_id;
static uint8_t expected_chunk;
K_MSGQ_DEFINE(inbox, sizeof(struct packet), 16, 4);
K_SEM_DEFINE(main_wakeup, 0, 1);

void ble_transport_wake(void) { k_sem_give(&main_wakeup); }

void ble_transport_wait(int32_t timeout_ms)
{
    /* Do not reset the semaphore before waiting: an RX event arriving between
     * draining the queues and this call must still wake the main thread. */
    (void)k_sem_take(&main_wakeup, K_MSEC(timeout_ms));
}
static uint32_t next_id;
static uint32_t pending_id;
/* Zero means there is no command awaiting human acknowledgment. */
static uint32_t latest_received_command;
static uint32_t latest_sent_command;
static int64_t pending_since;
static bool pending;
static bool pending_command;
static atomic_t reset_session;

/* CLIMBER uses one connection: business central OR phone-update peripheral.
 * Persist the operator's choice so a trial-image reboot can reconnect to the
 * phone. No automatic image confirmation or timeout back to business mode. */
static atomic_t ota_mode;
#ifdef CONFIG_CLIMBLINK_THROAT
static atomic_t calibration_mode;
bool throat_phone_mode(void) { return atomic_get(&calibration_mode)!=0; }
static const struct bt_data calibration_ad[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, BT_UUID_NUS_VAL),
};
#endif
static bool phone_role(void)
{
#ifdef CONFIG_CLIMBLINK_THROAT
    if(throat_phone_mode()) return true;
#endif
    return atomic_get(&ota_mode)!=0;
}

#if defined(CONFIG_CLIMBLINK_FOTA) && defined(CONFIG_DEMO_CENTRAL)
#ifdef CONFIG_BT_SMP
/* Store the last successfully paired OTA phone identity, never its key. */
static bt_addr_le_t phone_identity;
static struct k_spinlock phone_identity_lock;
static void remember_phone(const bt_addr_le_t *addr)
{
    k_spinlock_key_t key = k_spin_lock(&phone_identity_lock);
    phone_identity = *addr;
    k_spin_unlock(&phone_identity_lock, key);
}
static void ota_pairing_complete(struct bt_conn *conn, bool bonded)
{
    struct bt_conn_info info;
    if (!bonded || !atomic_get(&ota_mode) || bt_conn_get_info(conn, &info) ||
        info.role != BT_CONN_ROLE_PERIPHERAL) { return; }
    bt_addr_le_t addr = *bt_conn_get_dst(conn);
    remember_phone(&addr);
    if (settings_save_one("climblink_ota/phone", &addr, sizeof(addr))) {
        printk("Could not persist OTA phone identity\n");
    }
}
static struct bt_conn_auth_info_cb ota_pairing_info = { .pairing_complete = ota_pairing_complete };
#endif
#endif
#if defined(CONFIG_CLIMBLINK_FOTA) && defined(CONFIG_BT_SMP)
struct phone_bonds { unsigned int count; bt_addr_le_t last; };
static void count_phone_candidates(const struct bt_bond_info *info, void *context)
{
    struct phone_bonds *bonds = context;
    bonds->count++;
    bonds->last = info->addr;
}
static void forget_phone(void)
{
#ifdef CONFIG_DEMO_CENTRAL
    if (!atomic_get(&ota_mode)) { printk("Enable /ota on first\n"); return; }
#endif
    struct phone_bonds bonds = {0};
    bt_foreach_bond(BT_ID_DEFAULT, count_phone_candidates, &bonds);
    if (!bonds.count) { printk("No saved bonds\n"); return; }
    bt_addr_le_t addr = *BT_ADDR_LE_ANY;
#ifdef CONFIG_DEMO_CENTRAL
    k_spinlock_key_t key = k_spin_lock(&phone_identity_lock);
    addr = phone_identity;
    k_spin_unlock(&phone_identity_lock, key);
#endif
    if (bt_addr_le_eq(&addr, BT_ADDR_LE_ANY) || !bt_le_bond_exists(BT_ID_DEFAULT, &addr)) {
        if (bonds.count != 1) { printk("Phone identity unknown; multiple bonds kept\n"); return; }
        addr = bonds.last;
    }
    int err = bt_unpair(BT_ID_DEFAULT, &addr);
    if (err) { printk("Phone unpair failed: %d\n", err); }
    else { printk("Phone bond removed. Reconnect from Device Manager.\n"); }
}
#endif
#if defined(CONFIG_CLIMBLINK_FOTA) && defined(CONFIG_DEMO_CENTRAL)
static int ota_settings_set(const char *name, size_t len,
                            settings_read_cb read_cb, void *cb_arg)
{
#ifdef CONFIG_BT_SMP
    if (!strcmp(name, "phone")) {
        bt_addr_le_t addr;
        if (len != sizeof(addr)) { return -EINVAL; }
        int rc = read_cb(cb_arg, &addr, sizeof(addr));
        if (rc != sizeof(addr)) { return rc < 0 ? rc : -EINVAL; }
        remember_phone(&addr);
        return 0;
    }
#endif
    if (strcmp(name, "enabled")) { return -ENOENT; }
    if (len != sizeof(uint8_t)) { return -EINVAL; }
    uint8_t enabled;
    int rc = read_cb(cb_arg, &enabled, sizeof(enabled));
    if (rc < 0) { return rc; }
    if (rc != sizeof(enabled) || enabled > 1) { return -EINVAL; }
    atomic_set(&ota_mode, enabled);
    return 0;
}
SETTINGS_STATIC_HANDLER_DEFINE(climblink_ota, "climblink_ota", NULL,
                               ota_settings_set, NULL, NULL);
static const struct bt_data ota_advertising[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, SMP_BT_SVC_UUID_VAL),
};
#endif

static bool enqueue(const void *data, uint16_t len)
{
    if (!len || len > FRAME_MAX) { return false; }
    struct packet p = { .len = len };
    memcpy(p.data, data, len);
    bool queued = k_msgq_put(&inbox, &p, K_NO_WAIT) == 0;
    if (queued) { ble_transport_wake(); }
    return queued;
}
static ssize_t write_rx(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                        const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
    ARG_UNUSED(conn); ARG_UNUSED(attr); ARG_UNUSED(flags);
    /* A phone update session must not inject business messages. */
    if (phone_role()) { return BT_GATT_ERR(BT_ATT_ERR_WRITE_NOT_PERMITTED); }
    if (offset) { return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET); }
    if (!enqueue(buf, len)) { return BT_GATT_ERR(BT_ATT_ERR_INSUFFICIENT_RESOURCES); }
    return len;
}
static void ccc_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
    ARG_UNUSED(attr);
    if (!IS_ENABLED(CONFIG_DEMO_CENTRAL)) {
        atomic_set(&channel_ready, value == BT_GATT_CCC_NOTIFY);
        if (value != BT_GATT_CCC_NOTIFY) { atomic_clear(&ready); }
        printk("CHANNEL %s\n", value == BT_GATT_CCC_NOTIFY ? "READY" : "NOT_READY");
    }
}
BT_GATT_SERVICE_DEFINE(business_service,
    BT_GATT_PRIMARY_SERVICE(&service_uuid),
    BT_GATT_CHARACTERISTIC(&rx_uuid.uuid, BT_GATT_CHRC_WRITE_WITHOUT_RESP,
                           BT_GATT_PERM_WRITE, NULL, write_rx, NULL),
    BT_GATT_CHARACTERISTIC(&tx_uuid.uuid, BT_GATT_CHRC_NOTIFY,
                           BT_GATT_PERM_NONE, NULL, NULL, NULL),
    BT_GATT_CCC(ccc_changed, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE)
);
static int send_frame(const uint8_t *data, size_t len)
{
    if (!atomic_get(&channel_ready) || !peer) { return -ENOTCONN; }
    if (IS_ENABLED(CONFIG_DEMO_CENTRAL)) {
        return bt_gatt_write_without_response(peer, rx_handle, data, len, false);
    }
    return bt_gatt_notify(peer, &business_service.attrs[4], data, len);
}
static uint8_t notified(struct bt_conn *conn, struct bt_gatt_subscribe_params *params,
                        const void *data, uint16_t len)
{
    ARG_UNUSED(conn);
    if (!data) {
        params->value_handle = 0;
        atomic_clear(&ready);
        atomic_clear(&channel_ready);
        return BT_GATT_ITER_STOP;
    }
    if (!enqueue(data, len)) { printk("RX queue full/invalid packet\n"); }
    return BT_GATT_ITER_CONTINUE;
}
static void subscribed(struct bt_conn *conn, uint8_t err,
                       struct bt_gatt_subscribe_params *params)
{
    ARG_UNUSED(conn); ARG_UNUSED(params);
    atomic_set(&channel_ready, err == 0);
    if (err) { atomic_clear(&ready); }
    printk("CHANNEL %s subscribe_err=%u\n", err ? "NOT_READY" : "READY", err);
}
static uint8_t discovered(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                          struct bt_gatt_discover_params *params)
{
    int err;
    if (!attr) { printk("DISCOVERY missing type=%u range=%u-%u\n", params->type, params->start_handle, params->end_handle); return BT_GATT_ITER_STOP; }
    printk("DISCOVERY type=%u handle=%u\n", params->type, attr->handle);
    if (params->type == BT_GATT_DISCOVER_PRIMARY) {
        const struct bt_gatt_service_val *svc = attr->user_data;
        service_end = svc->end_handle;
        params->start_handle = attr->handle + 1;
        params->end_handle = service_end;
        params->uuid = &rx_uuid.uuid;
        params->type = BT_GATT_DISCOVER_CHARACTERISTIC;
    } else if (params->type == BT_GATT_DISCOVER_CHARACTERISTIC) {
        const struct bt_gatt_chrc *ch = attr->user_data;
        if (!bt_uuid_cmp(ch->uuid, &rx_uuid.uuid)) {
            rx_handle = ch->value_handle;
            params->start_handle = ch->value_handle + 1;
            params->uuid = &tx_uuid.uuid;
            err = bt_gatt_discover(conn, params);
            if (err) { printk("DISCOVERY TX error=%d\n", err); }
            return BT_GATT_ITER_STOP;
        }
        subscription.value_handle = ch->value_handle;
        params->start_handle = ch->value_handle + 1;
        params->uuid = &ccc_uuid.uuid;
        params->type = BT_GATT_DISCOVER_DESCRIPTOR;
    } else {
        if (!rx_handle) { printk("DISCOVERY missing RX\n"); return BT_GATT_ITER_STOP; }
        subscription.ccc_handle = attr->handle;
        subscription.value = BT_GATT_CCC_NOTIFY;
        subscription.notify = notified;
        subscription.subscribe = subscribed;
        atomic_set_bit(subscription.flags, BT_GATT_SUBSCRIBE_FLAG_VOLATILE);
        err = bt_gatt_subscribe(conn, &subscription);
        if (err) { printk("SUBSCRIBE error=%d\n", err); }
        return BT_GATT_ITER_STOP;
    }
    err = bt_gatt_discover(conn, params);
    if (err) { printk("DISCOVERY error=%d\n", err); }
    return BT_GATT_ITER_STOP;
}
static void start_radio(struct k_work *work);
K_WORK_DELAYABLE_DEFINE(radio_work, start_radio);
static bool match_ad(struct bt_data *data, void *user)
{
    bool *match = user;
    if (data->type == BT_DATA_UUID128_ALL || data->type == BT_DATA_UUID128_SOME) {
        for (size_t i = 0; i + 16 <= data->data_len; i += 16) {
            if (!memcmp(data->data + i, service_uuid.val, 16)) { *match = true; return false; }
        }
    }
    return true;
}
static void found(const bt_addr_le_t *addr, int8_t rssi, uint8_t type, struct net_buf_simple *ad)
{
    ARG_UNUSED(rssi);
    if (phone_role() || peer || (type != BT_GAP_ADV_TYPE_ADV_IND && type != BT_GAP_ADV_TYPE_ADV_DIRECT_IND)) { return; }
    bool match = false;
    bt_data_parse(ad, match_ad, &match);
    if (!match) { return; }
    int err = bt_le_scan_stop();
    if (!err) { err = bt_conn_le_create(addr, BT_CONN_LE_CREATE_CONN, BT_LE_CONN_PARAM_DEFAULT, &peer); }
    if (err) { printk("CONNECT error=%d\n", err); k_work_reschedule(&radio_work, K_SECONDS(1)); }
}
static const struct bt_data advertising[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, SERVICE_VAL),
};
static const struct bt_data scan_response[] = {
#ifdef CONFIG_CLIMBLINK_FLEET
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, BT_UUID_MDS_VAL),
#endif
    BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME)-1),
};
static void start_radio(struct k_work *work)
{
    ARG_UNUSED(work);
    int err;
    if (peer) {
#if defined(CONFIG_CLIMBLINK_FOTA) && defined(CONFIG_DEMO_CENTRAL)
        struct bt_conn_info info;
        /* Finish disconnecting an old-role connection before starting the new
         * radio mode. The disconnect callback schedules this worker again. */
        if (!bt_conn_get_info(peer, &info) &&
            ((info.role == BT_CONN_ROLE_PERIPHERAL) != phone_role())) {
            bt_conn_disconnect(peer, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
        }
#endif
        return;
    }
#if defined(CONFIG_CLIMBLINK_FOTA) && defined(CONFIG_DEMO_CENTRAL)
#ifdef CONFIG_CLIMBLINK_THROAT
    if(throat_phone_mode()){
        (void)bt_le_scan_stop();
        err=bt_le_adv_start(BT_LE_ADV_CONN_FAST_1,calibration_ad,ARRAY_SIZE(calibration_ad),
                            scan_response,ARRAY_SIZE(scan_response));
        if(err && err!=-EALREADY) k_work_reschedule(&radio_work,K_SECONDS(1));
        return;
    }
#endif
    if (atomic_get(&ota_mode)) {
        (void)bt_le_scan_stop();
        err = bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, ota_advertising,
                             ARRAY_SIZE(ota_advertising),
                             scan_response, ARRAY_SIZE(scan_response));
        printk("OTA mode: advertising CLIMBER for phone updates (error %d).\n", err);
        if (err && err != -EALREADY) { k_work_reschedule(&radio_work, K_SECONDS(1)); }
        return;
    }
    (void)bt_le_adv_stop();
#endif
    if (IS_ENABLED(CONFIG_DEMO_CENTRAL)) {
        err = bt_le_scan_start(BT_LE_SCAN_ACTIVE, found);
    } else {
        err = bt_le_adv_start(BT_LE_ADV_CONN_FAST_1, advertising, ARRAY_SIZE(advertising),
                              scan_response, ARRAY_SIZE(scan_response));
    }
    printk("RADIO %s err=%d\n", IS_ENABLED(CONFIG_DEMO_CENTRAL) ? "SCANNING" : "ADVERTISING", err);
    if (err && err != -EALREADY) { k_work_reschedule(&radio_work, K_SECONDS(1)); }
}
static void connected(struct bt_conn *conn, uint8_t err)
{
    if (err) {
        if (peer) { bt_conn_unref(peer); peer = NULL; }
        printk("CONNECT failed=%u\n", err);
        k_work_reschedule(&radio_work, K_SECONDS(1));
        return;
    }
    if (!peer) { peer = bt_conn_ref(conn); }
    atomic_set(&reset_session, 1);
    printk("CONNECTED\n");
#if defined(CONFIG_CLIMBLINK_FOTA) && defined(CONFIG_DEMO_CENTRAL)
    struct bt_conn_info info;
    if (bt_conn_get_info(conn, &info)) { ble_transport_disconnect(); return; }
    if ((info.role == BT_CONN_ROLE_PERIPHERAL) != phone_role()) {
        ble_transport_disconnect(); return;
    }
    if (info.role == BT_CONN_ROLE_PERIPHERAL) {
        printk("Phone connected. Business communication is paused.\n");
        if (IS_ENABLED(CONFIG_BT_SMP) && atomic_get(&ota_mode)) {
            int rc = bt_conn_set_security(conn, BT_SECURITY_L2);
            printk("OTA security request: rc=%d level=%u\n", rc,
                   (unsigned int)bt_conn_get_security(conn));
        }
        return; /* The phone is not BELAYER: do not run business discovery. */
    }
#endif
    if (IS_ENABLED(CONFIG_DEMO_CENTRAL)) {
        memset(&discovery, 0, sizeof(discovery));
        memset(&subscription, 0, sizeof(subscription));
        rx_handle = 0;
        discovery.uuid = &service_uuid.uuid;
        discovery.func = discovered;
        discovery.start_handle = BT_ATT_FIRST_ATTRIBUTE_HANDLE;
        discovery.end_handle = BT_ATT_LAST_ATTRIBUTE_HANDLE;
        discovery.type = BT_GATT_DISCOVER_PRIMARY;
        int rc = bt_gatt_discover(conn, &discovery);
        if (rc) { printk("DISCOVERY start error=%d\n", rc); }
    }
}
static void disconnected(struct bt_conn *conn, uint8_t reason)
{
#ifdef CONFIG_CLIMBLINK_THROAT
    struct bt_conn_info info;
    if(!bt_conn_get_info(conn,&info) && info.role==BT_CONN_ROLE_PERIPHERAL && !throat_needs_phone())
        atomic_clear(&calibration_mode);
#endif
    ARG_UNUSED(conn);
    atomic_clear(&ready);
    atomic_clear(&channel_ready);
    atomic_set(&reset_session, 1);
    printk("DISCONNECTED reason=0x%02x\n", reason);
    if (peer) { bt_conn_unref(peer); peer = NULL; }
    k_work_reschedule(&radio_work, K_SECONDS(1));
}
#if defined(CONFIG_CLIMBLINK_FOTA) && defined(CONFIG_DEMO_CENTRAL) && defined(CONFIG_BT_SMP)
static void security_changed(struct bt_conn *conn, bt_security_t level, enum bt_security_err err)
{
    if (atomic_get(&ota_mode) && conn == peer) {
        printk("OTA security result: level=%u error=%u\n", (unsigned int)level,
               (unsigned int)err);
    }
}
#endif
BT_CONN_CB_DEFINE(connection_callbacks) = {
    .connected = connected, .disconnected = disconnected,
#if defined(CONFIG_CLIMBLINK_FOTA) && defined(CONFIG_DEMO_CENTRAL) && defined(CONFIG_BT_SMP)
    .security_changed = security_changed,
#endif
};

static int send_identity(uint8_t type)
{
    uint8_t frame[1 + PEER_ID_PAYLOAD_SIZE] = { type };
    int err = peer_identity_encode(frame + 1, CONFIG_DEMO_DEVICE_ID, CONFIG_DEMO_PARTNER_ID);
    return err ? err : send_frame(frame, sizeof(frame));
}
static void reject_identity(void)
{
    printk("pair device rejected: expected %s\n", CONFIG_DEMO_PARTNER_ID);
    atomic_clear(&ready);
    atomic_clear(&channel_ready);
    ble_transport_disconnect();
}
static void process_identity(const struct packet *packet)
{
    if (!peer_identity_matches(packet->data + 1, packet->len - 1,
                               CONFIG_DEMO_DEVICE_ID, CONFIG_DEMO_PARTNER_ID)) {
        reject_identity(); return;
    }
    if (packet->data[0] == FRAME_ID_HELLO) {
        peer_hello_seen = true;
        send_identity(FRAME_ID_CONFIRM);
    } else { peer_ack_seen = true; }
    if (peer_hello_seen && peer_ack_seen && atomic_cas(&ready, 0, 1)) {
#ifdef CONFIG_CLIMBLINK_THROAT
        throat_link_ready();
#endif
        printk("pair device confirmed\n");
        printk("LINK READY self=%s partner=%s\n", CONFIG_DEMO_DEVICE_ID, CONFIG_DEMO_PARTNER_ID);
    }
}
static void process_packet(const struct packet *packet)
{
    const uint8_t *data = packet->data;
    size_t len = packet->len;
    if (data[0] == FRAME_ID_HELLO || data[0] == FRAME_ID_CONFIRM) {
        process_identity(packet); return;
    }
    if (!atomic_get(&ready)) { printk("REJECTED: partner ID not confirmed\n"); return; }
    if (len == 5 && data[0] == FRAME_ACK) {
        uint32_t id = sys_get_le32(data + 1);
        if (pending && pending_id == id) {
            if (pending_command) { fleet_record(FLEET_COMMAND_ACKED); }
            pending = false;
        }
        return;
    }
    if (data[0] == BLE_MESSAGE_HUMAN_ACK) {
        if (IS_ENABLED(CONFIG_DEMO_CENTRAL) && len == 5 &&
            latest_sent_command && sys_get_le32(data + 1) == latest_sent_command) {
            latest_sent_command = 0;
            if (receive_callback) { receive_callback(BLE_MESSAGE_HUMAN_ACK, NULL, 0); }
        }
        return;
    }
    if (len < HEADER_SIZE || (data[0] != BLE_MESSAGE_TEXT && data[0] != BLE_MESSAGE_COMMAND)) {
        printk("REJECTED invalid frame\n"); return;
    }
    uint32_t id = sys_get_le32(data + 1);
    uint8_t index = data[5] & 0x7f;
    bool final = (data[5] & 0x80) != 0;
    if (index == 0) {
        incoming_len = 0;
        incoming_id = id;
        incoming_type = data[0];
        expected_chunk = 0;
    }
    size_t chunk_len = len - HEADER_SIZE;
    if (incoming_id != id || incoming_type != data[0] || index != expected_chunk ||
        incoming_len + chunk_len > LINE_MAX) {
        incoming_len = 0; expected_chunk = 0xff;
        printk("REJECTED incomplete/oversized text\n"); return;
    }
    memcpy(incoming + incoming_len, data + HEADER_SIZE, chunk_len);
    incoming_len += chunk_len;
    expected_chunk++;
    if (!final) { return; }
    if ((incoming_type == BLE_MESSAGE_COMMAND &&
         (incoming_len != 1 || (uint8_t)incoming[0] < 1 || (uint8_t)incoming[0] > APP_COMMAND_BEGIN)) ||
        (incoming_type == BLE_MESSAGE_TEXT && memchr(incoming, 0, incoming_len))) {
        incoming_len = 0; expected_chunk = 0xff;
        printk("REJECTED invalid message\n"); return;
    }
    incoming[incoming_len] = 0;
    if (incoming_type == BLE_MESSAGE_COMMAND) {
        fleet_record(FLEET_COMMAND_RECEIVED);
        if (!IS_ENABLED(CONFIG_DEMO_CENTRAL)) { latest_received_command = id; }
    }
    if (receive_callback) { receive_callback(incoming_type, (const uint8_t *)incoming, incoming_len); }
    uint8_t reply[5] = { FRAME_ACK };
    sys_put_le32(id, reply + 1);
    int err = send_frame(reply, sizeof(reply));
    if (err) { printk("DELIVERY_REPLY failed id=%u err=%d\n", id, err); }
    incoming_len = 0;
    expected_chunk = 0xff;
}
int ble_transport_send(enum ble_message_type type, const uint8_t *data, size_t len)
{
    if (!data || !len || len > BLE_TEXT_MAX ||
        (type != BLE_MESSAGE_TEXT && type != BLE_MESSAGE_COMMAND)) { return -EINVAL; }
    if (type == BLE_MESSAGE_TEXT && memchr(data, 0, len)) { return -EINVAL; }
    if (type == BLE_MESSAGE_COMMAND && (len != 1 || data[0] < 1 || data[0] > APP_COMMAND_BEGIN)) { return -EINVAL; }
    if (!atomic_get(&ready)) { return -ENOTCONN; }
    if (pending) { return -EBUSY; }
    if (++next_id == 0) { ++next_id; }
    uint32_t id = next_id;
    pending_id = id;
    pending_since = k_uptime_get();
    pending = true;
    pending_command = type == BLE_MESSAGE_COMMAND;
    int err = 0;
    for (size_t offset = 0, index = 0; offset < len; index++) {
        uint8_t frame[FRAME_MAX] = {0};
        frame[0] = type;
        size_t chunk = MIN(len - offset, CHUNK_SIZE);
        sys_put_le32(id, frame + 1);
        frame[5] = index | (offset + chunk == len ? 0x80 : 0);
        memcpy(frame + HEADER_SIZE, data + offset, chunk);
        for (int retry = 0; retry < 100; retry++) {
            err = send_frame(frame, HEADER_SIZE + chunk);
            if (err != -ENOMEM && err != -ENOBUFS && err != -EAGAIN) { break; }
            k_sleep(K_MSEC(10));
        }
        if (err) { break; }
        offset += chunk;
    }
    if (err) {
        pending = false;
        if (pending_command) { fleet_record(FLEET_COMMAND_SEND_FAILED); }
    } else if (pending_command) {
        fleet_record(FLEET_COMMAND_SENT);
        if (IS_ENABLED(CONFIG_DEMO_CENTRAL)) { latest_sent_command = id; }
    }
    return err;
}
int ble_transport_confirm_latest(void)
{
    if (!atomic_get(&ready) || atomic_get(&reset_session)) { return -ENOTCONN; }
    if (!latest_received_command) { return -ENOENT; }
    uint8_t frame[5] = { BLE_MESSAGE_HUMAN_ACK };
    sys_put_le32(latest_received_command, frame + 1);
    int err = send_frame(frame, sizeof(frame));
    if (!err) { latest_received_command = 0; }
    return err;
}
int ble_send_text(const char *text)
{
    if (!text) { return -EINVAL; }
    size_t len = strnlen(text, BLE_TEXT_MAX + 1);
    return ble_transport_send(BLE_MESSAGE_TEXT, (const uint8_t *)text, len);
}
bool ble_transport_ready(void) { return atomic_get(&ready) != 0; }
bool ble_transport_pending(void) { return pending; }
void ble_transport_disconnect(void)
{
    if (peer) { bt_conn_disconnect(peer, BT_HCI_ERR_REMOTE_USER_TERM_CONN); }
}
#ifdef CONFIG_CLIMBLINK_THROAT
int throat_set_phone_mode(bool enable)
{
    if (atomic_get(&ota_mode)) { return -EPERM; }
    if (pending) { return -EBUSY; }
    if (atomic_set(&calibration_mode, enable) != enable) {
        atomic_clear(&ready);
        atomic_set(&reset_session, 1);
        if (peer) {
            ble_transport_disconnect();
        } else {
            (void)bt_le_adv_stop();
            k_work_reschedule(&radio_work, K_NO_WAIT);
        }
    }
    return 0;
}
#endif

bool ble_transport_ota_command(const char *line)
{
#if defined(CONFIG_CLIMBLINK_FOTA) && defined(CONFIG_BT_SMP)
    if (!strcmp(line, "/unpair phone")) {
        forget_phone();
        return true;
    }
#endif
#if defined(CONFIG_CLIMBLINK_FOTA) && defined(CONFIG_DEMO_CENTRAL)
#ifdef CONFIG_CLIMBLINK_THROAT
    if(throat_phone_mode() && !strcmp(line,"/ota on")){
        printk("Exit /cal mode first.\n"); return true;
    }
#endif
    if (strcmp(line, "/ota") && strcmp(line, "/ota on") && strcmp(line, "/ota off")) {
        return false;
    }
    if (strcmp(line, "/ota")) {
        if (pending) {
            printk("OTA mode unchanged: wait for the pending command to finish.\n");
            return true;
        }
        uint8_t enabled = !strcmp(line, "/ota on");
        int err = settings_save_one("climblink_ota/enabled", &enabled, sizeof(enabled));
        if (err) { printk("Unable to save OTA mode (error %d).\n", err); return true; }
        if (atomic_get(&ota_mode) != enabled) {
            atomic_set(&ota_mode, enabled);
#ifdef CONFIG_CLIMBLINK_THROAT
            if(!enabled && throat_needs_phone()) atomic_set(&calibration_mode,1);
#endif
            atomic_clear(&ready);
            atomic_clear(&channel_ready);
            atomic_set(&reset_session, 1);
            /* Always end the previous session, even if the operator toggles
             * on/off faster than radio_work runs. Never reuse cleared GATT state. */
            ble_transport_disconnect();
            k_work_reschedule(&radio_work, K_NO_WAIT);
        }
    }
    printk("OTA mode: %s. Use /ota on for phone updates; /ota off for BELAYER communication.\n",
           atomic_get(&ota_mode) ? "Enabled (saved across restart)" : "Disabled");
    return true;
#else
    ARG_UNUSED(line);
    return false;
#endif
}
int ble_transport_init(ble_receive_cb callback)
{
    uint8_t identity[PEER_ID_PAYLOAD_SIZE];
    if (peer_identity_encode(identity, CONFIG_DEMO_DEVICE_ID, CONFIG_DEMO_PARTNER_ID) ||
        !strcmp(CONFIG_DEMO_DEVICE_ID, CONFIG_DEMO_PARTNER_ID)) { return -EINVAL; }
    printk("current device id: %s\n", CONFIG_DEMO_DEVICE_ID);
    printk("expected partner id: %s\n", CONFIG_DEMO_PARTNER_ID);
    receive_callback = callback;
    int err = bt_enable(NULL);
    if (err) { return err; }
#if defined(CONFIG_CLIMBLINK_FOTA) && defined(CONFIG_DEMO_CENTRAL) && defined(CONFIG_BT_SMP)
    err = bt_conn_auth_info_cb_register(&ota_pairing_info);
#endif
    if (err) { return err; }
#ifdef CONFIG_BT_SETTINGS
    /* Restore identity and bond keys AFTER bt_enable and BEFORE advertising.
     * Otherwise a phone retains a key the rebooted device has forgotten.
     * Non-FOTA builds do not enable BT_SETTINGS and keep their original path. */
    err = settings_load();
    if (err) { printk("Unable to restore Bluetooth pairing settings (error %d).\n", err); }
    else { printk("Bluetooth pairing settings loaded.\n"); }
    if (err) { return err; }
#endif
#ifdef CONFIG_CLIMBLINK_THROAT
    atomic_set(&calibration_mode,throat_needs_phone() && !atomic_get(&ota_mode));
#endif
    k_work_reschedule(&radio_work, K_NO_WAIT);
    return 0;
}
void ble_transport_poll(void)
{
    if (atomic_cas(&reset_session, 1, 0)) {
        if (pending) {
            printk("DELIVERY_UNKNOWN connection changed id=%u\n", pending_id);
            if (pending_command) { fleet_record(FLEET_COMMAND_DELIVERY_UNKNOWN); }
        }
        pending = false;
        latest_received_command = 0;
        latest_sent_command = 0;
        peer_hello_seen = false;
        peer_ack_seen = false;
        identity_started = 0;
        identity_last_sent = 0;
        incoming_len = 0;
        expected_chunk = 0xff;
        k_msgq_purge(&inbox);
    }
    struct packet p;
    while (!k_msgq_get(&inbox, &p, K_NO_WAIT)) { process_packet(&p); }
    if (atomic_get(&channel_ready) && !atomic_get(&ready)) {
        int64_t now = k_uptime_get();
        if (!identity_started) { identity_started = now; }
        if (now - identity_started > 5000) {
            printk("pair device rejected: ID confirmation timeout\n");
            atomic_clear(&channel_ready);
            ble_transport_disconnect();
        } else if (!identity_last_sent || now - identity_last_sent >= 500) {
            send_identity(FRAME_ID_HELLO);
            identity_last_sent = now;
        }
    }
    if (pending && k_uptime_get() - pending_since > 3000) {
        if (pending_command) { fleet_record(FLEET_COMMAND_ACK_TIMEOUT); }
        printk("DELIVERY_UNKNOWN timeout id=%u (do not assume not received)\n", pending_id);
        pending = false;
    }
}
