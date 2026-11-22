/* D0/A0 = P0.02 = AIN0. Binary USB stream; no BLE or cloud. */
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/adc.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/dt-bindings/adc/nrf-saadc.h>
#include <hal/nrf_power.h>
#include <zephyr/sys/reboot.h>
#include <string.h>
#define RATE 8000
static const struct device *adc = DEVICE_DT_GET(DT_NODELABEL(adc));
static const struct device *usb = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
struct sample { uint32_t tick; int16_t raw; };
K_MSGQ_DEFINE(samples, sizeof(struct sample), 2048, 4);
K_SEM_DEFINE(due, 0, 1);
static atomic_t ticks;
static void timer_fn(struct k_timer *t) { ARG_UNUSED(t); atomic_inc(&ticks); k_sem_give(&due); }
K_TIMER_DEFINE(clock_timer, timer_fn, NULL);
static void acquire(void *a, void *b, void *c)
{
    ARG_UNUSED(a); ARG_UNUSED(b); ARG_UNUSED(c);
    if (!device_is_ready(adc)) return;
    const struct adc_channel_cfg cfg = {
        .gain = ADC_GAIN_1_6, .reference = ADC_REF_INTERNAL,
        .acquisition_time = ADC_ACQ_TIME(ADC_ACQ_TIME_MICROSECONDS, 10),
        .channel_id = 0, .input_positive = NRF_SAADC_AIN0,
    };
    if (adc_channel_setup(adc, &cfg)) return;
    int16_t values[256];
    const struct adc_sequence_options opts = {.interval_us = 125, .extra_samplings = 255};
    struct adc_sequence seq = {.channels = BIT(0), .buffer = values,
        .buffer_size = sizeof(values), .resolution = 12, .options = &opts};
    uint32_t dtr = 0;
    while (!dtr) { uart_line_ctrl_get(usb, UART_LINE_CTRL_DTR, &dtr); k_sleep(K_MSEC(20)); }
    uint32_t last_tick = 0;
    while (1) {
        /* SAADC internal 16 MHz timer: 125 us per sample within each block.
         * Block restarts have a gap; timestamp indices expose that gap. */
        uint32_t base = (uint32_t)k_ticks_to_us_floor64(k_uptime_ticks()) / 125;
        if (base <= last_tick) base = last_tick + 1;
        if (!adc_read(adc, &seq)) {
            for (int i = 0; i < 256; ++i) {
                struct sample item = {.tick = base + i, .raw = values[i]};
                k_msgq_put(&samples, &item, K_NO_WAIT);
            }
            last_tick = base + 255;
        } else { k_sleep(K_MSEC(10)); }
    }
}
K_THREAD_DEFINE(acq_thread, 2048, acquire, NULL, NULL, NULL, 2, 0, 100);
int main(void)
{
    if (!device_is_ready(usb)) return 0;
    while (1) {
        /* Fixed frame: TS14, uint32 rate, then 64 x (uint32 tick, int16 raw), LE.
         * Tick gaps expose missed samples/queue overflow; do not hide losses. */
        uint8_t frame[8 + 64 * 6] = {'T','S','1','4'};
        sys_put_le32(RATE, &frame[4]);
        for (int i = 0; i < 64; ++i) {
            struct sample s;
            k_msgq_get(&samples, &s, K_FOREVER);
            sys_put_le32(s.tick, &frame[8 + i*6]);
            sys_put_le16((uint16_t)s.raw, &frame[12 + i*6]);
        }
        for (size_t i = 0; i < sizeof(frame); ++i) uart_poll_out(usb, frame[i]);
    }
}

/* Software UF2 entry even when ADC/USB output is idle or blocked. */
static void boot_control(void *a, void *b, void *c)
{
    ARG_UNUSED(a); ARG_UNUSED(b); ARG_UNUSED(c);
    char line[32]; size_t used = 0;
    while (1) {
        uint32_t baud = 0;
        bool enter = false;
        if (device_is_ready(usb)) {
            if (!uart_line_ctrl_get(usb, UART_LINE_CTRL_BAUD_RATE, &baud) && baud == 1200) enter = true;
            unsigned char ch;
            while (uart_poll_in(usb, &ch) == 0) {
                if (ch == '\r' || ch == '\n') {
                    line[used] = 0;
                    if (!strcmp(line, "/bootloader")) enter = true;
                    used = 0;
                } else if (used < sizeof(line)-1) line[used++] = ch;
                else used = 0;
            }
        }
        if (enter) {
            nrf_power_gpregret_set(NRF_POWER, 0, 0x57);
            sys_reboot(SYS_REBOOT_COLD);
        }
        k_sleep(K_MSEC(20));
    }
}
K_THREAD_DEFINE(control_thread, 1024, boot_control, NULL, NULL, NULL, 3, 0, 200);
