#ifndef QXNDELLE_WIN_CAPTURE_POLICY_H
#define QXNDELLE_WIN_CAPTURE_POLICY_H
#include <stdint.h>
/* No valid first frame is distinct from an ordinary static-desktop wait.
 * A stalled first frame or a failed backend triggers the safe fallback. */
static inline int winCaptureFallback(int failed,int hasFrame,uint64_t elapsed) {
    return failed||(!hasFrame&&elapsed>=3500);
}
static inline int winCaptureSizeValid(int w,int h,unsigned expectedW,unsigned expectedH) {
    return w>0&&h>0&&(unsigned)w==expectedW&&(unsigned)h==expectedH;
}
#endif
