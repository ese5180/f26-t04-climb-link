#ifndef CLIMBLINK_RECOGNITION_MARKER_H
#define CLIMBLINK_RECOGNITION_MARKER_H
#include <stdbool.h>
enum marker_phase { MARKER_IDLE, MARKER_PROCESS, MARKER_GAP, MARKER_TAIL, MARKER_GUARD };
struct recognition_marker { enum marker_phase phase; bool high; int tail_ms; };
bool recognition_marker_begin(struct recognition_marker *m);
/* Returns one-shot timer delay; success_ms must be 0 (failure), 20 or 40. */
int recognition_marker_end(struct recognition_marker *m, int success_ms);
int recognition_marker_expire(struct recognition_marker *m);
int recognition_marker_abort(struct recognition_marker *m);
bool recognition_marker_busy(const struct recognition_marker *m);
#endif
