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
   CHECK(numberPixels(&image,n,digits[i],color,&cfg.tray.style[i%TI_COUNT]));
   int ink=0;
   for(int k=0;k<n*n;k++){
    DWORD v=image.bits[k],a=v>>24;
    CHECK((v&255)<=a&&((v>>8)&255)<=a&&((v>>16)&255)<=a);
    if(a>=128)ink++;
   }
   CHECK(ink>n/3);
   HICON icon=numberIcon(n,digits[i],color,&cfg.tray.style[i%TI_COUNT]);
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
 puts("v7 -> v8: all fields, F3, five saved history entries and input validation OK");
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
 int previousCPU=cpu->changed,previousGPU=gpu->changed;
 cfg.tray.font.percent=80;updateTrayIcons();
 CHECK(cpu->changed==previousCPU+1&&gpu->changed==previousGPU+1);
 c->mark=MARK_RIGHT;updateTrayIcons();c->marker=RGB(240,60,130);updateTrayIcons();
 CHECK(cpu->changed==previousCPU+3&&gpu->changed==previousGPU+1);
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
  CHECK(numberPixels(&cpuStamp,size,cpu.digits,cpu.color,&cfg.tray.style[TI_CPU_TEMP]));
  CHECK(numberPixels(&gpuStamp,size,gpu.digits,gpu.color,&cfg.tray.style[TI_GPU_TEMP]));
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
 int size=bound(GetSystemMetrics(SM_CXSMICON),12,NUMBER_MAX);
 HANDLE p=GetCurrentProcess();DWORD gdi=GetGuiResources(p,GR_GDIOBJECTS),user=GetGuiResources(p,GR_USEROBJECTS);
 LARGE_INTEGER freq,t0,t1;QueryPerformanceFrequency(&freq);QueryPerformanceCounter(&t0);
 for(int j=0;j<1000;j++){
  WCHAR value[8];wsprintfW(value,L"%d",24+j%75);
  HICON icon=numberIcon(size,value,RGB(135,220,200),&cfg.tray.style[j%2]);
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
 uxSelect(A_MARK+MARK_LEFT);
 CHECK(c->mark==MARK_LEFT&&fingerprint(&ui.numbers[0])!=first&&fingerprint(&ui.numbers[1])==second);
 uxControl(A_MARK_COLOR);
 Hit warm=uxControl(A_WARM);slide(warm,warm.x+warm.w);CHECK(c->warm==c->hot-1&&valid(&cfg));
 Hit hot=uxControl(A_HOT);slide(hot,hot.x);CHECK(c->hot>c->warm&&valid(&cfg));
 uxSelect(A_TINT+TINT_FIXED);uxSelect(A_SWATCH+3);CHECK(c->fixed==quickInks[3]);
 uxSelect(A_ICON_PICK+TI_GPU);uxSelect(A_TINT+TINT_USAGE);uxSelect(A_MARK+MARK_RIGHT);
 uxSelect(A_ICON_TOGGLE+TI_GPU);CHECK(cfg.tray.selected==(TI_TEMPS|TI_BIT(TI_GPU)));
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
 CHECK(c->mark==MARK_LEFT&&cfg.tray.style[TI_GPU].mode==TINT_USAGE&&cfg.tray.font.percent==70);
 U64 lower=regionFingerprint(215,650);
 data.cpuTemp+=10;drawSettingsPart(TRUE);CHECK(regionFingerprint(215,650)==lower);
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
  CHECK(numberPixels(&stamp,16,L"88",RGB(220,200,140),NULL)&&fingerprint(&stamp));
  CHECK(numberPixels(&stamp,18,L"5.2",RGB(220,200,140),g)&&fingerprint(&stamp));
  dropSurface(&stamp);
 }
 printf("Icon editor: one font (%d families tested), markers, slider limits, draft/undo, independent modes, F3 OK\n",familyCount);
}
static void testIcons(void){
 Config config=cfg,prior=ui.before;Metrics metrics=data;
 int scale=ui.scale,width=ui.width;
 cfg=preset(0);testIconImages();testMarkerVisibility();testNumberCost();testIconMigrations();testNotificationState();testIconSelection();testIconUI();
 cfg=config;data=metrics;ui.before=prior;ui.width=width;ui.scale=scale;
 ui.iconFonts=FALSE;ui.iconIndex=0;showPage(PG_PLACE);selectCurrentFace();drawSettings();
}
