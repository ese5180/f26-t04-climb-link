#ifndef CLIMBLINK_TILT_DETECTOR_H
#define CLIMBLINK_TILT_DETECTOR_H
#include <stdbool.h>
#include <stdint.h>
struct tilt_detector {
    bool latched;
    bool dwelling;
    int64_t since;
    int64_t last_sample;
};
/* Acceleration in mg. Start flat, +Z up; tilt toward +X. */
bool tilt_detector_update(struct tilt_detector *state, int32_t x, int32_t y,
                          int32_t z, int64_t now);
#endif
