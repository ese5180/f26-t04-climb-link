/* SPDX-License-Identifier: Apache-2.0 */
#ifndef BLE_TRANSPORT_H
#define BLE_TRANSPORT_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#define BLE_TEXT_MAX 160
enum ble_message_type { BLE_MESSAGE_TEXT = 1, BLE_MESSAGE_COMMAND = 3 };
/* Callback data is valid only during the call. Runs from ble_transport_poll(). */
typedef void (*ble_receive_cb)(enum ble_message_type type, const uint8_t *data, size_t len);
/* Call APIs from the application main thread; enqueue sensor events from other threads/ISRs. */
int ble_transport_init(ble_receive_cb callback);
void ble_transport_poll(void);
bool ble_transport_ready(void);
bool ble_transport_pending(void);
void ble_transport_disconnect(void);
/* Return 0 when locally queued; receipt is asynchronous. Negative errno on failure. */
int ble_send_text(const char *text);
int ble_transport_send(enum ble_message_type type, const uint8_t *data, size_t len);
#endif
