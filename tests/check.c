// These tests redirect every profile and history read/write to memory.
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
// Use genuine HICONs but keep all notification changes off the user's desktop.
static BOOL WINAPI recordNotification(DWORD op,PNOTIFYICONDATAW entry);
#define Shell_NotifyIconW recordNotification
typedef struct {DWORD n;BYTE bytes[16384];} TestValue;
static TestValue testProfile,testHistory;
static int registryWrites;
static BOOL denyHistory,denyProfile;
static int alerts;
static int WINAPI mockAlert(HWND owner,LPCWSTR text,LPCWSTR title,UINT flags){
 alerts++;return IDCANCEL;
}
#define MessageBoxW mockAlert
static TestValue *testValue(LPCWSTR path,LPCWSTR name){
 if(lstrcmpW(path,L"Software\\TinyTray"))return NULL;
 return !lstrcmpW(name,L"Profile")?&testProfile:!lstrcmpW(name,L"StyleHistory")?&testHistory:NULL;
}
static LSTATUS WINAPI testRead(HKEY key,LPCWSTR path,LPCWSTR name,DWORD flags,LPDWORD type,PVOID data,LPDWORD n){
 TestValue *v=testValue(path,name);
 if(!v||!v->n)return ERROR_FILE_NOT_FOUND;
 if(*n<v->n)return ERROR_MORE_DATA;
 *n=v->n;CopyMemory(data,v->bytes,*n);return ERROR_SUCCESS;
}
static LSTATUS WINAPI testWrite(HKEY key,LPCWSTR path,LPCWSTR name,DWORD type,LPCVOID data,DWORD n){
 TestValue *v=testValue(path,name);
 if(!v||n>sizeof(v->bytes)||key!=HKEY_CURRENT_USER||type!=REG_BINARY||(v==&testHistory&&denyHistory)||(v==&testProfile&&denyProfile))return ERROR_ACCESS_DENIED;
 registryWrites++;v->n=n;CopyMemory(v->bytes,data,n);return ERROR_SUCCESS;
}
#define RegGetValueW testRead
#define RegSetKeyValueW testWrite
#include "startup-stub.h"
#define wWinMain ApplicationMain
#define TINYTRAY_FAN_TEST
#include "../src/main.c"
#include "fan-stubs.h"
#undef wWinMain
static void bmp(Surface *s,const WCHAR *name){
 HANDLE f=CreateFileW(name,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,0,NULL);
 DWORD size=s->w*s->h*4,n;
 BITMAPFILEHEADER fh={0x4d42,54+size,0,0,54};
 BITMAPINFOHEADER bi={40,s->w,-s->h,1,32,BI_RGB};
 BOOL ok=f!=INVALID_HANDLE_VALUE&&WriteFile(f,&fh,14,&n,NULL)&&n==14
         &&WriteFile(f,&bi,40,&n,NULL)&&n==40
         &&WriteFile(f,s->bits,size,&n,NULL)&&n==size;
 if(f!=INVALID_HANDLE_VALUE&&!CloseHandle(f))ok=FALSE;
 if(!ok){fwprintf(stderr,L"Cannot write preview %ls\n",name);exit(32);}
}
_Static_assert(sizeof(StyleHistory)<=sizeof testHistory.bytes,"history fixture capacity");
#include "validate.h"
#include "icons.h"
#include "startup.h"
#include "frames.h"
#include "plots.h"
#include "alerts.h"
#include "motion.h"
#include "fans.h"
int wmain(int argc,WCHAR **argv){
 if(argc==3&&!lstrcmpW(argv[1],L"/fan-watch"))return fanWatchMain(argv[2]);
 instance=GetModuleHandleW(NULL);
 HICON icon=meterIcon();
 if(!icon){fprintf(stderr,"Missing app icon\n");return 2;}
 ni.hIcon=icon;
 cfg=preset(0);
 initSensors();sample();openDisplay();Sleep(1050);sample();
 wprintf(L"%d%% %d%%  %d %d  GPU %d %d %d/%d RAM %d/%d T %d\n",data.cpu,data.peak,data.clock,data.fastest,data.gpu,data.gpuTemp,data.vram,data.vramTotal,data.ram,data.ramTotal,data.cpuTemp);
 Metrics m=example(FALSE);
 Surface s={0};
 for(int i=0;i<6;i++){
  cfg.side=i%2;
  if(i==2)m=example(TRUE);
  if(!render(i>=4?&data:&m,&s,cfg.side?418:1280,48))return 1;
  WCHAR file[120];wsprintfW(file,L"previews\\preview%d.bmp",i);bmp(&s,file);
  wprintf(L"%s %dx%d\n",file,s.w,s.h);
 }
 dropSurface(&s);
 cfg=preset(0);setTransparent(TRUE);ui.before=cfg;ui.scale=100;initUIFonts();
 Metrics actual=data;
 data=example(FALSE);data.fps=0;data.cpu=12;data.peak=38;data.cpuTemp=43;data.gpu=6;data.gpuTemp=37;
 data.vram=25;data.ram=163;data.ramPct=34;data.clock=482;
 for(int i=0;i<data.num;i++)data.cores[i]=(53*i)%35;
 for(int i=0;i<PG_COUNT;i++){
  showPage(i);drawSettings();WCHAR file[120];wsprintfW(file,L"previews\\settings%d.bmp",i);bmp(&ui.buffer,file);
 }
 ui.width=windowWidth(3440,110);ui.scale=110;
 for(int i=0;i<PG_COUNT;i++){
  if(i==PG_ICONS){cfg.tray.enabled=1;cfg.tray.selected|=TI_BIT(TI_GPU)|TI_BIT(TI_RAM);cfg.tray.units=cfg.tray.selected;ui.before=cfg;}
  showPage(i);drawSettings();WCHAR file[120];wsprintfW(file,L"previews\\wide%d.bmp",i);bmp(&ui.buffer,file);
 }
 ui.width=0;
 data=actual;testFans();testIcons();testStartupDefinition();testStartupUi();testFrameSources();testPlots();testAlerts();testMotion();validate();
 closeSensors();testLoginReadiness();DestroyIcon(icon);return 0;
}
