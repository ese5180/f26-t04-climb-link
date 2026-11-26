/* SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/haptics/drv2605.h>
#include <zephyr/kernel.h>
#include "belayer_feedback.h"

#define RGB_NODE DT_NODELABEL(belayer_rgb)

#if DT_NODE_EXISTS(RGB_NODE) && !defined(CONFIG_DEMO_CENTRAL)
enum rgb_color {
    RGB_RED = BIT(0),
    RGB_GREEN = BIT(1),
    RGB_BLUE = BIT(2),
};

static const struct gpio_dt_spec channels[] = {
    GPIO_DT_SPEC_GET(DT_CHILD(RGB_NODE, red), gpios),
    GPIO_DT_SPEC_GET(DT_CHILD(RGB_NODE, green), gpios),
    GPIO_DT_SPEC_GET(DT_CHILD(RGB_NODE, blue), gpios),
};
static const uint8_t command_colors[] = {
    [APP_COMMAND_TAKE] = RGB_BLUE,
    [APP_COMMAND_SLACK] = RGB_GREEN | RGB_BLUE,
    [APP_COMMAND_STOP] = RGB_RED,
    [APP_COMMAND_LOWER] = RGB_RED | RGB_BLUE,
    [APP_COMMAND_SAFE] = RGB_GREEN,
    [APP_COMMAND_BEGIN] = RGB_RED | RGB_GREEN,
};

enum { FLASH_MS = 200, FLASH_PHASES = 3 };
static bool ready;
static uint8_t selected_color;
static uint8_t displayed_color;
static int64_t started_at;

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
    if (!ready || (unsigned int)command >= ARRAY_SIZE(command_colors)) {
        return;
    }
    selected_color = command_colors[command];
    started_at = k_uptime_get();
    set_color(selected_color);
}

int32_t belayer_feedback_poll(int32_t wait_ms)
{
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
