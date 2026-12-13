/* SPDX-License-Identifier: Apache-2.0 */
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <errno.h>
#include "ble_transport.h"
#include "command_colors.h"
#include "fleet_support.h"
#include "voice_confirmation.h"

#define RGB_NODE DT_NODELABEL(climber_rgb)
static const struct gpio_dt_spec channels[] = {
    GPIO_DT_SPEC_GET(DT_CHILD(RGB_NODE, red), gpios),
    GPIO_DT_SPEC_GET(DT_CHILD(RGB_NODE, green), gpios),
    GPIO_DT_SPEC_GET(DT_CHILD(RGB_NODE, blue), gpios),
};
static const struct device *const console = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));

static bool ready;
static int init_error;
static int64_t human_ack_until;
enum { WINDOW_MS = 3000 };
#ifdef CONFIG_CLIMBLINK_VOICE_DIRECT
static enum app_command displayed_command;
static int64_t display_until;
static bool human_ack_queued;
#else
static const struct device *const imu = DEVICE_DT_GET(DT_NODELABEL(lsm6ds3tr_c));
enum nod_phase { START_NEUTRAL, HEAD_DOWN, RETURN_NEUTRAL };
enum { SAMPLE_MS = 20, HOLD_MS = 80, INVALID_RESET_MS = 80 };
static enum app_command pending;
static bool pending_from_voice;
static enum nod_phase phase;
static bool filtering;
static int32_t filtered_y, filtered_z;
static int64_t deadline, next_sample, held_since, ignore_speech_through;
static int64_t invalid_since;
static int64_t capture_started, capture_next;
#endif

void voice_confirmation_reply(const char *message)
{
    while (*message) {
        uart_poll_out(console, *message++);
    }
    uart_poll_out(console, '\r');
    uart_poll_out(console, '\n');
}

void voice_confirmation_status(void)
{
    char status[112];
#ifdef CONFIG_CLIMBLINK_VOICE_DIRECT
    snprintk(status, sizeof(status), "PREVIEW ready=%d init_err=%d link=%d mode=direct display=%s",
             ready, init_error, ble_transport_ready(),
             displayed_command ? app_command_name(displayed_command) : "none");
#else
    snprintk(status, sizeof(status), "PREVIEW ready=%d init_err=%d link=%d pending=%s phase=%d axis=yz",
             ready, init_error, ble_transport_ready(),
             pending ? app_command_name(pending) : "none", phase);
#endif
    voice_confirmation_reply(status);
}

static int set_color(unsigned int color)
{
    int result = 0;
    for (size_t i = 0; i < ARRAY_SIZE(channels); i++) {
        int err = gpio_pin_set_dt(&channels[i], (color & BIT(i)) != 0);
        if (err && !result) { result = err; }
    }
    return result;
}

void voice_confirmation_human_ack(void)
{
    voice_confirmation_reply("HUMAN ACK: BELAYER button pressed.");
    /* Keep the pending command's color visible while the wearer is confirming it. */
#ifdef CONFIG_CLIMBLINK_VOICE_DIRECT
    if (displayed_command) {
        human_ack_queued = true;
        return;
    }
#else
    if (pending) { return; }
#endif
    if (ready && !set_color(RGB_GREEN)) {
        human_ack_until = k_uptime_get() + 1000;
    }
}

void voice_confirmation_init(void)
{
    for (size_t i = 0; i < ARRAY_SIZE(channels); i++) {
        init_error = gpio_is_ready_dt(&channels[i]) ?
            gpio_pin_configure_dt(&channels[i], GPIO_OUTPUT_INACTIVE) : -ENODEV;
        if (init_error) {
            printk("VOICE confirmation RGB unavailable\n");
            return;
        }
    }
#ifdef CONFIG_CLIMBLINK_VOICE_DIRECT
    ready = true;
#else
    /* The board powers the IMU at boot. Allow the rail to settle first. */
    k_sleep(K_MSEC(50));
    const struct sensor_value rate = { .val1 = 104 };
    int err = device_init(imu);
    if (!err) {
        err = sensor_attr_set(imu, SENSOR_CHAN_ACCEL_XYZ, SENSOR_ATTR_SAMPLING_FREQUENCY, &rate);
    }
    ready = err == 0;
    init_error = err;
    if (!ready) { printk("VOICE confirmation IMU unavailable: %d\n", err); }
#endif
}

#ifdef CONFIG_CLIMBLINK_VOICE_DIRECT
void voice_confirmation_note_direct_send(void)
{
    human_ack_queued = false;
}

bool voice_confirmation_pending(void)
{
    return false;
}

int voice_confirmation_request(enum app_command command)
{
    unsigned int color = command_color(command);
    if (!color) { return -EINVAL; }
    if (!ready) { return -ENODEV; }
    int err = app_send_command(command);
    if (err) { return err; }

    human_ack_until = 0;
    human_ack_queued = false;
    display_until = k_uptime_get() + WINDOW_MS;
    displayed_command = command;
    if (set_color(color)) {
        voice_confirmation_reply("VOICE DIRECT submitted; RGB update failed.");
    } else {
        char message[64];
        snprintk(message, sizeof(message), "VOICE DIRECT %s submitted over BLE.", app_command_name(command));
        voice_confirmation_reply(message);
    }
    return 0;
}

void voice_confirmation_offer(enum app_command command, int64_t speech_ms)
{
    ARG_UNUSED(speech_ms);
    int err = voice_confirmation_request(command);
    if (err) {
        char message[64];
        snprintk(message, sizeof(message), "VOICE DIRECT %s unsent: %d", app_command_name(command), err);
        voice_confirmation_reply(message);
    }
}
#else
void voice_confirmation_capture(void)
{
    if (!ready || pending || capture_started) {
        voice_confirmation_reply("IMU_CAPTURE unavailable or busy");
        return;
    }
    capture_next = capture_started = k_uptime_get();
    voice_confirmation_reply("IMU_CAPTURE BEGIN t_ms,x_mg,y_mg,z_mg");
}

bool voice_confirmation_pending(void)
{
    return pending != 0 || capture_started != 0;
}

static int start_confirmation(enum app_command command, bool from_voice)
{
    unsigned int color = command_color(command);
    if (!color) { return -EINVAL; }
    if (!ble_transport_ready()) { return -ENOTCONN; }
    if (pending || capture_started) { return -EBUSY; }
    if (!ready || set_color(color)) {
        if (ready) { (void)set_color(0); }
        return -ENODEV;
    }
    pending = command;
    pending_from_voice = from_voice;
    human_ack_until = 0;
    phase = START_NEUTRAL;
    filtering = false;
    held_since = -1;
    invalid_since = -1;
    next_sample = k_uptime_get();
    deadline = next_sample + WINDOW_MS;
    printk("VOICE %s awaiting nod confirmation\n", app_command_name(command));
    voice_confirmation_reply("PREVIEW accepted. Hold neutral, then nod and return within 3 seconds.");
    return 0;
}

int voice_confirmation_request(enum app_command command)
{
    return start_confirmation(command, false);
}

void voice_confirmation_offer(enum app_command command, int64_t speech_ms)
{
    if (speech_ms <= ignore_speech_through) { return; }
    if (start_confirmation(command, true) == -ENODEV) {
        printk("VOICE %s unsent: confirmation unavailable\n", app_command_name(command));
    }
}

static void clear_pending(int64_t now)
{
    pending = 0;
    ignore_speech_through = now;
    if (set_color(0)) {
        ready = false;
        printk("VOICE confirmation RGB failed to turn off\n");
    }
}
#endif

void voice_confirmation_poll(void)
{
    if (human_ack_until &&
        (k_uptime_get() >= human_ack_until || !ble_transport_ready())) {
        human_ack_until = 0;
        (void)set_color(0);
    }
#ifdef CONFIG_CLIMBLINK_VOICE_DIRECT
    if (displayed_command &&
        (k_uptime_get() >= display_until || !ble_transport_ready())) {
        displayed_command = 0;
        if (human_ack_queued && ble_transport_ready() && !set_color(RGB_GREEN)) {
            human_ack_until = k_uptime_get() + 1000;
        } else {
            (void)set_color(0);
        }
        human_ack_queued = false;
    }
#else
    if (capture_started) {
        int64_t now = k_uptime_get();
        if (now - capture_started >= 30000) {
            capture_started = 0;
            voice_confirmation_reply("IMU_CAPTURE END");
        } else if (now >= capture_next) {
            capture_next = now + SAMPLE_MS;
            struct sensor_value values[3];
            if (!sensor_sample_fetch_chan(imu, SENSOR_CHAN_ACCEL_XYZ) &&
                !sensor_channel_get(imu, SENSOR_CHAN_ACCEL_XYZ, values)) {
                char line[80];
                snprintk(line, sizeof(line), "IMU_CAPTURE %lld,%d,%d,%d",
                         (long long)(now - capture_started),
                         (int)(sensor_value_to_micro(&values[0]) * 1000LL / 9806650),
                         (int)(sensor_value_to_micro(&values[1]) * 1000LL / 9806650),
                         (int)(sensor_value_to_micro(&values[2]) * 1000LL / 9806650));
                voice_confirmation_reply(line);
            }
        }
        return;
    }
    if (!pending) { return; }
    int64_t now = k_uptime_get();
    if (now >= deadline || !ble_transport_ready()) {
        if (now >= deadline) {
            fleet_record(pending_from_voice ? FLEET_VOICE_CONFIRM_TIMEOUT :
                                             FLEET_PREVIEW_CONFIRM_TIMEOUT);
        }
        voice_confirmation_reply(now >= deadline ? "PREVIEW timeout; nothing sent." :
                                 "PREVIEW link interrupted; nothing sent.");
        printk("VOICE %s unsent: %s\n", app_command_name(pending),
               now >= deadline ? "confirmation timeout" : "link interrupted");
        clear_pending(now);
        return;
    }
    if (now < next_sample) { return; }
    if (now - next_sample >= SAMPLE_MS * 2) {
        phase = START_NEUTRAL;
        held_since = -1;
        invalid_since = -1;
        filtering = false;
    }
    next_sample = now + SAMPLE_MS;

    struct sensor_value values[3];
    int err = sensor_sample_fetch_chan(imu, SENSOR_CHAN_ACCEL_XYZ);
    if (!err) { err = sensor_channel_get(imu, SENSOR_CHAN_ACCEL_XYZ, values); }
    int32_t x = 0, y = 0, z = 0;
    if (!err) {
        x = sensor_value_to_micro(&values[0]) * 1000LL / 9806650;
        y = sensor_value_to_micro(&values[1]) * 1000LL / 9806650;
        z = sensor_value_to_micro(&values[2]) * 1000LL / 9806650;
    }
    int64_t norm = (int64_t)x*x + (int64_t)y*y + (int64_t)z*z;
    if (y <= 0 || norm < 800LL*800 || norm > 1200LL*1200) {
        /* Moving between poses can briefly invalidate the gravity estimate. */
        if (invalid_since < 0) { invalid_since = now; }
        if (now - invalid_since >= INVALID_RESET_MS) { phase = START_NEUTRAL; }
        held_since = -1;
        filtering = false;
        return;
    }
    invalid_since = -1;

    filtered_y = filtering ? filtered_y + (y - filtered_y) / 2 : y;
    filtered_z = filtering ? filtered_z + (z - filtered_z) / 2 : z;
    filtering = true;
    /* With the board mounted sideways, +Y carries gravity at neutral and
     * the recorded downstroke rotates it toward +Z. Compare tan(angle)
     * directly to avoid floating-point work in the sampling loop. */
    int64_t y_component = filtered_y;
    int64_t z_scaled = (int64_t)filtered_z * 1000;
    bool neutral = z_scaled >= -176 * y_component && z_scaled <= 384 * y_component;
    bool down = z_scaled >= 700 * y_component;
    if (!(phase == HEAD_DOWN ? down : neutral)) {
        held_since = -1;
        return;
    }
    if (held_since < 0) { held_since = now; }
    if (now - held_since < HOLD_MS) { return; }

    held_since = -1;
    if (phase == START_NEUTRAL) {
        phase = HEAD_DOWN;
        voice_confirmation_reply("PREVIEW neutral detected. Nod down.");
    } else if (phase == HEAD_DOWN) {
        phase = RETURN_NEUTRAL;
        voice_confirmation_reply("PREVIEW nod detected. Return to neutral.");
    } else {
        enum app_command command = pending;
        now = k_uptime_get();
        clear_pending(now);
        if (now >= deadline) {
            fleet_record(pending_from_voice ? FLEET_VOICE_CONFIRM_TIMEOUT :
                                             FLEET_PREVIEW_CONFIRM_TIMEOUT);
        } else {
            fleet_record(pending_from_voice ? FLEET_VOICE_NOD_CONFIRMED :
                                             FLEET_PREVIEW_NOD_CONFIRMED);
        }
        if (now >= deadline || !ready) {
            voice_confirmation_reply("PREVIEW expired or RGB failed; nothing sent.");
            printk("VOICE %s unsent: confirmation expired or RGB failed\n", app_command_name(command));
            return;
        }
        err = app_send_command(command);
        voice_confirmation_reply(err ? "PREVIEW confirmed; BLE submission failed." :
                                 "PREVIEW confirmed; submitted over BLE.");
        printk("VOICE %s %s after nod confirmation err=%d\n",
               app_command_name(command), err ? "unsent" : "sent", err);
    }
#endif
}
