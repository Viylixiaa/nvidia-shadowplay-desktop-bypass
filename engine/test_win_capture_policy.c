#include "WinCapturePolicy.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    assert(!winCaptureFallback(0,0,0));
    assert(!winCaptureFallback(0,0,3499));
    assert(winCaptureFallback(0,0,3500));
    assert(!winCaptureFallback(0,1,10000000));
    assert(winCaptureFallback(1,1,1));
    assert(winCaptureFallback(1,0,1));
    assert(winCaptureSizeValid(1920,1080,1920,1080));
    assert(!winCaptureSizeValid(1920,1079,1920,1080));
    assert(!winCaptureSizeValid(0,1080,1920,1080));
    assert(!winCaptureSizeValid(-1,1080,1920,1080));
    puts("10 GPU-direct fallback/size checks passed");
}
