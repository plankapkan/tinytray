// Deterministic clocks and synthetic readings. Registry and history are
// redirected to the in-memory fixture throughout these tests.
static void testAlertProfile(void){
 Config old=preset(0);old.version=0x5454000bu;
 old.game.modifiers=0;old.game.key=VK_F3;old.tray.enabled=1;
 old.plots[0].enabled=old.plots[1].enabled=1;old.plots[1].width=123;
 old.opacity=0;old.period=4;old.quality=QUALITY_FINE;
 Config c=old;memset(&c.alerts,0xff,sizeof c.alerts);
 CHECK(decodeConfig(&c,V11_SIZE,TRUE)&&valid(&c));
 CHECK(!memcmp((BYTE*)&old+4,(BYTE*)&c+4,V11_SIZE-4));
 AlertOptions defaults=alertDefaults();
 CHECK(!memcmp(&c.alerts,&defaults,sizeof defaults));
 CHECK(!c.alerts.enabled&&!c.alerts.requireAll&&!c.alerts.onlyBlocks);
 CHECK(c.alerts.limitMask==(TI_BIT(TI_GPU)|TI_BIT(TI_CPU)|TI_TEMPS));
 CHECK(c.alerts.showDelay==0&&c.alerts.hideDelay==3);
 Config bad=c;bad.alerts.showDelay=-1;CHECK(!valid(&bad));
 bad=c;bad.alerts.hideDelay=MAX_ALERT_DELAY+1;CHECK(!valid(&bad));
 bad=c;bad.alerts.limitMask|=TI_BIT(TI_GENERATED);CHECK(!valid(&bad));
 bad=c;bad.alerts.limit[TI_FPS]=0;CHECK(!valid(&bad));
 bad=c;bad.alerts.limit[TI_GPU]=101;CHECK(!valid(&bad));
 bad=c;bad.alerts.margin[TI_GPU_TEMP]=21;CHECK(!valid(&bad));
 bad=c;bad.alerts.place=3;CHECK(!valid(&bad));
 bad=c;bad.alerts.onlyBlocks=2;CHECK(!valid(&bad));
 bad=c;bad.alerts.requireAll=2;CHECK(!valid(&bad));
 bad=old;CHECK(!decodeConfig(&bad,V11_SIZE-1,FALSE));
 TestValue prior=testHistory,profile=testProfile;
 StyleHistory before=ui.history;BOOL loaded=ui.historyLoaded,failed=ui.historyError;
 int count=HISTORY_COUNT;
 for(int v=11;v<=12;v++){
  DWORD size=v==11?V11_SIZE:V12_SIZE,stride=sizeof(FILETIME)+size;
  old.version=0x54540000u+v;
  testHistory.n=sizeof count+count*stride;
  CopyMemory(testHistory.bytes,&count,sizeof count);
  for(int i=0;i<count;i++){
   FILETIME t={125+(DWORD)i,72};
   BYTE *entry=testHistory.bytes+sizeof count+i*stride;old.plots[1].width=73+i;
   CopyMemory(entry,&t,sizeof t);CopyMemory(entry+sizeof t,&old,V11_SIZE);
   if(v==12){
    // Use fixed byte offsets, independent of the application's decoder.
    DWORD fields[67]={1,1,2,6,20,3,2,3,1,1,1,383,15,15};
    CopyMemory(fields+14,defaults.limit,sizeof defaults.limit);
    CopyMemory(fields+24,defaults.margin,sizeof defaults.margin);
    fields[14+TI_GPU]=96-i;fields[24+TI_GPU_TEMP]=i;
    CopyMemory(entry+sizeof t+V11_SIZE,fields,sizeof fields);
   }
  }
  ui.historyLoaded=FALSE;
  CHECK(readHistory()&&ui.history.count==count);
  for(int i=0;i<count;i++){
   RestorePoint *pt=&ui.history.items[i];
   CHECK(pt->time.dwLowDateTime==125+i&&pt->config.plots[1].width==73+i);
   AlertOptions expected=defaults;
   if(v==12){
    expected.place=2;expected.enabled=expected.requireAll=expected.onlyBlocks=1;
    expected.limit[TI_GPU]=96-i;expected.margin[TI_GPU_TEMP]=i;
   }
   CHECK(!memcmp(&pt->config.alerts,&expected,sizeof expected));
   testProfile.n=size;CopyMemory(testProfile.bytes,testHistory.bytes+sizeof count+i*stride+sizeof(FILETIME),size);
   loadConfig();CHECK(!memcmp(&pt->config,&cfg,sizeof cfg));
   CHECK(!memcmp((BYTE*)&cfg+4,testProfile.bytes+4,V11_SIZE-4));
   CHECK(readProfileBytes(&c,testProfile.bytes,size,FALSE)&&!memcmp(&c,&cfg,sizeof c));
   CHECK(!readProfileBytes(&c,testProfile.bytes,size-1,FALSE));
  }
 }
 testProfile.bytes[V11_SIZE+14*4+TI_GPU*4]=255;
 CHECK(!readProfileBytes(&c,testProfile.bytes,V12_SIZE,TRUE));
 CHECK(!readProfileBytes(&c,testProfile.bytes,V12_SIZE+1,TRUE));
 CHECK(!readProfileBytes(&c,testProfile.bytes,sizeof c,TRUE));
 testHistory=prior;testProfile=profile;ui.history=before;ui.historyLoaded=loaded;ui.historyError=failed;
 printf("v11/v12 -> v14: F3, icons, plots, limits, five history slots, import and validation OK (%zu bytes)\n",sizeof(Config));
}
static void testAlertRules(void){
 cfg=preset(0);data=example(FALSE);resetLimits();
 cfg.tray.panel=0;cfg.game.enabled=0;
 CHECK(!wantedSensors(&cfg)&&!framesWanted());
 AlertOptions *a=&cfg.alerts;
 a->enabled=1;CHECK(wantedSensors(&cfg)==(S_CPU|S_GPU|S_TEMP|S_GPU_TEMP)&&!framesWanted());
 unsigned gpu=TI_BIT(TI_GPU),cpuT=TI_BIT(TI_CPU_TEMP),gpuT=TI_BIT(TI_GPU_TEMP);
 a->limitMask=gpu;a->onlyBlocks=1;
 CHECK(wantedSensors(&cfg)==S_GPU);
 data.gpu=94;sampleLimits(TRUE,FALSE,500);CHECK(!activeAlertBits());
 data.gpu=95;sampleLimits(TRUE,FALSE,1000);CHECK(activeAlertBits()==gpu);
 CHECK(wantedSensors(&cfg)==S_GPU_ALL&&!framesWanted());
 data.gpu=100;
 for(U64 t=2000;t<=3600000;t+=1000){
  sampleLimits(TRUE,FALSE,t);CHECK(activeAlertBits()==gpu&&!thresholds.due[TI_GPU]);
  clearFrameLimit();CHECK(activeAlertBits()==gpu);
 }
 // Short excursions between 87-90 and 100% must not flicker.
 U64 base=0xffffff00ull;
 for(int j=0;j<90;j++){
  data.gpu=(int[]){100,87,100,90,90,100,91,99,93}[j%9];
  sampleLimits(TRUE,FALSE,base+j*1000);CHECK(activeAlertBits()==gpu);
 }
 data.gpu=92;base+=90000;sampleLimits(TRUE,FALSE,base);
 CHECK(thresholds.due[TI_GPU]==base+3000&&activeAlertBits()==gpu);
 a->place=ALERT_TOP;a->onlyBlocks=FALSE;CHECK(!syncLimitRules());
 sampleLimits(TRUE,FALSE,base+2999);CHECK(activeAlertBits()==gpu);
 data.gpu=100;sampleLimits(TRUE,FALSE,base+3000);CHECK(activeAlertBits()==gpu&&!thresholds.due[TI_GPU]);
 data.gpu=90;sampleLimits(TRUE,FALSE,base+4000);
 sampleLimits(TRUE,FALSE,base+6999);CHECK(activeAlertBits()==gpu);
 sampleLimits(TRUE,FALSE,base+7000);CHECK(!activeAlertBits()&&wantedSensors(&cfg)==S_GPU);
 a->showDelay=2;a->hideDelay=1;a->onlyBlocks=TRUE;resetLimits();
 data.gpu=95;sampleLimits(TRUE,FALSE,0);CHECK(!activeAlertBits());
 data.gpu=94;sampleLimits(TRUE,FALSE,1999);CHECK(!activeAlertBits()&&!thresholds.due[TI_GPU]);
 data.gpu=97;sampleLimits(TRUE,FALSE,2000);sampleLimits(TRUE,FALSE,3999);CHECK(!activeAlertBits());
 sampleLimits(TRUE,FALSE,4000);CHECK(activeAlertBits()==gpu);
 a->showDelay=5;a->limit[TI_RAM]=82;sampleLimits(TRUE,FALSE,4500);
 CHECK(activeAlertBits()==gpu&&!thresholds.due[TI_GPU]);
 data.gpu=90;sampleLimits(TRUE,FALSE,5000);CHECK(activeAlertBits()==gpu);
 data.gpu=97;sampleLimits(TRUE,FALSE,9000);CHECK(activeAlertBits()==gpu);
 data.gpu=90;sampleLimits(TRUE,FALSE,10000);sampleLimits(TRUE,FALSE,11000);CHECK(!activeAlertBits());
 a->limitMask=TI_TEMPS;a->showDelay=0;a->hideDelay=0;resetLimits();
 CHECK(wantedSensors(&cfg)==(S_TEMP|S_GPU_TEMP));
 data.cpuTemp=85;data.gpuTemp=79;sampleLimits(TRUE,FALSE,1000);
 CHECK(activeAlertBits()==cpuT&&wantedSensors(&cfg)==(S_CPU_ALL|S_GPU_TEMP));
 data.cpuTemp=84;data.gpuTemp=80;sampleLimits(TRUE,FALSE,2000);
 CHECK(activeAlertBits()==TI_TEMPS&&wantedSensors(&cfg)==(S_CPU_ALL|S_GPU_ALL));
 data.cpuTemp=83;sampleLimits(TRUE,FALSE,3000);CHECK(activeAlertBits()==gpuT);
 data.gpuTemp=-1;sampleLimits(TRUE,FALSE,4000);CHECK(!activeAlertBits());
 a->showDelay=1;a->hideDelay=2;
 data.cpuTemp=85;sampleLimits(TRUE,FALSE,5000);
 data.gpuTemp=80;sampleLimits(TRUE,FALSE,6000);CHECK(activeAlertBits()==cpuT);
 data.cpuTemp=80;sampleLimits(TRUE,FALSE,7000);CHECK(activeAlertBits()==TI_TEMPS);
 sampleLimits(TRUE,FALSE,9000);CHECK(activeAlertBits()==gpuT);
 a->requireAll=TRUE;
 data.cpuTemp=85;data.gpuTemp=76;sampleLimits(TRUE,FALSE,10000);CHECK(!activeAlertBits());
 data.cpuTemp=84;data.gpuTemp=80;sampleLimits(TRUE,FALSE,11000);CHECK(!activeAlertBits());
 data.cpuTemp=86;sampleLimits(TRUE,FALSE,12000);CHECK(!activeAlertBits());
 data.gpuTemp=79;sampleLimits(TRUE,FALSE,13000);CHECK(!activeAlertBits());
 data.gpuTemp=80;sampleLimits(TRUE,FALSE,14000);sampleLimits(TRUE,FALSE,15000);CHECK(activeAlertBits()==TI_TEMPS);
 data.cpuTemp=84;data.gpuTemp=79;sampleLimits(TRUE,FALSE,16000);CHECK(activeAlertBits()==TI_TEMPS);
 data.gpuTemp=78;sampleLimits(TRUE,FALSE,17000);sampleLimits(TRUE,FALSE,18999);CHECK(activeAlertBits()==TI_TEMPS);
 sampleLimits(TRUE,FALSE,19000);CHECK(!activeAlertBits());
 a->requireAll=0;a->limitMask=TI_BIT(TI_FPS);resetLimits();
 CHECK(framesWanted()&&!wantedSensors(&cfg));
 CHECK(limitReached(TI_FPS,30)&&!limitReached(TI_FPS,31)&&!limitReached(TI_FPS,0));
 thresholds.active=a->limitMask;CHECK(limitReached(TI_FPS,32)&&!limitReached(TI_FPS,33));
 clearFrameLimit();CHECK(!activeAlertBits());cfg.quality=QUALITY_OFF;CHECK(!framesWanted());
 for(int j=0;j<COUNT(alertOrder);j++){
  int i=alertOrder[j],value=a->limit[i],sign=i==TI_FPS?1:-1;
  CHECK(!limitReached(i,-1)&&limitReached(i,value)&&!limitReached(i,value+sign));
  thresholds.active=TI_BIT(i);CHECK(limitReached(i,value+sign)&&!limitReached(i,releaseValue(i)));
  a->margin[i]=0;CHECK(limitReached(i,value)&&!limitReached(i,value+sign));
  thresholds.active=0;
 }
 cfg=preset(0);resetLimits();
 puts("Thresholds: one hour of sustained load, short dips, independent delays, any/all, cancellation, margin and sensor gating OK");
}
static void testAlertRendering(void){
 cfg=preset(0);cfg.opacity=100;cfg.game.opacity=100;cfg.lines=1;
 Surface row={0},plain={0};
 Slot left={10,2000,51,FALSE},right={2000,3150,51,TRUE};
 RECT screen={0,0,3440,1440};
 Metrics demo=alertExample(TI_BIT(TI_CPU)|TI_BIT(TI_GPU_TEMP));
 cfg.plots[PLOT_RAM].enabled=cfg.plots[PLOT_GPU].enabled=1;
 CHECK(render(&demo,&row,3440,51));bmp(&row,L"previews\\alerts-strip.bmp");
 cfg.alerts.onlyBlocks=1;
 unsigned cpu=TI_BIT(TI_CPU),gpu=TI_BIT(TI_GPU_TEMP);
 for(int idx=0;idx<3;idx++){
  cfg.alerts.place=idx;Config before=cfg;
  for(int n=1;n<=3;n++){
   unsigned causes=(n&1?cpu:0)|(n&2?gpu:0);
   Slot area=idx==ALERT_RIGHT?right:left;
   CHECK(prepareAlert(&demo,causes,&row,screen,area)&&!memcmp(&cfg,&before,sizeof cfg));
   cfg.enabled[BLOCK_FPS]=cfg.enabled[BLOCK_RAM]=0;
   cfg.enabled[BLOCK_CPU]=!!(n&1);cfg.enabled[BLOCK_GPU]=!!(n&2);
   if(idx==ALERT_TOP)CHECK(prepareGame(&demo,&plain,3440,1440));
   else CHECK(prepare(&demo,&plain,area));
   CHECK(plain.w==row.w&&plain.h==row.h&&fingerprint(&plain)==fingerprint(&row));
   cfg=before;
   POINT p=alertPoint(screen,area,row.w,row.h);
   if(idx==0)CHECK(p.x==10&&p.y==1440-53+(53-row.h)/2);
   if(idx==1)CHECK(p.x+row.w==3150&&p.y==1440-53+(53-row.h)/2);
   if(idx==2)CHECK(p.x==(3440-row.w)/2&&!p.y);
   POINT q=alertPoint((RECT){-3440,-1440,0,0},area,row.w,row.h);
   CHECK(q.x==p.x-3440&&q.y==p.y-1440);
  }
 }
 cfg.alerts.place=ALERT_LEFT;cfg.enabled[BLOCK_CPU]=0;
 Config original=cfg;
 CHECK(prepareAlert(&demo,cpu,&row,screen,left)&&!memcmp(&cfg,&original,sizeof cfg));
 CHECK(row.w<140&&row.w>20);
 cfg=original;cfg.enabled[BLOCK_CPU]=1;
 CHECK(prepareAlert(&demo,cpu|gpu,&row,screen,left));
 bmp(&row,L"previews\\alerts-blocks.bmp");
 dropSurface(&row);dropSurface(&plain);
 puts("Full/triggered blocks without recoloring, hidden values, all anchors and negative origins OK");
}
static void testAlertUI(void){
 int page=ui.page,scale=ui.scale,width=ui.width,index=ui.alertIndex;
 Config previous=ui.before;int writes=registryWrites;
 cfg=preset(0);cfg.opacity=0;cfg.plots[0].enabled=cfg.plots[1].enabled=1;
 cfg.show[O_PEAK]=cfg.show[O_EXTREMA]=0;data=example(FALSE);ui.before=cfg;
 ui.alertIndex=TI_CPU;ui.scale=100;ui.width=UI_MIN_W;
 showPage(PG_METERS);drawSettings();
 uxSelect(A_SECTION+PG_ALERTS);CHECK(ui.page==PG_ALERTS&&!changedSettings());
 const unsigned triggers=cfg.alerts.limitMask;
 uxSelect(A_AL_PICK+TI_GPU_TEMP);
 CHECK(ui.alertIndex==TI_GPU_TEMP&&!changedSettings());
 uxSelect(A_AL_FIXED+TI_GPU_TEMP);CHECK(!(cfg.alerts.limitMask&TI_BIT(TI_GPU_TEMP)));
 CHECK(selectedExample()!=TI_GPU_TEMP&&(cfg.alerts.limitMask&TI_BIT(selectedExample())));
 uxSelect(A_AL_FIXED+TI_GPU_TEMP);CHECK(cfg.alerts.limitMask==triggers);
 uxSelect(A_AL_ENABLE);CHECK(cfg.alerts.enabled);
 uxSelect(A_AL_PICK+TI_CPU_TEMP);
 uxSelect(A_AL_COMBINE+1);CHECK(cfg.alerts.requireAll);
 uxSelect(A_AL_COMBINE);CHECK(!cfg.alerts.requireAll);
 changeSlider(uxControl(A_AL_LIMIT),1);drawSettings();
 CHECK(cfg.alerts.margin[TI_CPU_TEMP]==1&&valid(&cfg));
 uxSelect(A_AL_RESET);
 CHECK(releaseValue(TI_CPU_TEMP)==83&&valid(&cfg));
 changeSlider(uxControl(A_AL_SHOW_DELAY),2);changeSlider(uxControl(A_AL_HIDE_DELAY),5);
 uxSelect(A_AL_ONLY+1);CHECK(cfg.alerts.onlyBlocks);
 CHECK(cfg.alerts.showDelay==2&&cfg.alerts.hideDelay==5&&valid(&cfg));
 CHECK(!memcmp(&cfg.game,&ui.before.game,sizeof cfg.game)&&cfg.side==ui.before.side&&valid(&cfg));
 data.gpu=86;data.cpuTemp=68;data.peak=82;data.fps=144;data.cpu=38;
 data.ramPct=58;data.gpuTemp=69;cpuSampleValid=peakSampleValid=TRUE;resetLimits();
 drawSettings();bmp(&ui.buffer,L"previews\\alerts-limit.bmp");
 int controls=ui.count;U64 sample=fingerprint(&ui.preview),window=fingerprint(&ui.buffer);
 data.gpu=91;drawSettingsPart(TRUE);
 CHECK(controls==ui.count&&fingerprint(&ui.preview)==sample&&fingerprint(&ui.buffer)!=window);
 U64 partial=fingerprint(&ui.buffer);drawSettings();CHECK(fingerprint(&ui.buffer)==partial);
 uxSelect(A_AL_PLACE+ALERT_TOP);uxSelect(A_AL_COMBINE+1);uxSelect(A_AL_PICK+TI_GPU);
 ui.scale=110;ui.width=windowWidth(3440,110);drawSettings();
 bmp(&ui.buffer,L"previews\\alerts-limit-wide.bmp");
 for(int k=0;k<COUNT(alertOrder);k++){
  ui.scale=(int[]){60,75,90,100,110,125,150,200}[k];ui.width=k%2?UI_MIN_W:windowWidth(3440,ui.scale);
  uxSelect(A_AL_PICK+alertOrder[k]);
  for(int f=0;f<ui.count;f++){
   Hit hit=uxControl(ui.hits[f].id);
   CHECK(hit.x>=0&&hit.x+hit.w<=UI_W&&hit.y>=0&&hit.y+hit.h<=UI_H);
  }
  changeSlider(uxControl(A_AL_SHOW_DELAY),k?MAX_ALERT_DELAY:0);
  changeSlider(uxControl(A_AL_HIDE_DELAY),k?0:MAX_ALERT_DELAY);drawSettings();CHECK(valid(&cfg));
 }
 ui.scale=scale;ui.width=width;
 Config custom=cfg;
 uxSelect(A_TAB+PG_PROFILES);uxSelect(A_PRESET+1);
 CHECK(!memcmp(&custom.alerts,&cfg.alerts,sizeof cfg.alerts));
 uxSelect(A_UNDO);CHECK(!memcmp(&custom,&cfg,sizeof cfg)&&registryWrites==writes);
 TestValue saved=testProfile;CHECK(saveConfig());cfg=preset(0);loadConfig();
 CHECK(!memcmp(&custom,&cfg,sizeof cfg));testProfile=saved;
 ui.page=page;ui.alertIndex=index;ui.before=previous;ui.alertCache=ui.sampleValid=FALSE;
 puts("Threshold UI: controls at eight DPI scales, live values, delays, placement, undo and persistence OK");
}
static void testAlerts(void){
 Metrics prior=data;Config c=cfg;BOOL cpu=cpuSampleValid,peak=peakSampleValid;
 testAlertProfile();testAlertRules();testAlertRendering();testAlertUI();
 cfg=c;data=prior;cpuSampleValid=cpu;peakSampleValid=peak;resetLimits();
}
