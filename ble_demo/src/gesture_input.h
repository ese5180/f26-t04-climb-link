#ifndef CLIMBLINK_GESTURE_INPUT_H
#define CLIMBLINK_GESTURE_INPUT_H
#include <stdbool.h>
#include <stdint.h>
enum gesture_state { GESTURE_NEUTRAL, GESTURE_SLEEP, GESTURE_NOD_RETURN,
    GESTURE_ARMED, GESTURE_COMMAND_RETURN, GESTURE_COOLDOWN };
enum gesture_event { GESTURE_NONE, GESTURE_WAKE, GESTURE_TAKE,
    GESTURE_SLACK, GESTURE_LOWER, GESTURE_SAFE, GESTURE_CANCEL };
enum gesture_cancel_reason { GESTURE_REASON_NONE, GESTURE_REASON_GAP,
    GESTURE_REASON_TIMEOUT, GESTURE_REASON_MOTION, GESTURE_REASON_SIDE,
    GESTURE_REASON_OPPOSITE };
struct gesture_input {
    enum gesture_state state;
    int nods;
    enum gesture_event selected_command;
    bool roll_armed;
    bool dwelling, sampled;
    int64_t since, deadline, last_sample;
    bool paused, filtered;
    int64_t invalid_since;
    int32_t filtered_x, filtered_y, filtered_z;
    enum gesture_cancel_reason cancel_reason;
    bool wake_active, wake_previous;
    int wake_ms;
    int64_t wake_since;
    /* Instrumentation only; no changes to recognition decisions. */
    bool wake_processing, command_processing;
};
void gesture_input_reset(struct gesture_input *g);
enum gesture_event gesture_input_update(struct gesture_input *g,
    int32_t x, int32_t y, int32_t z, int64_t now);
const char *gesture_input_state_name(const struct gesture_input *g);
const char *gesture_input_cancel_reason(const struct gesture_input *g);
#endif
