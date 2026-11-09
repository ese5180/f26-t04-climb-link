/* SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/atomic.h>
#include <string.h>
#include "ble_transport.h"
#include "app_commands.h"
#include "fleet_support.h"
#ifdef CONFIG_CLIMBLINK_FOTA
#include "fota_support.h"
#endif

static const struct device *console = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);
/* Blue is a brief device-received indication; green remains link-ready.
 * The callback runs in the main thread, so a deadline needs no locking. */
static const struct gpio_dt_spec feedback = GPIO_DT_SPEC_GET(DT_ALIAS(led2), gpios);
static int64_t feedback_until;
/* NCS 3.4.0's next-generation CDC driver starts USB OUT transfers when RX
 * interrupts are enabled. poll_in() alone does not start the first transfer.
 * Drain the UART here, but leave parsing and all BLE operations in main(). */
K_MSGQ_DEFINE(console_rx, sizeof(unsigned char), 512, 1);
static atomic_t console_overrun;
static void console_rx_ready(const struct device *dev, void *user_data)
{
    ARG_UNUSED(user_data);
    if (!uart_irq_update(dev)) { return; }
    while (uart_irq_rx_ready(dev)) {
        unsigned char chunk[32];
        int count = uart_fifo_read(dev, chunk, sizeof(chunk));
        if (count <= 0) { break; }
        for (int i = 0; i < count; ++i) {
            if (k_msgq_put(&console_rx, &chunk[i], K_NO_WAIT)) {
                atomic_set(&console_overrun, 1);
            }
        }
    }
}
static void received(enum ble_message_type type, const uint8_t *data, size_t len)
{
    if (type == BLE_MESSAGE_TEXT) {
        printk("ID:%s received data %.*s from=%s\n", CONFIG_DEMO_DEVICE_ID, (int)len, (const char *)data, CONFIG_DEMO_PARTNER_ID);
    } else {
        enum app_command command;
        if (!app_command_decode(data, len, &command)) {
            printk("ID:%s received command %s input=%u from=%s\n", CONFIG_DEMO_DEVICE_ID, app_command_name(command), (unsigned int)command, CONFIG_DEMO_PARTNER_ID);
            /* Non-blocking pulse: keep polling BLE while the LED is on.
             * This confirms device reception, not a climber's human ACK. */
            feedback_until = k_uptime_get() + 500;
        }
    }
}
static void input_line(const char *line)
{
    if (fleet_command(line)) { return; }
#ifdef CONFIG_CLIMBLINK_FOTA
    if (fota_command(line)) { return; }
#endif
    /* Local slash commands never go over the radio. Numbers 1-5 are typed
     * business commands; /send escapes a number into ordinary text. */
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
    fleet_init();
    if (!device_is_ready(console)) { return 0; }
    if (gpio_is_ready_dt(&led)) { gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE); }
    if (gpio_is_ready_dt(&feedback)) { gpio_pin_configure_dt(&feedback, GPIO_OUTPUT_INACTIVE); }
    int console_err = uart_irq_callback_user_data_set(console, console_rx_ready, NULL);
    if (console_err) { printk("Console RX init error=%d\n", console_err); return 0; }
    uart_irq_rx_enable(console);
    int err = ble_transport_init(received);
    if (err) { printk("BT init error=%d\n", err); return 0; }
#ifdef CONFIG_CLIMBLINK_FOTA
    fota_status();
#endif
    char line[BLE_TEXT_MAX + 6 + 1];
    size_t used = 0;
    bool overflow = false;
    while (true) {
        /* Drain queued BLE packets, advance the ID handshake and expire ACKs.
         * All business sends and receive callbacks share this main thread. */
        ble_transport_poll();
        fleet_poll();
#ifdef CONFIG_CLIMBLINK_FOTA
        fota_poll();
#endif
        unsigned char c;
        while (!k_msgq_get(&console_rx, &c, K_NO_WAIT)) {
            /* Never turn dropped USB bytes into a different valid command.
             * Discard buffered data and reject through the next line ending. */
            if (atomic_cas(&console_overrun, 1, 0)) {
                k_msgq_purge(&console_rx);
                used = 0;
                overflow = true;
                printk("INPUT overrun: resend after a newline\n");
                break;
            }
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
        if (gpio_is_ready_dt(&feedback)) {
            gpio_pin_set_dt(&feedback, k_uptime_get() < feedback_until);
        }
        k_sleep(K_MSEC(10));
    }
}
