// Public WDDM process frame totals, no frame hook, service or ETW session required.
// The MinGW headers used here omit d3dkmthk.h. Model the x64 ABI and verify sizes.
typedef struct {
 DWORD type; LUID luid; HANDLE process;
 union {ULONGLONG storage[97];struct {DWORD frame,cancelled,queued,pad;} source;} result;
 DWORD sourceId;
} KmtQuery;
_Static_assert(sizeof(KmtQuery)==0x328 && offsetof(KmtQuery,result)==24,"x64 D3DKMT_QUERYSTATISTICS ABI");
typedef struct {HDC dc;DWORD handle;LUID luid;DWORD sourceId;} KmtAdapter;
static LONG (WINAPI *queryKmt)(KmtQuery*);
static LUID displayLuid;
static DWORD displaySource;
static HMONITOR displayMonitor;
static BOOL openDisplayFor(HMONITOR screen){
 displayMonitor=NULL;
 MONITORINFOEXW info={0};info.cbSize=sizeof(info);
 BOOL haveName=screen&&GetMonitorInfoW(screen,(MONITORINFO*)&info);
 HMODULE g=GetModuleHandleW(L"gdi32.dll");
 LONG (WINAPI *open)(KmtAdapter*)=(void*)GetProcAddress(g,"D3DKMTOpenAdapterFromHdc");
 LONG (WINAPI *close)(DWORD*)=(void*)GetProcAddress(g,"D3DKMTCloseAdapter");
 queryKmt=(void*)GetProcAddress(g,"D3DKMTQueryStatistics");
 if(!open||!close||!queryKmt)return FALSE;
 KmtAdapter a={.dc=CreateDCW(L"DISPLAY",haveName?info.szDevice:NULL,NULL,NULL)};
 if(!a.dc)return FALSE;
 LONG status=open(&a);
 DeleteDC(a.dc);
 if(status<0)return FALSE;
 displayLuid=a.luid;displaySource=a.sourceId;displayMonitor=screen;
 close(&a.handle);return TRUE;
}
static BOOL openDisplay(void){
 return openDisplayFor(MonitorFromPoint((POINT){0,0},MONITOR_DEFAULTTOPRIMARY));
}
static LONG wddmStatus;
static BOOL presentCount(HANDLE process,DWORD *value){
 if(!queryKmt||!displayMonitor||!process){wddmStatus=(LONG)0xc00000bb;return FALSE;}
 KmtQuery q={.type=8,.luid=displayLuid,.process=process,.sourceId=displaySource};
 wddmStatus=queryKmt(&q);
 if(wddmStatus<0)return FALSE;
 *value=q.result.source.frame;return TRUE;
}
static HANDLE targetProcess;
static WCHAR targetName[MAX_PATH];
static DWORD prevFrames;
static LONGLONG prevTime;
static volatile LONG target;
enum { FPS_NONE,FPS_WDDM,FPS_DXGI,FPS_REFLEX,FPS_KERNEL,FPS_D3D9 };
static int frameSource,emptySamples;
static BOOL stripFrames(const Config *c){
 return c->quality&&c->enabled[BLOCK_FPS]&&
  (c->show[O_FPS]||c->show[O_FG]||c->show[O_EXTREMA]||c->show[O_HISTORY]);
}
static BOOL framesWanted(void){
 if(cfg.quality==QUALITY_OFF)return FALSE;
 unsigned icons=selectedIcons(&cfg);
 if(icons&TI_BIT(TI_FPS))return TRUE;
 if((icons&TI_BIT(TI_GENERATED))&&cfg.quality==QUALITY_FINE)return TRUE;
 // A hardware alert alone must not start a new ETW session.
 return (limitMetrics(&cfg.alerts)&TI_BIT(TI_FPS))||(stripNeeded(&cfg)&&stripFrames(&cfg));
}
static void syncDisplay(HWND window){
 HMONITOR screen=MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST);
 if(screen&&screen!=displayMonitor){prevTime=0;openDisplayFor(screen);}
}
static BOOL ownWindow(HWND w){
 DWORD id=0;GetWindowThreadProcessId(w,&id);return id==GetCurrentProcessId();
}
static BOOL shellWindow(HWND w){
 WCHAR name[128]={0};
 GetClassNameW(w,name,128);
 return !w || ownWindow(w) || !lstrcmpW(name,L"Shell_TrayWnd") || !lstrcmpW(name,L"Progman")
  || !lstrcmpW(name,L"WorkerW") || !lstrcmpW(name,L"Windows.UI.Core.CoreWindow")
  || !lstrcmpW(name,L"XamlExplorerHostIslandWindow") || !lstrcmpW(name,L"Shell_SecondaryTrayWnd")
  || !lstrcmpW(name,L"NotifyIconOverflowWindow") || !lstrcmpW(name,L"TopLevelWindowForOverflowXamlIsland");
}
static BOOL processName(HANDLE h,WCHAR *name){
 WCHAR path[1024];DWORD size=COUNT(path);
 if(!QueryFullProcessImageNameW(h,0,path,&size))return FALSE;
 const WCHAR *part=wcsrchr(path,L'\\');
 lstrcpynW(name,part?part+1:path,MAX_PATH);return TRUE;
}
typedef struct {DWORD pid; WCHAR name[MAX_PATH];} App;
static App apps[64];
static int appCount;
typedef struct {PCWSTR name;DWORD pid;HWND window;} AppSearch;
static BOOL CALLBACK listApp(HWND hwnd,LPARAM match){
 AppSearch *find=(AppSearch*)match;
 if(!IsWindowVisible(hwnd)||GetWindow(hwnd,GW_OWNER)||!GetWindowTextLengthW(hwnd)||shellWindow(hwnd))return TRUE;
 DWORD pid=0;GetWindowThreadProcessId(hwnd,&pid);
 if(!pid)return TRUE;
 if(!find)for(int i=0;i<appCount;i++)if(apps[i].pid==pid)return TRUE;
 HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
 if(!p)return TRUE;
 WCHAR path[MAX_PATH];
 BOOL ok=processName(p,path);CloseHandle(p);
 if(!ok||!lstrcmpiW(path,L"explorer.exe"))return TRUE;
 if(find){
  if(lstrcmpiW(path,find->name))return TRUE;
  find->pid=pid;find->window=hwnd;return FALSE;
 }
 apps[appCount].pid=pid;lstrcpyW(apps[appCount++].name,path);
 return appCount<COUNT(apps);
}
// An explicit overlay target can be windowed. A pinned FPS process takes priority.
static HWND gameWindow;
static DWORD gamePid;
static DWORD chooseTarget(void){
 DWORD current=(DWORD)target;
 if(targetProcess){
  DWORD code=0;
  if(!GetExitCodeProcess(targetProcess,&code)||code!=STILL_ACTIVE)current=0;
 }else if(current){
  // If the process cannot be queried, only retain a validated overlay window.
  DWORD owner=0;
  if(!gameWindow||!GetWindowThreadProcessId(gameWindow,&owner)||owner!=current)current=0;
 }
 if(cfg.selection==GAME_PIN){
  static HWND pinned;
  static WCHAR lastName[MAX_PATH];
  static ULONGLONG nextScan;
  if(!cfg.application[0])return 0;
  DWORD owner=0;
  if(current&&!lstrcmpiW(targetName,cfg.application)&&GetWindowThreadProcessId(pinned,&owner)&&current==owner){
   syncDisplay(pinned);return current;
  }
  if(!current&&!lstrcmpiW(lastName,cfg.application)&&GetTickCount64()<nextScan)return 0;
  lstrcpynW(lastName,cfg.application,COUNT(lastName));
  nextScan=GetTickCount64()+3000;
  AppSearch find={.name=cfg.application};EnumWindows(listApp,(LPARAM)&find);
  pinned=find.window;if(pinned)syncDisplay(pinned);
  return find.pid;
 }
 HWND active=GetForegroundWindow();if(shellWindow(active))return current;
 DWORD pid=0;GetWindowThreadProcessId(active,&pid);
 if((active==gameWindow&&pid==gamePid)||cfg.selection==GAME_ACTIVE || current==pid){syncDisplay(active);return pid;}
 RECT r;MONITORINFO mi={.cbSize=sizeof(mi)};
 GetMonitorInfoW(MonitorFromWindow(active,MONITOR_DEFAULTTOPRIMARY),&mi);
 if(!GetWindowRect(active,&r) || r.left>mi.rcMonitor.left+4 || r.top>mi.rcMonitor.top+4
    || r.right<mi.rcMonitor.right-4 || r.bottom<mi.rcMonitor.bottom-4)return current;
 WCHAR cls[128]={0};GetClassNameW(active,cls,COUNT(cls));
 if(!wcsncmp(cls,L"Chrome_",7)||!lstrcmpW(cls,L"MozillaWindowClass")||
    !lstrcmpW(cls,L"CabinetWClass")||!lstrcmpW(cls,L"ApplicationFrameWindow")||
    !lstrcmpW(cls,L"Notepad")||!lstrcmpW(cls,L"WindowsTerminal"))return current;
 syncDisplay(active);return pid;
}
// ETW filters by the window's PID. Its availability must not depend on
// opening a handle with the stronger rights required by WDDM.
static void setTarget(DWORD pid){
 InterlockedExchange(&target,0);
 if(targetProcess)CloseHandle(targetProcess);
 targetProcess=NULL;targetName[0]=0;
 if(pid){
  targetProcess=OpenProcess(PROCESS_QUERY_INFORMATION,FALSE,pid);
  if(!targetProcess)targetProcess=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
  if(!targetProcess||!processName(targetProcess,targetName))wsprintfW(targetName,L"PID %lu",pid);
 }
 data.fps=data.low=data.high=data.generated=data.count=0;prevTime=0;clearFrameLimit();
 frameSource=FPS_NONE;emptySamples=0;wddmStatus=0;
 InterlockedExchange(&target,pid);
}
static int osFPS(void){
 DWORD n;LARGE_INTEGER now,freq;
 if(!presentCount(targetProcess,&n)){prevTime=0;return 0;}
 QueryPerformanceCounter(&now);QueryPerformanceFrequency(&freq);
 LONGLONG delta=now.QuadPart-prevTime;
 DWORD d=n-prevFrames;
 int value=prevTime && delta>freq.QuadPart/10 && delta<freq.QuadPart*6 && d<60000 ?
  (int)((d*freq.QuadPart+delta/2)/delta):0;
 prevTime=now.QuadPart;prevFrames=n;
 return value>10000?0:value;
}
