#include <assert.h>
#include <stdio.h>
#include "PausePolicy.h"
int main(void) {
    PausePolicy p={0};pauseAutoSet(&p,1);
    assert(!pauseWanted(&p));
    pauseObserve(&p,1);assert(pauseWanted(&p));
    pauseObserve(&p,0);assert(pauseWanted(&p));
    pauseObserve(&p,-1);assert(pauseWanted(&p)&&p.scanError);
    pauseObserve(&p,0);assert(pauseWanted(&p));
    pauseObserve(&p,0);assert(!pauseWanted(&p));
    pauseObserve(&p,1);pauseManualToggle(&p);assert(!pauseWanted(&p)&&p.override);
    pauseObserve(&p,1);assert(!pauseWanted(&p));
    pauseObserve(&p,0);pauseObserve(&p,0);assert(!p.override);
    pauseObserve(&p,1);assert(pauseWanted(&p));
    pauseManualToggle(&p);pauseManualToggle(&p);assert(p.manual&&pauseWanted(&p));
    pauseObserve(&p,0);pauseObserve(&p,0);assert(pauseWanted(&p));
    pauseManualToggle(&p);assert(!pauseWanted(&p));
    pauseObserve(&p,1);pauseAutoSet(&p,0);assert(!pauseWanted(&p));
    pauseManualToggle(&p);assert(pauseWanted(&p));
    pauseAutoSet(&p,1);assert(pauseWanted(&p));
    // A user click follows the displayed/actual state even if a game-exit
    // notification changed the desired state just before their click.
    pauseAutoSet(&p,1);p.manual=0;
    pauseManualRequest(&p,1);assert(!pauseWanted(&p));
    pauseObserve(&p,1);pauseManualRequest(&p,0);assert(p.manual);
    puts("18 manual/automatic pause policy checks passed");
}
