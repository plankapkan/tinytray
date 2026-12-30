// All tests use an isolated copy of the UI state. They never save HKCU settings.
#define CHECK(e) do{if(!(e)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#e);exit(31);}}while(0)
#include "ux.h"
static unsigned long long fingerprint(Surface *s){
 GdiFlush();
 unsigned long long sum=0;
 for(int i=0;i<s->w*s->h;i++)sum+=(unsigned long long)s->bits[i]*(i+1);
 return sum;
}
static void validate(void){
 Config base=preset(0);
 CHECK(valid(&base));
 Config orig=base;
 orig.version=0x54540005u;
 orig.opacity=76;orig.show[O_PEAK]=0;orig.show[O_EXTREMA]=0;
 CHECK(decodeConfig(&orig,V5_SIZE,TRUE));
 CHECK(!orig.show[O_PEAK]&&!orig.show[O_EXTREMA]&&orig.opacity==0&&orig.storedOpacity==76);
 CHECK(orig.titleWeight==900&&orig.valueWeight==400);
 Config old=base;old.version=0x54540006u;old.opacity=0;old.side=1;old.fontSize=19;
 old.show[O_PEAK]=0;lstrcpyW(old.face,L"Segoe UI Variable Text");
 Config migrated={0};memcpy(&migrated,&old,V6_SIZE);
 CHECK(decodeConfig(&migrated,V6_SIZE,TRUE));
 CHECK(!memcmp((char*)&migrated+4,(char*)&old+4,V6_SIZE-4));
 CHECK(migrated.game.fontSize==19&&migrated.game.opacity==76&&migrated.game.rows==1);
 CHECK(migrated.game.anchor==1&&migrated.game.enabled&&migrated.game.key==VK_F10);
 CHECK(migrated.game.modifiers==(MOD_CONTROL|MOD_SHIFT));
 CHECK(!decodeConfig(&old,V6_SIZE-1,TRUE));
 Config bad=base;bad.order[2]=0;CHECK(!valid(&bad));
 bad=base;bad.fontSize=99999;CHECK(!valid(&bad));
 bad=base;bad.titleFace[LF_FACESIZE-1]=L'a';CHECK(!valid(&bad));
 bad=base;bad.game.anchor=6;CHECK(!valid(&bad));
 bad=base;bad.game.key=VK_F12;CHECK(!valid(&bad));
 bad=base;bad.game.key='A';bad.game.modifiers=MOD_SHIFT;CHECK(!valid(&bad));
 bad=base;bad.game.offsetY=401;CHECK(!valid(&bad));
 bad=base;bad.game.opacity=-1;CHECK(!valid(&bad));
 Config dirty=base;
 lstrcpyW(dirty.application,L"unused-test-application.exe");
 lstrcpyW(dirty.face,L"Long test family");lstrcpyW(dirty.face,L"ABC");
 lstrcpyW(dirty.titleFace,L"Long second family");lstrcpyW(dirty.titleFace,L"DEF");
 Config clean=cleanProfile(&dirty);
 CHECK(!clean.application[0]&&dirty.application[0]&&!clean.application[6]);
 CHECK(!clean.face[6]&&!clean.titleFace[8]&&dirty.face[6]&&dirty.titleFace[8]);
 dirty.selection=GAME_PIN;lstrcpyW(dirty.application,L"a.exe");clean=cleanProfile(&dirty);
 CHECK(!lstrcmpW(clean.application,L"a.exe")&&!clean.application[7]);
 CHECK(valid(&clean));
 CHECK(decodeRyzen(0)==-1 && decodeRyzen(0xffffffffu)==-1);
 CHECK(decodeRyzen((42u*8u)<<21)==42);
 CHECK(decodeRyzen((91u*8u<<21)|0x80000)==42);
 CHECK(decodeRyzen((92u*8u<<21)|0x30000)==43);
 cfg=base;
 int widths[]={1366,1920,3440};
 for(int i=0;i<COUNT(widths);i++){
  int span=widths[i],start=span*38/100;
  cfg.side=1;cfg.limit=2200;cfg.dx=400;
  Slot safe=taskbarSlot(span,53,start,span-start,span-240);
  CHECK(safe.right<=span-246&&safe.left>=span-start&&safe.right>safe.left);
  cfg.side=0;cfg.dx=0;
  Slot fallback=taskbarSlot(span,53,0,700,span-240);
  CHECK(fallback.alignRight&&fallback.left>=700&&fallback.right<=span-246);
  safe=taskbarSlot(span,53,start,span-start,span-240);
  CHECK(!safe.alignRight&&safe.right<start&&safe.left==10);
 }
 cfg=base;
 Metrics m=example(FALSE);
 Surface test={0};
 int modes[]={0,25,76,100};
 for(int j=0;j<COUNT(modes);j++){
  cfg.opacity=modes[j];CHECK(render(&m,&test,1290,51));
  GdiFlush();int bg=(cfg.opacity*255+50)/100,actual=0,painted=0;
  for(int i=0;i<test.w*test.h;i++){
   DWORD v=test.bits[i];int alpha=v>>24;
   CHECK(alpha>=bg&&alpha<=255);
   CHECK((int)((v>>16)&255)<=alpha && (int)((v>>8)&255)<=alpha && (int)(v&255)<=alpha);
   if(alpha==bg)actual++;
   if(alpha==255&&(v&0xffffff)==0xc1c17c)painted++;
  }
  CHECK((int)(test.bits[0]>>24)==bg);CHECK(actual>5000);CHECK(painted>10);
  printf("alpha %d%%: %d clear/background, %d solid title pixels\n",modes[j],actual,painted);
 }
 cfg.textOpacity=10;cfg.opacity=100;
 CHECK(render(&m,&test,1290,51));
 for(int i=0;i<test.w*test.h;i++)CHECK(test.bits[i]>>24==255);
 cfg.opacity=0;CHECK(render(&m,&test,1290,51));
 for(int i=0;i<test.w*test.h;i++)CHECK(test.bits[i]>>24<=26);
 Surface scaled={0};CHECK(scaleSurface(&scaled,&test,413,17));
 for(int i=0;i<scaled.w*scaled.h;i++){
  DWORD v=scaled.bits[i],a=v>>24;
  CHECK(a<=26&&(v&255)<=a&&((v>>8)&255)<=a&&((v>>16)&255)<=a);
 }
 dropSurface(&scaled);
 puts("Independent 10% text, scaled premultiplied pixels and clear backgrounds OK");
 dropSurface(&test);
 cfg=base;
 ui.scale=110;showPage(PG_LOOK);ui.previewTarget=1;drawSettings();
 Hit bg=which(A_BG);CHECK(bg.slider==&cfg.opacity);
 slide(bg,bg.x);CHECK(cfg.opacity==100);
 slide(bg,bg.x+bg.w);CHECK(cfg.opacity==0);
 act(A_CLEAR);CHECK(cfg.opacity==76);
 act(A_CLEAR);CHECK(cfg.opacity==0);
 drawSettings();bmp(&ui.buffer,L"previews\\transparent.bmp");
 ui.page=PG_FONTS;drawSettings();
 CHECK(familyCount>5);int idx=ui.fontIndex;
 unsigned long long first=fingerprint(&ui.preview);
 settingsProc(NULL,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA),MAKELPARAM(400,320));
 CHECK(ui.fontIndex==idx+1 && !lstrcmpiW(cfg.face,cfg.titleFace));
 drawSettings();CHECK(fingerprint(&ui.preview)!=first);
 settingsProc(NULL,WM_MOUSEWHEEL,MAKEWPARAM(0,WHEEL_DELTA),MAKELPARAM(400,320));
 drawSettings();CHECK(ui.fontIndex==idx && fingerprint(&ui.preview)==first);
 act(A_SCOPE+1);selectFace(idx-1,TRUE);
 CHECK(!lstrcmpiW(cfg.face,base.face)&&lstrcmpiW(cfg.titleFace,base.titleFace));
 act(A_SCOPE+2);selectFace(idx+1,TRUE);
 CHECK(!lstrcmpiW(cfg.face,families[idx+1])&&!lstrcmpiW(cfg.titleFace,families[idx-1]));
 act(A_TITLEWT+2);act(A_VALUEWT+1);CHECK(cfg.titleWeight==700&&cfg.valueWeight==600);
 act(A_SCOPE);selectFace(idx,TRUE);act(A_TITLEWT+3);act(A_VALUEWT);
 CHECK(!lstrcmpiW(cfg.face,base.face)&&!lstrcmpiW(cfg.titleFace,base.titleFace));
 CHECK(cfg.titleWeight==900&&cfg.valueWeight==400);
 drawSettings();bmp(&ui.buffer,L"previews\\fonts.bmp");
 printf("Wheel, instant preview, separate labels/values: %d families\n",familyCount);
 for(int j=0;j<familyCount;j++){
  selectFace(j,TRUE);
  CHECK(render(&m,&test,1290,51));
  CHECK(test.w>0 && test.h>0 && valid(&cfg));
 }
 dropSurface(&test);
 cfg=migrated;showPage(PG_GAME);ui.demo=1;
 drawSettings();bmp(&ui.buffer,L"previews\\game.bmp");
 CHECK(which(A_ANCHOR+5).id&&which(A_GAME_BIND).id&&which(A_GAME_BG).slider==&cfg.game.opacity);
 CHECK(ui.preview.h>0&&ui.preview.w>600);
 CHECK((ui.preview.bits[0]>>24)==194);
 Hit alpha=which(A_GAME_BG);
 slide(alpha,alpha.x+alpha.w);CHECK(!cfg.game.opacity&&!cfg.opacity);
 drawSettings();CHECK(!(ui.preview.bits[0]>>24));
 slide(alpha,alpha.x);CHECK(cfg.game.opacity==100&&!cfg.opacity);
 act(A_GAME_BIND);CHECK(ui.recording);
 MSG esc={.message=WM_KEYDOWN,.wParam=VK_ESCAPE};
 CHECK(uiKey(&esc)&&!ui.recording&&cfg.game.key==VK_F10);
 act(A_GAME_BIND);acceptGameKey(0,'C');CHECK(ui.recording);
 acceptGameKey(MOD_ALT,VK_F8);CHECK(!ui.recording&&cfg.game.modifiers==MOD_ALT&&cfg.game.key==VK_F8);
 act(A_GAME_ROWS+1);act(A_ANCHOR+5);drawSettings();
 CHECK(cfg.game.rows==2&&cfg.game.anchor==5&&ui.preview.h>40);
 Config snapshot=cfg;act(A_PRESET+1);CHECK(!memcmp(&snapshot.game,&cfg.game,sizeof cfg.game));
 act(A_GAME_RESET);CHECK(cfg.game.enabled&&cfg.game.key==VK_F10&&cfg.game.modifiers==(MOD_CONTROL|MOD_SHIFT));
 act(A_GAME_ENABLE);CHECK(!cfg.game.enabled);
 cfg=base;cfg.game.offsetX=400;cfg.game.offsetY=400;
 RECT edge=gameArea((RECT){-460,-123,-100,56});
 CHECK(edge.right-edge.left>=96&&edge.bottom-edge.top>=32);
 for(int i=0;i<6;i++){
  cfg.game.anchor=i;POINT pt=gamePoint(edge,72,17);
  CHECK(pt.x>=edge.left&&pt.x+72<=edge.right&&pt.y>=edge.top&&pt.y+17<=edge.bottom);
 }
 puts("v6 migration, game preview, shortcut capture/cancel, six anchors, margins and independent game alpha OK");
 cfg=base;selectCurrentFace();ui.page=PG_PLOTS;
 drawSettings();bmp(&ui.buffer,L"previews\\controls.bmp");
 int anti=0;
 for(int y=0;y<40;y++)for(int x=0;x<40;x++){
  int amount=edgeCoverage(x,y,22);
  if(amount>0&&amount<64)anti++;
 }
 CHECK(anti>20);
 DWORD before=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
 for(int i=0;i<100;i++){
  ui.page=i%PG_COUNT;ui.scale=(int[]){100,110,125,150,175}[i%5];
  ui.demo=i%3;drawSettings();
  CHECK(ui.count>0 && ui.count<COUNT(ui.hits));
  for(int j=0;j<ui.count;j++){
   Hit a=ui.hits[j];CHECK(a.x>=0&&a.y>=0&&a.x+a.w<=UI_W&&a.y+a.h<=UI_H);
  }
  GdiFlush();
 }
 DWORD after=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
 CHECK(after<=before+4);
 printf("100 redraws at 5 DPI scales: GDI %lu -> %lu, antialias coverage %d\n",before,after,anti);
 cfg=base;
 QueryPerformanceFrequency(&ticks);
 LONGLONG t=ticks.QuadPart;
 Sample game={.second=100},prior={0};
 game.swap[0]=(Stream){1,0,t-t/138,138,t/138,t/138};
 game.base=(Stream){0,0,t-t/69,69,t/81,t/59};
 game.oob=(Stream){0,0,t-t/69,69,t/69,t/69};
 applySample(&game,&prior,0);
 CHECK(data.generated==138&&data.fps==69&&data.high==81&&data.low==59);
 game.oob.count=0;applySample(&game,&prior,0);CHECK(!data.generated&&data.fps==69);
 applySample(&prior,&prior,62);CHECK(data.fps==62&&!data.low&&!data.high&&!data.generated);
 applySample(&prior,&prior,0);CHECK(!data.fps&&!data.generated);
 Stream burst={1,0,t/2,31,t/60,t/60};
 CHECK(rate(burst)==31);
 game=(Sample){.pid=45,.second=1};prior=(Sample){.pid=45,.second=0};
 game.swap[0]=(Stream){1,t+t/4,t*2-t/60,45,t/60,t/60};
 prior.swap[0]=burst;applySample(&game,&prior,0);
 CHECK(data.fps==45&&data.low==1&&data.high==60);
 puts("Frame statistics, gaps, boundaries and conditional FG checks OK");
 cfg=base;
 for(int k=0;k<BLOCKS;k++)cfg.enabled[k]=k==BLOCK_RAM;
 refreshSensors();CHECK(sensorMask==S_RAM&&data.ramTotal>0&&!query&&!nvModule&&!sensor.lib);
 cfg.enabled[BLOCK_RAM]=0;cfg.enabled[BLOCK_FPS]=1;refreshSensors();
 CHECK(!sensorMask&&framesWanted()&&!query&&!dev);
 cfg.enabled[BLOCK_FPS]=0;CHECK(!framesWanted());
 cfg=preset(2);refreshSensors();CHECK(sensorMask==(S_CPU|S_GPU|S_RAM));
 CHECK(!coreCount&&!perf&&!thermal&&!sensor.lib&&data.gpuTemp==-1&&data.vram==-1);
 cfg=base;refreshSensors();CHECK(sensorMask==(S_CPU_ALL|S_GPU_ALL|S_RAM));
 puts("Selective polling RAM / FPS / minimal / full preset OK");
 validateUX();
 dropSurface(&ui.scaled);dropSurface(&ui.preview);dropSurface(&ui.buffer);freeFamilies();
 for(int i=0;i<U_FONTS;i++)DeleteObject(ui.fonts[i]);
}
