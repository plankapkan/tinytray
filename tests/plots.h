// Input, timing and raster checks use in-memory profiles and a private DIB.
static void testLoadHistory(void){
 LoadHistory h={0};
 pushLoad(&h,99,19);pushLoad(&h,99,0);
 CHECK(h.count==1&&h.levels[loadIndex(&h,0)]==0);
 pushLoad(&h,100,-1);pushLoad(&h,101,100);pushLoad(&h,102,40);
 BYTE bins[10];
 loadColumns(&h,10,bins,10);
 CHECK(bins[0]==40&&bins[1]==100&&bins[2]==LOAD_MISSING&&bins[3]==0&&bins[4]==LOAD_MISSING);
 loadColumns(&h,10,bins,2);CHECK(bins[0]==100&&bins[1]==LOAD_MISSING);
 for(int n=103;n<=500;n++)pushLoad(&h,n,n%101);
 CHECK(h.count==LOAD_CAPACITY&&h.seconds[loadIndex(&h,179)]==321&&h.seconds[loadIndex(&h,0)]==500);
 pushLoad(&h,680,101);CHECK(h.count==1&&h.levels[loadIndex(&h,0)]==LOAD_MISSING);
 h=(LoadHistory){0};pushLoad(&h,0xfffffffeu,70);pushLoad(&h,1,80);
 loadColumns(&h,10,bins,10);CHECK(bins[0]==80&&bins[3]==70&&bins[2]==LOAD_MISSING);
 // A silent interval must not draw a line. Zero utilization still draws a point.
 cfg=preset(0);cfg.plots[0].seconds=10;
 Metrics m={0};LoadHistory *s=&m.loads[0];
 Surface canvas={0};CHECK(surface(&canvas,100,30));
 Paint p={.dc=canvas.dc,.pass=1,.m=&m,.size=22};
 pushLoad(s,1,100);pushLoad(s,2,-1);pushLoad(s,3,0);pushLoad(s,8,50);pushLoad(s,9,50);
 PatBlt(p.dc,0,0,100,30,BLACKNESS);
 drawLoadHistory(&p,PLOT_GPU,0,0,100,30);
 CHECK(GetPixel(p.dc,11,0)==cfg.color[GPU_COLOR]&&GetPixel(p.dc,33,29)==cfg.color[GPU_COLOR]);
 CHECK(GetPixel(p.dc,94,14)==cfg.color[GPU_COLOR]);
 for(int y=0;y<30;y++)CHECK(!GetPixel(p.dc,22,y)&&!GetPixel(p.dc,55,y));
 dropSurface(&canvas);
 puts("Load history: duplicate ticks, wrap, peaks, invalid values, real zero and discontinuities OK");
}
static void testPlotPolling(void){
 cfg=preset(2);ZeroMemory(cfg.show,sizeof cfg.show);
 for(int i=0;i<LOAD_PLOTS;i++)CHECK(!cfg.plots[i].enabled);
 CHECK(!stripSensors(&cfg));
 cfg.plots[PLOT_GPU].enabled=1;CHECK(stripSensors(&cfg)==S_GPU);
 cfg.plots[PLOT_RAM].enabled=1;CHECK(stripSensors(&cfg)==(S_GPU|S_RAM));
 CHECK(!stripFrames(&cfg));
 // The numbers can be hidden while both graphs still receive real readings.
 sample();
 CHECK(sensorMask==(S_GPU|S_RAM)&&data.ramTotal&&data.loads[PLOT_RAM].count==1);
 CHECK(data.loads[PLOT_RAM].levels[loadIndex(&data.loads[PLOT_RAM],0)]==data.ramPct);
 CHECK(data.loads[PLOT_GPU].levels[loadIndex(&data.loads[PLOT_GPU],0)]==(data.gpu<0?LOAD_MISSING:data.gpu));
 printf("Plot-only hardware poll: GPU %d%%, RAM %d%%\n",data.gpu,data.ramPct);
 LoadHistory original=data.loads[PLOT_RAM];updateLoads(FALSE);
 CHECK(!memcmp(&original,&data.loads[PLOT_RAM],sizeof original));
 cfg.enabled[BLOCK_GPU]=0;updateLoads(FALSE);
 CHECK(stripSensors(&cfg)==S_RAM&&!data.loads[PLOT_GPU].count&&data.loads[PLOT_RAM].count);
 cfg.enabled[BLOCK_GPU]=1;cfg.tray.panel=0;cfg.tray.enabled=1;cfg.tray.selected=TI_BIT(TI_GPU);
 updateLoads(FALSE);CHECK(wantedSensors(&cfg)==S_GPU&&!data.loads[0].count&&!data.loads[1].count);
 cfg.tray.panel=1;updateLoads(FALSE);
 CHECK(data.loads[0].count==1&&data.loads[1].count==1);
 cfg.plots[PLOT_GPU].enabled=cfg.plots[PLOT_RAM].enabled=0;updateLoads(TRUE);
 CHECK(!data.loads[0].count&&!data.loads[1].count&&!stripSensors(&cfg));
}
static void testPlotRendering(void){
 Surface s={0};
 Metrics m=example(FALSE);
 cfg=preset(0);cfg.opacity=100;
 CHECK(render(&m,&s,3440,48));int base=s.w;U64 plain=fingerprint(&s);
 cfg.plots[PLOT_GPU].enabled=1;CHECK(render(&m,&s,3440,48)&&s.w>base);
 int width=s.w;
 cfg.plots[PLOT_RAM].enabled=1;CHECK(render(&m,&s,3440,48)&&s.w>width);
 cfg.plots[PLOT_GPU].style=PLOT_BARS;cfg.plots[PLOT_GPU].tint=PLOT_BY_LOAD;
 CHECK(render(&m,&s,3440,48));bmp(&s,L"previews\\load-strip.bmp");
 cfg.plots[PLOT_GPU].enabled=cfg.plots[PLOT_RAM].enabled=0;
 CHECK(render(&m,&s,3440,48)&&s.w==base&&fingerprint(&s)==plain);
 for(int i=0;i<LOAD_PLOTS;i++){
  cfg=preset(2);ZeroMemory(cfg.show,sizeof cfg.show);cfg.opacity=0;
  LoadPlot *plot=&cfg.plots[i];plot->enabled=1;
  CHECK(render(&m,&s,3440,48)&&fingerprint(&s));
  U64 line=fingerprint(&s);int w=s.w;
  plot->style=PLOT_BARS;CHECK(render(&m,&s,3440,48)&&s.w==w&&fingerprint(&s)!=line);
  plot->tint=PLOT_CUSTOM;plot->color=RGB(33,76,233);
  CHECK(render(&m,&s,3440,48));
  int colored=0;
  for(int n=0;n<s.w*s.h;n++){
   DWORD v=s.bits[n];CHECK(!v||v==0xff214ce9u);colored+=!!v;
  }
  CHECK(colored>10);plot->scale=1;
  CHECK(render(&m,&s,3440,48)&&s.w>w);
  Metrics missing=m;if(i==PLOT_GPU)missing.gpu=-1;else missing.ramTotal=0;
  CHECK(!render(&missing,&s,3440,48));
  cfg.enabled[BLOCK_GPU+i]=0;CHECK(!render(&m,&s,3440,48));
 }
 cfg=preset(0);
 for(int i=0;i<LOAD_PLOTS;i++){
  LoadPlot *p=&cfg.plots[i];p->enabled=p->scale=1;p->style=i;p->width=260;p->seconds=180;p->height=36;
 }
 int widths[]={96,160,320,450,620,672,1047,1311,2232,3440};
 for(int mode=0;mode<3;mode++)for(int n=0;n<COUNT(widths);n++){
  cfg.lines=mode;cfg.game.rows=mode==2?2:1;
  CHECK(prepare(&m,&s,(Slot){0,widths[n],51})&&s.w<=widths[n]&&s.h<=51);
  CHECK(prepareGame(&m,&s,widths[n],200)&&s.w<=widths[n]&&s.h<=200);
 }
 dropSurface(&s);
 puts("Plots: line/bars, scales, transparency, hidden labels, missing sensors and 60 taskbar/game layouts OK");
}
static void testPlotControls(void){
 Config saved=ui.before;
 int page=ui.page,selected=ui.selected,scale=ui.scale,width=ui.width,preview=ui.previewTarget;
 cfg=preset(0);cfg.game.key=VK_F3;cfg.game.modifiers=0;ui.before=cfg;
 data=example(FALSE);data.fps=0;
 ui.width=UI_MIN_W;ui.scale=100;ui.previewTarget=2;
 showPage(PG_METERS);drawSettings();
 uxSelect(A_PICK+BLOCK_GPU);uxSelect(A_PLOT_OPEN);
 CHECK(ui.page==PG_PLOTS&&ui.selected==BLOCK_GPU&&previewInGame());
 int writes=registryWrites;
 U64 before=sampleFingerprint();
 uxSelect(A_PLOT_STYLE+PLOT_BARS);uxSelect(A_PLOT_TINT+PLOT_BY_LOAD);
 CHECK(!cfg.plots[0].enabled&&sampleFingerprint()==before);
 uxSelect(A_PLOT_ENABLE+BLOCK_GPU);
 CHECK(cfg.plots[0].enabled&&!cfg.plots[1].enabled&&sampleFingerprint()!=before);
 U64 bars=sampleFingerprint();uxSelect(A_PLOT_STYLE+PLOT_LINE);
 CHECK(sampleFingerprint()!=bars);uxSelect(A_PLOT_STYLE+PLOT_BARS);
 uxSelect(A_PICK+BLOCK_RAM);uxSelect(A_PLOT_ENABLE+BLOCK_RAM);
 CHECK(sampleFingerprint()!=bars);
 Hit seconds=uxControl(A_PLOT_SECONDS),widthHit=uxControl(A_PLOT_WIDTH),height=uxControl(A_PLOT_HEIGHT);
 changeSlider(seconds,45);changeSlider(widthHit,100);changeSlider(height,22);drawSettings();
 uxSelect(A_PLOT_SCALE);
 CHECK(cfg.plots[1].scale&&cfg.plots[1].seconds==45&&cfg.plots[1].width==100&&cfg.plots[1].height==22);
 CHECK(!cfg.plots[0].scale&&cfg.plots[0].seconds==90&&cfg.plots[0].style==PLOT_BARS&&cfg.plots[1].style==PLOT_LINE);
 CHECK(cfg.game.key==VK_F3&&cfg.seconds==90&&cfg.graphHeight==19&&valid(&cfg));
 bmp(&ui.buffer,L"previews\\plots-ram.bmp");
 uxSelect(A_PICK+BLOCK_GPU);bmp(&ui.buffer,L"previews\\plots-gpu.bmp");
 uxSelect(A_PREVIEW);U64 taskbar=sampleFingerprint();uxSelect(A_PLOT_ENABLE+BLOCK_RAM);
 CHECK(sampleFingerprint()!=taskbar&&cfg.plots[0].enabled&&!cfg.plots[1].enabled);
 uxSelect(A_PLOT_ENABLE+BLOCK_RAM);
 uxSelect(A_PICK+BLOCK_FPS);CHECK(uxControl(A_SECONDS).slider==&cfg.seconds);
 uxSelect(A_PICK+BLOCK_CPU);CHECK(uxControl(A_CMAX).slider==&cfg.barScale);
 uxSelect(A_SECTION+PG_METERS);uxSelect(A_PICK+BLOCK_GPU);uxSelect(A_TOGGLE+BLOCK_GPU);
 uxSelect(A_PLOT_OPEN);CHECK(!plotShown(BLOCK_GPU));uxSelect(A_PLOT_ENABLE+BLOCK_GPU);
 CHECK(plotShown(BLOCK_GPU)&&registryWrites==writes);
 Config custom=cfg;
 uxSelect(A_TAB+PG_PROFILES);uxSelect(A_PRESET+1);uxSelect(A_UNDO);
 CHECK(!memcmp(&cfg,&custom,sizeof cfg)&&registryWrites==writes);
 TestValue prior=testProfile;CHECK(saveConfig());cfg=preset(0);loadConfig();
 CHECK(!memcmp(&cfg,&custom,sizeof cfg));testProfile=prior;
 Config bad=cfg;bad.plots[0].width=0;CHECK(!valid(&bad));
 bad=cfg;bad.plots[1].seconds=181;CHECK(!valid(&bad));
 bad=cfg;bad.plots[0].tint=3;CHECK(!valid(&bad));
 bad=cfg;bad.plots[1].style=-1;CHECK(!valid(&bad));
 bad=cfg;bad.plots[0].scale=2;CHECK(!valid(&bad));
 ui.page=page;ui.selected=selected;ui.width=width;ui.scale=scale;ui.previewTarget=preview;ui.before=saved;
 puts("Plot UI: switches, shortcuts, independent settings, both previews, trial undo and profile round-trip OK");
}
static void testPlots(void){
 Config original=cfg;Metrics readings=data;unsigned mask=sensorMask;
 testLoadHistory();testPlotPolling();testPlotRendering();testPlotControls();
 cfg=original;data=readings;configureSensors(mask);
}
