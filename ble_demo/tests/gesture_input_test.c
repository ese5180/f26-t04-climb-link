#include <assert.h>
#include "gesture_input.h"
static struct gesture_input g;
static int64_t now;
static int counts[GESTURE_CANCEL+1];
static void pose(int x, int y, int z, int ms)
{
    for (int i=0;i<ms;i+=20) {
        enum gesture_event e=gesture_input_update(&g,x,y,z,now);
        counts[e]++; now+=20;
    }
}
static void reset(void)
{
    gesture_input_reset(&g); now=0;
    for (int i=0;i<=GESTURE_CANCEL;i++) { counts[i]=0; }
}
static void wake(void)
{
    int previous_wakes=counts[GESTURE_WAKE];
    pose(0,0,1000,240);
    pose(500,0,866,260); pose(0,0,1000,260);
    assert(counts[GESTURE_WAKE]==previous_wakes);
    pose(500,0,866,260); pose(0,0,1000,260);
    assert(counts[GESTURE_WAKE]==previous_wakes+1);
    assert(g.state==GESTURE_ARMED);
    assert(!g.wake_processing && !g.command_processing);
}
int main(void)
{
    reset();
    pose(0,0,1000,240); pose(-600,0,800,500); pose(0,0,1000,200);
    assert(counts[GESTURE_TAKE]==0); /* No command before wake. */
    reset(); wake();
    pose(-600,0,800,440);
    assert(g.command_processing);
    assert(counts[GESTURE_TAKE]==0); /* Must return neutral. */
    pose(0,0,1000,260); assert(counts[GESTURE_TAKE]==1);
    assert(!g.command_processing);
    pose(-600,0,800,2000); pose(0,0,1000,240);
    assert(counts[GESTURE_TAKE]==1); /* No repeated send. */
    reset(); wake();
    pose(600,0,800,440); pose(0,0,1000,260);
    assert(counts[GESTURE_SLACK]==1 && counts[GESTURE_TAKE]==0);
    reset(); wake();
    pose(-600,0,800,200); pose(0,0,1000,260);
    assert(counts[GESTURE_TAKE]==0); /* Short hold rejected. */
    pose(0,0,1000,5200); assert(counts[GESTURE_CANCEL]>=1);
    pose(-600,0,800,440); pose(0,0,1000,260);
    assert(counts[GESTURE_TAKE]==0); /* Expired wake. */
    reset(); wake();
    pose(-600,0,800,440); pose(600,0,800,40); pose(0,0,1000,260);
    assert(counts[GESTURE_TAKE]==0 && counts[GESTURE_SLACK]==0);
    reset(); wake();
    now+=100; pose(-600,0,800,440); pose(0,0,1000,260);
    assert(counts[GESTURE_CANCEL]>=1 && counts[GESTURE_TAKE]==0);
    reset(); wake();
    pose(1800,0,2400,440); pose(-600,0,800,440); pose(0,0,1000,260);
    assert(counts[GESTURE_CANCEL]>=1 && counts[GESTURE_TAKE]==0);
    reset();
    pose(0,0,1000,240); pose(500,0,866,260); pose(0,0,1000,3000);
    assert(counts[GESTURE_WAKE]==0); /* One nod expires. */
    reset(); wake();
    pose(0,600,800,440); assert(counts[GESTURE_CANCEL]>=1);
    /* User's resting Y offset must not prevent neutral or wake detection. */
    reset();
    pose(-80,-380,950,240); assert(g.state==GESTURE_SLEEP);
    pose(400,-380,850,260); pose(-80,-380,950,260);
    pose(400,-380,850,260); pose(-80,-380,950,260);
    assert(counts[GESTURE_WAKE]==1);
    pose(-550,-380,780,440); pose(-80,-380,950,260);
    assert(counts[GESTURE_TAKE]==1);
    reset();
    pose(0,560,829,240); assert(g.state==GESTURE_SLEEP); /* below 35 deg */
    reset();
    pose(0,590,807,440); assert(g.state==GESTURE_NEUTRAL); /* above 35 deg */
    pose(400,-380,850,240); assert(g.state==GESTURE_NEUTRAL); /* not neutral pitch */
    /* A brief impulse preserves awake state but cannot issue a command. */
    reset(); wake();
    pose(-1998,-1771,-731,100);
    assert(g.state==GESTURE_ARMED && g.paused && counts[GESTURE_CANCEL]==0);
    pose(0,0,1000,260);
    assert(!g.paused && counts[GESTURE_TAKE]==0 && counts[GESTURE_SLACK]==0);
    pose(-600,0,800,440); pose(0,0,1000,260);
    assert(counts[GESTURE_TAKE]==1);
    /* Invalid time may not complete a partially held command. */
    reset(); wake();
    pose(-600,0,800,200); pose(1800,0,2400,200);
    pose(-600,0,800,200); pose(0,0,1000,260);
    assert(counts[GESTURE_TAKE]==0 && counts[GESTURE_SLACK]==0);
    /* A short spike is also tolerated in the middle of the wake sequence. */
    reset(); pose(0,0,1000,240);
    pose(500,0,866,260); pose(1800,0,2400,100); pose(0,0,1000,260);
    pose(500,0,866,260); pose(0,0,1000,260);
    assert(counts[GESTURE_WAKE]==1);
    /* Persistent bad data cancels with a useful reason. */
    reset(); wake(); pose(1800,0,2400,440);
    assert(g.cancel_reason==GESTURE_REASON_MOTION && counts[GESTURE_CANCEL]==1);
    reset(); wake(); pose(0,600,800,440);
    assert(g.cancel_reason==GESTURE_REASON_SIDE && counts[GESTURE_CANCEL]==1);
    /* The wall-clock command window still expires while samples are invalid. */
    reset(); wake(); pose(0,0,1000,4800); pose(1800,0,2400,240);
    assert(counts[GESTURE_CANCEL]>=1 && counts[GESTURE_TAKE]==0);
    /* Wake holds accumulate valid intervals across brief invalid readings. */
    reset(); pose(0,0,1000,240);
    pose(500,0,866,80);
    assert(g.state==GESTURE_SLEEP && g.wake_ms>0 && g.wake_ms<80);
    assert(g.wake_processing);
    int saved_ms=g.wake_ms;
    pose(1800,0,2400,100);
    assert(g.wake_ms==saved_ms && g.state==GESTURE_SLEEP);
    assert(g.wake_processing); /* Timing spans the tolerated pause. */
    pose(500,0,866,60); assert(g.state==GESTURE_NOD_RETURN);
    assert(g.deadline==g.last_sample+3000);
    /* Split the neutral hold as well; invalid time must not be counted. */
    pose(0,0,1000,60);
    assert(g.state==GESTURE_NOD_RETURN && g.wake_ms<80);
    saved_ms=g.wake_ms; pose(1800,0,2400,100);
    assert(g.wake_ms==saved_ms && g.nods==0);
    pose(0,0,1000,80); assert(g.state==GESTURE_SLEEP && g.nods==1);
    /* A complete second nod near 2.8 seconds succeeds with the new window. */
    int64_t deadline=g.deadline;
    while (now<deadline-400) { pose(0,0,1000,20); }
    pose(500,0,866,180); pose(0,0,1000,180);
    assert(counts[GESTURE_WAKE]==1);
    reset(); pose(0,0,1000,240); pose(500,0,866,180); pose(0,0,1000,180);
    deadline=g.deadline;
    while (now<=deadline) { pose(0,0,1000,20); }
    assert(counts[GESTURE_CANCEL]==1 && counts[GESTURE_WAKE]==0);
    assert(!g.wake_processing && !g.command_processing);
    /* An idle, tilted board waits quietly for neutral, even over many seconds. */
    reset(); pose(0,600,800,5000);
    assert(g.state==GESTURE_NEUTRAL && g.paused);
    assert(counts[GESTURE_CANCEL]==0);
    pose(1800,0,2400,2000);
    assert(counts[GESTURE_CANCEL]==0);
    /* Active recognition cancels once; persistent bad pose must not repeat it. */
    reset(); wake(); pose(0,600,800,5000);
    assert(g.state==GESTURE_NEUTRAL && counts[GESTURE_CANCEL]==1);
    pose(1800,0,2400,2000);
    assert(counts[GESTURE_CANCEL]==1);
    /* Returning neutral re-arms recognition and permits a later cancellation. */
    wake(); pose(1800,0,2400,5000);
    assert(g.state==GESTURE_NEUTRAL && counts[GESTURE_CANCEL]==2);
    return 0;
}
