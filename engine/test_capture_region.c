#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "CaptureRegion.h"
static void patch(unsigned char *dst,const unsigned char *src,CaptureRegion r,int width) {
    for(int y=r.top;y<r.bottom;y++)
        memcpy(dst+y*width+r.left,src+y*width+r.left,r.right-r.left);
}
int main(void) {
    CaptureRegion r={0};
    assert(regionEmpty(r));
    regionAdd(&r,10,20,30,40,100,100);
    assert(r.left==10 && r.top==20 && r.right==30 && r.bottom==40);
    regionAdd(&r,5,25,70,50,100,100);
    assert(r.left==5 && r.top==20 && r.right==70 && r.bottom==50);
    regionAdd(&r,-30,-20,2,2,100,100);
    assert(r.left==0 && r.top==0 && r.right==70 && r.bottom==50);
    regionAdd(&r,999,999,1000,1000,100,100);
    assert(r.right==70 && r.bottom==50);
    assert(!regionIsFull(regionPreferFull(r,100,100),100,100));
    assert(regionIsFull(regionPreferFull((CaptureRegion){0,0,90,90},100,100),100,100));
    assert(regionIsFull(regionPreferFull((CaptureRegion){0},100,100),100,100));
    assert(regionIsFull(regionFull(1920,1080),1920,1080));
    // Distinct changes across queued frames must be applied in order.
    unsigned char before[64]={0},a[64]={0},b[64]={0},dst[64]={0};
    memcpy(a,before,64);a[1]=7;a[2]=8;
    memcpy(b,a,64);b[50]=99;
    patch(dst,a,(CaptureRegion){1,0,3,1},8);
    patch(dst,b,(CaptureRegion){2,6,3,7},8);
    assert(!memcmp(dst,b,64));
    // A newer full update supersedes every older patch.
    patch(dst,a,regionFull(8,8),8);assert(!memcmp(dst,a,64));
    assert(regionContains(regionFull(8,8),(CaptureRegion){1,0,3,1}));
    assert(regionContains((CaptureRegion){1,0,4,3},(CaptureRegion){1,0,3,1}));
    assert(!regionContains((CaptureRegion){2,0,4,3},(CaptureRegion){1,0,3,1}));
    assert(!regionContains((CaptureRegion){0},(CaptureRegion){1,0,3,1}));
    assert(!regionContains(regionFull(8,8),(CaptureRegion){0}));
    // If newer pixels cover every earlier change, one upload is equivalent.
    memcpy(b,a,64);b[1]=22;b[2]=33;b[3]=44;
    memset(dst,0,64);
    patch(dst,b,(CaptureRegion){1,0,4,1},8);
    assert(!memcmp(dst,b,64));
    puts("17 capture-region tests passed");
}
