#ifndef QXNDELLE_DETECTION_WARMUP_H
#define QXNDELLE_DETECTION_WARMUP_H
#include <stdint.h>
/* Track successful, focused native presentations, not NVIDIA recognition.
 * The overlay has no public recognition acknowledgement in this app. */
#define DETECT_WARMUP_MS 4000ULL
#define DETECT_TIMEOUT_MS 15000ULL
#define DETECT_MIN_PRESENTS 120U
typedef struct {
    uint64_t started, focusedSince;
    unsigned presented;
    int focused;
} DetectionWarmup;
enum DetectionOutcome { DETECT_WAIT, DETECT_COMPLETE, DETECT_TIMEOUT };
static inline void detectReset(DetectionWarmup *state,uint64_t now) {
    *state=(DetectionWarmup){0};state->started=now;
}
static inline enum DetectionOutcome detectTick(DetectionWarmup *state,uint64_t now,int good) {
    if(now-state->started>=DETECT_TIMEOUT_MS)return DETECT_TIMEOUT;
    if(!good) {
        state->focused=0;state->presented=0;
        return DETECT_WAIT;
    }
    if(!state->focused) {
        state->focused=1;state->focusedSince=now;state->presented=0;
    }
    if(state->presented<DETECT_MIN_PRESENTS)state->presented++;
    if(state->presented>=DETECT_MIN_PRESENTS && now-state->focusedSince>=DETECT_WARMUP_MS)
        return DETECT_COMPLETE;
    return DETECT_WAIT;
}
#endif
