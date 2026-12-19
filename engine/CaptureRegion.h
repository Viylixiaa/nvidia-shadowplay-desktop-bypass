#ifndef QXNDELLE_CAPTURE_REGION_H
#define QXNDELLE_CAPTURE_REGION_H
#include <stdint.h>
/* Union of updated pixel regions in a desktop frame. Use a full copy for
 * large regions, unavailable metadata, and the first captured frame. */
typedef struct {int left,top,right,bottom;} CaptureRegion;
static inline CaptureRegion regionFull(int w,int h) {return (CaptureRegion){0,0,w,h};}
static inline int regionEmpty(CaptureRegion r) {return r.left>=r.right||r.top>=r.bottom;}
static inline int regionIsFull(CaptureRegion r,int w,int h) {
    return r.left==0&&r.top==0&&r.right==w&&r.bottom==h;
}
/* A newer patch can supersede an older one only if every older pixel
 * falls inside the newer rectangle. Empty metadata is never sufficient. */
static inline int regionContains(CaptureRegion outer,CaptureRegion inner) {
    return !regionEmpty(outer) && !regionEmpty(inner) &&
        outer.left<=inner.left && outer.top<=inner.top &&
        outer.right>=inner.right && outer.bottom>=inner.bottom;
}
static inline void regionAdd(CaptureRegion *r,int l,int t,int right,int bottom,int w,int h) {
    if(l<0)l=0;
    if(t<0)t=0;
    if(right>w)right=w;
    if(bottom>h)bottom=h;
    if(l>=right||t>=bottom)return;
    if(regionEmpty(*r)){*r=(CaptureRegion){l,t,right,bottom};return;}
    if(l<r->left)r->left=l;
    if(t<r->top)r->top=t;
    if(right>r->right)r->right=right;
    if(bottom>r->bottom)r->bottom=bottom;
}
static inline CaptureRegion regionPreferFull(CaptureRegion r,int w,int h) {
    if(regionEmpty(r))return regionFull(w,h);
    int64_t area=(int64_t)(r.right-r.left)*(r.bottom-r.top);
    return area*4 >= (int64_t)w*h*3 ? regionFull(w,h) : r;
}
#endif
