#include <assert.h>
#include <stdio.h>
#include "DetectionWarmup.h"
int main(void) {
    DetectionWarmup d;
    detectReset(&d,0);
    assert(detectTick(&d,0,1)==DETECT_WAIT);
    for(unsigned i=1;i<240;i++)
        assert(detectTick(&d,(uint64_t)i*16,1)==DETECT_WAIT);
    assert(detectTick(&d,4000,1)==DETECT_COMPLETE);
    detectReset(&d,10);
    assert(detectTick(&d,10,1)==DETECT_WAIT);
    assert(detectTick(&d,4010,1)==DETECT_WAIT); /* time alone insufficient */
    assert(detectTick(&d,4500,0)==DETECT_WAIT); /* lost focus/error resets */
    assert(d.presented==0 && !d.focused);
    assert(detectTick(&d,5000,1)==DETECT_WAIT);
    assert(d.focusedSince==5000 && d.presented==1);
    assert(detectTick(&d,15010,0)==DETECT_TIMEOUT);
    detectReset(&d,100);
    assert(detectTick(&d,15099,0)==DETECT_WAIT);
    assert(detectTick(&d,15100,1)==DETECT_TIMEOUT);
    puts("10 detection warm-up checks and 239 presentation steps passed");
}
