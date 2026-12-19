#include "ReplayPolicy.h"
#include <assert.h>
#include <stdio.h>
int main(void){
 assert(replayDecision(0,1,1,0,50)==REPLAY_CANCEL);
 assert(replayDecision(1,0,1,0,50)==REPLAY_CANCEL);
 assert(replayDecision(1,1,0,0,50)==REPLAY_CANCEL);
 assert(replayDecision(1,1,1,1,100)==REPLAY_WAIT);
 assert(replayDecision(1,1,1,0,20)==REPLAY_WAIT);
 assert(replayDecision(1,1,1,0,60)==REPLAY_SEND);
 assert(replayDecision(2,1,1,0,60)==REPLAY_SEND);
 assert(replayDecision(2,1,1,1,2000)==REPLAY_CANCEL);
 puts("8 replay routing checks passed");
}
