#ifndef QXNDELLE_TOAST_MOTION_H
#define QXNDELLE_TOAST_MOTION_H
/* Integer cubic ease-out. Monotonic, bounded, and independent of timer cadence. */
#define TOAST_ENTER_MS 220u
typedef struct { int offset; unsigned alpha; int finished; } ToastMotion;
static inline ToastMotion toastMotion(unsigned elapsed,int distance) {
    if(elapsed>=TOAST_ENTER_MS)return (ToastMotion){0,255,1};
    unsigned remaining=TOAST_ENTER_MS-elapsed;
    unsigned cube=remaining*remaining*remaining;
    unsigned total=TOAST_ENTER_MS*TOAST_ENTER_MS*TOAST_ENTER_MS;
    unsigned rest=(cube*255u+total/2u)/total;
    int offset=(int)(((unsigned long long)cube*(unsigned)distance+total/2u)/total);
    return (ToastMotion){offset,255u-rest,0};
}
#endif
