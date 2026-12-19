#include "ToastMotion.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    for(int distance=0;distance<=72;distance++) {
        ToastMotion previous=toastMotion(0,distance);
        assert(previous.alpha==0&&previous.offset==distance&&!previous.finished);
        for(unsigned t=1;t<=TOAST_ENTER_MS+20;t++) {
            ToastMotion m=toastMotion(t,distance);
            assert(m.alpha>=previous.alpha&&m.alpha<=255);
            assert(m.offset<=previous.offset&&m.offset>=0);
            assert(m.finished==(t>=TOAST_ENTER_MS));
            previous=m;
        }
        assert(previous.alpha==255&&previous.offset==0&&previous.finished);
    }
    puts("17,520 toast motion samples passed");
}
