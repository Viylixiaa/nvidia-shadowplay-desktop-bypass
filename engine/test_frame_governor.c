#include <assert.h>
#include <stdio.h>
#include "FrameGovernor.h"
static void frames(FrameGovernor *g,uint64_t *now,unsigned seconds,int bad) {
    for(unsigned i=0;i<seconds*60;i++) {
        // Integer milliseconds approximate nominal 60Hz, carry remainder.
        *now+=i%3==0?16:17;
        governorTick(g,*now,bad);
    }
}
int main(void) {
    FrameGovernor g;
    uint64_t now=100;
    governorReset(&g,now);
    assert(!g.reduced);
    frames(&g,&now,3,0);
    assert(!g.reduced);
    frames(&g,&now,2,0);
    assert(g.reduced);
    now+=17;governorTick(&g,now,1);
    assert(g.reduced);
    now+=17;governorTick(&g,now,1);
    assert(!g.reduced);
    frames(&g,&now,11,0);
    assert(!g.reduced);
    frames(&g,&now,5,0);
    assert(g.reduced);
    // Four nonconsecutive bad frames in a single window also restore priority.
    for(int i=0;i<4;i++){now+=17;governorTick(&g,now,1);now+=17;governorTick(&g,now,0);}
    assert(!g.reduced);
    // Repeated low-cadence intervals never lower the priority.
    governorReset(&g,now);
    for(int i=0;i<500;i++){now+=25;governorTick(&g,now,0);}
    assert(!g.reduced);
    // Recovery requires healthy windows, not merely elapsed time.
    governorReset(&g,now);
    frames(&g,&now,9,1);
    assert(!g.reduced);
    puts("10 adaptive-priority tests passed");
}
