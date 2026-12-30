#define wWinMain ApplicationMain
#include "../src/main.c"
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
#include "validate.h"
int wmain(int argc,WCHAR **argv){
 instance=GetModuleHandleW(NULL);
 HICON icon=meterIcon();
 if(!icon){fprintf(stderr,"Missing app icon\n");return 2;}
 DestroyIcon(icon);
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
 cfg=preset(0);ui.before=cfg;ui.scale=100;ui.demo=1;initUIFonts();
 for(int i=0;i<PG_COUNT;i++){
  showPage(i);drawSettings();WCHAR file[120];wsprintfW(file,L"previews\\settings%d.bmp",i);bmp(&ui.buffer,file);
 }
 validate();closeSensors();return 0;
}
