// Isolate all windows on a disposable non-input desktop. The foreground HWND is
// supplied by the test because GetForegroundWindow returns NULL there. No input
// is sent to the desktop in use and no profile changes are written.
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <psapi.h>
#include <stdio.h>
#include <evntrace.h>
static HWND activeFixture;
static int saveFailures,warnings;
static LSTATUS WINAPI denyWrite(HKEY key,LPCWSTR path,LPCWSTR value,DWORD type,LPCVOID bytes,DWORD count){
 saveFailures++;return ERROR_ACCESS_DENIED;
}
static int WINAPI countWarning(HWND window,LPCWSTR message,LPCWSTR title,UINT flags){
 warnings++;return IDCANCEL;
}
#define RegSetKeyValueW denyWrite
#define MessageBoxW countWarning
#define GetForegroundWindow() activeFixture
#include "startup-stub.h"
static ULONG WINAPI testProvider(TRACEHANDLE handle,LPCGUID guid,ULONG op,UCHAR level,ULONGLONG any,
                                 ULONGLONG all,ULONG timeout,PENABLE_TRACE_PARAMETERS params);
#define EnableTraceEx2 testProvider
#define wWinMain ApplicationMain
#define TINYTRAY_FAN_TEST
#include "../src/main.c"
#include "fan-stubs.h"
#undef wWinMain
#undef EnableTraceEx2
#undef MessageBoxW
#undef RegSetKeyValueW
#undef GetForegroundWindow

static HWND fixture;
static PROCESS_INFORMATION child;
static void finishFixture(void){
 if(fixture&&IsWindow(fixture))PostMessageW(fixture,WM_CLOSE,0,0);
 if(child.hProcess){WaitForSingleObject(child.hProcess,3000);CloseHandle(child.hProcess);CloseHandle(child.hThread);}
}
#define ASSERT_OK(c) do{if(!(c)){fprintf(stderr,"FAIL line %d: %s Win32 %lu\n",__LINE__,#c,GetLastError());finishFixture();exit(5);}}while(0)
// Exercise the real frame selector with a private ETW substitute. The real
// Direct3D window below supplies the PID and device, never another program.
#define MOCK_SESSION ((TRACEHANDLE)0x7454)
static int kernelStarts,kernelStops,pidFilters;
static ULONG WINAPI testProvider(TRACEHANDLE handle,LPCGUID guid,ULONG op,UCHAR level,ULONGLONG any,
                                 ULONGLONG all,ULONG timeout,PENABLE_TRACE_PARAMETERS params){
 ASSERT_OK(handle==MOCK_SESSION);
 if(op==EVENT_CONTROL_CODE_DISABLE_PROVIDER){
  if(IsEqualGUID(guid,&dxg))kernelStops++;
  return ERROR_SUCCESS;
 }
 ASSERT_OK(params&&params->FilterDescCount==1&&params->EnableFilterDesc);
 EVENT_FILTER_DESCRIPTOR *filter=params->EnableFilterDesc;
 if(IsEqualGUID(guid,&dxg)){
  ASSERT_OK(filter->Type==EVENT_FILTER_TYPE_EVENT_ID&&filter->Size==6);
  USHORT *spec=(USHORT*)(UINT_PTR)filter->Ptr;
  ASSERT_OK(spec[0]==1&&spec[1]==1&&spec[2]==184&&any==0x08000000&&all==any);
  kernelStarts++;
 }else{
  ASSERT_OK(filter->Type==EVENT_FILTER_TYPE_PID&&filter->Size==sizeof(DWORD));
  ASSERT_OK(*(DWORD*)(UINT_PTR)filter->Ptr==child.dwProcessId);
  pidFilters++;
 }
 return ERROR_SUCCESS;
}
static void testFallbackFlow(void){
 ASSERT_OK(!session&&!kernelActive&&gameWindow==fixture&&activeFixture==fixture);
 Config saved=cfg;Metrics before=data;
 LONG (WINAPI *query)(KmtQuery*)=queryKmt;queryKmt=NULL;
 cfg.quality=QUALITY_FINE;cfg.enabled[BLOCK_FPS]=1;cfg.show[O_FPS]=1;
 QueryPerformanceFrequency(&ticks);session=MOCK_SESSION;
 setTarget(child.dwProcessId);
 frames();ASSERT_OK(!kernelStarts&&!data.fps&&pidFilters==3);
 frames();ASSERT_OK(kernelStarts==1&&kernelActive&&!data.fps);
 // Fill both slots adjacent to a timer boundary to avoid a wall-clock race.
 LARGE_INTEGER now;QueryPerformanceCounter(&now);
 LONGLONG second=now.QuadPart/ticks.QuadPart-2;
 for(int i=0;i<2;i++){
  Sample *s=&buckets[(second+i)&3];
  s->pid=child.dwProcessId;s->second=second+i;s->kernel[0].count=75;
 }
 frames();frameStatus();
 ASSERT_OK(data.fps==75&&frameSource==FPS_KERNEL&&kernelStarts==1);
 ASSERT_OK((UINT_PTR)GetPropW(host,L"TinyTray.FPS")==75);
 WCHAR label[96];ASSERT_OK(wcsstr(frameStatusText(QUALITY_FINE,label),L"DxgKrnl"));
 for(int i=0;i<2;i++)buckets[(second+i)&3].swap[0].count=73;
 frames();ASSERT_OK(data.fps==73&&frameSource==FPS_DXGI&&kernelActive);
 frames();ASSERT_OK(data.fps==73&&!kernelActive&&kernelStops==1);
 cfg.quality=QUALITY_OFF;frames();frameStatus();
 ASSERT_OK(!target&&!providerPid&&!GetPropW(host,L"TinyTray.FPS"));
 session=0;queryKmt=query;data=before;cfg=saved;
 setTarget(child.dwProcessId);osFPS();frameStatus();
 puts("Real Direct3D target: missing WDDM, filtered kernel fallback, DXGI recovery and shutdown OK");
}
static void pump(int ms){
 ULONGLONG until=GetTickCount64()+ms;
 do{
  MSG msg;
  while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){
   TranslateMessage(&msg);DispatchMessageW(&msg);
  }
  ULONGLONG now=GetTickCount64();
  if(now>=until)break;
  MsgWaitForMultipleObjectsEx(0,NULL,(DWORD)(until-now),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
 }while(TRUE);
}
static void press(void){
 SendMessageW(host,WM_HOTKEY,hud.keyId,MAKELPARAM(hud.mods,hud.key));
 pump(30);
}
static void state(BOOL visible){
 ASSERT_OK((hud.hwnd&&IsWindowVisible(hud.hwnd))==visible);
 if(visible){
  RECT expected,actual;
  ASSERT_OK(gameClient(fixture,&expected));
  expected=gameArea(expected);
  POINT p=gamePoint(expected,hud.pixels.w,hud.pixels.h);
  ASSERT_OK(GetWindowRect(hud.hwnd,&actual));
  ASSERT_OK(actual.left==p.x&&actual.top==p.y&&actual.right==p.x+hud.pixels.w&&actual.bottom==p.y+hud.pixels.h);
  ASSERT_OK(actual.left>=expected.left&&actual.right<=expected.right&&actual.top>=expected.top&&actual.bottom<=expected.bottom);
  DWORD style=(DWORD)GetWindowLongPtrW(hud.hwnd,GWL_EXSTYLE);
  DWORD bits=WS_EX_TRANSPARENT|WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE;
  ASSERT_OK((style&bits)==bits);
  ASSERT_OK(SendMessageW(hud.hwnd,WM_NCHITTEST,0,MAKELPARAM(p.x+5,p.y+5))==HTTRANSPARENT);
  ASSERT_OK(SendMessageW(hud.hwnd,WM_MOUSEACTIVATE,0,0)==MA_NOACTIVATE);
 }
}
static void loadForTest(void){
 loadConfig();
 // RegisterHotKey is shared even across separate desktops. Never reserve a
 // normal user's shortcut for the duration of a benchmark.
 cfg.game.modifiers=MOD_CONTROL|MOD_SHIFT|MOD_ALT;cfg.game.key=VK_F23;
 cfg.alerts=alertDefaults();cfg.tray=trayDefaults();cfg.game.enabled=1;cfg.quality=QUALITY_OS;cfg.selection=GAME_AUTO;cfg.period=1;
}
static void startFixture(WCHAR *desktop){
 WCHAR args[]=L"tests\\presents.exe --overlay";
 STARTUPINFOW st={.cb=sizeof(st),.lpDesktop=desktop};
 ASSERT_OK(CreateProcessW(L"tests\\presents.exe",args,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,NULL,&st,&child));
 for(int i=0;i<200;i++){
  fixture=FindWindowW(L"STATIC",L"TinyTray Direct3D fixture");
  if(fixture&&GetPropW(fixture,L"FixtureReady"))break;
  if(WaitForSingleObject(child.hProcess,50)==WAIT_OBJECT_0)break;
 }
 DWORD status,pid;GetExitCodeProcess(child.hProcess,&status);
 printf("Direct3D process %lu, status %lu\n",child.dwProcessId,status);
 ASSERT_OK(fixture&&GetPropW(fixture,L"FixtureReady")&&GetWindowThreadProcessId(fixture,&pid)&&pid==child.dwProcessId);
}
// Keep the full graph and frame-generation block populated for a repeatable
// upper-end rendering workload. All simulated values live in this test only.
static void graphBench(void){
 Metrics prior=data;
 data=example(TRUE);
 data.count=cfg.seconds;
 for(int n=0;n<data.count;n++){
  data.values[n]=139+n%11;data.lows[n]=n%15?120:24;
 }
 Config restore=cfg;
 cfg.show[O_PEAK]=cfg.show[O_EXTREMA]=cfg.show[O_HISTORY]=1;
 cfg.show[O_FPS]=cfg.show[O_FG]=cfg.show[O_SCALE]=cfg.show[O_CORES]=1;
 for(int i=0;i<BLOCKS;i++)cfg.enabled[i]=1;
 cfg.plots[PLOT_GPU].enabled=cfg.plots[PLOT_RAM].enabled=1;
 cfg.plots[PLOT_GPU].style=PLOT_BARS;cfg.plots[PLOT_GPU].tint=PLOT_BY_LOAD;
 updateGame(fixture,TRUE);
 state(TRUE);
 HANDLE p=GetCurrentProcess();FILETIME c,e,k0,k1,u0,u1;
 GetProcessTimes(p,&c,&e,&k0,&u0);
 DWORD gdi=GetGuiResources(p,GR_GDIOBJECTS);
 LARGE_INTEGER freq,t0,t1;QueryPerformanceFrequency(&freq);QueryPerformanceCounter(&t0);
 int count=250;
 for(int n=0;n<count;n++){
  data.fps=139+n%11;data.generated=data.fps*2;data.low=n%13?137:6;history(&data);
  pushLoad(&data.loads[PLOT_GPU],LOAD_CAPACITY+n,30+n%71);
  pushLoad(&data.loads[PLOT_RAM],LOAD_CAPACITY+n,50+n%11);
  updateGame(fixture,TRUE);
 }
 QueryPerformanceCounter(&t1);GetProcessTimes(p,&c,&e,&k1,&u1);
 double seconds=(double)(ft(k1)+ft(u1)-ft(k0)-ft(u0))/1e7;
 printf("FPS, CPU, GPU and RAM graphs + FG, %d redraws at %dx%d, wall %.3f ms/paint, CPU %.3f ms/paint, %.5f%% PC if 1 Hz (render only)\n",
   count,hud.pixels.w,hud.pixels.h,(t1.QuadPart-t0.QuadPart)*1000./freq.QuadPart/count,seconds*1000./count,seconds*100/count/GetActiveProcessorCount(ALL_PROCESSOR_GROUPS));
 ASSERT_OK(GetGuiResources(p,GR_GDIOBJECTS)<=gdi+1);
 cfg=restore;data=prior;
}
static void benchmark(int seconds){
 IO_COUNTERS before,after;
 FILETIME create,exitTime,k0,k1,u0,u1;
 HANDLE p=GetCurrentProcess();PROCESS_MEMORY_COUNTERS_EX mem={.cb=sizeof mem};
 int visible=0,framesSeen=0;
 GetProcessIoCounters(p,&before);
 GetProcessTimes(p,&create,&exitTime,&k0,&u0);
 ULONGLONG start=GetTickCount64();
 for(int i=0;i<seconds;i++){
  pump(1000);
  if(hud.hwnd&&IsWindowVisible(hud.hwnd))visible++;
  if(data.fps)framesSeen++;
 }
 ULONGLONG elapsed=GetTickCount64()-start;
 GetProcessTimes(p,&create,&exitTime,&k1,&u1);
 GetProcessIoCounters(p,&after);
 GetProcessMemoryInfo(p,(PROCESS_MEMORY_COUNTERS*)&mem,sizeof(mem));
 double cpu=(double)(ft(k1)+ft(u1)-ft(k0)-ft(u0))/1e7;
 printf("test PID %lu %.3f s, visible %d, FPS samples %d, last %d, CPU %.5f s (%.5f%% PC), WS %.2f MiB, private %.2f MiB, read %llu B / write %llu B\n",
  GetCurrentProcessId(),elapsed/1000.,visible,framesSeen,data.fps,cpu,cpu*100000./elapsed/GetActiveProcessorCount(ALL_PROCESSOR_GROUPS),
  mem.WorkingSetSize/1048576.,mem.PrivateUsage/1048576.,after.ReadTransferCount-before.ReadTransferCount,after.WriteTransferCount-before.WriteTransferCount);
 fflush(stdout);
 ASSERT_OK(visible==(gameWindow?seconds:0));
}
static void clickControl(int id){
 Hit item=which(id);
 ASSERT_OK(item.id==id);
 LPARAM p=MAKELPARAM(sc(item.x+item.w/2),sc(item.y+item.h/2));
 SendMessageW(settings,WM_LBUTTONDOWN,MK_LBUTTON,p);
 SendMessageW(settings,WM_LBUTTONUP,0,p);
 UpdateWindow(settings);
}
static void dragToEnd(int id){
 Hit item=which(id);
 ASSERT_OK(item.id==id&&item.slider);
 int y=sc(item.y+item.h/2);
 LPARAM start=MAKELPARAM(sc(item.x+8),y),end=MAKELPARAM(sc(item.x+item.w-2),y);
 SendMessageW(settings,WM_LBUTTONDOWN,MK_LBUTTON,start);
 SendMessageW(settings,WM_MOUSEMOVE,MK_LBUTTON,end);
 SendMessageW(settings,WM_LBUTTONUP,0,end);
 UpdateWindow(settings);
}
static void checkSamplePosition(void){
 RECT bounds=previewBounds(),rect;
 POINT expected=gamePoint(gameArea(bounds),ui.preview.w,ui.preview.h);
 ASSERT_OK(ui.sampleWindow&&IsWindowVisible(ui.sampleWindow));
 ASSERT_OK(GetWindowRect(ui.sampleWindow,&rect));
 ASSERT_OK(rect.left==expected.x&&rect.top==expected.y&&rect.right-rect.left==ui.preview.w&&rect.bottom-rect.top==ui.preview.h);
 ASSERT_OK(SendMessageW(ui.sampleWindow,WM_NCHITTEST,0,MAKELPARAM(rect.left+2,rect.top+2))==HTTRANSPARENT);
 ASSERT_OK(GetWindow(ui.sampleWindow,GW_OWNER)==settings);
}
// Drive the actual native popup loop on the test desktop. No mouse or
// keyboard input is injected into the user's session.
static WNDPROC previousHostProc;
static int popupCount,popupTarget;
static BOOL menuTimerExpired,repeatedClick;
static void CALLBACK cancelStuckMenu(HWND h,UINT msg,UINT_PTR id,DWORD now){
 KillTimer(h,id);menuTimerExpired=TRUE;EndMenu();
}
static LRESULT CALLBACK observePopup(HWND h,UINT msg,WPARAM w,LPARAM l){
 if(msg==WM_INITMENUPOPUP){
  HMENU menu=(HMENU)w;
  popupCount++;
  ASSERT_OK(IsMenu(menu)&&GetMenuItemCount(menu)>=7);
  ASSERT_OK(GetMenuState(menu,MENU_VISIBILITY,MF_BYCOMMAND)!=(UINT)-1);
  ASSERT_OK(GetMenuState(menu,MENU_EXIT,MF_BYCOMMAND)!=(UINT)-1);
  ASSERT_OK(GetMenuState(menu,MENU_STARTUP,MF_BYCOMMAND)!=(UINT)-1);
  if(repeatedClick){
   repeatedClick=FALSE;
   PostMessageW(h,TRAY_EVENT,FIRST_METRIC_ID,WM_RBUTTONUP);
   return CallWindowProcW(previousHostProc,h,msg,w,l);
  }
  int pos=0;
  if(popupTarget){
   BOOL found=FALSE;
   for(int i=0;i<GetMenuItemCount(menu);i++){
    UINT command=GetMenuItemID(menu,i);
    if(command==popupTarget){found=TRUE;break;}
    if(!(GetMenuState(menu,i,MF_BYPOSITION)&MF_SEPARATOR))pos++;
   }
   ASSERT_OK(found);
   for(int i=0;i<=pos;i++)PostMessageW(h,WM_KEYDOWN,VK_DOWN,1);
  }
  PostMessageW(h,WM_KEYDOWN,popupTarget?VK_RETURN:VK_ESCAPE,1);
 }
 return CallWindowProcW(previousHostProc,h,msg,w,l);
}
static void trayClick(int command){
 int count=popupCount,expected=repeatedClick?2:1;popupTarget=command;menuTimerExpired=FALSE;
 ASSERT_OK(SetTimer(host,991,1500,cancelStuckMenu));
 SendMessageW(host,TRAY_EVENT,1,WM_RBUTTONUP);
 if(expected==2)pump(35);
 KillTimer(host,991);
 ASSERT_OK(!menuTimerExpired&&popupCount==count+expected&&!menuBusy&&!reopenMenu);
}
static WNDPROC previousEditorProc;
static BOOL dropdownSeen;
static LRESULT CALLBACK observeDropdown(HWND h,UINT msg,WPARAM w,LPARAM l){
 if(msg==WM_INITMENUPOPUP){
  dropdownSeen=TRUE;
  PostMessageW(host,TRAY_EVENT,FIRST_METRIC_ID+TI_GPU_TEMP,WM_RBUTTONUP);
 }
 return CallWindowProcW(previousEditorProc,h,msg,w,l);
}
static void testTrayOverDropdown(void){
 int count=popupCount,period=cfg.period;
 popupTarget=MENU_ICONS;menuTimerExpired=FALSE;
 previousEditorProc=(WNDPROC)SetWindowLongPtrW(settings,GWLP_WNDPROC,(LONG_PTR)observeDropdown);
 ASSERT_OK(previousEditorProc&&SetTimer(host,991,1500,cancelStuckMenu));
 clickControl(A_PERIOD);pump(35);UpdateWindow(settings);
 KillTimer(host,991);
 SetWindowLongPtrW(settings,GWLP_WNDPROC,(LONG_PTR)previousEditorProc);
 ASSERT_OK(dropdownSeen&&!menuTimerExpired&&popupCount==count+1&&!menuBusy&&!reopenMenu);
 ASSERT_OK(cfg.period==period&&ui.page==PG_ICONS&&which(A_ICON_VIEW).id);
}
static void testTray(void){
 HWND editor=settings;Config draft=cfg;
 previousHostProc=(WNDPROC)SetWindowLongPtrW(host,GWLP_WNDPROC,(LONG_PTR)observePopup);
 ASSERT_OK(previousHostProc);
 trayClick(0);repeatedClick=TRUE;trayClick(0);
 ASSERT_OK(settings==editor&&!memcmp(&draft,&cfg,sizeof draft));
 trayClick(MENU_VISIBILITY);ASSERT_OK(!cfg.tray.panel&&settings==editor);
 trayClick(MENU_VISIBILITY);ASSERT_OK(cfg.tray.panel&&settings==editor);
 int writes=saveFailures;
 trayClick(MENU_STARTUP);UpdateWindow(settings);
 ASSERT_OK(ui.page==PG_INPUT&&which(A_STARTUP).id&&ui.focus==A_STARTUP&&!startupEdit());
 clickControl(A_STARTUP);ASSERT_OK(startupEdit()==1&&changedSettings()&&!setupWrites);
 clickControl(A_TAB+PG_ICONS);trayClick(MENU_STARTUP);UpdateWindow(settings);
 ASSERT_OK(ui.page==PG_INPUT&&startupEdit()==1&&!setupWrites);
 clickControl(A_STARTUP);ASSERT_OK(!startupEdit()&&!setupWrites&&!setupRuns);
 ShowWindow(settings,SW_MINIMIZE);pump(35);ASSERT_OK(IsIconic(settings));
 trayClick(MENU_ICONS);UpdateWindow(settings);
 ASSERT_OK(!IsIconic(settings)&&ui.page==PG_ICONS&&which(A_TRAY_ENABLE).id);
 clickControl(A_ICON_VIEW+1);ASSERT_OK(iconFontPage()&&which(A_NUM_SIZE).id);
 SendMessageW(host,TRAY_EVENT,FIRST_METRIC_ID+TI_GPU_TEMP,WM_LBUTTONUP);
 UpdateWindow(settings);
 ASSERT_OK(settings==editor&&ui.page==PG_ICONS&&!ui.iconFonts&&ui.iconIndex==TI_GPU_TEMP);
 clickControl(A_MARK_WEIGHT+MARK_THICK);
 ASSERT_OK(cfg.tray.markWeight[TI_GPU_TEMP]==MARK_THICK&&cfg.tray.markWeight[TI_CPU_TEMP]==MARK_MEDIUM);
 clickControl(A_ICON_UNIT);ASSERT_OK(activeUnit(TI_GPU_TEMP)==IU_DEGREE&&!activeUnit(TI_CPU_TEMP));
 clickControl(A_TEMP_UNIT);ASSERT_OK(activeUnit(TI_GPU_TEMP)==(cfg.show[O_FAHRENHEIT]?IU_F:IU_C));
 clickControl(A_TEMP_UNIT+1);ASSERT_OK(activeUnit(TI_GPU_TEMP)==IU_DEGREE);
 clickControl(A_ICON_VIEW+1);clickControl(A_NUM_WINDOWS);
 ASSERT_OK(!lstrcmpW(cfg.tray.font.face,NUMBER_SYSTEM_FACE)&&cfg.tray.font.weight==400);
 clickControl(A_ICON_VIEW);ASSERT_OK(!!which(A_ICON_UNIT).id);
 clickControl(A_ONLY_ICONS_GAME);ASSERT_OK(!cfg.tray.panel&&cfg.tray.enabled&&cfg.game.enabled);
 clickControl(A_TAB+PG_PROFILES);clickControl(A_PRESET+1);ASSERT_OK(ui.trying);
 trayClick(MENU_FPS);UpdateWindow(settings);
 ASSERT_OK(ui.trying&&ui.page==PG_INPUT&&cfg.quality==QUALITY_OFF);
 trayClick(MENU_ETW);UpdateWindow(settings);
 ASSERT_OK(ui.trying&&cfg.quality==QUALITY_FINE&&saveFailures==writes&&!session);
 testTrayOverDropdown();clickControl(A_UNDO);
 ASSERT_OK(!ui.trying&&cfg.quality==draft.quality&&!cfg.tray.panel&&cfg.tray.enabled);
 cfg=draft;
 trayClick(MENU_ALERTS);UpdateWindow(settings);ASSERT_OK(ui.page==PG_ALERTS&&which(A_AL_TEST).id);
 trayClick(MENU_FANS);UpdateWindow(settings);ASSERT_OK(ui.page==PG_FANS&&which(A_FAN_TEST).id);
 trayClick(MENU_GAME);UpdateWindow(settings);ASSERT_OK(ui.page==PG_GAME);
 clickControl(A_TAB+PG_PLACE);
 ASSERT_OK(saveFailures==writes&&!memcmp(&cfg,&draft,sizeof cfg));
 SetWindowLongPtrW(host,GWLP_WNDPROC,(LONG_PTR)previousHostProc);
 puts("Native tray: repeated right-click, open dropdown, editor open/minimized, numeric click, per-icon marks, startup draft, Windows font and FPS/ETW trial OK");
}
static void nativePlotFlow(void){
 Config draft=cfg;
 cfg.enabled[BLOCK_GPU]=cfg.enabled[BLOCK_RAM]=1;
 cfg.plots[PLOT_GPU].enabled=cfg.plots[PLOT_RAM].enabled=0;
 clickControl(A_TAB+PG_METERS);clickControl(A_PICK+BLOCK_GPU);clickControl(A_PLOT_OPEN);
 ASSERT_OK(ui.page==PG_PLOTS&&ui.selected==BLOCK_GPU&&!plotShown(BLOCK_GPU));
 clickControl(A_PLOT_STYLE+PLOT_BARS);clickControl(A_PLOT_TINT+PLOT_BY_LOAD);
 dragToEnd(A_PLOT_SECONDS);dragToEnd(A_PLOT_HEIGHT);
 ASSERT_OK(!plotShown(BLOCK_GPU)&&cfg.plots[PLOT_GPU].seconds==180&&cfg.plots[PLOT_GPU].height==36);
 clickControl(A_PLOT_ENABLE+BLOCK_GPU);clickControl(A_PLOT_ENABLE+BLOCK_RAM);
 clickControl(A_PLOT_SCALE);dragToEnd(A_PLOT_WIDTH);clickControl(A_PREVIEW_GAME);pump(60);
 ASSERT_OK(ui.selected==BLOCK_RAM&&previewInGame()&&ui.exampleVisible);
 ASSERT_OK(plotShown(BLOCK_GPU)&&plotShown(BLOCK_RAM)&&cfg.plots[PLOT_RAM].scale);
 ASSERT_OK(cfg.plots[PLOT_RAM].width==260&&cfg.plots[PLOT_GPU].style==PLOT_BARS);
 ASSERT_OK(data.loads[PLOT_GPU].count&&data.loads[PLOT_RAM].count&&ui.live.dc);
 clickControl(A_TAB+PG_GAME);clickControl(A_NATIVE);checkSamplePosition();
 clickControl(A_TAB+PG_METERS);clickControl(A_SECTION+PG_PLOTS);
 clickControl(A_PLOT_ENABLE+BLOCK_RAM);clickControl(A_PLOT_ENABLE+BLOCK_GPU);pump(60);
 ASSERT_OK(!data.loads[PLOT_RAM].count&&!data.loads[PLOT_GPU].count);
 cfg=draft;clickControl(A_TAB+PG_PLACE);
 puts("Native graph cards, switches, drags, live sampling, 1:1 in-game preview and independent stop OK");
}
static void nativeFanFlow(void){
 Config draft=cfg;
 clickControl(A_TAB+PG_FANS);pump(80);UpdateWindow(settings);
 ASSERT_OK(ui.page==PG_FANS&&fanPageVisible()&&ui.fanChannel==FAN_CPU&&!(fanRunning|ui.fanArm));
 clickControl(A_FAN_STRIP+FAN_CPU);clickControl(A_FAN_STRIP+FAN_GPU);
 ASSERT_OK((cfg.fans.strip&(FAN_BIT(FAN_CPU)|FAN_BIT(FAN_GPU)))==(FAN_BIT(FAN_CPU)|FAN_BIT(FAN_GPU)));
 clickControl(A_FAN_SELECT+FAN_PUMP);
 ASSERT_OK(!which(A_FAN_ARM).id&&!which(A_FAN_POINT).id&&!which(A_FAN_DEFAULT).id);
 clickControl(A_FAN_STRIP+FAN_PUMP);clickControl(A_FAN_SELECT+FAN_SYS);
 ASSERT_OK(ui.fanChannel==FAN_SYS&&ui.fanSource==FS_CPU_TEMP);
 clickControl(A_FAN_USE+FS_GPU_LOAD);clickControl(A_FAN_MIX+FC_MIN);
 ASSERT_OK(ui.fanSource==FS_GPU_LOAD&&cfg.fans.rule[FAN_SYS].combine==FC_MIN);
 clickControl(A_FAN_INPUT+FS_CPU_TEMP);
 int id=A_FAN_POINT+3;Hit pt=which(id);ASSERT_OK(pt.id==id);
 LPARAM start=MAKELPARAM(sc(pt.x+pt.w/2),sc(pt.y+pt.h/2));
 LPARAM stop=MAKELPARAM(sc(inputX(74)),sc(outputY(62)));
 SendMessageW(settings,WM_LBUTTONDOWN,MK_LBUTTON,start);
 ASSERT_OK(GetCapture()==settings&&ui.drag.id==id);
 SendMessageW(settings,WM_MOUSEMOVE,MK_LBUTTON,stop);
 SendMessageW(settings,WM_LBUTTONUP,0,stop);UpdateWindow(settings);
 FanPoint *p=&cfg.fans.rule[FAN_SYS].knots[FS_CPU_TEMP][3];
 ASSERT_OK(GetCapture()!=settings&&p->x==74&&abs(p->y-62)<=1);
 int y=p->y;
 MSG key={.hwnd=settings,.message=WM_KEYDOWN,.wParam=VK_UP};
 ASSERT_OK(uiKey(&key)&&p->y==y+1);
 dragToEnd(A_FAN_TEST_VALUE);
 ASSERT_OK(ui.testingFan&&ui.fanTestValue==100&&!fanRunning&&!ui.fanArm&&!fanStub.writes);
 clickControl(A_FAN_TEST);dragToEnd(A_FAN_FALL);
 ASSERT_OK(!ui.testingFan&&cfg.fans.rule[FAN_SYS].fall==60);
 clickControl(A_FAN_COPY);clickControl(A_FAN_SELECT+FAN_GPU);clickControl(A_FAN_PASTE);
 ASSERT_OK(cfg.fans.rule[FAN_GPU].floor==30&&cfg.fans.rule[FAN_GPU].fall==60&&valid(&cfg));
 clickControl(A_FAN_DEFAULT);ASSERT_OK(cfg.fans.rule[FAN_GPU].fall==6);
 cfg=draft;clickControl(A_TAB+PG_PLACE);pump(40);
 ASSERT_OK(!fanPageVisible()&&!fanRunning&&!fanStub.writes&&!fanStub.pump);
 puts("Native cooling: tray, RPM toggles, pump lock, source, drag, keyboard, test slider and copy/reset OK");
}
#include "native-alerts.h"
static void settingsFlow(void){
 Config initial=cfg;
 int writes=saveFailures;
 uiRegister();openSettings();pump(40);
 ASSERT_OK(settings&&IsWindowVisible(settings)&&ui.page==PG_PLACE&&which(A_AUTO).id);
 testTray();nativePlotFlow();nativeFanFlow();nativeAlertEditor();
 clickControl(A_NATIVE);ASSERT_OK(traySample);
 SendMessageW(settings,WM_TIMER,TIMER_TRAY_SAMPLE,0);UpdateWindow(settings);
 ASSERT_OK(!traySample&&ui.page==PG_PLACE);
 clickControl(A_SIDE+1);
 if(cfg.limit)clickControl(A_AUTO);
 ASSERT_OK(!cfg.limit&&cfg.side&&!which(A_LIMIT).id);
 clickControl(A_AUTO);ASSERT_OK(cfg.limit>0&&which(A_LIMIT).id);
 clickControl(A_AUTO);ASSERT_OK(!cfg.limit);
 clickControl(A_NATIVE);ASSERT_OK(traySample);
 clickControl(A_TAB+PG_GAME);ASSERT_OK(!traySample);
 ASSERT_OK(ui.page==PG_GAME&&ui.exampleVisible&&ui.generated.w>0);
 clickControl(A_NATIVE);checkSamplePosition();
 for(int i=0;i<6;i++){
  clickControl(A_ANCHOR+i);ASSERT_OK(cfg.game.anchor==i);checkSamplePosition();
 }
 dragToEnd(A_GAME_X);dragToEnd(A_GAME_Y);checkSamplePosition();
 ASSERT_OK(cfg.game.offsetX==400&&cfg.game.offsetY==400);
 clickControl(A_GAME_ZERO);checkSamplePosition();
 ASSERT_OK(!cfg.game.offsetX&&!cfg.game.offsetY);
 dragToEnd(A_GAME_BG);ASSERT_OK(!cfg.game.opacity&&cfg.opacity==initial.opacity);
 dragToEnd(A_GAME_SIZE);ASSERT_OK(cfg.game.fontSize==36&&cfg.fontSize==initial.fontSize);
 checkSamplePosition();
 HWND sample=ui.sampleWindow;
 SendMessageW(settings,WM_KILLFOCUS,(WPARAM)fixture,0);UpdateWindow(settings);
 ASSERT_OK(!ui.sampleWindow&&!IsWindow(sample)&&!gameWindow);
 clickControl(A_NATIVE);checkSamplePosition();
 clickControl(A_TAB+PG_PROFILES);ASSERT_OK(!ui.sampleWindow);
 Config beforeTrial=cfg;
 clickControl(A_PRESET+1);clickControl(A_PRESET+2);
 ASSERT_OK(ui.trying&&cfg.fontSize==18);
 clickControl(A_UNDO);ASSERT_OK(!memcmp(&cfg,&beforeTrial,sizeof cfg));
 clickControl(A_CANCEL);pump(35);
 ASSERT_OK(!settings&&!ui.buffer.dc&&!ui.preview.dc&&!ui.live.dc&&!ui.generated.dc&&!ui.style.dc);
 ASSERT_OK(!memcmp(&cfg,&initial,sizeof cfg)&&saveFailures==writes);
 ASSERT_OK(matchesKey(&initial.game)&&!gameWindow);
 puts("Native settings: auto width, real clicks/drags, all 6 full-size positions, focus, profiles, cancel and cleanup OK");
}
int wmain(int argc,WCHAR **argv){
 if(argc==3&&!lstrcmpW(argv[1],L"/fan-watch"))return fanWatchMain(argv[2]);
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 WCHAR desktopName[72];wsprintfW(desktopName,L"TinyTrayTest_%u",GetCurrentProcessId());
 HDESK original=GetThreadDesktop(GetCurrentThreadId());
 HDESK desktop=CreateDesktopW(desktopName,NULL,NULL,0,GENERIC_ALL,NULL);
 ASSERT_OK(desktop&&SetThreadDesktop(desktop));
 startFixture(desktopName);
 instance=GetModuleHandleW(NULL);
 WNDCLASSW w={.lpfnWndProc=proc,.lpszClassName=L"TinyTray.Test",.hInstance=instance};
 ASSERT_OK(RegisterClassW(&w));overlayRegister();
 host=CreateWindowExW(WS_EX_TOOLWINDOW,w.lpszClassName,L"TinyTray.Test",WS_POPUP,0,0,1,1,NULL,NULL,instance,NULL);
 ASSERT_OK(host);
 loadForTest();Config originalConfig=cfg;
 initSensors();openDisplay();sample();syncTimers();
 activeFixture=fixture;
 committed=cfg;
 ASSERT_OK(RegisterHotKey(NULL,70,cfg.game.modifiers,cfg.game.key));
 startShortcut();ASSERT_OK(!hud.keyId&&hud.retries>0);
 ASSERT_OK(UnregisterHotKey(NULL,70));
 SendMessageW(host,WM_TIMER,TIMER_SHORTCUT,0);
 ASSERT_OK(matchesKey(&cfg.game)&&!hud.retries);
 puts("Automatic registration after startup conflict OK");
 GameOptions alternate=cfg.game;alternate.key=VK_F24;
 ASSERT_OK(RegisterHotKey(NULL,71,alternate.modifiers,alternate.key));
 ASSERT_OK(!registerShortcut(&alternate)&&matchesKey(&cfg.game));
 ASSERT_OK(UnregisterHotKey(NULL,71));
 ASSERT_OK(registerShortcut(&alternate)&&matchesKey(&alternate));
 ASSERT_OK(registerShortcut(&cfg.game)&&matchesKey(&cfg.game));
 ASSERT_OK(RegisterHotKey(NULL,71,alternate.modifiers,alternate.key)&&UnregisterHotKey(NULL,71));
 puts("Windows shortcut conflict, rollback and change OK");
 committed=ui.before=originalConfig;cfg.game=alternate;
 saveSettings();
 ASSERT_OK(saveFailures==1&&warnings==1&&matchesKey(&originalConfig.game));
 ASSERT_OK(!memcmp(&committed,&originalConfig,sizeof committed));cfg=originalConfig;
 puts("Denied profile write leaves previous shortcut and committed profile intact");
 settingsFlow();nativeAlertDesktop();nativeAutoHide();
 cfg.enabled[BLOCK_GPU]=cfg.enabled[BLOCK_RAM]=1;
 cfg.plots[PLOT_GPU].enabled=cfg.plots[PLOT_RAM].enabled=1;
 cfg.tray.panel=0;cfg.tray.enabled=1;cfg.tray.selected=TI_TEMPS;refresh();pump(60);
 ASSERT_OK(!trackFrames&&sensorMask==(S_TEMP|S_GPU_TEMP));
 press();state(TRUE);ASSERT_OK(trackFrames&&(sensorMask&S_CPU));
 ASSERT_OK(data.loads[0].count&&data.loads[1].count);
 press();state(FALSE);ASSERT_OK(!trackFrames&&sensorMask==(S_TEMP|S_GPU_TEMP));
 ASSERT_OK(!data.loads[0].count&&!data.loads[1].count);
 cfg.tray.enabled=0;refresh();ASSERT_OK(!sensorMask&&!trackFrames&&!target);
 press();state(TRUE);ASSERT_OK(trackFrames&&sensorMask);
 press();state(FALSE);ASSERT_OK(!sensorMask&&!trackFrames&&!target);
 cfg=originalConfig;refresh();
 puts("Icons + hotkey, hotkey only: full sensors on demand, released on overlay close OK");
 press();state(TRUE);
 ASSERT_OK((DWORD)target==child.dwProcessId&&chooseTarget()==child.dwProcessId);
 testFallbackFlow();
 printf("Windowed Direct3D, HUD %d x %d. Input-transparent, no activation\n",hud.pixels.w,hud.pixels.h);
 POINT point;RECT area;GetWindowRect(hud.hwnd,&area);
 point=(POINT){area.left+8,area.top+8};
 HWND below=WindowFromPoint(point);
 printf("WindowFromPoint: %s\n",below==fixture?"Direct3D window":below==hud.hwnd?"overlay":"outside input desktop");
 ASSERT_OK(below!=hud.hwnd);
 activeFixture=host;gameEvent(NULL,EVENT_SYSTEM_FOREGROUND,host,0,0,0,0);pump(35);state(FALSE);
 setTarget(GetCurrentProcessId());data.fps=777;data.generated=888;data.count=12;
 activeFixture=fixture;gameEvent(NULL,EVENT_SYSTEM_FOREGROUND,fixture,0,0,0,0);pump(35);state(TRUE);
 ASSERT_OK((DWORD)target==child.dwProcessId&&data.fps!=777&&data.generated!=888&&data.count<2);
 printf("Frame source restored before first paint after foreground change\n");
 ShowWindow(fixture,SW_MINIMIZE);pump(40);updateGame(activeFixture,FALSE);state(FALSE);
 ShowWindow(fixture,SW_RESTORE);pump(40);updateGame(activeFixture,FALSE);state(TRUE);
 SetWindowPos(fixture,NULL,118,123,748,402,SWP_NOACTIVATE|SWP_NOZORDER);pump(150);state(TRUE);
 puts("Foreground switch, minimize, restore, move/resize OK");
 SetWindowLongPtrW(fixture,GWL_STYLE,WS_VISIBLE|WS_POPUP);
 SetWindowPos(fixture,HWND_TOP,0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN),SWP_FRAMECHANGED|SWP_NOACTIVATE);
 pump(160);state(TRUE);
 RECT r;ASSERT_OK(gameClient(fixture,&r));
 ASSERT_OK(r.left==0&&r.top==0&&r.right==GetSystemMetrics(SM_CXSCREEN)&&r.bottom==GetSystemMetrics(SM_CYSCREEN));
 nativeAlertGame();
 for(int j=0;j<6;j++){
  cfg.game.anchor=j;cfg.game.rows=1+j%2;cfg.game.offsetY=19;
  refresh();state(TRUE);
 }
 cfg=originalConfig;refresh();
 ASSERT_OK(!memcmp(&cfg,&originalConfig,sizeof cfg));
 printf("Borderless Direct3D %ld x %ld, HUD %d x %d, all six anchors OK\n",r.right,r.bottom,hud.pixels.w,hud.pixels.h);
 press();state(FALSE);ASSERT_OK(!hud.hwnd&&!hud.focus&&!hud.move&&!hud.pixels.dc&&!gameWindow);
 DWORD gdi=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS),user=GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS);
 for(int j=0;j<30;j++){toggleGame(fixture);state(TRUE);toggleGame(fixture);state(FALSE);}
 pump(150);
 ASSERT_OK(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<=gdi+1);
 ASSERT_OK(GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS)<=user+1);
 puts("30 toggles without GDI or USER object growth");
 fflush(stdout);
 if(argc==2){
  int sec=bound(_wtoi(argv[1]),1,80);
  pump(2100);benchmark(sec);
  press();pump(2100);benchmark(sec);
 }else press();
 state(TRUE);graphBench();
 finishFixture();pump(100);updateGame(fixture,TRUE);
 ASSERT_OK(!gameWindow&&!hud.hwnd);
 shutdownOverlay();
 ASSERT_OK(RegisterHotKey(NULL,71,cfg.game.modifiers,cfg.game.key)&&UnregisterHotKey(NULL,71));
 KillTimer(host,TIMER_SENSORS);DestroyWindow(host);closeSensors();setTarget(0);
 SetThreadDesktop(original);CloseDesktop(desktop);
 puts("Window exit and hotkey release OK");
 return 0;
}
