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
    pose(0,900,436,440); assert(counts[GESTURE_CANCEL]>=1);
    /* A resting offset inside the new 20 degree limit permits wake detection. */
    reset();
    pose(-80,-300,950,240); assert(g.state==GESTURE_SLEEP);
    pose(400,-300,850,260); pose(-80,-300,950,260);
    pose(400,-300,850,260); pose(-80,-300,950,260);
    assert(counts[GESTURE_WAKE]==1);
    pose(-550,-380,780,440); pose(-80,-380,950,260);
    assert(counts[GESTURE_TAKE]==1);
    reset();
    pose(0,326,946,240); assert(g.state==GESTURE_SLEEP); /* about +19 degrees */
    reset();
    pose(0,358,934,440); assert(g.state==GESTURE_NEUTRAL); /* about +21 degrees */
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
    reset(); wake(); pose(0,900,436,440);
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
    reset(); wake(); pose(0,900,436,5000);
    assert(g.state==GESTURE_NEUTRAL && counts[GESTURE_CANCEL]==1);
    pose(1800,0,2400,2000);
    assert(counts[GESTURE_CANCEL]==1);
    /* Returning neutral re-arms recognition and permits a later cancellation. */
    wake(); pose(1800,0,2400,5000);
    assert(g.state==GESTURE_NEUTRAL && counts[GESTURE_CANCEL]==2);
    /* Side commands require wake, a 300 ms hold and an actual roll return. */
    reset(); pose(0,0,1000,240);
    pose(0,700,714,500); pose(0,0,1000,300);
    assert(counts[GESTURE_LOWER]==0 && counts[GESTURE_SAFE]==0);
    reset(); wake(); pose(0,700,714,500);
    assert(g.state==GESTURE_COMMAND_RETURN && g.selected_command==GESTURE_LOWER);
    assert(g.command_processing && counts[GESTURE_LOWER]==0);
    pose(0,700,714,500);
    assert(counts[GESTURE_LOWER]==0); /* X alone cannot confirm neutral. */
    pose(0,0,1000,300);
    assert(counts[GESTURE_LOWER]==1 && counts[GESTURE_SAFE]==0);
    assert(counts[GESTURE_TAKE]==0 && counts[GESTURE_SLACK]==0);
    assert(!g.command_processing && g.state==GESTURE_COOLDOWN);
    pose(0,700,714,2000); pose(0,0,1000,300);
    assert(counts[GESTURE_LOWER]==1);
    reset(); wake(); pose(0,-700,714,500); pose(0,0,1000,300);
    assert(counts[GESTURE_SAFE]==1 && counts[GESTURE_LOWER]==0);
    /* A partial return above 25 degrees cannot confirm a side command. */
    reset(); wake(); pose(0,700,714,500); pose(0,470,883,400);
    assert(counts[GESTURE_LOWER]==0 && g.state==GESTURE_COMMAND_RETURN);
    pose(0,0,1000,300); assert(counts[GESTURE_LOWER]==1);
    /* Short holds, sub-threshold angles and diagonal poses do not select. */
    reset(); wake(); pose(0,700,714,180); pose(0,0,1000,300);
    pose(0,-400,916,600); pose(0,0,1000,300);
    pose(600,600,529,600); pose(0,0,1000,300);
    assert(g.state==GESTURE_ARMED);
    assert(counts[GESTURE_LOWER]==0 && counts[GESTURE_SAFE]==0);
    assert(counts[GESTURE_TAKE]==0 && counts[GESTURE_SLACK]==0);
    /* Changing to another command after selection cancels before filtering. */
    reset(); wake(); pose(0,700,714,500); pose(0,-700,714,20);
    assert(counts[GESTURE_CANCEL]==1 && g.cancel_reason==GESTURE_REASON_OPPOSITE);
    pose(0,0,1000,300); assert(counts[GESTURE_LOWER]==0 && counts[GESTURE_SAFE]==0);
    reset(); wake(); pose(0,700,714,500); pose(-600,0,800,20);
    assert(counts[GESTURE_CANCEL]==1 && counts[GESTURE_TAKE]==0);
    /* Invalid motion interrupts the continuous hold, and the 5 s window expires. */
    reset(); wake(); pose(0,700,714,200); pose(1800,0,2400,100);
    pose(0,700,714,200); pose(0,0,1000,300);
    assert(counts[GESTURE_LOWER]==0);
    reset(); wake(); pose(0,0,1000,4700); pose(0,700,714,500);
    assert(counts[GESTURE_CANCEL]==1 && counts[GESTURE_LOWER]==0);
    /* Both signs retain the excessive-roll rejection beyond about 60 degrees. */
    reset(); wake(); pose(0,-900,436,5000);
    assert(counts[GESTURE_CANCEL]==1 && counts[GESTURE_SAFE]==0);
    /* A large resting lean blocks wake until the user returns upright. */
    reset(); pose(0,560,829,240);
    pose(500,500,707,260); pose(0,560,829,260);
    pose(500,500,707,260); pose(0,560,829,700);
    assert(counts[GESTURE_WAKE]==0 && g.state==GESTURE_NEUTRAL);
    assert(!g.roll_armed && !g.command_processing);
    wake(); pose(0,700,714,500); pose(0,0,1000,300);
    assert(counts[GESTURE_LOWER]==1);
    reset(); pose(0,-326,946,240);
    assert(g.state==GESTURE_SLEEP && !g.paused); /* about -19 degrees */
    reset(); pose(0,-358,934,1000);
    assert(g.state==GESTURE_NEUTRAL && g.paused && counts[GESTURE_CANCEL]==0);
    /* The same limit applies during the downward stroke and return. */
    reset(); pose(0,0,1000,240); pose(700,340,650,440);
    assert(counts[GESTURE_CANCEL]==1 && g.cancel_reason==GESTURE_REASON_SIDE);
    reset(); pose(0,0,1000,240); pose(500,0,866,260);
    assert(g.state==GESTURE_NOD_RETURN);
    pose(0,-358,934,440);
    assert(counts[GESTURE_CANCEL]==1 && g.cancel_reason==GESTURE_REASON_SIDE);
    return 0;
}
