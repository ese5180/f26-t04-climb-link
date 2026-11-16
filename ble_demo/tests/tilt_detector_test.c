#include <assert.h>
#include "tilt_detector.h"
int main(void)
{
    struct tilt_detector s = {0};
    for (int t=0; t<=1000; t+=20) { assert(!tilt_detector_update(&s, 0, 0, 1000, t)); }
    for (int t=1020; t<1320; t+=20) { assert(!tilt_detector_update(&s, 600, 0, 800, t)); }
    assert(tilt_detector_update(&s, 600, 0, 800, 1320));
    for (int t=1340; t<=2000; t+=20) { assert(!tilt_detector_update(&s, 600, 0, 800, t)); }
    assert(!tilt_detector_update(&s, 0, 0, 1000, 2020));
    assert(!s.latched);
    /* Wrong direction, shock, and interrupted dwell must not trigger. */
    for (int t=2040; t<=2400; t+=20) { assert(!tilt_detector_update(&s, -600, 0, 800, t)); }
    assert(!tilt_detector_update(&s, 600, 0, 800, 2420));
    assert(!tilt_detector_update(&s, 1800, 0, 2400, 2440));
    assert(!s.dwelling);
    assert(!tilt_detector_update(&s, 600, 0, 800, 2460));
    assert(!tilt_detector_update(&s, 600, 0, 800, 2800));
    for (int t=2820; t<3100; t+=20) { assert(!tilt_detector_update(&s, 600, 0, 800, t)); }
    assert(tilt_detector_update(&s, 600, 0, 800, 3100));
    s = (struct tilt_detector){0};
    for (int t=0; t<300; t+=20) { assert(!tilt_detector_update(&s, 600, 0, 800, t)); }
    assert(!tilt_detector_update(&s, 0, 0, 1000, 300));
    for (int t=320; t<620; t+=20) { assert(!tilt_detector_update(&s, 600, 0, 800, t)); }
    assert(tilt_detector_update(&s, 600, 0, 800, 620));
    /* Below 30 degrees and inverted attitudes never qualify. */
    s = (struct tilt_detector){0};
    for (int t=0; t<=400; t+=20) { assert(!tilt_detector_update(&s, 490, 0, 872, t)); }
    for (int t=420; t<=800; t+=20) { assert(!tilt_detector_update(&s, 600, 0, -800, t)); }
    return 0;
}
