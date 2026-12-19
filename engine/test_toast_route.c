#include "ToastRoute.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    const wchar_t names[][32]={L"DISPLAY2",L"DISPLAY1"};
    assert(toastRoute(L"",names,2,0,1)==0);
    assert(toastRoute(L"",names,2,-1,1)==1);
    assert(toastRoute(L"DISPLAY1",names,2,0,1)==1);
    assert(toastRoute(L"DISPLAY2",names,2,1,1)==0);
    assert(toastRoute(L"DISPLAY1",names,1,0,0)==0);
    assert(toastRoute(L"DISPLAY3",names,2,0,1)==1);
    assert(toastRoute(L"",names,0,0,0)==-1);
    puts("7 notification routing checks passed");
}
