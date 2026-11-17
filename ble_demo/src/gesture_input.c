#include "gesture_input.h"
/* 清空识别进度，回到等待回正状态。 */
void gesture_input_reset(struct gesture_input *g)
{
    *g = (struct gesture_input){ .state = GESTURE_NEUTRAL };
}
/* 将取消原因转换成串口日志中可读的文字。 */
const char *gesture_input_cancel_reason(const struct gesture_input *g)
{
    switch (g->cancel_reason) {
    case GESTURE_REASON_GAP: return "sample_gap";
    case GESTURE_REASON_TIMEOUT: return "window_timeout";
    case GESTURE_REASON_MOTION: return "motion_or_invalid_pose_400ms";
    case GESTURE_REASON_SIDE: return "side_tilt_400ms";
    case GESTURE_REASON_OPPOSITE: return "opposite_command";
    default: return "none";
    }
}
/* 取消本轮识别并保存原因，要求用户回正后重新开始。 */
static enum gesture_event cancel(struct gesture_input *g, enum gesture_cancel_reason reason)
{
    gesture_input_reset(g);
    g->cancel_reason = reason;
    return GESTURE_CANCEL;
}
/* 将内部状态转换成 WAIT_NEUTRAL、SLEEP、AWAKE 等显示名称。 */
const char *gesture_input_state_name(const struct gesture_input *g)
{
    switch (g->state) {
    case GESTURE_NEUTRAL: return "WAIT_NEUTRAL";
    case GESTURE_SLEEP: return "SLEEP";
    case GESTURE_NOD_RETURN: return "NOD_RETURN";
    case GESTURE_ARMED: return "AWAKE";
    case GESTURE_COMMAND_RETURN: return "COMMAND_RETURN";
    case GESTURE_COOLDOWN: return "COOLDOWN";
    default: return "UNKNOWN";
    }
}
/* 检查条件是否连续保持指定毫秒数；条件不满足时重新计时。 */
static bool held(struct gesture_input *g, bool condition, int64_t now, int ms)
{
    if (!condition) { g->dwelling = false; return false; }
    if (!g->dwelling) { g->dwelling = true; g->since = now; }
    return now - g->since >= ms;
}
/* 唤醒专用保持判断：累计 80 ms 有效姿态时间，短暂无效读数不计时但可保留进度。
 * 有效姿态离开目标区域，或本段累计尝试超过 1 秒时，重新累计。 */
static bool wake_held(struct gesture_input *g, bool condition, int64_t now, int dt)
{
    if (!condition || (g->wake_active && now-g->wake_since>1000)) {
        g->wake_active=false; g->wake_previous=false; g->wake_ms=0;
    }
    if (!condition) { return false; }
    if (!g->wake_active) { g->wake_active=true; g->wake_since=now; }
    /* Count only intervals whose endpoints are valid and meet the same pose.
     * Invalid samples break adjacency, but preserve progress for this attempt. */
    if (g->wake_previous) { g->wake_ms+=dt; }
    g->wake_previous=true;
    return g->wake_ms>=80;
}
/* 切换状态，并清除上一阶段的保持计时；点头次数和总窗口由调用处管理。 */
static void enter(struct gesture_input *g, enum gesture_state state)
{
    g->state = state;
    g->dwelling = false;
    g->wake_active=false; g->wake_previous=false; g->wake_ms=0;
}

/* 按两个平面的比例区分前后与左右动作。正 X 为低头，正 Y 暂定为左倾。
 * 侧倾指令要求前后在 ±15 度内；前后指令沿用约 35 度的侧倾容差。 */
static enum gesture_event command_pose(int32_t x, int32_t y, int32_t z)
{
    int64_t xx = (int64_t)x * x;
    int64_t yy = (int64_t)y * y;
    int64_t zz = (int64_t)z * z;
    int64_t pitch_norm = xx + zz;
    int64_t roll_norm = yy + zz;
    bool pitch_command = xx * 4 >= pitch_norm;
    bool roll_command = yy * 4 >= roll_norm;

    /* 同时达到两个方向的指令角度时，等待用户做出更明确的姿态。 */
    if (pitch_command && roll_command) {
        return GESTURE_NONE;
    }
    if (pitch_command && yy * 1000 <= (xx + yy + zz) * 329) {
        return x > 0 ? GESTURE_SLACK : GESTURE_TAKE;
    }
    if (roll_command && xx * 1000 <= pitch_norm * 67) {
        return y > 0 ? GESTURE_LOWER : GESTURE_SAFE;
    }
    return GESTURE_NONE;
}
/* 每次采样调用：验证加速度、滤波、判断姿态，再推进手势状态机。
 * 输入单位为 mg，时间单位为 ms；调用方已调整 X 方向，此处正 X 表示低头。
 * 返回唤醒、TAKE、SLACK、LOWER、SAFE、取消或无事件；发送由 imu_input.c 负责。 */
enum gesture_event gesture_input_update(struct gesture_input *g,
    int32_t x, int32_t y, int32_t z, int64_t now)
{
    /* 采样间隔超过 60 ms 或时间倒退时取消，避免把缺失数据当成持续保持。 */
    int dt=g->sampled ? (int)(now-g->last_sample) : 0;
    if (g->sampled && (now < g->last_sample || now - g->last_sample > 60)) {
        cancel(g, GESTURE_REASON_GAP);
        g->sampled = true; g->last_sample = now;
        return GESTURE_CANCEL;
    }
    g->sampled = true; g->last_sample = now;
    /* 3 秒双点头窗口和 5 秒指令窗口都按实际时间计算，暂停不会延长窗口。 */
    if (g->deadline && now >= g->deadline) {
        return cancel(g, GESTURE_REASON_TIMEOUT);
    }
    int64_t xx=(int64_t)x*x, yy=(int64_t)y*y, zz=(int64_t)z*z;
    int64_t norm=xx+yy+zz;
    /* 等待回正和双点头阶段要求左右在约 ±20 度内。
     * 唤醒后选择侧倾指令时，允许侧倾至约 60 度。 */
    bool valid=norm>=800LL*800 && norm<=1200LL*1200 && z>0;
    bool selecting_roll = g->state == GESTURE_ARMED ||
        (g->state == GESTURE_COMMAND_RETURN &&
         (g->selected_command == GESTURE_LOWER || g->selected_command == GESTURE_SAFE));
    bool waking = g->state == GESTURE_NEUTRAL || g->state == GESTURE_SLEEP ||
                  g->state == GESTURE_NOD_RETURN;
    bool side_invalid;
    if (waking) {
        side_invalid = yy * 1000 > (yy + zz) * 117;
    } else if (selecting_roll) {
        side_invalid = yy * 4 > (yy + zz) * 3;
    } else {
        side_invalid = yy * 1000 > norm * 329;
    }
    /* Invalid time never advances dwell. Wake-only progress can survive a
     * brief invalid interval; command holds still restart from zero. */
    /* 无效读数先暂停；连续无效达到 400 ms 后取消。指令连续保持会清零。 */
    if (!valid || side_invalid) {
        g->dwelling=false;
        g->wake_previous=false;
        g->filtered=false;
        if (!g->paused) { g->paused=true; g->invalid_since=now; }
        /* 已在等待回正时持续保留暂停状态，避免每隔 400 ms 重复取消和刷屏。
         * 回正仍需通过下方连续 200 ms 的检查，才能重新开始识别。 */
        if (g->state != GESTURE_NEUTRAL && now-g->invalid_since>=400) {
            return cancel(g, valid ? GESTURE_REASON_SIDE : GESTURE_REASON_MOTION);
        }
        return GESTURE_NONE;
    }
    g->paused=false;
    /* Filtering must not hide an opposite excursion after command selection. */
    enum gesture_event raw_command = command_pose(x, y, z);
    if (g->state == GESTURE_COMMAND_RETURN && raw_command != GESTURE_NONE &&
        raw_command != g->selected_command) {
        return cancel(g, GESTURE_REASON_OPPOSITE);
    }
    /* 只过滤有效读数：新值与上一滤波值各占一半，减少抖动。 */
    if (!g->filtered) {
        g->filtered_x=x; g->filtered_y=y; g->filtered_z=z; g->filtered=true;
    } else {
        /* First-order low-pass, alpha=1/2, about 29ms time constant at 50Hz.
         * Only raw-valid samples enter the filter; invalid spikes cannot
         * create filtered gestures. Raw samples remain available in logs. */
        g->filtered_x+=(x-g->filtered_x)/2;
        g->filtered_y+=(y-g->filtered_y)/2;
        g->filtered_z+=(z-g->filtered_z)/2;
    }
    x=g->filtered_x; y=g->filtered_y; z=g->filtered_z;
    xx=(int64_t)x*x; yy=(int64_t)y*y; zz=(int64_t)z*z;
    /* Pitch is measured in the XZ plane, independent of the allowed Y lean. */
    /* 用 X²/(X²+Z²) 比较角度门槛，无需实际计算反三角函数。
     * 前后回正约 ±15 度；唤醒低头约 20 度；选指令约 30 度。 */
    int64_t pitch_norm=xx+zz;
    bool neutral=xx*1000<=pitch_norm*67; /* pitch within +/-15 degrees */
    bool roll_neutral = yy * 1000 <= (yy + zz) * 179; /* approximately +/-25 degrees */
    bool nod=x>0 && xx*1000>=pitch_norm*117; /* approximately 20 degrees */
    enum gesture_event command = command_pose(x, y, z);
    switch (g->state) {
    case GESTURE_NEUTRAL:
        /* WAIT_NEUTRAL：连续回正 200 ms 后，才允许开始双点头。 */
        if (held(g, neutral, now, 200)) { enter(g, GESTURE_SLEEP); }
        break;
    case GESTURE_SLEEP:
        /* SLEEP：等待低头达到 20 度并累计 80 ms；此状态不是硬件低功耗睡眠。
         * 第一次低头确认后启动 3 秒窗口，随后等待回正。 */
        if (!g->nods) { g->wake_processing=nod; }
        if (wake_held(g, nod, now, dt)) {
            if (!g->nods) { g->deadline=now+3000; }
            enter(g, GESTURE_NOD_RETURN);
        }
        break;
    case GESTURE_NOD_RETURN:
        /* NOD_RETURN：回正累计 80 ms 算完成一次点头。
         * 第一次后等待第二次；第二次后唤醒，并启动 5 秒指令窗口。 */
        if (wake_held(g, neutral, now, dt)) {
            if (++g->nods==2) {
                g->wake_processing=false;
                enter(g, GESTURE_ARMED); g->deadline=now+5000;
                return GESTURE_WAKE;
            }
            enter(g, GESTURE_SLEEP);
        }
        break;
    case GESTURE_ARMED:
        /* AWAKE：前后或左右达到约 30 度，连续保持 300 ms 后锁定指令。
         * 尚未锁定时，离开角度区域或改变方向都会重新计算保持时间。 */
        /* 先观察到回正，再接受侧倾，避免唤醒时已有的侧倾偏移直接选中指令。 */
        if (neutral && roll_neutral) {
            g->roll_armed = true;
        }
        if (!g->roll_armed && (command == GESTURE_LOWER || command == GESTURE_SAFE)) {
            command = GESTURE_NONE;
        }
        g->command_processing = command != GESTURE_NONE;
        if (command == GESTURE_NONE) {
            g->selected_command = GESTURE_NONE;
            g->dwelling = false;
        }
        else {
            if (g->selected_command != command) {
                g->selected_command = command;
                g->dwelling = false;
            }
            if (held(g, true, now, 300)) { enter(g, GESTURE_COMMAND_RETURN); }
        }
        break;
    case GESTURE_COMMAND_RETURN:
        /* COMMAND_RETURN：等待连续回正 120 ms 后确认指令；反向倾斜会取消。
         * 只产生一次识别事件，随后进入冷却；此处不判断 BLE 是否送达。 */
        /* Opposite excursion cancels rather than switching commands. */
        if (command != GESTURE_NONE && command != g->selected_command) {
            return cancel(g, GESTURE_REASON_OPPOSITE);
        }
        /* 左右指令必须在 YZ 平面回到约 ±25 度内，才能确认。
         * 前后指令继续使用原有回正条件，兼容日常佩戴的 Y 偏移。 */
        if (g->selected_command == GESTURE_LOWER || g->selected_command == GESTURE_SAFE) {
            neutral = neutral && roll_neutral;
        }
        if (held(g, neutral, now, 120)) {
            g->command_processing=false;
            enum gesture_event event = g->selected_command;
            enter(g, GESTURE_COOLDOWN); g->deadline=0; g->since=now;
            return event;
        }
        break;
    case GESTURE_COOLDOWN:
        /* COOLDOWN：等待 1 秒，避免重复触发，然后重新要求回正。 */
        if (now-g->since>=1000) { gesture_input_reset(g); }
        break;
    }
    return GESTURE_NONE;
}
