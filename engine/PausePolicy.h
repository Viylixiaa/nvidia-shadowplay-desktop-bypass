#ifndef QXNDELLE_PAUSE_POLICY_H
#define QXNDELLE_PAUSE_POLICY_H
/* Pure policy: manual pause persists until resumed; a user override of
 * automatic pause persists until two successful scans with no games. */
typedef struct {
    int automatic, manual, gamePresent, override, emptyScans, scanError;
} PausePolicy;
static inline int pauseWanted(const PausePolicy *p) {
    return p->manual || (p->automatic && p->gamePresent && !p->override);
}
static inline void pauseObserve(PausePolicy *p,int observation) {
    if(observation<0){p->scanError=1;p->emptyScans=0;return;}
    p->scanError=0;
    if(observation>0){p->gamePresent=1;p->emptyScans=0;return;}
    if(p->gamePresent || p->override) {
        if(++p->emptyScans>=2){p->gamePresent=0;p->override=0;p->emptyScans=0;}
    }
}
static inline void pauseManualRequest(PausePolicy *p,int wasPaused) {
    if(wasPaused) {
        p->manual=0;
        if(p->automatic&&p->gamePresent)p->override=1;
    } else p->manual=1;
}
static inline void pauseManualToggle(PausePolicy *p) {
    pauseManualRequest(p,pauseWanted(p));
}
static inline void pauseAutoSet(PausePolicy *p,int enabled) {
    p->automatic=enabled!=0;
    p->gamePresent=0;p->override=0;p->emptyScans=0;p->scanError=0;
}
#endif
