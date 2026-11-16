#include "tilt_detector.h"
bool tilt_detector_update(struct tilt_detector *s, int32_t x, int32_t y,
                          int32_t z, int64_t now)
{
    int64_t xx = (int64_t)x*x, yy = (int64_t)y*y, zz = (int64_t)z*z;
    int64_t norm = xx + yy + zz;
    bool valid = norm >= 800LL*800 && norm <= 1200LL*1200;
    /* Reject gaps: missing readings cannot count as continuous dwell. */
    if (now - s->last_sample > 60 || now < s->last_sample) { s->dwelling = false; }
    s->last_sample = now;
    if (!valid) { s->dwelling = false; return false; }
    /* Rearm within 15 degrees of +Z (cos^2(15) ~= 0.933). */
    if (s->latched) {
        if (z > 0 && zz*1000 >= norm*933) { s->latched = false; }
        return false;
    }
    /* +X is >= 30 degrees from the YZ plane, upper hemisphere only.
     * Quasi-static demo, not a general motion/gesture classifier. */
    if (x <= 0 || z <= 0 || xx*4 < norm) { s->dwelling = false; return false; }
    if (!s->dwelling) { s->dwelling = true; s->since = now; }
    if (now - s->since < 300) { return false; }
    s->latched = true;
    s->dwelling = false;
    return true;
}
