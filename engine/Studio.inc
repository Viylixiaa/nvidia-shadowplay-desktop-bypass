/* Included once in the renderer's UI thread. */
#define F3_ID 103
#include "ReplayPolicy.h"
#define REPLAY_TIMER 415
static ULONGLONG replayStart;
static HWND replayFocus;
static void cancelReplay(void){
 KillTimer(window,REPLAY_TIMER);replayFocus=NULL;
}
static BOOL replayRegistered;
static unsigned replayMode;
static const wchar_t *knobs[]={L"Contrast",L"Saturation",L"Brightness",L"Warmth",L"Shadows",L"Highlight recovery"};
static const wchar_t *sizes[]={L"1080p  -  1920 x 1080",L"1440p / 2K  -  2560 x 1440",L"4K UHD  -  3840 x 2160"};
static const wchar_t *replays[]={L"Off / bind F3 in NVIDIA",L"F3 sends Alt+F10",L"F3 sends Alt+Shift+F10"};
static DWORD readOption(const wchar_t *key,DWORD fallback,DWORD max){
 DWORD v=0,n=sizeof(v);
 return RegGetValueW(HKEY_CURRENT_USER,gamingSettingsKey,key,RRF_RT_REG_DWORD,NULL,&v,&n)==ERROR_SUCCESS&&v<=max?v:fallback;
}
static void saveOption(const wchar_t *key,DWORD v){
 RegSetKeyValueW(HKEY_CURRENT_USER,gamingSettingsKey,key,REG_DWORD,&v,sizeof(v));
}
static void saveGrade(void){
 saveOption(L"Look",look);
 RegSetKeyValueW(HKEY_CURRENT_USER,gamingSettingsKey,L"GradeAdjust",REG_BINARY,adjust,sizeof(adjust));
 gradeDirty=TRUE;
}
static void loadStudio(void){
 resolution=readOption(L"Resolution",0,2);
 look=readOption(L"Look",0,LOOK_COUNT-1);
 hdrInput=readOption(L"HdrToSdr",0,1);
 replayMode=readOption(L"ReplayF3",1,2);
 DWORD n=sizeof(adjust);
 if(RegGetValueW(HKEY_CURRENT_USER,gamingSettingsKey,L"GradeAdjust",RRF_RT_REG_BINARY,NULL,adjust,&n)!=ERROR_SUCCESS||n!=sizeof(adjust))memset(adjust,0,sizeof(adjust));
 for(int i=0;i<6;i++)if(adjust[i]<-5||adjust[i]>5)adjust[i]=0;
}
static void registerReplay(void){
 cancelReplay();
 if(replayRegistered)UnregisterHotKey(window,F3_ID);
 replayRegistered=replayMode&&RegisterHotKey(window,F3_ID,MOD_NOREPEAT,VK_F3);
 if(replayMode&&!replayRegistered)notifyUser(L"F3 unavailable - shortcut in use");
}
static void replayRequest(void){
 if(!replayMode||!replayRegistered||replayFocus)return;
 replayFocus=GetForegroundWindow();replayStart=GetTickCount64();
 if(!replayFocus||!SetTimer(window,REPLAY_TIMER,16,NULL)){
  cancelReplay();notifyUser(L"Replay shortcut unavailable");
 }
}
static void replayTick(void){
 if(!replayFocus)return;
 const int mods[]={VK_F3,VK_MENU,VK_CONTROL,VK_SHIFT,VK_LWIN,VK_RWIN,VK_F10};
 BOOL held=FALSE;
 for(unsigned i=0;i<sizeof(mods)/sizeof(*mods);i++)if(GetAsyncKeyState(mods[i])&0x8000)held=TRUE;
 enum ReplayDecision action=replayDecision(replayMode,replayRegistered,
     GetForegroundWindow()==replayFocus,held,GetTickCount64()-replayStart);
 if(action==REPLAY_WAIT)return;
 cancelReplay();
 if(action==REPLAY_CANCEL){notifyUser(L"Replay cancelled - retry F3");return;}
 INPUT keys[6]={0};UINT n=0;
 WORD chord[]={VK_LMENU,VK_LSHIFT,VK_F10};
 if(replayMode==1)chord[1]=VK_F10;
 UINT len=replayMode==1?2:3;
 for(UINT i=0;i<len;i++){
  keys[n].type=INPUT_KEYBOARD;
  keys[n].ki.wScan=(WORD)MapVirtualKeyW(chord[i],MAPVK_VK_TO_VSC);
  if(!keys[n].ki.wScan){notifyUser(L"Replay key mapping failed");return;}
  keys[n++].ki.dwFlags=KEYEVENTF_SCANCODE;
 }
 for(UINT i=len;i>0;i--){keys[n]=keys[i-1];keys[n++].ki.dwFlags|=KEYEVENTF_KEYUP;}
 UINT sent=SendInput(n,keys,sizeof(INPUT));
 if(sent!=n){
  if(sent){UINT heldCount=sent<=len?sent:n-sent;if(heldCount)SendInput(heldCount,keys+n-heldCount,sizeof(INPUT));}
  notifyUser(L"Replay shortcut blocked");
 }else notifyUser(L"Replay requested");
}
static void pick(HMENU menu,UINT id,const wchar_t *label,BOOL selected){
 AppendMenuW(menu,MF_STRING|(selected?MF_CHECKED:0),id,label);
}
static void studioMenu(HMENU root){
 HMENU presets=CreatePopupMenu(),tune=CreatePopupMenu(),size=CreatePopupMenu(),keys=CreatePopupMenu(),color=CreatePopupMenu();
 for(unsigned i=0;i<LOOK_COUNT;i++)pick(presets,500+i,looks[i].name,i==look);
 for(int i=0;i<6;i++){
  HMENU sub=CreatePopupMenu();wchar_t label[64];
  for(int j=-5;j<=5;j++){
   swprintf(label,64,j==0?L"Default":L"%+d",j);
   pick(sub,600+i*11+j+5,label,adjust[i]==j);
  }
  swprintf(label,64,L"%ls  (%+d)",knobs[i],adjust[i]);
  AppendMenuW(tune,MF_POPUP,(UINT_PTR)sub,label);
 }
 AppendMenuW(tune,MF_STRING,670,L"Reset adjustments");
 pick(color,680,L"SDR",!hdrInput);pick(color,681,L"HDR to SDR (Windows capture)",hdrInput);
 for(unsigned i=0;i<3;i++){pick(size,700+i,sizes[i],resolution==i);pick(keys,710+i,replays[i],replayMode==i);}
 AppendMenuW(root,MF_POPUP,(UINT_PTR)presets,L"Game filters");
 AppendMenuW(root,MF_POPUP,(UINT_PTR)tune,L"Adjust colors");
 AppendMenuW(root,MF_POPUP,(UINT_PTR)color,L"Input color range");
 AppendMenuW(root,MF_POPUP,(UINT_PTR)size,L"Recording resolution");
 AppendMenuW(root,MF_POPUP,(UINT_PTR)keys,replayMode&&!replayRegistered?L"F3 highlight (key unavailable)":L"F3 highlight");
 AppendMenuW(root,MF_SEPARATOR,0,NULL);
}
static BOOL studioAction(UINT id){
 if(id>=500&&id<500+LOOK_COUNT){look=id-500;memset(adjust,0,sizeof(adjust));saveGrade();notifyUser(looks[look].name);}
 else if(id>=600&&id<666){adjust[(id-600)/11]=(int)((id-600)%11)-5;saveGrade();}
 else if(id==670){memset(adjust,0,sizeof(adjust));saveGrade();}
 else if(id==680||id==681){
  if(id==681&&MessageBoxW(window,L"Use this only with Windows HDR enabled on the source monitor. Windows capture may show a border. The output will be tone-mapped SDR.",titleBase,MB_YESNO|MB_ICONINFORMATION)!=IDYES)return TRUE;
  hdrInput=id==681;saveOption(L"HdrToSdr",hdrInput);
  if(hdrInput){preferDuplication=TRUE;setWinCapturePreference(TRUE);}
  gradeDirty=TRUE;captureReinit=TRUE;
 }else if(id>=700&&id<=702){
  if(id-700==resolution)return TRUE;
  if(MessageBoxW(window,L"Finish your current clip before changing resolution. Higher resolutions use more GPU resources. Apply now?",titleBase,MB_YESNO|MB_ICONQUESTION)==IDYES)pendingResolution=(int)id-700;
 }else if(id>=710&&id<=712){
  replayMode=id-710;saveOption(L"ReplayF3",replayMode);registerReplay();
 }else return FALSE;
 return TRUE;
}
