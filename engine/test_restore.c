#include "RestorePolicy.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    for(unsigned m=0;m<=PREVIEW_READY_FULL;m++){
        assert(restoreMode(m,2,1)==m);
        assert(restoreMode(m,2,0)==PREVIEW_NORMAL);
        assert(restoreMode(m,1,1)==(m>=PREVIEW_READY?PREVIEW_PARKED:m));
    }
    assert(restoreMode(99,2,1)==PREVIEW_READY);
    for(int n=1;n<=12;n++)for(int i=-1;i<=n;i++)for(int j=-1;j<=n;j++){
        int s=0,d=n-1;restorePair(n,i,j,&s,&d);
        assert(s>=0 && s<n && d>=0 && d<n);
        assert(n==1 || s!=d);
        if(i>=0 && i<n)assert(s==i);
        if(j>=0 && j<n && s!=j)assert(d==j);
    }
    puts("Saved preview modes and monitor fallback checks passed");
}
