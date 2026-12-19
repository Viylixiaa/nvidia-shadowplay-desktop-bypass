#ifndef QXNDELLE_REGION_SET_H
#define QXNDELLE_REGION_SET_H
#include "CaptureRegion.h"
/* A bounded copy plan. Each rectangle is copied from the current complete
 * desktop, including move sources/destinations. Never approximate away
 * changed pixels. Merge cheap neighboring boxes; collapse to one bounding
 * box if the metadata is too fragmented. */
#define MAX_COPY_REGIONS 4
#define COPY_COMMAND_PIXELS 4096
typedef struct { CaptureRegion rect[MAX_COPY_REGIONS]; unsigned count; int collapsed; } CaptureRegionSet;
static inline int64_t regionArea(CaptureRegion r) {
    return regionEmpty(r)?0:(int64_t)(r.right-r.left)*(r.bottom-r.top);
}
static inline CaptureRegion regionUnion(CaptureRegion a,CaptureRegion b,int w,int h) {
    regionAdd(&a,b.left,b.top,b.right,b.bottom,w,h);
    return a;
}
static inline CaptureRegionSet regionSetFull(int w,int h) {
    CaptureRegionSet s={0};s.count=1;s.rect[0]=regionFull(w,h);return s;
}
static inline int regionSetIsFull(CaptureRegionSet s,int w,int h) {
    return s.count==1&&regionIsFull(s.rect[0],w,h);
}
static inline CaptureRegion regionSetBounds(CaptureRegionSet s,int w,int h) {
    CaptureRegion r={0};
    for(unsigned i=0;i<s.count;i++)r=regionUnion(r,s.rect[i],w,h);
    return r;
}
static inline void regionSetAdd(CaptureRegionSet *s,int l,int t,int r,int b,int w,int h) {
    CaptureRegion q={0};regionAdd(&q,l,t,r,b,w,h);
    if(regionEmpty(q))return;
    if(s->collapsed) {s->rect[0]=regionUnion(s->rect[0],q,w,h);return;}
    /* A region can replace all overlapping/nearby boxes if their union
     * costs no more than their combined pixels plus one API call estimate.
     * Restart after merging as the merged rectangle may cover others. */
    for(unsigned i=0;i<s->count;) {
        CaptureRegion u=regionUnion(q,s->rect[i],w,h);
        if(regionArea(u)<=regionArea(q)+regionArea(s->rect[i])+COPY_COMMAND_PIXELS) {
            q=u;s->rect[i]=s->rect[--s->count];i=0;
        } else i++;
    }
    if(s->count==MAX_COPY_REGIONS) {
        q=regionUnion(q,regionSetBounds(*s,w,h),w,h);
        s->count=1;s->rect[0]=q;s->collapsed=1;
    } else s->rect[s->count++]=q;
}
static inline CaptureRegionSet regionSetFinish(CaptureRegionSet s,int w,int h) {
    if(!s.count)return regionSetFull(w,h);
    int64_t pixels=0;
    for(unsigned i=0;i<s.count;i++)pixels+=regionArea(s.rect[i]);
    CaptureRegion bound=regionSetBounds(s,w,h);
    /* Never transfer more pixels than the previous bounding/full plan.
     * Overlapping unmerged rectangles can overcount their coverage. */
    if(regionArea(bound)<=pixels+(int64_t)COPY_COMMAND_PIXELS*(s.count-1)) {
        if(regionIsFull(regionPreferFull(bound,w,h),w,h))return regionSetFull(w,h);
        s.count=1;s.rect[0]=bound;
    } else if(pixels*4>=(int64_t)w*h*3) {
        return regionSetFull(w,h);
    }
    return s;
}
static inline int regionSetCovers(CaptureRegionSet newer,CaptureRegionSet older) {
    if(!older.count||!newer.count)return 0;
    for(unsigned i=0;i<older.count;i++) {
        int covered=0;
        for(unsigned j=0;j<newer.count;j++)if(regionContains(newer.rect[j],older.rect[i])){covered=1;break;}
        if(!covered)return 0;
    }
    return 1;
}
#endif
