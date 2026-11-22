/* Bench prototype: deliberate wake sequence gates four gesture commands. */
#include <zephyr/kernel.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/sys/reboot.h>
#include <hal/nrf_power.h>
#include <string.h>
#include "imu_input.h"
#include "tilt_detector.h"
#include "gesture_input.h"
#include "app_commands.h"
#include "recognition_marker.h"

static const struct device *imu = DEVICE_DT_GET(DT_NODELABEL(lsm6ds3tr_c));
static const struct i2c_dt_spec imu_bus = I2C_DT_SPEC_GET(DT_NODELABEL(lsm6ds3tr_c));
static const struct gpio_dt_spec sample_pin = GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), sample_gpios);
static const struct gpio_dt_spec event_pin = GPIO_DT_SPEC_GET(DT_PATH(zephyr_user), event_gpios);
static struct tilt_detector detector;
static bool healthy, stream;
static bool enabled;
static int64_t next_sample, next_log;
static uint32_t samples, errors, events, missed;
static int32_t accel[3];
static int init_error;
static struct gesture_input gesture;
static bool tilt_mode;
/* Fixed mounting convention: negative raw X is head-down after every boot. */
static bool pitch_inverted = true;
static uint32_t send_failures;
static struct recognition_marker marker;
static struct k_spinlock marker_lock;
static int64_t process_start;
static const char *process_name;
static void marker_expired(struct k_timer *timer);
K_TIMER_DEFINE(marker_timer, marker_expired, NULL);

/* 定时器回调：切换 D1 的间隔、成功尾脉冲和保护阶段，并安排下一次切换。 */
static void marker_expired(struct k_timer *timer)
{
    ARG_UNUSED(timer);
    k_spinlock_key_t key=k_spin_lock(&marker_lock);
    int delay=recognition_marker_expire(&marker);
    gpio_pin_set_dt(&event_pin, marker.high);
    if (delay) { k_timer_start(&marker_timer,K_MSEC(delay),K_NO_WAIT); }
    k_spin_unlock(&marker_lock,key);
}

/* 将手势识别进度同步到 D1 波形，并打印尝试的开始、结束、耗时和结果。 */
static void sync_timings(enum gesture_event event, const char *override)
{
    /* 成功尾脉冲编码：唤醒 10、TAKE 20、SLACK 30、LOWER 40、SAFE 50 ms。 */
    int success_ms = 0;
    switch (event) {
    case GESTURE_WAKE: success_ms = 10; break;
    case GESTURE_TAKE: success_ms = 20; break;
    case GESTURE_SLACK: success_ms = 30; break;
    case GESTURE_LOWER: success_ms = 40; break;
    case GESTURE_SAFE: success_ms = 50; break;
    default: break;
    }
    const char *result=override ? override : success_ms ? "recognized" :
        event==GESTURE_CANCEL ? gesture_input_cancel_reason(&gesture) : "pose_left";
    bool active=gesture.wake_processing || gesture.command_processing;
    bool began=false, ended=false;
    int64_t now=k_uptime_get();
    k_spinlock_key_t key=k_spin_lock(&marker_lock);
    if (active && marker.phase==MARKER_IDLE) {
        began=recognition_marker_begin(&marker);
        gpio_pin_set_dt(&event_pin,marker.high);
    } else if (!active && marker.phase==MARKER_PROCESS) {
        int delay=recognition_marker_end(&marker,success_ms);
        gpio_pin_set_dt(&event_pin,marker.high);
        if (delay) { k_timer_start(&marker_timer,K_MSEC(delay),K_NO_WAIT); }
        ended=true;
    }
    k_spin_unlock(&marker_lock,key);
    if (began) {
        process_start=now;
        process_name=gesture.wake_processing ? "wake" : "command";
        printk("IMU TIMING %s BEGIN t_ms=%lld\n",process_name,(long long)now);
    }
    if (ended) {
        printk("IMU TIMING %s END t_ms=%lld elapsed_ms=%lld result=%s suffix_ms=%d\n",
               process_name,(long long)now,(long long)(now-process_start),result,success_ms);
    }
}

/* 将加速度交给手势状态机并更新计时标记；尾脉冲及保护期间暂停新的识别。 */
static enum gesture_event update_gesture(int32_t x, int32_t y, int32_t z, int64_t now)
{
    k_spinlock_key_t key=k_spin_lock(&marker_lock);
    bool busy=recognition_marker_busy(&marker);
    k_spin_unlock(&marker_lock,key);
    if (busy) {
        /* Preserve sampling but do not overlap a new attempt with the suffix
         * or 100ms framing guard. Invalid time contributes to no dwell. */
        gesture.sampled=true; gesture.last_sample=now;
        gesture.dwelling=false; gesture.wake_previous=false; gesture.filtered=false;
        return GESTURE_NONE;
    }
    enum gesture_event event=gesture_input_update(&gesture,x,y,z,now);
    /* End markers BEFORE logging/attempting BLE sends, excluding send time. */
    sync_timings(event, NULL);
    return event;
}

/* 重置手势和倾斜检测状态，终止当前计时及待输出的成功尾脉冲。 */
static void reset_input(void)
{
    gesture_input_reset(&gesture);
    if (healthy) { sync_timings(GESTURE_CANCEL, "manual_reset"); }
    k_spinlock_key_t key=k_spin_lock(&marker_lock);
    k_timer_stop(&marker_timer);
    int delay=recognition_marker_abort(&marker);
    if (healthy) { gpio_pin_set_dt(&event_pin,0); }
    if (delay) { k_timer_start(&marker_timer,K_MSEC(delay),K_NO_WAIT); }
    k_spin_unlock(&marker_lock,key);
    detector = (struct tilt_detector){0};
}

/* 处理识别结果：打印唤醒或取消信息；四种指令只尝试发送一次并记录结果。 */
static void gesture_event(enum gesture_event event, int64_t now)
{
    if (event == GESTURE_NONE) { return; }
    if (event == GESTURE_CANCEL) {
        printk("IMU gesture cancelled reason=%s: return neutral and wake again\n", gesture_input_cancel_reason(&gesture)); return;
    }
    if (event == GESTURE_WAKE) {
        printk("IMU AWAKE t_ms=%lld window=5000ms: up TAKE, down SLACK, +Y left LOWER, -Y right SAFE; hold then return neutral\n", (long long)now);
        return;
    }
    enum app_command command;
    switch (event) {
    case GESTURE_TAKE: command = APP_COMMAND_TAKE; break;
    case GESTURE_SLACK: command = APP_COMMAND_SLACK; break;
    case GESTURE_LOWER: command = APP_COMMAND_LOWER; break;
    case GESTURE_SAFE: command = APP_COMMAND_SAFE; break;
    default: return;
    }
    events++;
    int err = app_send_command(command);
    if (err) {
        send_failures++;
        printk("IMU %s event=%u send failed err=%d; no retry, wake again\n", app_command_name(command), events, err);
    } else {
        printk("IMU %s event=%u queued; device receipt is asynchronous, not a human ACK\n", app_command_name(command), events);
    }
}

/* 读取芯片身份寄存器，输出固件版本、传感器/I2C/GPIO 就绪状态和错误码。 */
static void diagnostics(void)
{
    uint8_t id = 0;
    int err = i2c_is_ready_dt(&imu_bus) ?
              i2c_reg_read_byte_dt(&imu_bus, 0x0f, &id) : -ENODEV;
    printk("IMU diag build=imu13 bootloader_cmd=1 markers=coded sensor_ready=%u bus_ready=%u gpio_ready=%u/%u init_err=%d id_err=%d WHO_AM_I=0x%02x expected=0x6a\n",
           device_is_ready(imu), i2c_is_ready_dt(&imu_bus),
           gpio_is_ready_dt(&sample_pin), gpio_is_ready_dt(&event_pin),
           init_error, err, id);
}

/* 等待供电稳定，初始化 IMU 和测量引脚，核对芯片身份后启用采样。 */
void imu_input_init(void)
{
    /* The fixed regulator's boot-on path does not wait startup-delay-us in
     * this SDK. Defer sensor init and explicitly allow power-up to settle. */
    k_sleep(K_MSEC(50));
    init_error = device_init(imu);
    if (!device_is_ready(imu) || !gpio_is_ready_dt(&sample_pin) ||
        !gpio_is_ready_dt(&event_pin)) {
        printk("IMU unavailable: sensor/GPIO init failed\n"); diagnostics(); return;
    }
    int err = gpio_pin_configure_dt(&sample_pin, GPIO_OUTPUT_INACTIVE);
    if (!err) { err = gpio_pin_configure_dt(&event_pin, GPIO_OUTPUT_INACTIVE); }
    uint8_t id = 0;
    if (!err) { err = i2c_reg_read_byte_dt(&imu_bus, 0x0f, &id); }
    if (err || id != 0x6a) {
        printk("IMU init failed err=%d WHO_AM_I=0x%02x expected=0x6a\n", err, id); return;
    }
    const struct sensor_value rate = { .val1 = 104 };
    err = sensor_attr_set(imu, SENSOR_CHAN_ACCEL_XYZ, SENSOR_ATTR_SAMPLING_FREQUENCY, &rate);
    if (err) { init_error=err; printk("IMU sampling setup failed err=%d\n", err); return; }
    healthy = true;
    enabled = true;
    next_sample = k_uptime_get() + 50;
    reset_input();
    printk("IMU ready build=imu13 WHO_AM_I=0x%02x poll=20ms -X=head-down +Y=left; D1=process,gap20ms,wake10/TAKE20/SLACK30/LOWER40/SAFE50ms\n", id);
}

/* 低功耗时停止读取并关闭加速度计；恢复 104 Hz 后重新等待回正。
 * 陀螺仪原本已关闭。设置失败时保留原运行状态，由调用者拒绝切换模式。 */
int imu_input_set_enabled(bool requested)
{
    if (!healthy || requested == enabled) { return 0; }
    const struct sensor_value rate = { .val1 = requested ? 104 : 0 };
    int err = sensor_attr_set(imu, SENSOR_CHAN_ACCEL_XYZ,
                              SENSOR_ATTR_SAMPLING_FREQUENCY, &rate);
    if (err) { return err; }
    reset_input();
    enabled = requested;
    gpio_pin_set_dt(&sample_pin, 0);
    /* Allow fresh sensor data after startup; do not count the pause as missed samples. */
    next_sample = requested ? k_uptime_get() + 50 : 0;
    next_log = 0;
    printk("IMU enabled=%u accel_hz=%d; %s\n", enabled, rate.val1,
           enabled ? "return neutral to begin" : "sampling and gestures stopped");
    return 0;
}

/* 主循环定期调用：约每 20 ms 读取 XYZ、输出 D0 标记、运行识别并按需打印数据。 */
void imu_input_poll(void)
{
    if (!healthy || !enabled) { return; }
    int64_t now = k_uptime_get();
    if (now < next_sample) { return; }
    if (next_sample && now - next_sample >= 20) { missed += (now-next_sample)/20; }
    /* Skip overdue periods instead of fabricating catch-up samples. */
    next_sample = now + 20;
    gpio_pin_set_dt(&sample_pin, 1);
    int err = sensor_sample_fetch_chan(imu, SENSOR_CHAN_ACCEL_XYZ);
    struct sensor_value values[3];
    if (!err) { err = sensor_channel_get(imu, SENSOR_CHAN_ACCEL_XYZ, values); }
    gpio_pin_set_dt(&sample_pin, 0);
    if (err) {
        errors++;
        detector.dwelling = false;
        if (!tilt_mode) { gesture_event(update_gesture(0, 0, 0, now), now); }
        if (errors == 1 || errors % 50 == 0) { printk("IMU read error=%d count=%u\n", err, errors); }
        return;
    }
    samples++;
    for (int i = 0; i < 3; i++) {
        accel[i] = sensor_value_to_micro(&values[i]) * 1000LL / 9806650;
    }
    if (!tilt_mode) {
        gesture_event(update_gesture(pitch_inverted ? -accel[0] : accel[0], accel[1], accel[2], now), now);
    } else if (tilt_detector_update(&detector, accel[0], accel[1], accel[2], now)) {
        events++;
        printk("IMU TILT event=%u t_ms=%lld x_mg=%d y_mg=%d z_mg=%d\n",
               events, (long long)now, accel[0], accel[1], accel[2]);
    }
    if (stream && now >= next_log) {
        next_log = now + 200;
        printk("IMU sample t_ms=%lld x_mg=%d y_mg=%d z_mg=%d latched=%u state=%s paused=%u fx=%d fy=%d fz=%d nods=%d wake_ms=%d\n",
               (long long)now, accel[0], accel[1], accel[2], detector.latched, gesture_input_state_name(&gesture), gesture.paused, gesture.filtered_x, gesture.filtered_y, gesture.filtered_z, gesture.nods, gesture.wake_ms);
    }
}

/* 处理 IMU 串口命令及进入烧录模式的命令；返回是否已识别并处理该命令。 */
bool imu_input_command(const char *line)
{
    if (!strcmp(line, "/bootloader")) {
        /* Adafruit nRF52 UF2 bootloader's documented software-entry magic.
         * Only built into the non-FOTA IMU/CLIMBER profile. */
        printk("BOOTLOADER entering UF2 mode\n");
        k_sleep(K_MSEC(100));
        nrf_power_gpregret_set(NRF_POWER, 0, 0x57);
        sys_reboot(SYS_REBOOT_COLD);
        return true;
    }
    if (!strcmp(line, "/imu mode gesture")) { tilt_mode=false; reset_input(); printk("IMU mode=gesture; return neutral\n"); }
    else if (!strcmp(line, "/imu mode tilt")) { tilt_mode=true; reset_input(); printk("IMU mode=tilt; test events only, no BLE sends\n"); }
    else if (!strcmp(line, "/imu pitch normal")) { pitch_inverted=false; reset_input(); printk("IMU +X=head-down\n"); }
    else if (!strcmp(line, "/imu pitch invert")) { pitch_inverted=true; reset_input(); printk("IMU -X=head-down\n"); }
    else if (!strcmp(line, "/imu cancel")) { reset_input(); printk("IMU cancelled; return neutral\n"); }
    else if (!strcmp(line, "/imu stream on")) { stream = true; }
    else if (!strcmp(line, "/imu stream off")) { stream = false; }
    else if (!strcmp(line, "/imu")) {
        printk("IMU ready=%u samples=%u errors=%u events=%u missed_periods=%u latched=%u stream=%u\n",
               healthy, samples, errors, events, missed, detector.latched, stream);
        printk("IMU mode=%s state=%s pitch_inverted=%u send_failures=%u paused=%u reason=%s\n", tilt_mode ? "tilt" : "gesture", gesture_input_state_name(&gesture), pitch_inverted, send_failures, gesture.paused, gesture_input_cancel_reason(&gesture));
        printk("IMU enabled=%u accel_hz=%d\n", enabled, enabled ? 104 : 0);
        if (!healthy) { diagnostics(); }
    } else if (!strcmp(line, "/imu diag")) {
        diagnostics();
    } else if (!strncmp(line, "/imu", 4)) {
        printk("IMU commands: /imu | /imu diag | /imu stream on/off | /imu mode gesture/tilt | /imu pitch normal/invert | /imu cancel\n");
    } else { return false; }
    return true;
}
