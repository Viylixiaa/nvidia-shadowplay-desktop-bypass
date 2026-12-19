#ifndef QX_REPLAY_POLICY
#define QX_REPLAY_POLICY
enum ReplayDecision { REPLAY_CANCEL,REPLAY_WAIT,REPLAY_SEND };
static inline enum ReplayDecision replayDecision(unsigned mode,int registered,int sameWindow,
                                                int held,unsigned long long elapsed){
 if(!registered||mode<1||mode>2||!sameWindow||elapsed>=2000)return REPLAY_CANCEL;
 if(held||elapsed<35)return REPLAY_WAIT;
 return REPLAY_SEND;
}
#endif
