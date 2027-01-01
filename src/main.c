#include "common.h"
#include "startup.h"
#ifndef STARTUP_STATUS
#define STARTUP_STATUS() startupTask(STARTUP_QUERY)
#define STARTUP_CHANGE(owner,enable) changeStartup(owner,enable)
#define STARTUP_LAUNCH() startupTask(STARTUP_RUN)
#endif

#define HOST_CLASS L"TinyTray.Owner.6"
#define PANEL_CLASS L"TinyTray.Meter.6"
#define OPEN_SETTINGS (WM_APP+10)
#define UPDATE_PANEL (WM_APP+11)
#define TRAY_EVENT (WM_APP+12)
#define OPEN_TRAY_MENU (WM_APP+14)
#define RESUME_OVERLAY (WM_APP+15)
#define TIMER_SENSORS 1
#define TIMER_ATTACH 3
#define TIMER_LOGIN 5
#define TIMER_ALERT 6

static HINSTANCE instance;
static HWND host,bar,panel,settings;
static BOOL menuBusy,reopenMenu,renderPending,traySample;
static Surface picture;
static NOTIFYICONDATAW ni={.cbSize=sizeof(ni)};
static HWINEVENTHOOK barHook;
static UINT restart;
static int timerStep,sensorElapsed,frameElapsed;
static BOOL trackFrames,panelRequested;
static Config committed;
static BOOL wantPanel(void){return cfg.tray.panel||traySample;}
static U64 alertUntil,alertDemoUntil;
static BOOL stripNeeded(const Config *c){
 return c->tray.panel||traySample||(gameWindow&&c->game.enabled)||(settings&&!IsIconic(settings));
}
static void syncTimers(void);
static void sensorStatus(void);
static void openGameSettings(void);
static void openIconSettings(int index);
static void shortcutPressed(void);
static void openSettings(void);
static void updateSettings(void);
static void syncPreviewBounds(void);
static void cancelSettings(void);
static void uiRegister(void);
static BOOL uiKey(MSG *msg);
static void showMenu(void);
static void attach(void);
static void refresh(void);
static void postRefresh(void){
 if(host && !renderPending){renderPending=TRUE;PostMessageW(host,UPDATE_PANEL,0,0);}
}
static void CALLBACK moved(HWINEVENTHOOK hook,DWORD ev,HWND wnd,LONG obj,LONG child,DWORD tid,DWORD time){
 if(wnd==bar && obj==OBJID_WINDOW)postRefresh();
}
static void attach(void){
 panelRequested=wantPanel();
 if(!panelRequested){
  KillTimer(host,TIMER_ATTACH);
  if(barHook){UnhookWinEvent(barHook);barHook=NULL;}
  if(panel)DestroyWindow(panel);
  dropSurface(&picture);
  bar=FindWindowW(L"Shell_TrayWnd",NULL);
  return;
 }
 if(panel && IsWindow(panel))return;
 bar=FindWindowW(L"Shell_TrayWnd",NULL);
 if(bar)panel=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_LAYERED,PANEL_CLASS,L"TinyTray",
    WS_CHILD,0,0,1,1,bar,NULL,instance,NULL);
 if(!panel){SetTimer(host,TIMER_ATTACH,900,NULL);return;}
 KillTimer(host,TIMER_ATTACH);
 if(barHook)UnhookWinEvent(barHook);
 DWORD tid=GetWindowThreadProcessId(bar,NULL);
 if(tid)barHook=SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE,EVENT_OBJECT_LOCATIONCHANGE,NULL,moved,0,tid,WINEVENT_OUTOFCONTEXT);
}
typedef struct {int left,right,height,alignRight;} Slot;
static Slot trayLayoutSide(int span,int height,int start,int iconsEnd,int tray,int limit,int dx,int side){
 int first=start>=0&&start<span?start:span*38/100;
 int last=iconsEnd>first&&iconsEnd<=span?iconsEnd:first+height;
 if(first>=span/5)last=max(last,span-first);
 int leftEnd=max(0,first-12),rightStart=min(span,last+12);
 int rightEnd=tray>0&&tray<=span?tray-6:span-min(278,span/4);
 int leftRoom=leftEnd-10,rightRoom=rightEnd-rightStart;
 // A left-aligned Start can leave no room at all on the requested side.
 BOOL right=side?(rightRoom>=96||rightRoom>=leftRoom):(leftRoom<96&&rightRoom>leftRoom);
 if(right){
  int end=bound(rightEnd+dx,min(rightEnd,rightStart+96),rightEnd);
  return (Slot){limit?max(rightStart,end-limit):rightStart,end,max(0,height-2),TRUE};
 }
 int begin=bound(10+dx,0,max(0,leftEnd-96));
 if(limit)leftEnd=min(leftEnd,begin+limit);
 return (Slot){begin,leftEnd,max(0,height-2),FALSE};
}
static Slot trayLayout(int span,int height,int start,int iconsEnd,int tray,int limit,int dx){
 return trayLayoutSide(span,height,start,iconsEnd,tray,limit,dx,cfg.side);
}
static int barEdge(PCWSTR name,int origin,BOOL end){
 HWND item=bar?FindWindowExW(bar,NULL,name,NULL):NULL;
 RECT r;
 if(!item||!GetWindowRect(item,&r)||r.right<=r.left)return -1;
 return (end?r.right:r.left)-origin;
}
static Slot slotAtSide(int limit,int dx,int side){
 RECT r;
 if(!bar||!GetWindowRect(bar,&r))
  r=(RECT){0,0,GetSystemMetrics(SM_CXSCREEN),MulDiv(48,GetDpiForSystem(),96)};
 return trayLayoutSide(r.right-r.left,r.bottom-r.top,barEdge(L"Start",r.left,FALSE),
   barEdge(L"ReBarWindow32",r.left,TRUE),barEdge(L"TrayNotifyWnd",r.left,FALSE),limit,dx,side);
}
static Slot slotAt(int limit,int dx){return slotAtSide(limit,dx,cfg.side);}
static Slot currentSlot(int limit){return slotAt(limit,cfg.dx);}
static Slot slot(void){return currentSlot(cfg.limit);}
static BOOL prepare(const Metrics *m,Surface *s,Slot area){
 int w=area.right-area.left;
 if(!render(m,s,w,area.height))return FALSE;
 if(s->w>w||s->h>area.height){
  // Only for extreme user settings. Keep the entire line inside the available space.
  Surface fit={0};int destW=s->w,destH=s->h;
  if(destW>w){destH=max(1,MulDiv(destH,w,destW));destW=w;}
  if(destH>area.height){destW=max(1,MulDiv(destW,area.height,destH));destH=area.height;}
  if(!scaleSurface(&fit,s,destW,destH))return FALSE;
  dropSurface(s);*s=fit;
 }
 return TRUE;
}
#include "tray-icons.h"
#include "spikes.h"
#include "overlay.h"
static POINT trayPoint(Slot area,int w,int h){
 return (POINT){area.alignRight?area.right-w:area.left,bound((area.height+2-h)/2+cfg.dy,0,area.height+2-h)};
}
#include "alert-window.h"
// Publish diagnostics like the existing temperature status. No logfile,
// network, or game access is needed to verify the currently displayed FPS.
static void frameStatus(void){
 if(!host)return;
 static DWORD last[8];
 DWORD values[]={data.fps,frameSource,(DWORD)target,(DWORD)wddmStatus,session!=0,
                 traceError?traceError:providerError,kernelActive,kernelError};
 static const WCHAR *names[]={L"TinyTray.FPS",L"TinyTray.FPS.Source",L"TinyTray.FPS.PID",
  L"TinyTray.FPS.WDDM",L"TinyTray.FPS.ETW",L"TinyTray.FPS.Error",L"TinyTray.FPS.Kernel",L"TinyTray.FPS.KernelError"};
 for(int i=0;i<COUNT(values);i++)if(last[i]!=values[i]){
  if(values[i])SetPropW(host,names[i],(HANDLE)(ULONG_PTR)values[i]);
  else RemovePropW(host,names[i]);
  last[i]=values[i];
 }
}
static void refresh(void){
 checkSpikeConfig();
 if(alertUntil||alertDemoUntil||spikes.timerAt)expireSpikes(GetTickCount64());
 if(host&&panelRequested!=wantPanel())attach();
 if(settings)syncPreviewBounds();
 BOOL hardwareBefore=sensorMask!=0;
 if(sensorMask!=wantedSensors(&cfg)){
  // Enabling extra counters on demand can reset the PDH rate query.
  // Keep the real CPU sample that caused this alert for the first paint.
  int cpu=data.cpu,peak=data.peak;
  refreshSensors();
  if(!cpuSampleValid&&(activeAlertBits()&TI_BIT(TI_CPU)))data.cpu=cpu;
  if(!peakSampleValid&&(activeAlertBits()&TI_BIT(TI_PEAK)))data.peak=peak;
  sensorStatus();
  if(settings)updateSettings();
 }
 updateLoads(FALSE);
 if(trackFrames!=framesWanted()||hardwareBefore!=(sensorMask!=0)||(!settings&&!trackFrames&&session))syncTimers();
 updateTrayIcons();syncAlertView();
 if(gameWindow)updateGame(GetForegroundWindow(),TRUE);
 frameStatus();
 if(!panel)return;
 RECT r;
 if((!cfg.tray.panel&&!traySample)||!GetWindowRect(bar,&r)||!IsWindowVisible(bar)||r.top>=GetSystemMetrics(SM_CYSCREEN)-4||r.bottom<=4){
  if(IsWindowVisible(panel))ShowWindow(panel,SW_HIDE);
  return;
 }
 Slot area=slot();
 Metrics model;if(traySample)model=example(FALSE);
 if(!prepare(traySample?&model:&data,&picture,area)){ShowWindow(panel,SW_HIDE);return;}
 POINT pt=trayPoint(area,picture.w,picture.h);
 if(alertOverlaps((POINT){r.left+pt.x,r.top+pt.y},picture.w,picture.h)){ShowWindow(panel,SW_HIDE);return;}
 SetWindowPos(panel,HWND_TOP,pt.x,pt.y,picture.w,picture.h,SWP_NOACTIVATE);
 POINT src={0};
 SIZE size={picture.w,picture.h};
 BLENDFUNCTION blendFn={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
 BOOL shown=UpdateLayeredWindow(panel,NULL,NULL,&size,picture.dc,&src,0,&blendFn,ULW_ALPHA);
 SetPropW(host,L"TinyTray.Paint",(HANDLE)(INT_PTR)(shown?1:-((int)GetLastError())));
 if(shown){
  if(!IsWindowVisible(panel))SetWindowPos(panel,HWND_TOP,0,0,0,0,SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOMOVE|SWP_NOSIZE);
 }
}
static void syncTimers(void){
 // One wake-up and one paint for coincident FPS and hardware samples.
 BOOL wasTracking=trackFrames;
 trackFrames=framesWanted();
 if(trackFrames&&!wasTracking){
  if(!displayMonitor)openDisplay();
  if(!settings&&committed.quality==QUALITY_FINE&&!session)startTrace();
 }
 BOOL hardware=wantedSensors(&cfg)!=0;
 timerStep=trackFrames?(hardware?min(periods[cfg.period],1000):1000):periods[cfg.period];
 sensorElapsed=frameElapsed=0;
 if(trackFrames||hardware)SetTimer(host,TIMER_SENSORS,timerStep,NULL);
 else KillTimer(host,TIMER_SENSORS);
 if(!trackFrames){
  if(target)setTarget(0);
  if(session){
   if(settings)traceProcess(0);
   else stopTrace();
  }
 }
}
static BOOL tick(void){
 BOOL changed=FALSE,hardware=FALSE,framesReady=FALSE;
 sensorElapsed+=timerStep;
 if(sensorElapsed>=periods[cfg.period]){
  sensorElapsed=0;
  if(sensorMask){sample();sensorStatus();hardware=changed=TRUE;}
 }
 if(trackFrames){
  frameElapsed+=timerStep;
  if(frameElapsed>=1000){
   BOOL hadTarget=target!=0;
   frameElapsed=0;frames();framesReady=TRUE;
   if(hadTarget||target)changed=TRUE;
  }
 }
 if((hardware||framesReady)&&(cfg.alerts.highlight||cfg.alerts.popup||cfg.alerts.sustain)){
  U64 now=GetTickCount64();
  sampleSpikes(hardware,framesReady,now);
  if(expireSpikes(now))changed=TRUE;
 }
 return changed;
}
static BOOL elevate(BOOL open,BOOL fps){
 WCHAR exe[MAX_PATH];
 if(!GetModuleFileNameW(NULL,exe,COUNT(exe)))return FALSE;
 SHELLEXECUTEINFOW req={.cbSize=sizeof(req),.hwnd=settings?settings:host,
    .lpVerb=L"runas",.lpFile=exe,.lpParameters=fps?(open?L"/fps-settings":L"/fps"):(open?L"/sensor-settings":L"/sensor"),.nShow=SW_SHOWNORMAL};
 return ShellExecuteExW(&req);
}
static int startupEdit(void);
static BOOL commitStartup(int change);
static BOOL saveRollbackPoint(void);
static BOOL revertHistory(void);
static BOOL commitSettings(void){
 if(settings&&!saveRollbackPoint()){
  MessageBoxW(settings,L"Не удалось сохранить предыдущий вид. Настройки не изменены.",L"TinyTray",MB_OK|MB_ICONWARNING);
  return FALSE;
 }
 if(!saveConfig()){
  BOOL restored=!settings||revertHistory();
  MessageBoxW(settings?settings:host,restored?L"Не удалось сохранить настройки в профиле Windows. Проверьте права на запись и повторите попытку.":
   L"Профиль не изменён. Не удалось восстановить историю настроек.",
   L"TinyTray",MB_OK|MB_ICONWARNING);
  return FALSE;
 }
 committed=cleanProfile(&cfg);
 return TRUE;
}
static void rollbackSettings(const Config *before){
 committed=*before;
 if(!storeProfile(before))MessageBoxW(settings?settings:host,
   L"Не удалось восстановить старый профиль. Новые параметры остались сохранёнными.",L"TinyTray",MB_OK|MB_ICONWARNING);
 else if(settings&&!revertHistory())MessageBoxW(settings,L"Не удалось восстановить историю настроек.",L"TinyTray",MB_OK|MB_ICONWARNING);
}
static BOOL restartElevated(BOOL fps){
 // The elevated instance must see the new profile when it starts.
 Config before=committed;
 if(!commitSettings())return FALSE;
 if(!elevate(settings!=NULL,fps)){rollbackSettings(&before);return FALSE;}
 if(settings)DestroyWindow(settings);
 DestroyWindow(host);return TRUE;
}
static void enableRyzen(void){
 if(sensor.state!=RYZEN_NEEDS_ADMIN)return;
 Config before=cfg;
 if(!(iconSensors(&cfg)&S_TEMP)){cfg.enabled[BLOCK_CPU]=1;cfg.show[O_CPUTEMP]=1;}
 if(!restartElevated(FALSE))cfg=before;
}
static void sensorStatus(void){
 if(!host)return;
 SetPropW(host,L"TinyTray.Opacity",(HANDLE)(INT_PTR)(cfg.opacity+1));
 SetPropW(host,L"TinyTray.CPU.State",(HANDLE)(INT_PTR)(sensor.state+1));
 SetPropW(host,L"TinyTray.CPU.Celsius",(HANDLE)(INT_PTR)(data.cpuTemp+1));
 SetPropW(host,L"TinyTray.CPU.HResult",(HANDLE)(ULONG_PTR)(DWORD)sensor.status);
}
static BOOL applyConfig(BOOL prompt){
 int startup=settings?startupEdit():0;
 BOOL relaunch=startup>0&&!elevated();
 BOOL hadTrace=session!=0,wantTrace=cfg.quality==QUALITY_FINE&&framesWanted()&&!relaunch;
 if(wantTrace){
  if(!session)startTrace();
  if(!session && prompt){
   if(traceError==ERROR_ACCESS_DENIED){
    if(MessageBoxW(settings?settings:host,
      L"Покадровая статистика требует прав администратора. Перезапустить TinyTray с запросом Windows?\n\nОбычный FPS доступен без повышения прав.",
      L"TinyTray",MB_YESNO|MB_ICONQUESTION)!=IDYES)return FALSE;
    return restartElevated(TRUE);
   }
   WCHAR message[128];wsprintfW(message,L"Сбор ETW недоступен. Код Windows %u.",traceError);
   MessageBoxW(settings?settings:host,message,L"TinyTray",MB_OK|MB_ICONINFORMATION);return FALSE;
  }
 }
 Config before=committed;
 if(!commitSettings()){
  if(!hadTrace&&session)stopTrace();
  return FALSE;
 }
 if(startup&&!commitStartup(startup)){
  rollbackSettings(&before);
  if(!hadTrace&&session)stopTrace();
  return FALSE;
 }
 if(relaunch){
  if(STARTUP_LAUNCH()==S_OK){
   DestroyWindow(settings);DestroyWindow(host);return TRUE;
  }
  MessageBoxW(settings,L"Автозапуск сохранён. Не удалось запустить защищённую копию сейчас. Она запустится при следующем входе в Windows.",L"TinyTray",MB_OK|MB_ICONWARNING);
 }
 if(!wantTrace&&session)stopTrace();
 refreshSensors();sensorStatus();syncTimers();postRefresh();return TRUE;
}
// A second tray click can arrive inside TrackPopupMenu's modal loop.
// Unwind that loop first, including when a settings drop-down owns it.
static int trackMenu(HWND owner,HMENU menu,POINT pt){
 menuBusy=TRUE;
 int id=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,pt.x,pt.y,0,owner,NULL);
 menuBusy=FALSE;
 DestroyMenu(menu);
 if(host)PostMessageW(host,WM_NULL,0,0);
 if(reopenMenu){
  reopenMenu=FALSE;
  if(host)PostMessageW(host,OPEN_TRAY_MENU,0,0);
  return 0;
 }
 return id;
}
static HICON meterIcon(void){
 return (HICON)LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,
   GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_DEFAULTCOLOR);
}
// Explorer and PnP devices may be late at sign-in. Never change service
// settings. Retry the missing sources for at most a minute, then stop.
static int loginRetries;
static BOOL waitingForRyzen(void){
 return (sensorMask&S_TEMP)&&(sensor.state==RYZEN_UNAVAILABLE||sensor.state==RYZEN_BUSY);
}
static BOOL waitingForLogin(void){
 if(waitingForRyzen()||((sensorMask&S_GPU_ALL)&&!dev)||!bar||!IsWindow(bar))return TRUE;
 if(mainIconActive)return FALSE;
 for(int i=0;i<TI_COUNT;i++)if(sentIcons[i].active)return FALSE;
 return TRUE;
}
static void retryLogin(void){
 if(!loginRetries)return;
 if(waitingForRyzen()&&(!sensor.device||!sensor.mutex))initRyzen();
 if((sensorMask&S_GPU_ALL)&&!dev){closeNv();initNv();}
 if(!bar||!IsWindow(bar))attach();
 sample();sensorStatus();updateTrayIcons();
 if(!--loginRetries||!waitingForLogin()){KillTimer(host,TIMER_LOGIN);loginRetries=0;}
 postRefresh();
}
static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
 if(msg==restart&&restart){forgetTrayIcons();attach();postRefresh();return 0;}
 switch(msg){
 case OPEN_SETTINGS:openSettings();return 0;
 case OPEN_TRAY_MENU:showMenu();return 0;
 case RESUME_OVERLAY:{
  // Only resume the same foreground game after an explicit local upgrade.
  HWND active=GetForegroundWindow();DWORD pid=0;
  if(h==host&&cfg.game.enabled&&!gameWindow&&!settings&&(HWND)l==active&&
     GetWindowThreadProcessId(active,&pid)&&pid==(DWORD)w)toggleGame(active);
  return 0;
 }
 case WM_HOTKEY:
  if(h==host&&hud.keyId&&w==(WPARAM)hud.keyId&&HIWORD(l)==hud.key&&(LOWORD(l)&~MOD_NOREPEAT)==hud.mods)
   shortcutPressed();
  return 0;
 case GAME_MOVED:
  hud.pending=FALSE;if(gameWindow)updateGame(GetForegroundWindow(),FALSE);if(settings)syncPreviewBounds();return 0;
 case UPDATE_PANEL:renderPending=FALSE;refresh();return 0;
 case TRAY_EVENT:
  if(LOWORD(l)==WM_RBUTTONUP||LOWORD(l)==WM_CONTEXTMENU)showMenu();
  else if(LOWORD(l)==WM_LBUTTONUP||LOWORD(l)==NIN_KEYSELECT){
   if(w>=FIRST_METRIC_ID&&w<FIRST_METRIC_ID+TI_COUNT)openIconSettings((int)w-FIRST_METRIC_ID);
   else openSettings();
  }
  return 0;
 case WM_RBUTTONUP:showMenu();return 0;
 case WM_LBUTTONUP:PostMessageW(host,OPEN_SETTINGS,0,0);return 0;
 case WM_MOUSEACTIVATE:return MA_NOACTIVATE;
 case WM_DISPLAYCHANGE:if(trackFrames)openDisplay();prevTime=0;postRefresh();return 0;
 case WM_SETTINGCHANGE:case WM_DPICHANGED:postRefresh();return 0;
 case WM_TIMER:
  if(h!=host)break;
  if(w==TIMER_ALERT){
   KillTimer(host,TIMER_ALERT);spikes.timerAt=0;
   if(expireSpikes(GetTickCount64())){if(settings)updateSettings();postRefresh();}
   return 0;
  }
  if(w==TIMER_SHORTCUT){retryShortcut();return 0;}
  if(w==TIMER_LOGIN){retryLogin();return 0;}
  if(w==TIMER_ATTACH)attach();
  else if(w==TIMER_SENSORS&&!tick())return 0;
  if(settings)updateSettings();postRefresh();return 0;
 case WM_POWERBROADCAST:
  if(h==host&&(w==PBT_APMSUSPEND||w==PBT_APMRESUMEAUTOMATIC)){
   resetSpikes();endAlertDemo();closeAlertView();postRefresh();
  }
  return TRUE;
 case WM_ENDSESSION:if(w)stopTrace();return 0;
 case WM_DESTROY:
  if(h!=host){
   if(panel==h)panel=NULL;
   if(host&&panelRequested)SetTimer(host,TIMER_ATTACH,1000,NULL);return 0;
  }
  closeAlertView();shutdownOverlay();
  if(barHook)UnhookWinEvent(barHook);
  if(settings)DestroyWindow(settings);
  removeTrayIcons();
  host=NULL;if(panel)DestroyWindow(panel);
  PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(h,msg,w,l);
}
#include "settings.h"
#include "tray.h"
// Explicit local restart for in-place upgrades. Do not retire a different
// installation, a process with a settings window, or a changing window owner.
static BOOL closePrevious(HWND old,PCWSTR installed){
 DWORD pid=0,check=0;
 if(FindWindowW(UI_CLASS,NULL)||!GetWindowThreadProcessId(old,&pid))return FALSE;
 HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid);
 if(!process)return FALSE;
 WCHAR local[1024],remote[1024];DWORD capacity=COUNT(remote);
 DWORD n=GetModuleFileNameW(NULL,local,COUNT(local));
 BOOL match=n&&n<COUNT(local)-32&&QueryFullProcessImageNameW(process,0,remote,&capacity);
 if(match&&installed)match=samePath(remote,installed);
 else if(match&&lstrcmpiW(local,remote)){
  WCHAR *part=wcsrchr(local,L'\\');
  if(part)lstrcpyW(part+1,L"TinyTray.previous.exe");
  match=part&&!lstrcmpiW(local,remote);
 }
 BOOL ok=match&&GetWindowThreadProcessId(old,&check)&&check==pid&&!FindWindowW(UI_CLASS,NULL)
    &&PostMessageW(old,WM_CLOSE,0,0)&&WaitForSingleObject(process,5000)==WAIT_OBJECT_0;
 CloseHandle(process);return ok;
}
// Explicit setup for admin deployment. A regular launch never registers
// a task, replaces files, closes an editor or interrupts a running game.
static HRESULT setupAndStart(HWND old){
 if(!elevated())return E_ACCESSDENIED;
 HRESULT hr=startupTask(STARTUP_ENABLE);
 if(hr!=S_OK)return hr;
 if(old&&(FindWindowW(OVERLAY_CLASS,NULL)||!closePrevious(old,NULL)))return HRESULT_FROM_WIN32(ERROR_BUSY);
 return startupTask(STARTUP_RUN);
}
static HWND waitForOwner(void){
 for(int i=0;i<100;i++){
  HWND window=FindWindowW(HOST_CLASS,NULL);
  if(window)return window;
  Sleep(50);
 }
 return NULL;
}
// Explicit, elevated update of an existing installation. No paths, process IDs
// or task actions come from the command line. The user's profile is untouched.
static HRESULT updateStartup(HWND old){
 StartupPaths p;
 if(!elevated()||!startupPaths(&p)||!safeStartupCopy(&p))return E_ACCESSDENIED;
 Scheduler s={0};IRegisteredTask *task=NULL;
 HRESULT hr=openScheduler(&s,&p);
 if(SUCCEEDED(hr))hr=readStartupTask(&s,&p,&task);
 if(hr==S_FALSE)hr=HRESULT_FROM_WIN32(ERROR_NOT_FOUND);
 HWND active=GetForegroundWindow(),overlay=FindWindowW(OVERLAY_CLASS,NULL);
 DWORD oldPid=0,hudPid=0,game=0;
 if(SUCCEEDED(hr)&&old){
  if(overlay&&IsWindowVisible(overlay)&&GetWindowThreadProcessId(old,&oldPid)&&
     GetWindowThreadProcessId(overlay,&hudPid)&&oldPid==hudPid)
   GetWindowThreadProcessId(active,&game);
  if(!closePrevious(old,p.exe))hr=HRESULT_FROM_WIN32(ERROR_BUSY);
 }
 if(SUCCEEDED(hr)){
  // IgnoreNew can still reject a demand start for a brief time after exit.
  TASK_STATE state=TASK_STATE_UNKNOWN;
  for(int i=0;i<100;i++){
   hr=IRegisteredTask_get_State(task,&state);
   if(FAILED(hr)||state==TASK_STATE_READY)break;
   Sleep(50);
  }
  if(SUCCEEDED(hr)&&state!=TASK_STATE_READY)hr=HRESULT_FROM_WIN32(ERROR_BUSY);
 }
 if(SUCCEEDED(hr)){
  StartupChange change={0};
  hr=installStartupCopy(&p,&change);
  if(SUCCEEDED(hr)&&(!safeStartupCopy(&p)||!sameBuild(&p)))hr=E_FAIL;
  VARIANT none={0};IRunningTask *running=NULL;
  if(SUCCEEDED(hr))hr=IRegisteredTask_Run(task,none,&running);
  if(running)IRunningTask_Release(running);
  finishStartupCopy(&p,&change,SUCCEEDED(hr));
  if(FAILED(hr)&&old&&safeStartupCopy(&p)){
   running=NULL;IRegisteredTask_Run(task,none,&running);
   if(running)IRunningTask_Release(running);
  }
  if(SUCCEEDED(hr)){
   HWND fresh=waitForOwner();
   if(!fresh)hr=HRESULT_FROM_WIN32(ERROR_TIMEOUT);
   else if(game&&GetForegroundWindow()==active)PostMessageW(fresh,RESUME_OVERLAY,game,(LPARAM)active);
  }
 }
 if(task)IRegisteredTask_Release(task);
 closeScheduler(&s);return hr;
}
int WINAPI wWinMain(HINSTANCE inst,HINSTANCE prev,PWSTR args,int show){
 instance=inst;
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 BOOL capture=!lstrcmpiW(args,L"/fps")||!lstrcmpiW(args,L"/fps-settings");
 BOOL sensors=!lstrcmpiW(args,L"/sensor")||!lstrcmpiW(args,L"/sensor-settings");
 BOOL open=!lstrcmpiW(args,L"/settings")||!lstrcmpiW(args,L"/fps-settings")||!lstrcmpiW(args,L"/sensor-settings");
 HWND old=FindWindowW(HOST_CLASS,NULL);
 if(!lstrcmpW(args,L"/startup-update"))return (int)updateStartup(old);
 if(!lstrcmpW(args,L"/startup-install"))return (int)setupAndStart(old);
 if(!wcsncmp(args,L"/startup-",9))return (int)startupWorker(args);
 BOOL login=!lstrcmpW(args,STARTUP_ARGS);
 if(login){
  if(!elevated())return ERROR_ACCESS_DENIED;
  // A non-elevated settings window may still be closing after Save.
  for(int n=0;old&&n<100&&IsWindow(old);n++)Sleep(50);
  if(FindWindowW(HOST_CLASS,NULL))return 0;
  old=NULL;
 }
 if(!old&&(!*args||!lstrcmpiW(args,L"/settings"))&&!elevated()&&STARTUP_LAUNCH()==S_OK){
  old=waitForOwner();
  if(old&&!open)return 0;
 }
 if(old&&!lstrcmpiW(args,L"/restart")){
  if(!closePrevious(old,NULL))return 2;
  old=FindWindowW(HOST_CLASS,NULL);
 }
 if(old && !capture && !sensors){PostMessageW(old,OPEN_SETTINGS,0,0);return 0;}
 if(old && (capture||sensors)){
  for(int n=0;n<40 && IsWindow(old);n++)Sleep(50);
  if(IsWindow(old)){PostMessageW(old,OPEN_SETTINGS,0,0);return 0;}
 }
 loadConfig();committed=cfg;
 if(sensors&&!(iconSensors(&cfg)&S_TEMP)){cfg.enabled[BLOCK_CPU]=1;cfg.show[O_CPUTEMP]=1;}
 if(capture){cfg.quality=QUALITY_FINE;if(!(selectedIcons(&cfg)&TI_FRAMES))cfg.enabled[BLOCK_FPS]=1;}
 initSensors();if(framesWanted())openDisplay();sample();
 if(cfg.quality==QUALITY_FINE&&framesWanted()){
  startTrace();
  if(!session && capture){
   WCHAR message[200];wsprintfW(message,L"Запустить ETW не удалось (код %u). Остаётся обычный счётчик Windows.",traceError);
   MessageBoxW(NULL,message,L"TinyTray",MB_OK);
  }
 }
 ni.hIcon=meterIcon();
 WNDCLASSW wc={.lpfnWndProc=proc,.lpszClassName=PANEL_CLASS,.hInstance=inst,.hCursor=LoadCursorW(NULL,IDC_ARROW)};
 RegisterClassW(&wc);wc.lpszClassName=HOST_CLASS;RegisterClassW(&wc);
 uiRegister();overlayRegister();
 host=CreateWindowExW(WS_EX_TOOLWINDOW,HOST_CLASS,L"TinyTray",WS_POPUP,0,0,1,1,NULL,NULL,inst,NULL);
 if(!host){stopTrace();closeSensors();return 1;}
 restart=RegisterWindowMessageW(L"TaskbarCreated");
 if(elevated()){
  // Only accept the two parameter-free notifications from Explorer and a
  // second normal launch. Settings and privilege changes require local UI.
  ChangeWindowMessageFilterEx(host,OPEN_SETTINGS,MSGFLT_ALLOW,NULL);
  if(restart)ChangeWindowMessageFilterEx(host,restart,MSGFLT_ALLOW,NULL);
 }
 ni.hWnd=host;ni.uID=1;ni.uFlags=NIF_ICON|NIF_TIP|NIF_MESSAGE;ni.uCallbackMessage=TRAY_EVENT;
 startShortcut();
 updateTrayIcons();
 sensorStatus();attach();syncTimers();frames();postRefresh();if(open)openSettings();
 if(login&&waitingForLogin()&&SetTimer(host,TIMER_LOGIN,2000,NULL))loginRetries=30;
 MSG msg;while(GetMessageW(&msg,NULL,0,0)>0){
  if(settings && uiKey(&msg))continue;TranslateMessage(&msg);DispatchMessageW(&msg);
 }
 stopTrace();setTarget(0);closeSensors();dropSurface(&picture);DestroyIcon(ni.hIcon);
 return 0;
}
