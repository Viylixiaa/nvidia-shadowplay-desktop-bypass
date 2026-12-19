#ifndef TOAST_ROUTE_H
#define TOAST_ROUTE_H
#include <wchar.h>
/* An empty choice follows focus. A missing fixed display temporarily
 * selects primary without forgetting the saved Windows device. */
static inline int toastRoute(const wchar_t *choice,const wchar_t names[][32],int n,int active,int primary) {
    if(!n)return -1;
    if(!choice[0]&&active>=0&&active<n)return active;
    if(choice[0])for(int i=0;i<n;i++)if(!wcscmp(choice,names[i]))return i;
    return primary>=0&&primary<n?primary:0;
}
#endif
