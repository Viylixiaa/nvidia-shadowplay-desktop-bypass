#ifndef RESTORE_POLICY_H
#define RESTORE_POLICY_H
enum PreviewMode { PREVIEW_NORMAL, PREVIEW_PARKED, PREVIEW_COMPACT, PREVIEW_HIDDEN, PREVIEW_READY, PREVIEW_READY_FULL };
static inline enum PreviewMode restoreMode(unsigned saved,int displays,int canRestore) {
    if(!canRestore)return PREVIEW_NORMAL;
    if(saved>PREVIEW_READY_FULL)saved=PREVIEW_READY;
    if(displays<2 && (saved==PREVIEW_READY || saved==PREVIEW_READY_FULL))return PREVIEW_PARKED;
    return (enum PreviewMode)saved;
}
static inline void restorePair(int n,int src,int dst,int *s,int *d) {
    if(n<1)return;
    if(src>=0 && src<n)*s=src;
    if(dst>=0 && dst<n && dst!=*s)*d=dst;
    if(*d==*s || *d<0 || *d>=n)*d=(*s+1)%n;
}
#endif
