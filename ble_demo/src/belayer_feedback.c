/* SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/haptics/drv2605.h>
#include <zephyr/kernel.h>
#include <errno.h>
#include "belayer_feedback.h"
#include "ble_transport.h"
#include "command_colors.h"

#define RGB_NODE DT_NODELABEL(belayer_rgb)

#if DT_NODE_EXISTS(RGB_NODE) && !defined(CONFIG_DEMO_CENTRAL)
static const struct gpio_dt_spec channels[] = {
    GPIO_DT_SPEC_GET(DT_CHILD(RGB_NODE, red), gpios),
    GPIO_DT_SPEC_GET(DT_CHILD(RGB_NODE, green), gpios),
    GPIO_DT_SPEC_GET(DT_CHILD(RGB_NODE, blue), gpios),
};

enum { FLASH_MS = 200, FLASH_PHASES = 3 };
static bool ready;
static uint8_t selected_color;
static uint8_t displayed_color;
static int64_t started_at;

static const struct gpio_dt_spec confirm_button =
    GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), belayer_confirm_gpios);
static struct gpio_callback button_callback;
static bool button_ready, raw_pressed, stable_pressed;
static int64_t button_changed_at;

static void confirm_button_changed(const struct device *port, struct gpio_callback *callback,
                                   uint32_t pins)
{
    ARG_UNUSED(port);
    ARG_UNUSED(callback);
    ARG_UNUSED(pins);
    ble_transport_wake();
}

static int32_t poll_confirm_button(int32_t wait_ms)
{
    if (!button_ready) { return wait_ms; }
    int pressed = gpio_pin_get_dt(&confirm_button);
    if (pressed < 0) { return wait_ms; }

    int64_t now = k_uptime_get();
    if (raw_pressed != (pressed != 0)) {
        raw_pressed = pressed != 0;
        button_changed_at = now;
    }
    if (raw_pressed == stable_pressed) { return wait_ms; }
    if (now - button_changed_at < 30) { return MIN(wait_ms, 10); }

    stable_pressed = raw_pressed;
    if (stable_pressed) {
        int err = ble_transport_confirm_latest();
        if (!err) {
            printk("BELAYER human confirmation submitted\n");
        } else if (err != -ENOENT && err != -ENOTCONN) {
            printk("BELAYER human confirmation failed: %d\n", err);
        }
    }
    return wait_ms;
}

#if DT_NODE_HAS_STATUS(DT_NODELABEL(belayer_haptic), okay) && defined(CONFIG_HAPTICS_DRV2605)
static const struct device *const haptic = DEVICE_DT_GET(DT_NODELABEL(belayer_haptic));
static bool haptic_ready;
static bool vibrating;
/* ROM effect 15 is a finite 750 ms buzz. Stop it at the end of each flash. */
static struct drv2605_rom_data buzz = {
    .trigger = DRV2605_MODE_INTERNAL_TRIGGER,
    .library = DRV2605_LIBRARY_TS2200_A,
    .seq_regs = {15},
};

static void init_haptic(void)
{
    const union drv2605_config_data config = {.rom_data = &buzz};

    if (!device_is_ready(haptic)) {
        printk("BELAYER haptic unavailable (check DRV2605L at I2C address 0x5a)\n");
        return;
    }
    int err = drv2605_haptic_config(haptic, DRV2605_HAPTICS_SOURCE_ROM, &config);
    if (err) {
        printk("BELAYER haptic configuration failed: %d\n", err);
        return;
    }
    haptic_ready = true;
}

static void set_haptic(bool enabled)
{
    if (!haptic_ready || enabled == vibrating) {
        return;
    }

    int err = enabled ? haptics_start_output(haptic) : haptics_stop_output(haptic);
    if (err) {
        printk("BELAYER haptic %s failed: %d\n", enabled ? "start" : "stop", err);
        haptic_ready = false;
        return;
    }
    vibrating = enabled;
}
#else
static void init_haptic(void) {}
static void set_haptic(bool enabled) { ARG_UNUSED(enabled); }
#endif

static void set_color(uint8_t color)
{
    if (color == displayed_color) {
        return;
    }
    for (size_t channel = 0; channel < ARRAY_SIZE(channels); channel++) {
        gpio_pin_set_dt(&channels[channel], (color & BIT(channel)) != 0);
    }
    displayed_color = color;
}

void belayer_feedback_init(void)
{
    button_ready = gpio_is_ready_dt(&confirm_button) &&
        !gpio_pin_configure_dt(&confirm_button, GPIO_INPUT);
    if (button_ready) {
        int pressed = gpio_pin_get_dt(&confirm_button);
        stable_pressed = raw_pressed = pressed > 0;
        gpio_init_callback(&button_callback, confirm_button_changed, BIT(confirm_button.pin));
        button_ready = pressed >= 0 &&
            !gpio_add_callback(confirm_button.port, &button_callback) &&
            !gpio_pin_interrupt_configure_dt(&confirm_button, GPIO_INT_EDGE_BOTH);
    }
    for (size_t channel = 0; channel < ARRAY_SIZE(channels); channel++) {
        if (!gpio_is_ready_dt(&channels[channel]) ||
            gpio_pin_configure_dt(&channels[channel], GPIO_OUTPUT_INACTIVE)) {
            printk("BELAYER RGB init failed on channel %u\n", (unsigned int)channel);
            return;
        }
    }
    ready = true;
    init_haptic();
}

void belayer_feedback_trigger(enum app_command command)
{
    uint8_t color = command_color(command);
    if (!ready || !color) {
        return;
    }
    selected_color = color;
    started_at = k_uptime_get();
    set_color(selected_color);
}

int32_t belayer_feedback_poll(int32_t wait_ms)
{
    wait_ms = poll_confirm_button(wait_ms);
    if (!selected_color) {
        return wait_ms;
    }

    int64_t elapsed = k_uptime_get() - started_at;
    if (elapsed >= FLASH_MS * FLASH_PHASES) {
        selected_color = 0;
        set_color(0);
        set_haptic(false);
        return wait_ms;
    }

    bool active = (elapsed / FLASH_MS) % 2 == 0;
    set_color(active ? selected_color : 0);
    set_haptic(active);
    int32_t until_transition = FLASH_MS - (int32_t)(elapsed % FLASH_MS);
    return MIN(wait_ms, until_transition);
}
#else
void belayer_feedback_init(void) {}

void belayer_feedback_trigger(enum app_command command)
{
    ARG_UNUSED(command);
}

int32_t belayer_feedback_poll(int32_t wait_ms)
{
    return wait_ms;
}
#endif
