#ifndef QXNDELLE_FRAME_GOVERNOR_H
#define QXNDELLE_FRAME_GOVERNOR_H
#include <stdint.h>
/* Adaptive, hysteretic scheduling only: never changes FPS or resolution.
 * Quick promotion to normal priority on sustained missed deadlines; slow
 * demotion after several healthy windows, with a cooldown after promotion. */
typedef struct {
    uint64_t windowStart,cooldownUntil;
    unsigned samples,bad,consecutiveBad,stableWindows;
    int reduced;
} FrameGovernor;
static inline void governorReset(FrameGovernor *g,uint64_t now) {
    *g=(FrameGovernor){0};
    g->windowStart=now;
}
/* Returns nonzero only when the requested scheduling priority changes. */
static inline int governorTick(FrameGovernor *g,uint64_t now,int bad) {
    int wasReduced=g->reduced;
    g->samples++;
    if(bad){g->bad++;g->consecutiveBad++;}
    else g->consecutiveBad=0;
    if(g->reduced && (g->consecutiveBad>=2 || g->bad>=4)) {
        g->reduced=0;
        g->cooldownUntil=now+12000;
        g->stableWindows=0;
        g->windowStart=now;
        g->samples=0;g->bad=0;g->consecutiveBad=0;
        return wasReduced!=g->reduced;
    }
    if(now-g->windowStart>=1000) {
        /* Roughly 60 calls/second. Fewer than 55 is not a healthy window,
         * even if individual deadline metadata was missed. */
        int healthy=g->samples>=55 && g->bad<=1;
        if(!g->reduced) {
            if(healthy && now>=g->cooldownUntil)g->stableWindows++;
            else g->stableWindows=0;
            if(g->stableWindows>=4) {
                g->reduced=1;g->stableWindows=0;
            }
        }
        g->windowStart=now;g->samples=0;g->bad=0;
    }
    return wasReduced!=g->reduced;
}
#endif
