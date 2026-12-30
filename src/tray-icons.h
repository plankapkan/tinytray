#include "number-icon.h"
#define FIRST_METRIC_ID 100
static const WCHAR *metricNames[TI_COUNT]={
 L"Температура CPU",L"Температура GPU",L"Загрузка CPU",L"Загрузка GPU",
 L"Оперативная память",L"Видеопамять",L"Самое загруженное ядро",
 L"Частота CPU",L"Кадры в секунду",L"Кадры с генерацией"
};
typedef struct {
 WCHAR digits[8],detail[64];
 COLORREF color;
 int value;
 IconUnit unit;
} IconReading;
static int metricValue(int i,const Metrics *m){
 switch(i){
 case TI_CPU_TEMP:return m->cpuTemp;
 case TI_GPU_TEMP:return m->gpuTemp;
 case TI_CPU:return m==&data&&!(sensorMask&S_CPU)?-1:m->cpu;
 case TI_GPU:return m->gpu;
 case TI_RAM:return m->ramTotal?m->ramPct:-1;
 case TI_VRAM:return m->vramTotal>0&&m->vram>=0?MulDiv(m->vram,100,m->vramTotal):-1;
 case TI_PEAK:return m->num?m->peak:-1;
 case TI_CLOCK:return m->clock>0?m->clock:-1;
 case TI_FPS:return cfg.quality&&m->fps>0?m->fps:-1;
 case TI_GENERATED:return cfg.quality==QUALITY_FINE&&m->generated>0?m->generated:-1;
 }
 return -1;
}
static COLORREF readingColor(const IconStyle *style,const Metrics *m,int value){
 if(value<0)return RGB(159,170,181);
 if(style->mode==TINT_FIXED)return style->fixed;
 int t=style->mode==TINT_CPU?m->cpuTemp:style->mode==TINT_GPU?m->gpuTemp:value;
 if(t<0)return style->fixed;
 return style->level[t>=style->hot?2:t>=style->warm?1:0];
}
static IconReading iconReading(int i,const Metrics *m){
 IconReading r={0};
 int value=metricValue(i,m);
 r.value=value;r.color=readingColor(&cfg.tray.style[i],m,value);
 if(value<0){
  lstrcpyW(r.digits,L"-");
  PCWSTR missing=L"Нет данных";
  if(i==TI_FPS||i==TI_GENERATED)
   missing=!cfg.quality?L"Сбор FPS отключён":i==TI_GENERATED?
     (cfg.quality!=QUALITY_FINE?L"Нужен режим ETW":L"Генерация не обнаружена"):L"Ожидание игры";
  else if(i==TI_CPU_TEMP&&sensor.state==RYZEN_NEEDS_ADMIN)missing=L"Нужны права администратора";
  lstrcpyW(r.detail,missing);return r;
 }
 r.unit=activeUnit(i);
 if(i==TI_CPU_TEMP||i==TI_GPU_TEMP){
  if(cfg.show[O_FAHRENHEIT])value=MulDiv(value,9,5)+32;
  wsprintfW(r.detail,L"%d °%s",value,cfg.show[O_FAHRENHEIT]?L"F":L"C");
 }else if(i==TI_CLOCK){
  int tenth=(value+5)/10;
  wsprintfW(r.digits,L"%d.%d",min(99,tenth/10),tenth%10);
  wsprintfW(r.detail,L"%d.%02d %s",value/100,value%100,unitNames[metricUnit(i)].text);
  return r;
 }else if(i==TI_RAM||i==TI_VRAM){
  int used=i==TI_RAM?m->ram:m->vram,total=i==TI_RAM?m->ramTotal:m->vramTotal;
  wsprintfW(r.detail,L"%d%%  ·  %d.%d / %d.%d ГБ",value,used/10,used%10,total/10,total%10);
 }else if(i==TI_GENERATED)wsprintfW(r.detail,L"%s  %d FPS",m->tech,value);
 else if(i==TI_FPS)wsprintfW(r.detail,L"%d FPS",value);
 else wsprintfW(r.detail,L"%d%%",value);
 if(value>=1000)wsprintfW(r.digits,L"%dk",min(99,value/1000));
 else wsprintfW(r.digits,L"%d",value);
 return r;
}
typedef struct {
 BOOL active;
 int size;
 IconUnit unit;
 COLORREF color;
 WCHAR digits[8],tip[128];
 NumberFont font;
 IconStyle style;
} SentIcon;
static SentIcon sentIcons[TI_COUNT];
static BOOL mainIconActive;
static void forgetTrayIcons(void){
 ZeroMemory(sentIcons,sizeof sentIcons);mainIconActive=FALSE;
}
static void refreshAppTip(void){
 if(mainIconActive&&!Shell_NotifyIconW(NIM_MODIFY,&ni))mainIconActive=FALSE;
}
static void setMainIcon(BOOL show){
 if(show&&!mainIconActive&&ni.hWnd&&ni.hIcon)
  mainIconActive=Shell_NotifyIconW(NIM_ADD,&ni)||Shell_NotifyIconW(NIM_MODIFY,&ni);
 if(!show&&mainIconActive){
  Shell_NotifyIconW(NIM_DELETE,&ni);mainIconActive=FALSE;
 }
}
static BOOL syncMetric(int i,BOOL show,int size){
 SentIcon *old=&sentIcons[i];
 if(!show&&!old->active)return FALSE;
 NOTIFYICONDATAW entry={.cbSize=sizeof(entry),.hWnd=host,.uID=FIRST_METRIC_ID+i};
 IconReading value={0};
 if(show){
  value=iconReading(i,&data);
  // A generation count only has meaning while the game is producing it.
  if(i==TI_GENERATED&&value.value<0)show=FALSE;
 }
 if(!show){
  if(old->active)Shell_NotifyIconW(NIM_DELETE,&entry);
  old->active=FALSE;return FALSE;
 }
 wsprintfW(entry.szTip,L"%s  ·  %s\nTinyTray",metricNames[i],value.detail);
 const IconStyle *style=&cfg.tray.style[i];
 BOOL imageChanged=!old->active||old->size!=size||old->color!=value.color||
                   old->unit!=value.unit||lstrcmpW(value.digits,old->digits)||!sameMark(style,&old->style)||
                   !sameNumberFont(&cfg.tray.font,&old->font);
 if(!imageChanged&&!lstrcmpW(entry.szTip,old->tip))return TRUE;
 entry.uFlags=NIF_TIP|NIF_MESSAGE;entry.uCallbackMessage=TRAY_EVENT;
 if(imageChanged){
  entry.hIcon=numberIcon(size,value.digits,value.color,style,value.unit);
  if(!entry.hIcon)return old->active;
  entry.uFlags|=NIF_ICON;
 }
 BOOL ok=Shell_NotifyIconW(old->active?NIM_MODIFY:NIM_ADD,&entry);
 // Explorer may either have lost the ID or kept it after a taskbar rebuild.
 if(!ok&&imageChanged)ok=Shell_NotifyIconW(old->active?NIM_ADD:NIM_MODIFY,&entry);
 if(entry.hIcon)DestroyIcon(entry.hIcon);
 old->active=ok;
 if(ok){
  old->size=size;old->unit=value.unit;old->color=value.color;old->style=*style;old->font=cfg.tray.font;
  lstrcpyW(old->digits,value.digits);lstrcpyW(old->tip,entry.szTip);
 }
 return ok;
}
static void updateTrayIcons(void){
 if(!host||ni.hWnd!=host)return;
 unsigned selected=selectedIcons(&cfg);
 BOOL any=FALSE;
 int size=selected?bound(GetSystemMetrics(SM_CXSMICON),12,NUMBER_MAX):0;
 for(int i=0;i<TI_COUNT;i++)if(syncMetric(i,(selected&TI_BIT(i))!=0,size))any=TRUE;
 // The user must always have a way back into settings, even if a game ends.
 setMainIcon(!any||cfg.tray.appIcon);
}
static void removeTrayIcons(void){
 for(int i=0;i<TI_COUNT;i++)syncMetric(i,FALSE,0);
 setMainIcon(FALSE);
}
