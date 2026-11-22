#include <assert.h>
#include "recognition_marker.h"
static void success(int width)
{
    struct recognition_marker m={0};
    assert(recognition_marker_begin(&m) && m.high);
    assert(!recognition_marker_busy(&m));
    assert(!recognition_marker_begin(&m));
    assert(recognition_marker_end(&m,width)==20 && !m.high);
    assert(recognition_marker_busy(&m));
    assert(!recognition_marker_begin(&m));
    assert(recognition_marker_expire(&m)==width && m.high);
    assert(recognition_marker_expire(&m)==100 && !m.high);
    assert(!recognition_marker_begin(&m)); /* No candidate can mimic a suffix. */
    assert(recognition_marker_expire(&m)==0 && !m.high);
    assert(!recognition_marker_busy(&m));
    assert(recognition_marker_begin(&m));
}
int main(void)
{
    success(10); success(20); success(30); success(40); success(50);
    struct recognition_marker m={0};
    assert(recognition_marker_begin(&m));
    assert(recognition_marker_end(&m,0)==100 && !m.high);
    assert(recognition_marker_expire(&m)==0 && !m.high); /* Failure: never high again. */
    assert(recognition_marker_begin(&m));
    assert(recognition_marker_end(&m,20)==20);
    assert(recognition_marker_abort(&m)==100 && !m.high);
    assert(recognition_marker_expire(&m)==0 && !m.high); /* Abort before success suffix. */
    assert(recognition_marker_begin(&m));
    assert(recognition_marker_end(&m,40)==20);
    assert(recognition_marker_expire(&m)==40 && m.high);
    assert(recognition_marker_abort(&m)==100 && !m.high);
    assert(recognition_marker_expire(&m)==0 && !m.high);
    assert(recognition_marker_begin(&m));
    assert(recognition_marker_end(&m,99)==100 && !m.high); /* Unknown success code rejected. */
    assert(recognition_marker_expire(&m)==0);
    assert(recognition_marker_begin(&m));
    assert(recognition_marker_end(&m,15)==100 && !m.high);
    return 0;
}
