// Native image, lifetime, migration and sensor-selection tests.
typedef struct {int added,changed,removed;BOOL present;WCHAR tip[128];} ObservedTrayItem;
static ObservedTrayItem trayItems[FIRST_METRIC_ID+TI_COUNT];
static int droppedId=-1;
static BOOL WINAPI recordNotification(DWORD op,PNOTIFYICONDATAW entry){
 CHECK(entry->cbSize==sizeof(*entry)&&entry->uID<COUNT(trayItems)&&entry->hWnd==host);
 ObservedTrayItem *item=&trayItems[entry->uID];
 if(op==NIM_DELETE){
  item->removed++;item->present=FALSE;return TRUE;
 }
 CHECK((entry->uFlags&(NIF_TIP|NIF_MESSAGE))==(NIF_TIP|NIF_MESSAGE));
 CHECK(entry->uCallbackMessage==TRAY_EVENT&&entry->szTip[0]);
 if(op==NIM_ADD){
  if(item->present)return FALSE;
  CHECK(entry->uFlags&NIF_ICON);
  item->added++;item->present=TRUE;
 }else{
  CHECK(op==NIM_MODIFY&&item->present);
  if((int)entry->uID==droppedId){item->present=FALSE;droppedId=-1;return FALSE;}
  item->changed++;
 }
 if(entry->uFlags&NIF_ICON){
  ICONINFO info={0};
  CHECK(entry->hIcon&&GetIconInfo(entry->hIcon,&info)&&info.fIcon);
  CHECK(info.hbmColor&&info.hbmMask);
  DeleteObject(info.hbmColor);DeleteObject(info.hbmMask);
 }
 lstrcpynW(item->tip,entry->szTip,COUNT(item->tip));
 return TRUE;
}
static void testIconImages(void){
 int sizes[]={16,18,20,24,32,48,64};
 const WCHAR *digits[]={L"0",L"1",L"11",L"41",L"58",L"72",L"88",L"99",L"100",L"115",L"144",L"288",L"5.2",L"-"};
 Surface sheet={0},image={0};CHECK(surface(&sheet,COUNT(digits)*73,2*274));
 fill(sheet.dc,0,0,sheet.w,274,RGB(34,37,42));
 fill(sheet.dc,0,274,sheet.w,274,RGB(240,241,245));
 int y=4;
 HANDLE process=GetCurrentProcess();DWORD objects=GetGuiResources(process,GR_USEROBJECTS);
 for(int j=0;j<COUNT(sizes);j++){
  int n=sizes[j];
  for(int i=0;i<COUNT(digits);i++){
   COLORREF color=i%3==0?RGB(111,225,164):i%3==1?RGB(126,199,255):RGB(250,110,117);
   CHECK(numberPixels(&image,n,digits[i],color,numberMark(i%TI_COUNT),IU_NONE));
   int ink=0;
   for(int k=0;k<n*n;k++){
    DWORD v=image.bits[k],a=v>>24;
    CHECK((v&255)<=a&&((v>>8)&255)<=a&&((v>>16)&255)<=a);
    if(a>=128)ink++;
   }
   CHECK(ink>n/3);
   HICON icon=numberIcon(n,digits[i],color,numberMark(i%TI_COUNT),IU_NONE);
   CHECK(icon);
   int x=i*73+(73-n)/2;
   CHECK(DrawIconEx(sheet.dc,x,y,icon,n,n,0,NULL,DI_NORMAL));
   CHECK(DrawIconEx(sheet.dc,x,y+274,icon,n,n,0,NULL,DI_NORMAL));
   CHECK(DestroyIcon(icon));
  }
  y+=n+6;
 }
 GdiFlush();bmp(&sheet,L"previews\\tray-numbers.bmp");
 CHECK(GetGuiResources(process,GR_USEROBJECTS)<=objects+1);
 dropSurface(&sheet);dropSurface(&image);
 puts("Native 16-64 px icons: light and dark backgrounds, alpha and USER lifetime OK");
}
static void testUnitImages(void){
 const int sizes[]={12,16,18,20,22,24,28,32,48,64};
 const WCHAR *digits[]={L"63",L"49",L"8",L"43",L"100",L"112",L"5.2",L"5.1",L"144",L"288",L"203",L"52",L"-"};
 const IconUnit units[]={IU_C,IU_C,IU_PERCENT,IU_PERCENT,IU_PERCENT,IU_PERCENT,IU_GHZ_RU,IU_GHZ,IU_FPS,IU_FPS,IU_F,IU_DEGREE,IU_C};
 const int metrics[]={TI_CPU_TEMP,TI_GPU_TEMP,TI_GPU,TI_RAM,TI_VRAM,TI_PEAK,TI_CLOCK,TI_CLOCK,TI_FPS,TI_GENERATED,TI_CPU_TEMP,TI_CPU_TEMP,TI_GPU_TEMP};
 Surface sheet={0},plain={0},with={0};
 int half=8;
 for(int j=0;j<COUNT(sizes);j++)half+=sizes[j]+8;
 CHECK(surface(&sheet,COUNT(digits)*76,2*half));
 fill(sheet.dc,0,0,sheet.w,half,RGB(34,37,42));
 fill(sheet.dc,0,half,sheet.w,half,RGB(240,241,245));
 int y=8;
 HANDLE process=GetCurrentProcess();DWORD objects=GetGuiResources(process,GR_USEROBJECTS);
 for(int j=0;j<COUNT(sizes);j++){
  int n=sizes[j];
  for(int k=0;k<COUNT(digits);k++){
   IconStyle style=cfg.tray.style[metrics[k]];
   NumberMark variant=numberMark(metrics[k]);
   if(k==3)variant.kind=MARK_LEFT;
   if(k==5)variant.kind=MARK_RIGHT;
   CHECK(numberPixels(&plain,n,digits[k],style.fixed,variant,IU_NONE));
   CHECK(numberPixels(&with,n,digits[k],style.fixed,variant,units[k]));
   CHECK((fingerprint(&plain)==fingerprint(&with))==(digits[k][0]==L'-'));
   HICON icon=numberIcon(n,digits[k],style.fixed,variant,units[k]);CHECK(icon);
   int x=k*76+(76-n)/2;
   CHECK(DrawIconEx(sheet.dc,x,y,icon,n,n,0,NULL,DI_NORMAL));
   CHECK(DrawIconEx(sheet.dc,x,y+half,icon,n,n,0,NULL,DI_NORMAL));
   CHECK(DestroyIcon(icon));
  }
  y+=n+8;
 }
 GdiFlush();bmp(&sheet,L"previews\\tray-units.bmp");
 CHECK(GetGuiResources(process,GR_USEROBJECTS)<=objects+1);
 dropSurface(&sheet);dropSurface(&plain);dropSurface(&with);
 puts("Native unit images: Celsius, Fahrenheit, percent, GHz (Latin/Cyrillic), FPS and missing readings OK");
}
// HICON and the settings preview take different paths through GDI. A
// premultiplied bitmap passed directly to CreateIconIndirect can look
// correct at opaque centres while losing contrast on every curved edge.
static void testIconParity(void){
 const int sizes[]={12,16,18,20,24,32,48,64};
 const COLORREF backgrounds[]={RGB(34,37,42),RGB(240,241,245)};
 const COLORREF colors[]={RGB(0,255,0),RGB(24,66,100),RGB(237,172,212)};
 const IconUnit units[]={IU_NONE,IU_DEGREE,IU_C};
 const BLENDFUNCTION blend={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
 Surface raw={0},pair={0};
 int cases=0,worst=0;
 cfg=preset(0);
 for(int j=0;j<COUNT(sizes);j++){
  int n=sizes[j];
  CHECK(surface(&pair,2*n,n));
  for(int kind=MARK_NONE;kind<MARK_COUNT;kind++)for(int k=0;k<MARK_WEIGHTS;k++){
   NumberMark mark={kind,k,RGB(242,70,42)};
   for(int t=0;t<COUNT(units);t++)for(int outline=0;outline<=1;outline++){
    cfg.tray.font.outline=outline;
    CHECK(numberPixels(&raw,n,L"54",colors[t],mark,units[t]));
    HICON icon=numberIcon(n,L"54",colors[t],mark,units[t]);CHECK(icon);
    for(int side=0;side<COUNT(backgrounds);side++){
     fill(pair.dc,0,0,2*n,n,backgrounds[side]);
     CHECK(DrawIconEx(pair.dc,0,0,icon,n,n,0,NULL,DI_NORMAL));
     CHECK(AlphaBlend(pair.dc,n,0,n,n,raw.dc,0,0,n,n,blend));
     GdiFlush();
     for(int y=0;y<n;y++)for(int x=0;x<n;x++){
      const DWORD *pixel=pair.bits+pair.w*y+x;
      for(int shift=0;shift<24;shift+=8){
       int a=(pixel[0]>>shift)&255,b=(pixel[n]>>shift)&255;
       worst=max(worst,abs(a-b));
      }
     }
     cases++;
    }
    CHECK(DestroyIcon(icon));
   }
  }
 }
 dropSurface(&pair);dropSurface(&raw);
 printf("HICON vs settings on two backgrounds: %d comparisons, largest RGB difference %d/255\n",cases,worst);
 CHECK(worst<=2); // Allow integer rounding at both blend steps.
}
static void testUnitPlacement(void){
 cfg=preset(0);
 cfg.tray.units=TI_BIT(TI_COUNT)-1;
 cfg.tray.compactTemps=0;
 cfg.quality=QUALITY_FINE;
 Metrics sample=example(TRUE);
 for(int i=0;i<TI_COUNT;i++){
  IconReading r=iconReading(i,&sample);
  CHECK(r.unit==(i<TI_CPU?IU_C:percentMetric(i)?IU_PERCENT:i==TI_CLOCK?IU_GHZ_RU:IU_FPS));
 }
 cfg.show[O_FAHRENHEIT]=cfg.show[O_LATIN]=1;
 CHECK(iconReading(TI_CLOCK,&sample).unit==IU_GHZ);
 CHECK(iconReading(TI_CPU_TEMP,&sample).unit==IU_F);
 cfg.tray.compactTemps=TI_BIT(TI_GPU_TEMP);CHECK(iconReading(TI_GPU_TEMP,&sample).unit==IU_DEGREE);
 sample.cpuTemp=-1;CHECK(iconReading(TI_CPU_TEMP,&sample).unit==IU_NONE);
 cfg.tray.font.outline=0;
 Surface image={0};NumberMark mark=numberMark(0);
 int cases=0;
 for(int size=12;size<=NUMBER_MAX;size++)for(int unit=IU_C;unit<IU_COUNT;unit++){
  for(int option=0;option<2*(MARK_COUNT-1)*MARK_WEIGHTS;option++){
   cfg.tray.font.percent=option%2?70:100;
   mark.kind=MARK_TOP+option/2%(MARK_COUNT-1);
   mark.weight=option/(2*(MARK_COUNT-1));
   SIZE tag=unitSize(unit,size,cfg.tray.font.percent);
   const WCHAR *digits=unit==IU_GHZ||unit==IU_GHZ_RU?L"5.2":option%2?L"52":L"100";
   CHECK(numberPixels(&image,size,digits,RGB(120,230,200),mark,unit));
   int band=markerSide(size,mark);
   int top=mark.kind==MARK_TOP?band:0,bottom=mark.kind==MARK_TOP?size:size-band;
   int edge=0;
   for(int y=top;y<bottom;y++)for(int x=0;x<size;x++)if(image.bits[y*size+x]>>24)edge=max(edge,x+1);
   int split=edge-tag.cx,numberTop=size,numberBottom=0,tagTop=size,tagBottom=0;
   for(int y=top;y<bottom;y++)for(int x=0;x<size;x++){
    DWORD v=image.bits[y*size+x],a=v>>24;
    CHECK((v&255)<=a&&((v>>8)&255)<=a&&((v>>16)&255)<=a);
    if(!a)continue;
    if(x>=split){tagTop=min(y,tagTop);tagBottom=max(y,tagBottom);}
    else{CHECK(x<split-1);numberTop=min(y,numberTop);numberBottom=max(y,numberBottom);}
   }
   CHECK(split>0&&tagTop<numberTop&&tagBottom<numberBottom);
   CHECK(mark.kind==MARK_TOP?tagTop>top:numberBottom+1<bottom);
   cases++;
  }
 }
 dropSurface(&image);
 printf("Superscript ink to the right of, and raised above, the last digit: %d layouts OK\n",cases);
}
static void testMarkWeights(void){
 cfg=preset(0);
 cfg.tray.font.outline=0;
 CHECK(cfg.tray.font.percent==100);
 CHECK(traySideForDpi(96)==16&&traySideForDpi(106)==18&&traySideForDpi(120)==20);
 CHECK(traySideForDpi(144)==24&&traySideForDpi(192)==32&&traySideForDpi(384)==64);
 CHECK(traySideForDpi(48)==12&&traySideForDpi(480)==64);
 Surface image={0};
 int cases=0;
 for(int size=12;size<=NUMBER_MAX;size++)for(int kind=MARK_TOP;kind<MARK_COUNT;kind++){
  int last=0;
  for(int j=0;j<MARK_WEIGHTS;j++){
   NumberMark mark={kind,j,RGB(255,0,0)};
   CHECK(numberPixels(&image,size,L"54",RGB(0,255,0),mark,IU_NONE));
   int band=markerSide(size,mark),top=kind==MARK_TOP?0:size-band;
   int firstDigit=size,lastDigit=-1,rows=0;
   CHECK(band>last);last=band;
   for(int y=0;y<size;y++){
    BOOL row=FALSE;
    for(int x=0;x<size;x++){
     DWORD v=image.bits[y*size+x];
     if(!v)continue;
     if(y>=top&&y<top+band){
      CHECK(!(v&0xffff)&&((v>>16)&255)==(v>>24));
      if(kind==MARK_LEFT)CHECK(x<size/2);
      if(kind==MARK_RIGHT)CHECK(x>=size/2);
      row=TRUE;
     }else{
      CHECK(!(v&0xff00ff)&&((v>>8)&255)==(v>>24));
      firstDigit=min(y,firstDigit);lastDigit=max(y,lastDigit);
     }
    }
    if(row){
     if(!dotMark(kind))CHECK(image.bits[y*size+size/2]==0xffff0000u);
     rows++;
    }
   }
   CHECK(rows==band&&lastDigit>firstDigit);
   CHECK(kind==MARK_TOP?firstDigit>=band+1:lastDigit<size-band-1);
   if(!dotMark(kind)&&(size==16||size==18)){
    CHECK(band==j+1);
    CHECK(lastDigit-firstDigit+1==size-3-(j==MARK_THICK));
   }
   cases++;
  }
 }
 CHECK(!numberPixels(&image,18,L"64",0,(NumberMark){MARK_TOP,-1,0},IU_NONE));
 CHECK(!numberPixels(&image,18,L"64",0,(NumberMark){MARK_BOTTOM,MARK_WEIGHTS,0},IU_NONE));
 dropSurface(&image);
 printf("Marker widths: %d layouts, separated ink and retained 13/15 px digit heights at 96/106 DPI OK\n",cases);
}
static void testIconMigrations(void){
 Config c=preset(1);c.version=0x54540007u;c.side=1;c.game.key=VK_F3;c.game.modifiers=0;c.opacity=0;
 Config v7={0};memcpy(&v7,&c,V7_SIZE);
 CHECK(decodeConfig(&v7,V7_SIZE,TRUE)&&valid(&v7)&&v7.tray.panel&&!v7.tray.enabled);
 CHECK(!memcmp((BYTE*)&v7+4,(BYTE*)&c+4,V7_SIZE-4)&&v7.tray.selected==TI_TEMPS);
 // A full history has a different stride after adding TrayOptions.
 TestValue saved=testHistory;
 int count=HISTORY_COUNT;
 memcpy(testHistory.bytes,&count,sizeof count);
 DWORD stride=sizeof(FILETIME)+V7_SIZE;
 testHistory.n=sizeof count+count*stride;
 for(int i=0;i<count;i++){
  c.fontSize=14+i;
  FILETIME t={137+(DWORD)i,541};
  BYTE *entry=testHistory.bytes+sizeof count+i*stride;
  memcpy(entry,&t,sizeof t);memcpy(entry+sizeof t,&c,V7_SIZE);
 }
 ui.historyLoaded=FALSE;
 CHECK(readHistory()&&ui.history.count==count);
 for(int i=0;i<count;i++){
  RestorePoint *pt=&ui.history.items[i];
  CHECK(pt->config.fontSize==14+i&&pt->config.tray.panel&&!pt->config.tray.enabled);
  CHECK(pt->time.dwLowDateTime==137+(DWORD)i&&pt->config.game.key==VK_F3);
 }
 testHistory=saved;ui.historyLoaded=FALSE;ui.history=(StyleHistory){0};
 Config bad=v7;bad.tray.selected=TI_BIT(TI_COUNT);CHECK(!valid(&bad));
 bad=v7;bad.tray.style[0].warm=bad.tray.style[0].hot;CHECK(!valid(&bad));
 bad=v7;bad.tray.style[TI_CLOCK].mode=TINT_USAGE;CHECK(!valid(&bad));
 bad=v7;bad.tray.style[1].level[2]=0xffffffffu;CHECK(!valid(&bad));
 bad=v7;bad.tray.panel=-1;CHECK(!valid(&bad));
 bad=v7;bad.tray.style[0].mark=MARK_COUNT;CHECK(!valid(&bad));
 bad=v7;bad.tray.style[0].marker=0xffffff01;CHECK(!valid(&bad));
 bad=v7;bad.tray.font.percent=110;CHECK(!valid(&bad));
 bad=v7;bad.tray.font.weight=2048;CHECK(!valid(&bad));
 bad=v7;bad.tray.font.outline=-1;CHECK(!valid(&bad));
 bad=v7;bad.tray.font.face[LF_FACESIZE-1]=L'a';CHECK(!valid(&bad));
 puts("v7 -> v11: all fields, F3, five saved history entries and input validation OK");
}
static void testOldTrayHistory(DWORD size){
 Config old=preset(0);
 int version=size==V10_SIZE?10:size==V9_SIZE?9:8;
 old.version=0x54540000u+version;old.game.key=VK_F3;old.game.modifiers=0;
 old.tray.panel=0;old.tray.enabled=1;old.tray.selected=TI_TEMPS|TI_BIT(TI_GPU);
 old.tray.font=(NumberFont){L"Calibri",600,90,0};
 old.tray.style[TI_GPU_TEMP].mark=MARK_BOTTOM;
 old.tray.style[TI_CPU_TEMP].marker=RGB(240,197,72);
 if(size>=V9_SIZE){old.tray.units=TI_TEMPS;old.tray.compactTemps=TI_BIT(TI_GPU_TEMP);}
 if(size==V10_SIZE){
  old.tray.markWeight[TI_CPU_TEMP]=MARK_THICK;
  old.graphWidth=50;old.graphHeight=16;old.seconds=35;
 }
 Config current=old;
 memset(current.plots,0xff,sizeof current.plots);
 if(size==V8_SIZE)current.tray.units=current.tray.compactTemps=~0u;
 if(size<V10_SIZE)current.tray.markWeight[TI_CPU_TEMP]=-1;
 CHECK(decodeConfig(&current,size,TRUE)&&valid(&current));
 CHECK(!memcmp((const BYTE*)&current+4,(const BYTE*)&old+4,size-4));
 CHECK(current.tray.units==old.tray.units&&current.tray.compactTemps==old.tray.compactTemps);
 CHECK(!memcmp(current.tray.markWeight,old.tray.markWeight,sizeof old.tray.markWeight));
 for(int i=0;i<LOAD_PLOTS;i++){
  CHECK(!current.plots[i].enabled&&current.plots[i].seconds==old.seconds);
  CHECK(current.plots[i].height==old.graphHeight&&current.plots[i].width==min(old.graphWidth,90));
 }
 Config bad=current;bad.tray.units=TI_BIT(TI_COUNT);CHECK(!valid(&bad));
 bad=current;bad.tray.compactTemps=TI_BIT(TI_CPU);CHECK(!valid(&bad));
 bad=current;bad.tray.markWeight[0]=-1;CHECK(!valid(&bad));
 bad=current;bad.tray.markWeight[TI_COUNT-1]=MARK_WEIGHTS;CHECK(!valid(&bad));
 bad=old;CHECK(!decodeConfig(&bad,size-1,FALSE));
 TestValue saved=testHistory;
 int count=HISTORY_COUNT;
 memcpy(testHistory.bytes,&count,sizeof count);
 DWORD stride=sizeof(FILETIME)+size;
 testHistory.n=sizeof count+count*stride;
 for(int i=0;i<count;i++){
  old.tray.font.percent=85+i;
  FILETIME t={271+(DWORD)i,542};
  BYTE *entry=testHistory.bytes+sizeof count+i*stride;
  memcpy(entry,&t,sizeof t);memcpy(entry+sizeof t,&old,size);
 }
 ui.historyLoaded=FALSE;
 CHECK(readHistory()&&ui.history.count==count);
 for(int i=0;i<count;i++){
  RestorePoint *pt=&ui.history.items[i];
  CHECK(pt->config.tray.font.percent==85+i&&!pt->config.tray.panel&&pt->config.tray.enabled);
  CHECK(!lstrcmpW(pt->config.tray.font.face,L"Calibri")&&pt->config.tray.units==old.tray.units);
  CHECK(pt->config.tray.compactTemps==old.tray.compactTemps&&pt->config.tray.markWeight[0]==old.tray.markWeight[0]);
  CHECK(!pt->config.plots[PLOT_GPU].enabled&&!pt->config.plots[PLOT_RAM].enabled);
  CHECK(pt->time.dwLowDateTime==271+(DWORD)i&&pt->config.game.key==VK_F3);
 }
 testHistory=saved;ui.historyLoaded=FALSE;ui.history=(StyleHistory){0};
 printf("v%d -> v11: preserved icon settings, typeface, units and five history entries, charts off OK\n",version);
}
static void testNotificationState(void){
 NOTIFYICONDATAW prev=ni;
 cfg=preset(0);data=example(TRUE);
 host=ni.hWnd=(HWND)(UINT_PTR)2;
 ni.uID=1;ni.uFlags=NIF_TIP|NIF_ICON|NIF_MESSAGE;ni.uCallbackMessage=TRAY_EVENT;
 shortcutTip();updateTrayIcons();
 ObservedTrayItem *app=&trayItems[1],*cpu=&trayItems[FIRST_METRIC_ID+TI_CPU_TEMP],*gpu=&trayItems[FIRST_METRIC_ID+TI_GPU_TEMP];
 CHECK(app->added==1&&!cpu->present&&!gpu->present);
 cfg.tray.enabled=1;updateTrayIcons();
 CHECK(cpu->added==1&&gpu->added==1&&app->present);
 CHECK(wcsstr(cpu->tip,L"CPU")&&wcsstr(cpu->tip,L"63 °C")&&wcsstr(gpu->tip,L"49 °C"));
 updateTrayIcons();CHECK(!cpu->changed&&!gpu->changed);
 IconStyle *c=&cfg.tray.style[TI_CPU_TEMP];
 CHECK(sentIcons[0].color==c->level[0]);
 data.cpuTemp=c->warm;updateTrayIcons();CHECK(cpu->changed==1&&sentIcons[0].color==c->level[1]);
 data.cpuTemp=c->hot;updateTrayIcons();CHECK(cpu->changed==2&&sentIcons[0].color==c->level[2]);
 c->mode=TINT_FIXED;c->fixed=RGB(230,198,144);updateTrayIcons();
 CHECK(cpu->changed==3&&sentIcons[0].color==c->fixed&&!gpu->changed);
 c->mode=TINT_GPU;data.gpuTemp=c->hot;updateTrayIcons();
 CHECK(cpu->changed==4&&sentIcons[0].color==c->level[2]);
 data.gpuTemp=-1;updateTrayIcons();
 CHECK(sentIcons[0].color==c->fixed&&!lstrcmpW(sentIcons[1].digits,L"-"));
 int changed=cpu->changed;
 cfg.tray.units=TI_TEMPS;updateTrayIcons();
 CHECK(cpu->changed==changed+1&&sentIcons[0].unit==IU_DEGREE&&sentIcons[1].unit==IU_NONE);
 cfg.tray.compactTemps&=~TI_BIT(TI_CPU_TEMP);updateTrayIcons();
 CHECK(cpu->changed==changed+2&&sentIcons[0].unit==IU_C);
 updateTrayIcons();CHECK(cpu->changed==changed+2);
 cfg.tray.units=0;updateTrayIcons();CHECK(cpu->changed==changed+3&&sentIcons[0].unit==IU_NONE);
 int previousCPU=cpu->changed,previousGPU=gpu->changed;
 cfg.tray.font.percent=80;updateTrayIcons();
 CHECK(cpu->changed==previousCPU+1&&gpu->changed==previousGPU+1);
 c->mark=MARK_RIGHT;updateTrayIcons();c->marker=RGB(240,60,130);updateTrayIcons();
 CHECK(cpu->changed==previousCPU+3&&gpu->changed==previousGPU+1);
 cfg.tray.markWeight[TI_CPU_TEMP]=MARK_THICK;updateTrayIcons();updateTrayIcons();
 CHECK(cpu->changed==previousCPU+4&&gpu->changed==previousGPU+1);
 c->mark=MARK_NONE;updateTrayIcons();
 cfg.tray.markWeight[TI_CPU_TEMP]=MARK_THIN;updateTrayIcons();
 CHECK(cpu->changed==previousCPU+5&&gpu->changed==previousGPU+1);
 cfg.tray.appIcon=0;updateTrayIcons();CHECK(!app->present&&cpu->present);
 droppedId=FIRST_METRIC_ID;data.cpuTemp++;updateTrayIcons();
 CHECK(cpu->present&&cpu->added==2);
 cfg.tray.selected=TI_BIT(TI_GENERATED);updateTrayIcons();
 CHECK(!cpu->present&&!gpu->present&&app->present);
 cfg.quality=QUALITY_FINE;updateTrayIcons();
 CHECK(!app->present&&trayItems[FIRST_METRIC_ID+TI_GENERATED].present);
 data.generated=0;updateTrayIcons();CHECK(app->present&&!trayItems[FIRST_METRIC_ID+TI_GENERATED].present);
 cfg.tray.selected=TI_BIT(TI_COUNT)-1;cfg.tray.appIcon=1;data=example(TRUE);
 updateTrayIcons();
 for(int i=0;i<TI_COUNT;i++)CHECK(trayItems[FIRST_METRIC_ID+i].present);
 ZeroMemory(trayItems,sizeof trayItems);forgetTrayIcons();updateTrayIcons();
 for(int i=0;i<TI_COUNT;i++)CHECK(trayItems[FIRST_METRIC_ID+i].added==1);
 forgetTrayIcons();updateTrayIcons();CHECK(mainIconActive);
 for(int i=0;i<TI_COUNT;i++)CHECK(sentIcons[i].active&&trayItems[FIRST_METRIC_ID+i].changed==1);
 cfg.tray.enabled=0;updateTrayIcons();
 for(int i=0;i<TI_COUNT;i++)CHECK(trayItems[FIRST_METRIC_ID+i].removed==1);
 CHECK(app->present);removeTrayIcons();CHECK(!app->present);
 host=NULL;ni=prev;
 puts("10 numeric IDs: add/modify/remove, threshold edges, fixed colors, stale shell, FG and fallback icon OK");
}
static void testMarkerVisibility(void){
 cfg=preset(0);data=example(TRUE);
 data.cpuTemp=data.gpuTemp=95;
 IconReading cpu=iconReading(TI_CPU_TEMP,&data),gpu=iconReading(TI_GPU_TEMP,&data);
 CHECK(cpu.color==gpu.color&&!lstrcmpW(cpu.digits,gpu.digits));
 Surface cpuStamp={0},gpuStamp={0};
 for(int size=12;size<=NUMBER_MAX;size++){
  CHECK(numberPixels(&cpuStamp,size,cpu.digits,cpu.color,cpu.mark,cpu.unit));
  CHECK(numberPixels(&gpuStamp,size,gpu.digits,gpu.color,gpu.mark,gpu.unit));
  CHECK(fingerprint(&cpuStamp)!=fingerprint(&gpuStamp));
  CHECK(cpuStamp.bits[(size-1)*size+size/2]==0xffffd15e);
  CHECK(gpuStamp.bits[size/2]==0xff7bd1ff);
 }
 dropSurface(&cpuStamp);dropSurface(&gpuStamp);
 cfg.show[O_FAHRENHEIT]=1;
 cpu=iconReading(TI_CPU_TEMP,&data);
 CHECK(!lstrcmpW(cpu.digits,L"203")&&cpu.color==cfg.tray.style[TI_CPU_TEMP].level[2]);
 puts("Equal red CPU/GPU readings still have distinct markers at 12-64 px, thresholds stay in Celsius OK");
}
static void testNumberCost(void){
 cfg=preset(0);
 int size=trayIconSide();
 HANDLE p=GetCurrentProcess();DWORD gdi=GetGuiResources(p,GR_GDIOBJECTS),user=GetGuiResources(p,GR_USEROBJECTS);
 LARGE_INTEGER freq,t0,t1;QueryPerformanceFrequency(&freq);QueryPerformanceCounter(&t0);
 for(int j=0;j<1000;j++){
  WCHAR value[8];wsprintfW(value,L"%d",24+j%75);
  HICON icon=numberIcon(size,value,RGB(135,220,200),numberMark(j%2),IU_C);
  CHECK(icon&&DestroyIcon(icon));
 }
 GdiFlush();QueryPerformanceCounter(&t1);
 CHECK(GetGuiResources(p,GR_GDIOBJECTS)<=gdi+1&&GetGuiResources(p,GR_USEROBJECTS)<=user+1);
 printf("1000 fully rebuilt %d px HICONs, %.3f ms/icon (no shell calls), no GDI/USER growth\n",size,
  (t1.QuadPart-t0.QuadPart)/(double)freq.QuadPart);
}
static void testIconSelection(void){
 cfg=preset(0);
 cfg.tray.panel=0;
 CHECK(!wantedSensors(&cfg)&&!framesWanted());
 cfg.tray.enabled=1;
 CHECK(wantedSensors(&cfg)==(S_TEMP|S_GPU_TEMP)&&!framesWanted());
 cfg.tray.selected=TI_BIT(TI_GPU);CHECK(wantedSensors(&cfg)==S_GPU);
 cfg.tray.style[TI_GPU].mode=TINT_CPU;CHECK(wantedSensors(&cfg)==(S_GPU|S_TEMP));
 cfg.tray.selected=TI_BIT(TI_FPS);cfg.quality=QUALITY_OS;
 CHECK(!wantedSensors(&cfg)&&framesWanted());
 cfg.enabled[BLOCK_FPS]=0;CHECK(!shownFrameMode()&&frameMode(&cfg)==QUALITY_OS);
 setFrameMode(QUALITY_FINE);CHECK(!cfg.enabled[BLOCK_FPS]&&framesWanted()&&frameMode(&cfg)==QUALITY_FINE);
 cfg.tray.selected=TI_BIT(TI_GENERATED);
 CHECK(framesWanted());setFrameMode(QUALITY_OS);CHECK(!framesWanted());
 cfg.quality=QUALITY_OFF;CHECK(!framesWanted());
 cfg.tray.selected=TI_TEMPS;cfg.game.enabled=1;
 for(int k=0;k<BLOCKS;k++)cfg.enabled[k]=0;
 CHECK(!validateEdits()&&ui.page==PG_METERS);
 cfg.tray.selected=0;CHECK(!valid(&cfg));
 cfg.tray.enabled=0;CHECK(valid(&cfg));
 puts("Icons-only reads just the requested sensors, external color sources and frame stream OK");
}
static void testIconUI(void){
 cfg=preset(0);cfg.game.key=VK_F3;cfg.game.modifiers=0;cfg.game.enabled=0;
 ui.before=cfg;ui.scale=100;ui.width=UI_MIN_W;ui.iconIndex=TI_CPU_TEMP;
 int writes=registryWrites;
 data=example(TRUE);showPage(PG_ICONS);drawSettings();
 CHECK(!cfg.tray.enabled&&cfg.tray.panel);
 uxSelect(A_ONLY_ICONS_GAME);
 CHECK(!cfg.tray.panel&&cfg.tray.enabled&&cfg.game.enabled&&cfg.game.key==VK_F3&&!cfg.game.modifiers);
 CHECK(cfg.tray.selected==TI_TEMPS);
 uxSelect(A_MAIN_ICON);CHECK(!cfg.tray.appIcon);
 IconStyle *c=&cfg.tray.style[TI_CPU_TEMP],*g=&cfg.tray.style[TI_GPU_TEMP];
 U64 first=fingerprint(&ui.numbers[0]),second=fingerprint(&ui.numbers[1]);
 CHECK(c->mark==MARK_BOTTOM&&g->mark==MARK_TOP);
 uxSelect(A_MARK_WEIGHT+MARK_THICK);
 CHECK(cfg.tray.markWeight[0]==MARK_THICK&&cfg.tray.markWeight[1]==MARK_MEDIUM);
 CHECK(fingerprint(&ui.numbers[0])!=first&&fingerprint(&ui.numbers[1])==second);
 uxSelect(A_MARK+MARK_NONE);
 CHECK(!which(A_MARK_COLOR).id&&!which(A_MARK_WEIGHT).id&&!which(A_MARK_WEIGHT+MARK_THICK).id);
 uxSelect(A_MARK+MARK_BOTTOM);
 CHECK(cfg.tray.markWeight[0]==MARK_THICK);
 uxSelect(A_MARK_WEIGHT+MARK_MEDIUM);
 CHECK(fingerprint(&ui.numbers[0])==first);
 CHECK(!cfg.tray.units&&!ui.readings[0].unit);
 uxSelect(A_ICON_UNIT);
 CHECK(cfg.tray.units==TI_BIT(TI_CPU_TEMP)&&ui.readings[0].unit==IU_DEGREE&&!ui.readings[1].unit);
 U64 compact=fingerprint(&ui.numbers[0]);
 uxSelect(A_TEMP_UNIT);CHECK(ui.readings[0].unit==IU_C&&fingerprint(&ui.numbers[0])!=compact);
 CHECK(preferredUnit(TI_GPU_TEMP)==IU_DEGREE);
 uxSelect(A_TEMP_UNIT+1);CHECK(ui.readings[0].unit==IU_DEGREE&&fingerprint(&ui.numbers[0])==compact);
 CHECK(fingerprint(&ui.numbers[0])!=first&&fingerprint(&ui.numbers[1])==second);
 bmp(&ui.buffer,L"previews\\tray-unit-editor.bmp");
 uxSelect(A_ICON_UNIT);
 CHECK(!cfg.tray.units&&fingerprint(&ui.numbers[0])==first);
 uxSelect(A_ICON_UNIT);first=fingerprint(&ui.numbers[0]);
 uxSelect(A_MARK+MARK_LEFT);
 CHECK(c->mark==MARK_LEFT&&fingerprint(&ui.numbers[0])!=first&&fingerprint(&ui.numbers[1])==second);
 uxControl(A_MARK_COLOR);
 first=fingerprint(&ui.numbers[0]);
 uxSelect(A_MARK_WEIGHT+MARK_THIN);
 CHECK(fingerprint(&ui.numbers[0])!=first&&fingerprint(&ui.numbers[1])==second);
 Hit warm=uxControl(A_WARM);slide(warm,warm.x+warm.w);CHECK(c->warm==c->hot-1&&valid(&cfg));
 Hit hot=uxControl(A_HOT);slide(hot,hot.x);CHECK(c->hot>c->warm&&valid(&cfg));
 uxSelect(A_TINT+TINT_FIXED);uxSelect(A_SWATCH+3);CHECK(c->fixed==quickInks[3]);
 uxSelect(A_ICON_PICK+TI_GPU);uxSelect(A_TINT+TINT_USAGE);uxSelect(A_MARK+MARK_RIGHT);
 uxSelect(A_ICON_TOGGLE+TI_GPU);CHECK(cfg.tray.selected==(TI_TEMPS|TI_BIT(TI_GPU)));
 uxSelect(A_ICON_UNIT);CHECK(ui.readings[TI_GPU].unit==IU_PERCENT);
 uxSelect(A_ICON_PICK+TI_CPU_TEMP);CHECK(c->fixed==quickInks[3]&&c->mark==MARK_LEFT);
 bmp(&ui.buffer,L"previews\\tray-colors.bmp");
 uxSelect(A_ICON_VIEW+1);
 CHECK(pickingFont()&&ui.iconFonts&&familyCount>5);
 bmp(&ui.buffer,L"previews\\tray-font.bmp");
 first=fingerprint(&ui.numbers[0]);second=fingerprint(&ui.numbers[1]);
 int idx=ui.fontIndex;
 settingsProc(NULL,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA),MAKELPARAM(sc(UI_X+80),sc(FIRST_FACE_Y+20)));
 drawSettings();
 CHECK(ui.fontIndex==idx+1&&!lstrcmpW(cfg.tray.font.face,families[idx+1]));
 CHECK(!lstrcmpW(ui.before.face,cfg.face)&&!lstrcmpW(ui.before.titleFace,cfg.titleFace));
 uxSelect(A_NUM_WEIGHT);uxSelect(A_NUM_OUTLINE);
 Hit size=uxControl(A_NUM_SIZE);slide(size,size.x);drawSettings();
 CHECK(cfg.tray.font.percent==70&&cfg.tray.font.weight==400&&!cfg.tray.font.outline);
 CHECK(fingerprint(&ui.numbers[0])!=first&&fingerprint(&ui.numbers[1])!=second);
 Config expected=cleanProfile(&cfg);TestValue saved=testProfile;
 CHECK(saveConfig());cfg=(Config){0};loadConfig();
 CHECK(!memcmp(&expected,&cfg,sizeof cfg));testProfile=saved;writes++;
 CHECK(!cfg.tray.panel&&!cfg.tray.appIcon&&cfg.tray.enabled&&cfg.game.key==VK_F3);
 CHECK(cfg.tray.units==(TI_BIT(TI_CPU_TEMP)|TI_BIT(TI_GPU))&&activeUnit(TI_CPU_TEMP)==IU_DEGREE);
 CHECK(c->mark==MARK_LEFT&&cfg.tray.style[TI_GPU].mode==TINT_USAGE&&cfg.tray.font.percent==70);
 CHECK(cfg.tray.markWeight[0]==MARK_THIN&&cfg.tray.markWeight[1]==MARK_MEDIUM);
 U64 lower=regionFingerprint(215,650);
 data.cpuTemp+=10;drawSettingsPart(TRUE);CHECK(regionFingerprint(215,650)==lower);
 uxSelect(A_NUM_WINDOWS);
 CHECK(!lstrcmpW(cfg.tray.font.face,NUMBER_SYSTEM_FACE)&&cfg.tray.font.weight==400);
 CHECK(cfg.tray.font.percent==70&&!cfg.tray.font.outline&&ui.fontIndex==idx);
 uxSelect(A_NUM_RESET);CHECK(sameNumberFont(&cfg.tray.font,&ui.before.tray.font)&&ui.fontIndex==idx);
 uxSelect(A_ICON_VIEW);uxSelect(A_ICON_TOGGLE+TI_GPU);uxSelect(A_ICON_TOGGLE+TI_CPU_TEMP);uxSelect(A_ICON_TOGGLE+TI_GPU_TEMP);
 CHECK(!cfg.tray.enabled&&!cfg.tray.selected&&cfg.game.enabled);
 uxSelect(A_TRAY_ENABLE);CHECK(cfg.tray.enabled&&cfg.tray.selected==TI_TEMPS&&!cfg.tray.panel);
 CHECK(valid(&cfg)&&registryWrites==writes);
 Config custom=cfg;
 uxSelect(A_TAB+PG_PROFILES);uxSelect(A_PRESET+1);
 CHECK(!memcmp(&custom.tray,&cfg.tray,sizeof cfg.tray));
 uxSelect(A_UNDO);CHECK(!memcmp(&cfg,&custom,sizeof cfg));
 for(int i=0;i<familyCount;i++){
  lstrcpyW(cfg.tray.font.face,families[i]);
  Surface stamp={0};
  CHECK(numberPixels(&stamp,16,L"88",RGB(220,200,140),(NumberMark){0},IU_NONE)&&fingerprint(&stamp));
  CHECK(numberPixels(&stamp,18,L"5.2",RGB(220,200,140),numberMark(TI_GPU_TEMP),IU_GHZ_RU)&&fingerprint(&stamp));
  CHECK(numberPixels(&stamp,36,L"5.2",RGB(220,200,140),numberMark(TI_GPU_TEMP),IU_GHZ_RU)&&fingerprint(&stamp));
  CHECK(numberPixels(&stamp,48,L"100",RGB(220,200,140),numberMark(TI_GPU_TEMP),IU_PERCENT)&&fingerprint(&stamp));
  dropSurface(&stamp);
 }
 printf("Icon editor: one font (%d families tested), markers, slider limits, draft/undo, independent modes, F3 OK\n",familyCount);
}
static void testIcons(void){
 Config config=cfg,prior=ui.before;Metrics metrics=data;
 int scale=ui.scale,width=ui.width;
 cfg=preset(0);testIconImages();testUnitImages();testIconParity();testUnitPlacement();testMarkWeights();testMarkerVisibility();testNumberCost();
 testIconMigrations();testOldTrayHistory(V8_SIZE);testOldTrayHistory(V9_SIZE);testOldTrayHistory(V10_SIZE);
 testNotificationState();testIconSelection();testIconUI();
 cfg=config;data=metrics;ui.before=prior;ui.width=width;ui.scale=scale;
 ui.iconFonts=FALSE;ui.iconIndex=0;showPage(PG_PLACE);selectCurrentFace();drawSettings();
}
