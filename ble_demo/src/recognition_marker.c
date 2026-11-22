#include "recognition_marker.h"
bool recognition_marker_begin(struct recognition_marker *m)
{
    if (m->phase!=MARKER_IDLE) { return false; }
    m->phase=MARKER_PROCESS; m->high=true; m->tail_ms=0;
    return true;
}
int recognition_marker_end(struct recognition_marker *m, int success_ms)
{
    if (m->phase!=MARKER_PROCESS) { return 0; }
    m->high=false;
    if (success_ms >= 10 && success_ms <= 50 && success_ms % 10 == 0) {
        m->phase=MARKER_GAP; m->tail_ms=success_ms;
        return 20;
    }
    m->phase=MARKER_GUARD;
    return 100;
}
int recognition_marker_expire(struct recognition_marker *m)
{
    switch (m->phase) {
    case MARKER_GAP:
        m->phase=MARKER_TAIL; m->high=true; return m->tail_ms;
    case MARKER_TAIL:
        m->phase=MARKER_GUARD; m->high=false; return 100;
    case MARKER_GUARD:
        m->phase=MARKER_IDLE; m->high=false; return 0;
    default: return 0;
    }
}
int recognition_marker_abort(struct recognition_marker *m)
{
    m->high=false; m->tail_ms=0;
    if (m->phase==MARKER_IDLE) { return 0; }
    m->phase=MARKER_GUARD; return 100;
}
bool recognition_marker_busy(const struct recognition_marker *m)
{
    return m->phase!=MARKER_IDLE && m->phase!=MARKER_PROCESS;
}
