#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include "CaptureRegionSet.h"
static int covers(CaptureRegionSet s,int x,int y) {
    for(unsigned i=0;i<s.count;i++){
        CaptureRegion r=s.rect[i];
        if(x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom)return 1;
    }
    return 0;
}
static uint32_t rng=13;
static unsigned randomNumber(void){rng=rng*1664525u+1013904223u;return rng>>8;}
int main(void) {
    CaptureRegionSet r={0};
    regionSetAdd(&r,0,0,100,100,1920,1080);
    regionSetAdd(&r,1820,980,1920,1080,1920,1080);
    r=regionSetFinish(r,1920,1080);
    assert(r.count==2);
    assert(regionArea(r.rect[0])+regionArea(r.rect[1])==20000);
    assert(!covers(r,960,540));
    assert(covers(r,0,0)&&covers(r,1919,1079));
    CaptureRegionSet older={0}, newer={0};
    regionSetAdd(&older,0,0,100,100,1920,1080);
    regionSetAdd(&older,1820,980,1920,1080,1920,1080);
    regionSetAdd(&newer,0,0,101,101,1920,1080);
    assert(!regionSetCovers(newer,older));
    regionSetAdd(&newer,1819,979,1920,1080,1920,1080);
    assert(regionSetCovers(newer,older));
    assert(!regionSetCovers(older,newer));
    assert(regionSetCovers(regionSetFull(1920,1080),newer));
    assert(regionSetIsFull(regionSetFinish((CaptureRegionSet){0},1920,1080),1920,1080));
    // 10,000 randomized plans, with negative/oversized rectangles,
    // verify every changed pixel survives merges, collapse and fallback.
    for(unsigned test=0;test<10000;test++) {
        CaptureRegionSet s={0};
        CaptureRegion baseline={0};
        unsigned char expected[128][128]={0};
        unsigned n=1+randomNumber()%18;
        for(unsigned i=0;i<n;i++) {
            int l=(int)(randomNumber()%170)-20,t=(int)(randomNumber()%170)-20;
            int r=l+(int)(randomNumber()%50),b=t+(int)(randomNumber()%50);
            regionSetAdd(&s,l,t,r,b,128,128);
            regionAdd(&baseline,l,t,r,b,128,128);
            for(int y=t<0?0:t;y<b&&y<128;y++)
                for(int x=l<0?0:l;x<r&&x<128;x++)expected[y][x]=1;
        }
        s=regionSetFinish(s,128,128);
        assert(s.count>0&&s.count<=MAX_COPY_REGIONS);
        int64_t actualArea=0;
        for(unsigned i=0;i<s.count;i++) {
            CaptureRegion a=s.rect[i];
            actualArea+=regionArea(a);
            assert(a.left>=0&&a.top>=0&&a.right<=128&&a.bottom<=128&&!regionEmpty(a));
        }
        assert(actualArea<=regionArea(regionPreferFull(baseline,128,128)));
        for(int y=0;y<128;y++)for(int x=0;x<128;x++)
            if(expected[y][x])assert(covers(s,x,y));
    }
    // Larger dimensions exercise sparse copy plans and the area bound.
    for(unsigned test=0;test<10000;test++) {
        CaptureRegionSet s={0};
        CaptureRegion baseline={0};
        unsigned n=1+randomNumber()%20;
        CaptureRegion original[20]={0};
        for(unsigned i=0;i<n;i++) {
            int l=(int)(randomNumber()%2100)-90,t=(int)(randomNumber()%1260)-90;
            int r=l+(int)(randomNumber()%500),b=t+(int)(randomNumber()%500);
            regionSetAdd(&s,l,t,r,b,1920,1080);
            regionAdd(&baseline,l,t,r,b,1920,1080);
            regionAdd(&original[i],l,t,r,b,1920,1080);
        }
        s=regionSetFinish(s,1920,1080);
        int64_t actualArea=0;
        for(unsigned i=0;i<s.count;i++)actualArea+=regionArea(s.rect[i]);
        assert(actualArea<=regionArea(regionPreferFull(baseline,1920,1080)));
        for(unsigned i=0;i<n;i++)if(!regionEmpty(original[i])) {
            CaptureRegionSet one={0};one.count=1;one.rect[0]=original[i];
            assert(regionSetCovers(s,one));
        }
    }
    puts("9 region-set checks and 20000 randomized coverage/transfer cases passed");
}
