/* Native simulation of WinRT permission outcomes and the live session. */
#include <assert.h>
#include <stdio.h>
#include <stddef.h>
#define STDMETHODCALLTYPE
typedef int HRESULT,INT32,BOOL,AsyncStatus,IAsyncInfo;
typedef unsigned char BYTE;
typedef struct {unsigned a,b,c;unsigned char d[8];} GUID;
enum {TRUE=1,FALSE=0,S_OK=0,E_PENDING=-1,E_FAIL=-2,E_ABORT=-3,E_ACCESSDENIED=-4,Started=0,Completed,Canceled,Error};
#define FAILED(x) ((x)<0)
#define SUCCEEDED(x) ((x)>=0)
#define RELEASE(x) ((x)=NULL)
static int active=1,state,code,required=1,writes,ignore;
static void *session=&active;
static int query(const GUID*,void**);
#define QI(p,i,v) query(i,(void**)(v))
#define factory(n,i,v) query(i,v)
#define IAsyncInfo_Cancel(i) 0
#define IAsyncInfo_get_Status(i,s) (*(s)=state,0)
#define IAsyncInfo_get_ErrorCode(i,e) (*(e)=E_FAIL,0)
#include "../engine/BorderAccess.inc"
static int get(BorderSession *s,BYTE *b){(void)s;*b=required;return 0;}
static int set(BorderSession *s,BYTE b){(void)s;if(!ignore)required=b;writes++;return 0;}
static int results(PermissionResult *r,int *v){(void)r;*v=code;return 0;}
static int request(BorderAccess *a,int kind,PermissionResult **r){
    (void)a;assert(kind==0);
    static const struct ResultV v={.GetResults=results};
    static PermissionResult value={&v};*r=&value;return 0;
}
static int query(const GUID *id,void **out){
    static const struct BorderV v={.Get=get,.Set=set};
    static BorderSession b={&v};
    static const struct AccessV a={.Request=request};
    static BorderAccess access={&a};
    if(id==&iidAccess)*out=&access;else if(id==&iidAsync)*out=&state;else *out=&b;
    return 0;
}
int main(void){
    for(code=0;code<4;code++){
        assert(borderBegin()==0);state=Started;assert(borderPoll()==E_PENDING);
        state=Completed;assert(borderPoll()==E_ACCESSDENIED);
        assert(!borderRequested()&&!borderPending()&&writes==0);
    }
    for(state=Canceled;state<=Error;state++){assert(!borderBegin());assert(borderPoll()<0&&!writes);}
    code=4;state=Completed;ignore=1;assert(!borderBegin());assert(borderPoll()<0&&!borderRequested());
    ignore=0;assert(!borderBegin());assert(borderPoll()==0&&borderRequested()&&!required);
    assert(borderConsentStatus()==4 && borderAccepted());
    ignore=1;
    assert(borderRestore()==E_ACCESSDENIED && borderRequested() && borderAccepted());
    ignore=0;
    assert(!borderRestore()&&required&&!borderRequested());
    borderLoad(TRUE);ignore=1;
    assert(applyBorder(TRUE)==E_ACCESSDENIED && !borderAccepted() && borderRequested());
    ignore=0;assert(!borderBegin());assert(!borderPoll() && borderAccepted());
    assert(!borderRestore());assert(!borderBegin());assert(borderBegin()==E_PENDING);
    endPermission(TRUE);assert(!borderPending() && borderPoll()==E_ABORT);
    puts("Consent, rejection, cancellation, failure, ignored property and restore passed");
}
