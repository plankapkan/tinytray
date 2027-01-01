// Deterministic clocks and synthetic readings. The test binary never arms
// the user's instance or modifies its profile.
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
 CHECK(!c.alerts.highlight&&!c.alerts.popup&&!c.alerts.sustain&&!c.alerts.requireAll&&!c.alerts.onlyBlocks);
 CHECK(c.alerts.triggerMask==(TI_BIT(TI_GPU)|TI_BIT(TI_CPU)|TI_TEMPS)&&c.alerts.limitMask==c.alerts.triggerMask);
 Config bad=c;bad.alerts.steps[TI_GPU][1]=bad.alerts.steps[TI_GPU][2];CHECK(!valid(&bad));
 bad=c;bad.alerts.steps[TI_CPU_TEMP][0]=0;CHECK(!valid(&bad));
 bad=c;bad.alerts.window=0;CHECK(!valid(&bad));
 bad=c;bad.alerts.duration=-1;CHECK(!valid(&bad));
 bad=c;bad.alerts.ink[1]=0x12345678;CHECK(!valid(&bad));
 bad=c;bad.alerts.triggerMask|=TI_BIT(TI_CLOCK);CHECK(!valid(&bad));
 bad=c;bad.alerts.limitMask|=TI_BIT(TI_GENERATED);CHECK(!valid(&bad));
 bad=c;bad.alerts.limit[TI_FPS]=0;CHECK(!valid(&bad));
 bad=c;bad.alerts.limit[TI_GPU]=101;CHECK(!valid(&bad));
 bad=c;bad.alerts.margin[TI_GPU_TEMP]=21;CHECK(!valid(&bad));
 bad=c;bad.alerts.place=3;CHECK(!valid(&bad));
 bad=c;bad.alerts.onlyBlocks=2;CHECK(!valid(&bad));
 bad=c;bad.alerts.requireAll=2;CHECK(!valid(&bad));
 bad=old;CHECK(!decodeConfig(&bad,V11_SIZE-1,FALSE));
 TestValue prior=testHistory;
 StyleHistory before=ui.history;BOOL loaded=ui.historyLoaded,failed=ui.historyError;
 int count=HISTORY_COUNT;
 DWORD stride=sizeof(FILETIME)+V11_SIZE;
 testHistory.n=sizeof count+count*stride;
 CopyMemory(testHistory.bytes,&count,sizeof count);
 for(int i=0;i<count;i++){
  FILETIME t={125+(DWORD)i,72};
  BYTE *entry=testHistory.bytes+sizeof count+i*stride;old.plots[1].width=73+i;
  CopyMemory(entry,&t,sizeof t);CopyMemory(entry+sizeof t,&old,V11_SIZE);
 }
 ui.historyLoaded=FALSE;
 CHECK(readHistory()&&ui.history.count==count);
 for(int i=0;i<count;i++){
  RestorePoint *pt=&ui.history.items[i];
  CHECK(pt->time.dwLowDateTime==125+i&&pt->config.plots[1].width==73+i);
  CHECK(!memcmp(&pt->config.alerts,&defaults,sizeof defaults));
 }
 testHistory=prior;ui.history=before;ui.historyLoaded=loaded;ui.historyError=failed;
 printf("v11 -> v12: F3, icons, plots, five prior profiles, default-off alerts and validation OK (%zu bytes)\n",sizeof(Config));
}
static void testSpikeMath(void){
 AlertOptions a=alertDefaults();
 for(int j=0;j<COUNT(alertOrder);j++){
  int i=alertOrder[j];
  for(int k=0;k<3;k++){
   int step=a.steps[i][k],v=i==TI_FPS?100-step:10+step;
   int ref=i==TI_FPS?100:10;
   CHECK(spikeLevel(&a,i,v,3*ref,3)==k+1);
   CHECK(spikeLevel(&a,i,v+(i==TI_FPS?1:-1),3*ref,3)==k);
  }
  CHECK(spikeLevel(&a,i,-1,50,1)==0&&spikeLevel(&a,i,80,0,0)==0);
 }
 CHECK(spikeLevel(&a,TI_FPS,0,144,1)==0);
 CHECK(spikeLevel(&a,TI_FPS,72,288,2)==3);
 CHECK(spikeLevel(&a,TI_FPS,73,288,2)==2);
 CHECK(spikeLevel(&a,TI_FPS,120,99,1)==0);
 CHECK(spikeLevel(&a,TI_CPU_TEMP,47,105,2)==0);
 SpikeTrack t={0};
 CHECK(!pushSpike(&t,&a,TI_CPU,10,0,1000)&&!t.held);
 CHECK(pushSpike(&t,&a,TI_CPU,65,1000,1000)==3&&t.held==3);
 CHECK(!pushSpike(&t,&a,TI_CPU,65,2000,1000)&&t.held==3);
 CHECK(!pushSpike(&t,&a,TI_CPU,10,3000,1000)&&!t.held);
 CHECK(!pushSpike(&t,&a,TI_CPU,-1,4000,1000)&&!t.count);
 CHECK(!pushSpike(&t,&a,TI_CPU,99,5000,1000));
 CHECK(!pushSpike(&t,&a,TI_CPU,0,6000,1000));
 CHECK(!pushSpike(&t,&a,TI_CPU,80,30000,1000)&&t.count==1);
 for(int i=1;i<=200;i++)CHECK(!pushSpike(&t,&a,TI_CPU,80,30000+500*i,500));
 CHECK(t.count==SPIKE_SAMPLES&&!t.held);
 t=(SpikeTrack){0};CHECK(!pushSpike(&t,&a,TI_GPU,0,0xffffff00ull,5000));
 CHECK(pushSpike(&t,&a,TI_GPU,35,0xffffff00ull+5000,5000)==2);
 t=(SpikeTrack){0};
 CHECK(!pushSpike(&t,&a,TI_FPS,144,1000,1000));
 CHECK(pushSpike(&t,&a,TI_FPS,72,2000,1000)==3);
 CHECK(!pushSpike(&t,&a,TI_FPS,0,3000,1000)&&!t.count&&!t.held);
 CHECK(!pushSpike(&t,&a,TI_FPS,20,4000,1000)&&!t.held);
 puts("Eight metrics, 24 threshold boundaries, relative FPS, zero, warm-up, recovery, wrap and gaps OK");
}
static void testAlertRules(void){
 cfg=preset(0);data=example(FALSE);resetSpikes();
 cfg.tray.panel=0;cfg.game.enabled=0;
 CHECK(!wantedSensors(&cfg)&&!framesWanted());
 AlertOptions *a=&cfg.alerts;
 a->highlight=1;CHECK(!wantedSensors(&cfg)&&!framesWanted());
 a->popup=1;CHECK(wantedSensors(&cfg)==(S_CPU|S_GPU|S_TEMP|S_GPU_TEMP)&&!framesWanted());
 a->triggerMask=TI_BIT(TI_GPU);a->onlyBlocks=1;
 CHECK(wantedSensors(&cfg)==S_GPU);
 data.gpu=15;sampleSpikes(TRUE,FALSE,1000);
 CHECK(!activeAlertBits()&&!data.level[TI_GPU]);
 data.gpu=35;sampleSpikes(TRUE,FALSE,2000);
 CHECK(!activeAlertBits()&&data.level[TI_GPU]==1);
 data.gpu=85;sampleSpikes(TRUE,FALSE,3000);
 CHECK(activeAlertBits()==TI_BIT(TI_GPU)&&alertUntil==9000&&data.level[TI_GPU]==3);
 CHECK(wantedSensors(&cfg)==S_GPU_ALL&&!framesWanted());
 CHECK(expireSpikes(6000)&&!data.level[TI_GPU]&&activeAlertBits());
 requestAlert(TI_BIT(TI_GPU),8500);CHECK(alertUntil==9000);
 CHECK(expireSpikes(9000)&&!activeAlertBits()&&wantedSensors(&cfg)==S_GPU);
 requestAlert(TI_BIT(TI_GPU),28999);CHECK(!activeAlertBits());
 requestAlert(TI_BIT(TI_GPU),29000);CHECK(activeAlertBits());
 a->highlight=0;a->popup=0;a->sustain=1;
 a->limitMask=TI_BIT(TI_CPU_TEMP)|TI_BIT(TI_GPU_TEMP);resetSpikes();
 CHECK(wantedSensors(&cfg)==(S_TEMP|S_GPU_TEMP));
 data.cpuTemp=85;data.gpuTemp=79;sampleSpikes(TRUE,FALSE,1000);
 CHECK(activeAlertBits()==TI_BIT(TI_CPU_TEMP)&&!alertUntil&&!data.level[TI_CPU_TEMP]);
 CHECK(wantedSensors(&cfg)==(S_CPU_ALL|S_GPU_TEMP));
 data.cpuTemp=84;data.gpuTemp=80;sampleSpikes(TRUE,FALSE,2000);
 CHECK(activeAlertBits()==TI_TEMPS&&wantedSensors(&cfg)==(S_CPU_ALL|S_GPU_ALL));
 expireSpikes(9999999);CHECK(activeAlertBits()==TI_TEMPS);
 data.cpuTemp=83;sampleSpikes(TRUE,FALSE,3000);
 CHECK(activeAlertBits()==TI_BIT(TI_GPU_TEMP));
 data.gpuTemp=-1;sampleSpikes(TRUE,FALSE,4000);CHECK(!activeAlertBits());
 a->requireAll=TRUE;
 data.cpuTemp=85;data.gpuTemp=76;sampleSpikes(TRUE,FALSE,5000);CHECK(!activeAlertBits());
 data.cpuTemp=84;data.gpuTemp=80;sampleSpikes(TRUE,FALSE,6000);CHECK(!activeAlertBits());
 data.cpuTemp=86;sampleSpikes(TRUE,FALSE,7000);CHECK(activeAlertBits()==TI_TEMPS);
 data.cpuTemp=84;data.gpuTemp=79;sampleSpikes(TRUE,FALSE,8000);CHECK(activeAlertBits()==TI_TEMPS);
 data.gpuTemp=78;sampleSpikes(TRUE,FALSE,9000);CHECK(!activeAlertBits());
 a->requireAll=0;a->popup=1;data.cpuTemp=87;sampleSpikes(TRUE,FALSE,10000);
 requestAlert(TI_BIT(TI_GPU),10000);CHECK(activeAlertBits()==(TI_BIT(TI_CPU_TEMP)|TI_BIT(TI_GPU)));
 CHECK(expireSpikes(16000)&&activeAlertBits()==TI_BIT(TI_CPU_TEMP));
 a->limitMask=TI_BIT(TI_FPS);a->popup=0;resetSpikes();
 CHECK(framesWanted()&&!wantedSensors(&cfg));
 setLimitState(TI_FPS,30);combineLimits();CHECK(activeAlertBits());
 setLimitState(TI_FPS,32);combineLimits();CHECK(activeAlertBits());
 setLimitState(TI_FPS,33);combineLimits();CHECK(!activeAlertBits());
 setLimitState(TI_FPS,0);combineLimits();CHECK(!activeAlertBits());
 cfg.quality=QUALITY_OFF;CHECK(!framesWanted());
 cfg=preset(0);resetSpikes();
 puts("Timed/continuous overlap, independent release, cooldown, any/all, hysteresis, FPS and sensor gating OK");
}
static void testAlertRendering(void){
 cfg=preset(0);cfg.opacity=100;cfg.game.opacity=100;cfg.lines=1;
 Surface row={0},plain={0};
 Slot left={10,2000,51,FALSE},right={2000,3150,51,TRUE};
 RECT screen={0,0,3440,1440};
 Metrics demo=example(FALSE);
 for(int j=0;j<COUNT(alertOrder);j++)for(int stage=1;stage<=3;stage++){
  int i=alertOrder[j];Metrics m=alertExample(i,stage,FALSE);
  CHECK(render(&m,&row,3440,51));
  DWORD color=rgbPixel(cfg.alerts.ink[stage-1]),pixels=0;
  for(int n=0;n<row.w*row.h;n++)if((row.bits[n]&0xffffff)==color)pixels++;
  CHECK(pixels>0);
  m.level[i]=0;CHECK(render(&m,&plain,3440,51));
  CHECK(row.w==plain.w&&row.h==plain.h&&fingerprint(&row)!=fingerprint(&plain));
 }
 demo.level[TI_CPU]=1;demo.level[TI_GPU_TEMP]=2;demo.level[TI_FPS]=3;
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
 puts("24 numeric ink comparisons, full/triggered blocks, hidden values, all anchors and negative origins OK");
}
static void testAlertUI(void){
 int page=ui.page,scale=ui.scale,width=ui.width,index=ui.alertIndex,view=ui.alertPage;
 Config previous=ui.before;int writes=registryWrites;
 cfg=preset(0);cfg.opacity=0;cfg.plots[0].enabled=cfg.plots[1].enabled=1;
 cfg.show[O_PEAK]=cfg.show[O_EXTREMA]=0;data=example(FALSE);ui.before=cfg;
 ui.alertIndex=TI_CPU;ui.alertPage=0;ui.scale=100;ui.width=UI_MIN_W;
 showPage(PG_METERS);drawSettings();
 uxSelect(A_SECTION+PG_ALERTS);CHECK(ui.page==PG_ALERTS&&!changedSettings());
 const unsigned triggers=cfg.alerts.triggerMask;
 uxSelect(A_AL_EDIT+TI_GPU_TEMP);
 CHECK(ui.alertIndex==TI_GPU_TEMP&&ui.alertPage==1&&!changedSettings());
 uxSelect(A_AL_FIXED+TI_GPU_TEMP);CHECK(!(cfg.alerts.limitMask&TI_BIT(TI_GPU_TEMP)));
 uxSelect(A_AL_FIXED+TI_GPU_TEMP);CHECK(cfg.alerts.limitMask==triggers);
 uxSelect(A_AL_COLOR);CHECK(cfg.alerts.highlight&&!cfg.alerts.popup&&!cfg.alerts.sustain);
 uxSelect(A_AL_POPUP);CHECK(cfg.alerts.popup);
 uxSelect(A_AL_PICK+TI_FPS);CHECK(ui.alertIndex==TI_FPS);
 uxSelect(A_AL_TRIGGER+TI_FPS);CHECK(cfg.alerts.triggerMask==(triggers|TI_BIT(TI_FPS)));
 uxSelect(A_AL_TRIGGER+TI_FPS);uxSelect(A_AL_PICK+TI_CPU_TEMP);
 U64 before=fingerprint(&ui.live);
 Hit low=uxControl(A_AL_STEP),mid=uxControl(A_AL_STEP+1),high=uxControl(A_AL_STEP+2);
 changeSlider(low,50);drawSettings();
 CHECK(cfg.alerts.steps[TI_CPU_TEMP][0]==9&&valid(&cfg)&&fingerprint(&ui.live)!=before);
 changeSlider(mid,0);changeSlider(high,0);CHECK(valid(&cfg)&&cfg.alerts.steps[TI_CPU_TEMP][2]==11);
 uxSelect(A_AL_RESET);CHECK(cfg.alerts.steps[TI_CPU_TEMP][0]==5);
 changeSlider(uxControl(A_AL_WINDOW),10);changeSlider(uxControl(A_AL_HOLD),7);drawSettings();
 CHECK(cfg.alerts.window==10&&cfg.alerts.hold==7);
 changeSlider(uxControl(A_AL_WINDOW),3);changeSlider(uxControl(A_AL_HOLD),3);
 uxSelect(A_AL_TINT+TI_PEAK);CHECK(!(cfg.alerts.colorMask&TI_BIT(TI_PEAK)));
 uxSelect(A_AL_PICK+TI_CPU_TEMP);bmp(&ui.buffer,L"previews\\alerts-jump.bmp");
 uxSelect(A_AL_SUSTAIN);CHECK(cfg.alerts.sustain&&ui.alertPage==1);
 uxSelect(A_AL_COMBINE+1);CHECK(cfg.alerts.requireAll);
 uxSelect(A_AL_COMBINE);CHECK(!cfg.alerts.requireAll);
 changeSlider(uxControl(A_AL_LIMIT),1);drawSettings();
 CHECK(cfg.alerts.margin[TI_CPU_TEMP]==1&&valid(&cfg));
 uxSelect(A_AL_RESET);
 CHECK(releaseValue(TI_CPU_TEMP)==83&&valid(&cfg));
 bmp(&ui.buffer,L"previews\\alerts-limit.bmp");
 uxSelect(A_AL_VIEW+2);uxSelect(A_AL_PLACE+ALERT_TOP);uxSelect(A_AL_ONLY+1);
 uxSelect(A_AL_MIN+2);CHECK(cfg.alerts.minimum==3);
 changeSlider(uxControl(A_AL_DURATION),8);changeSlider(uxControl(A_AL_QUIET),38);drawSettings();
 CHECK(cfg.alerts.onlyBlocks&&cfg.alerts.place==ALERT_TOP&&cfg.alerts.duration==8&&cfg.alerts.quiet==38);
 CHECK(!memcmp(&cfg.game,&ui.before.game,sizeof cfg.game)&&cfg.side==ui.before.side&&valid(&cfg));
 bmp(&ui.buffer,L"previews\\alerts-panel.bmp");
 ui.scale=110;ui.width=windowWidth(3440,110);drawSettings();
 bmp(&ui.buffer,L"previews\\alerts-panel-wide.bmp");
 uxSelect(A_AL_VIEW+1);bmp(&ui.buffer,L"previews\\alerts-limit-wide.bmp");
 uxSelect(A_AL_VIEW);bmp(&ui.buffer,L"previews\\alerts-jump-wide.bmp");
 for(int k=0;k<COUNT(alertOrder);k++){
  ui.scale=(int[]){60,75,90,100,110,125,150,200}[k];ui.width=k%2?UI_MIN_W:windowWidth(3440,ui.scale);
  uxSelect(A_AL_PICK+alertOrder[k]);
  for(int j=0;j<3;j++){
   uxSelect(A_AL_VIEW+j);
   for(int f=0;f<ui.count;f++){
    Hit hit=uxControl(ui.hits[f].id);
    CHECK(hit.x>=0&&hit.x+hit.w<=UI_W&&hit.y>=0&&hit.y+hit.h<=UI_H);
   }
  }
 }
 ui.scale=scale;ui.width=width;
 Config custom=cfg;
 uxSelect(A_TAB+PG_PROFILES);uxSelect(A_PRESET+1);
 CHECK(!memcmp(&custom.alerts,&cfg.alerts,sizeof cfg.alerts));
 uxSelect(A_UNDO);CHECK(!memcmp(&custom,&cfg,sizeof cfg)&&registryWrites==writes);
 TestValue saved=testProfile;CHECK(saveConfig());cfg=preset(0);loadConfig();
 CHECK(!memcmp(&custom,&cfg,sizeof cfg));testProfile=saved;
 ui.page=page;ui.alertIndex=index;ui.alertPage=view;ui.before=previous;ui.alertCache=ui.sampleValid=FALSE;
 puts("Alert UI: all controls at eight DPI scales, individual masks, sliders, condition logic, undo and persistence OK");
}
static void testAlerts(void){
 Metrics prior=data;Config c=cfg;
 testAlertProfile();testSpikeMath();testAlertRules();testAlertRendering();testAlertUI();
 cfg=c;data=prior;resetSpikes();
}
