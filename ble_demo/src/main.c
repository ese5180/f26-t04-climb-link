/* SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/gpio.h>
#include <string.h>
#include "ble_transport.h"
#include "app_commands.h"

static const struct device *console = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);
static void received(enum ble_message_type type, const uint8_t *data, size_t len)
{
    if (type == BLE_MESSAGE_TEXT) {
        printk("ID:%s received data %.*s from=%s\n", CONFIG_DEMO_DEVICE_ID, (int)len, (const char *)data, CONFIG_DEMO_PARTNER_ID);
    } else {
        enum app_command command;
        if (!app_command_decode(data, len, &command)) {
            printk("ID:%s received command %s input=%u from=%s\n", CONFIG_DEMO_DEVICE_ID, app_command_name(command), (unsigned int)command, CONFIG_DEMO_PARTNER_ID);
            /* Future integration point: LED/haptic feedback for this command. */
        }
    }
}
static void input_line(const char *line)
{
    if (!strcmp(line, "/status")) {
        printk("current device id: %s\n", CONFIG_DEMO_DEVICE_ID);
        printk("STATUS role=%s link=%s pending=%u self=%s partner=%s\n", IS_ENABLED(CONFIG_DEMO_CENTRAL) ? "central" : "peripheral",
               ble_transport_ready() ? "READY" : "DISCONNECTED", ble_transport_pending(),
               CONFIG_DEMO_DEVICE_ID, CONFIG_DEMO_PARTNER_ID);
        return;
    }
    if (!strcmp(line, "/disconnect")) { ble_transport_disconnect(); return; }
    if (line[0] >= '1' && line[0] <= '5' && line[1] == 0) {
        unsigned int input = line[0] - '0';
        enum app_command command;
        app_command_from_input(input, &command);
        int err = app_send_input(input);
        if (!err) { printk("ID:%s command %s sent input=%u\n", CONFIG_DEMO_DEVICE_ID, app_command_name(command), input); }
        else { printk("ID:%s command %s send failed err=%d\n", CONFIG_DEMO_DEVICE_ID, app_command_name(command), err); }
        return;
    }
    /* Escape numeric inputs and local commands to preserve generic text access. */
    const char *text = !strncmp(line, "/send ", 6) ? line + 6 : line;
    int err = ble_send_text(text);
    if (!err) { printk("ID:%s data %s sent\n", CONFIG_DEMO_DEVICE_ID, text); }
    else { printk("ID:%s data %s send failed err=%d\n", CONFIG_DEMO_DEVICE_ID, text, err); }
}
int main(void)
{
    if (!device_is_ready(console)) { return 0; }
    if (gpio_is_ready_dt(&led)) { gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE); }
    int err = ble_transport_init(received);
    if (err) { printk("BT init error=%d\n", err); return 0; }
    char line[BLE_TEXT_MAX + 6 + 1];
    size_t used = 0;
    bool overflow = false;
    while (true) {
        ble_transport_poll();
        unsigned char c;
        while (!uart_poll_in(console, &c)) {
            if (c == '\n' || c == '\r') {
                if (overflow) { printk("INPUT rejected: maximum 160 data bytes per line\n"); }
                else if (used) {
                    line[used] = 0;
                    size_t payload_len = !strncmp(line, "/send ", 6) ? used - 6 : used;
                    if (payload_len > BLE_TEXT_MAX) { printk("INPUT rejected: maximum 160 data bytes per line\n"); }
                    else { input_line(line); }
                }
                used = 0; overflow = false;
            } else if (c >= 32 || c == '\t') {
                if (used < sizeof(line)-1) { line[used++] = c; } else { overflow = true; }
            } else { overflow = true; }
        }
        if (gpio_is_ready_dt(&led)) { gpio_pin_set_dt(&led, ble_transport_ready()); }
        k_sleep(K_MSEC(10));
    }
}
