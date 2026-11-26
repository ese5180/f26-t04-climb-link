/* SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/sys/atomic.h>
#include <string.h>
#include "ble_transport.h"
#include "app_commands.h"
#include "belayer_feedback.h"
#include "fleet_support.h"
#include "imu_input.h"
#ifdef CONFIG_CLIMBLINK_THROAT
#include "throat_input.h"
#endif
#ifdef CONFIG_CLIMBLINK_FOTA
#include "fota_support.h"
#ifndef CONFIG_CLIMBLINK_IMU
#include <hal/nrf_power.h>
#include <zephyr/sys/reboot.h>
#endif
#endif

static const struct device *console = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios);
/* Blue is a brief device-received indication; green normally shows link-ready.
 * The callback runs in the main thread, so a deadline needs no locking. */
static const struct gpio_dt_spec feedback = GPIO_DT_SPEC_GET(DT_ALIAS(led2), gpios);
static int64_t feedback_until;
/* Low-power mode suppresses the green LED and unnecessary idle polling.
 * BLE connection parameters and receive feedback remain unchanged.
 * Volatile on purpose: a restart restores the original visible link indicator. */
static bool low_power;

static bool power_command(const char *data, size_t len, bool remote)
{
    const char *on = "/lowpower on";
    const char *off = "/lowpower off";
    const char *status = "/lowpower";
    bool requested = low_power;
    if (len == strlen(on) && !memcmp(data, on, len)) { requested = true; }
    else if (len == strlen(off) && !memcmp(data, off, len)) { requested = false; }
    else if (!(len == strlen(status) && !memcmp(data, status, len))) { return false; }

    /* Stop the optional IMU before allowing the 100 ms idle wait. */
    if (requested != low_power) {
        int err = imu_input_set_enabled(!requested);
        if (err) {
            printk("POWER change failed: IMU err=%d; mode unchanged\n", err);
            if (remote) { ble_send_text("POWER change failed: IMU; mode unchanged"); }
            return true;
        }
        low_power = requested;
    }

    const char *reply = low_power ? "POWER low: green LED off; idle wait up to 100 ms, RX wakes immediately; BLE active"
                                  : "POWER normal: green link LED on when ready; main loop polls every 10 ms; BLE active";
    printk("%s\n", reply);
    /* The PPK2-powered board has no USB console. Its connected peer can send
     * /send /lowpower on|off and receive this state report over existing BLE. */
    if (remote) { ble_send_text(reply); }
    return true;
}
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
        ble_transport_wake();
    }
}
static void received(enum ble_message_type type, const uint8_t *data, size_t len)
{
    if (type == BLE_MESSAGE_TEXT) {
        if (power_command((const char *)data, len, true)) { return; }
        printk("ID:%s received data %.*s from=%s\n", CONFIG_DEMO_DEVICE_ID, (int)len, (const char *)data, CONFIG_DEMO_PARTNER_ID);
    } else {
        enum app_command command;
        if (!app_command_decode(data, len, &command)) {
            printk("ID:%s received command %s input=%u from=%s\n", CONFIG_DEMO_DEVICE_ID, app_command_name(command), (unsigned int)command, CONFIG_DEMO_PARTNER_ID);
            /* Non-blocking pulse: keep polling BLE while the LED is on.
             * This confirms device reception, not a climber's human ACK. */
            feedback_until = k_uptime_get() + 500;
            belayer_feedback_trigger(command);
        }
    }
}
static void input_line(const char *line)
{
#if defined(CONFIG_CLIMBLINK_FOTA) && !defined(CONFIG_CLIMBLINK_IMU)
    if (!strcmp(line, "/bootloader status")) {
        printk("BOOTLOADER role=%s layout=fota uf2=1\n", CONFIG_DEMO_DEVICE_ID);
        return;
    }
    if (!strcmp(line, "/bootloader")) {
        if (ble_transport_pending()) {
            printk("BOOTLOADER busy: command delivery pending\n");
            return;
        }
        printk("BOOTLOADER entering UF2 mode\n");
        k_sleep(K_MSEC(100));
        /* The factory XIAO UF2 bootloader consumes this GPREGRET value. */
        nrf_power_gpregret_set(NRF_POWER, 0, 0x57);
        sys_reboot(SYS_REBOOT_COLD);
        return;
    }
#endif
    if (power_command(line, strlen(line), false)) { return; }
    if (imu_input_command(line)) { return; }
    if (ble_transport_ota_command(line)) { return; }
    if (fleet_command(line)) { return; }
#ifdef CONFIG_CLIMBLINK_FOTA
    if (fota_command(line)) { return; }
#endif
    /* Local slash commands never go over the radio. Numbers 1-6 are typed
     * business commands; /send escapes a number into ordinary text. */
    if (!strcmp(line, "/status")) {
        printk("current device id: %s\n", CONFIG_DEMO_DEVICE_ID);
        printk("STATUS role=%s link=%s pending=%u self=%s partner=%s\n", IS_ENABLED(CONFIG_DEMO_CENTRAL) ? "central" : "peripheral",
               ble_transport_ready() ? "READY" : "DISCONNECTED", ble_transport_pending(),
               CONFIG_DEMO_DEVICE_ID, CONFIG_DEMO_PARTNER_ID);
        return;
    }
    if (!strcmp(line, "/disconnect")) { ble_transport_disconnect(); return; }
    if (line[0] >= '1' && line[0] <= '6' && line[1] == 0) {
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
    imu_input_init();
    if (!device_is_ready(console)) { return 0; }
    if (gpio_is_ready_dt(&led)) { gpio_pin_configure_dt(&led, GPIO_OUTPUT_INACTIVE); }
    if (gpio_is_ready_dt(&feedback)) { gpio_pin_configure_dt(&feedback, GPIO_OUTPUT_INACTIVE); }
    belayer_feedback_init();
    int console_err = uart_irq_callback_user_data_set(console, console_rx_ready, NULL);
    if (console_err) { printk("Console RX init error=%d\n", console_err); return 0; }
    uart_irq_rx_enable(console);
#ifdef CONFIG_CLIMBLINK_THROAT
    int throat_err = throat_start();
    if (throat_err) { printk("Throat initialization failed: %d\n", throat_err); return throat_err; }
#endif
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
        imu_input_poll();
#ifdef CONFIG_CLIMBLINK_THROAT
        throat_poll();
#endif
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
        if (gpio_is_ready_dt(&led)) { gpio_pin_set_dt(&led, ble_transport_ready() && !low_power); }
        if (gpio_is_ready_dt(&feedback)) {
            gpio_pin_set_dt(&feedback, k_uptime_get() < feedback_until);
        }
        if (low_power && ble_transport_ready() && !ble_transport_pending()) {
            /* Connected idle: up to ten timed wakeups/second instead of ~100.
             * BLE RX and console RX wake immediately via the semaphore. Keep
             * the LED deadline precise and periodically service Fleet/FOTA.
             * Handshake and pending ACKs retain the original 10 ms cadence.
             * This blocks only main; Zephyr's BLE threads/radio keep running. */
            int64_t remaining = feedback_until - k_uptime_get();
            int32_t wait_ms = (remaining > 0 && remaining < 100) ? (int32_t)remaining : 100;
            ble_transport_wait(belayer_feedback_poll(wait_ms));
        } else {
            k_sleep(K_MSEC(belayer_feedback_poll(10)));
        }
    }
}
