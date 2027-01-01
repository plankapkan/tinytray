// Exercise rendered hit regions, without opening native dialogs or changing HKCU.
static Hit uxControl(int id){
 Hit item=which(id);
 if(item.id!=id||at(item.x+item.w/2,item.y+item.h/2).id!=id)
  fprintf(stderr,"Unreachable id %d on page %d\n",id,ui.page);
 CHECK(item.id==id&&at(item.x+item.w/2,item.y+item.h/2).id==id);
 return item;
}
static void uxSelect(int id){
 act(uxControl(id).id);
 drawSettings();
}
static U64 regionFingerprint(int top,int bottom){
 GdiFlush();
 U64 sum=0;
 for(int y=sc(top);y<sc(bottom);y++)for(int x=sc(UI_X+125);x<sc(UI_R);x++){
  sum+=(U64)(ui.buffer.bits[ui.buffer.w*y+x]&0xffffff)*(ui.buffer.w*y+x+1);
 }
 return sum;
}
static U64 sampleFingerprint(void){return regionFingerprint(ROW_TOP+ROW_H,ROW_TOP+ROW_H*2);}
static void testStyles(void){
 // A trial can start from an *unsaved* manual change. Both versions must survive.
 cfg=preset(0);setTransparent(TRUE);cfg.side=1;cfg.dx=-37;cfg.period=4;
 ui.before=cfg;Config original=cfg;CHECK(saveConfig());
 cfg.fontSize=26;cfg.titleWeight=700;cfg.color[CPU_COLOR]=RGB(174,209,248);
 Config custom=cfg;
 ui.manualWidth=430;
 int writes=registryWrites;
 uxSelect(A_TAB+PG_PROFILES);
 CHECK(!memcmp(&custom,&cfg,sizeof cfg)&&!ui.trying);
 CHECK(which(A_LOAD).id&&which(A_EXPORT).id);
 uxSelect(A_PRESET+2);
 CHECK(ui.trying&&cfg.dx==-37&&cfg.period==4&&cfg.side&&cfg.fontSize==18);
 CHECK(registryWrites==writes);
 cfg.dx=-25;cfg.game.anchor=4;cfg.period=2;
 uxSelect(A_PRESET);uxSelect(A_PRESET+1);
 CHECK(cfg.dx==-25&&cfg.game.anchor==4&&cfg.period==2);
 CHECK(cfg.fontSize==17&&registryWrites==writes);
 uxSelect(A_TAB+PG_PLACE);uxSelect(A_UNDO);
 CHECK(!memcmp(&cfg,&custom,sizeof cfg)&&!ui.trying&&registryWrites==writes&&ui.manualWidth==430);
 uxSelect(A_TAB+PG_PROFILES);uxSelect(A_RESET);uxSelect(A_UNDO);
 CHECK(!memcmp(&cfg,&custom,sizeof cfg)&&registryWrites==writes);
 uxSelect(A_PRESET+1);
 Config compact=cfg;
 denyHistory=TRUE;CHECK(!saveRollbackPoint());denyHistory=FALSE;
 CHECK(registryWrites==writes&&!testHistory.n);
 CHECK(saveRollbackPoint()&&saveConfig()&&registryWrites==writes+2);
 ui.historyLoaded=ui.historyError=ui.trying=FALSE;ui.trial=0;
 ui.history=(StyleHistory){0};ui.personal=(Config){0};
 cfg=(Config){0};loadConfig();ui.before=cfg;
 CHECK(!memcmp(&cfg,&compact,sizeof cfg)&&readHistory()&&ui.history.count==2);
 uxSelect(A_HISTORY);
 bmp(&ui.buffer,L"previews\\history.bmp");
 uxSelect(A_RECALL);CHECK(!memcmp(&cfg,&custom,sizeof cfg));
 uxSelect(A_RECALL+1);CHECK(!memcmp(&cfg,&original,sizeof cfg));
 uxSelect(A_UNDO);CHECK(!memcmp(&cfg,&compact,sizeof cfg));
 TestValue intact=testHistory;testHistory.n--;ui.historyLoaded=FALSE;
 CHECK(!readHistory()&&ui.historyError&&!ui.history.count);
 ui.historyLoaded=FALSE;testHistory=intact;CHECK(readHistory());
 for(int i=0;i<10;i++){Config c=original;c.fontSize=12+i;remember(&ui.history,&c);}
 CHECK(ui.history.count==HISTORY_COUNT&&ui.history.items[0].config.fontSize==21);
 remember(&ui.history,&ui.history.items[2].config);
 CHECK(ui.history.count==HISTORY_COUNT&&ui.history.items[0].config.fontSize==19);
 CHECK(ui.history.items[4].config.fontSize==17);
 // The first registry write succeeds and rotates a full history. A failure
 // on the second must restore the exact prior history and the current profile.
 CHECK(testWrite(HKEY_CURRENT_USER,regPath,historyName,REG_BINARY,&ui.history,sizeof ui.history)==ERROR_SUCCESS);
 TestValue full=testHistory,prior=testProfile;
 StyleHistory before=ui.history;
 uxSelect(A_STYLES);uxSelect(A_PRESET+2);
 denyProfile=TRUE;settings=(HWND)(UINT_PTR)1;
 int warnings=alerts;
 CHECK(!commitSettings()&&alerts==warnings+1);
 denyProfile=FALSE;settings=NULL;
 CHECK(!memcmp(&testHistory,&full,sizeof full)&&!memcmp(&testProfile,&prior,sizeof prior));
 CHECK(!memcmp(&ui.history,&before,sizeof before));
 // Cancelling the confirmation before a sensor restart cannot save a trial.
 writes=registryWrites;int state=sensor.state;sensor.state=RYZEN_NEEDS_ADMIN;
 saveWithSensor();CHECK(registryWrites==writes&&alerts==warnings+2&&ui.trying);
 sensor.state=state;uxSelect(A_UNDO);
 uxSelect(A_STYLES);
 puts("Profile previews: no writes, undo preserves edits, denied/corrupt backup, simulated restart and 5-version history OK");
}
static void validateUX(void){
 Config configBefore=cfg;
 Metrics dataBefore=data;
 cfg=preset(0);ui.before=cfg;ui.scale=110;
 ui.keyboard=ui.recording=FALSE;ui.previewTarget=1;ui.hot=ui.focus=ui.pressed=0;
 data=example(FALSE);data.fps=0;showPage(PG_PLACE);drawSettings();
 printf("Initial settings controls: %d\n",ui.count);
 CHECK(which(A_TAB+PG_FANS).id&&ui.count<=22&&!which(A_LOAD).id&&!which(A_EXPORT).id&&!which(A_LIMIT).id);
 CHECK(ui.live.w>0&&ui.preview.w>0&&ui.generated.w>0);
 CHECK(regionFingerprint(ROW_TOP,ROW_TOP+ROW_H)!=sampleFingerprint());
 CHECK(regionFingerprint(ROW_TOP+2*ROW_H,ROW_TOP+3*ROW_H)!=sampleFingerprint());
 U64 start=sampleFingerprint();
 CHECK(uxControl(A_DX).lo==-10&&uxControl(A_DX).hi>0);
 uxSelect(A_SIDE+1);CHECK(cfg.side==1&&ui.page==PG_PLACE&&sampleFingerprint()!=start);
 U64 right=sampleFingerprint();Hit horizontal=uxControl(A_DX);
 CHECK(horizontal.lo<0&&horizontal.hi==0);
 slide(horizontal,horizontal.x);drawSettings();CHECK(cfg.dx<0&&sampleFingerprint()!=right);
 uxSelect(A_ZERO);CHECK(!cfg.dx&&sampleFingerprint()==right);
 uxSelect(A_AUTO);CHECK(cfg.limit==availableWidth()&&which(A_LIMIT).slider==&cfg.limit);
 Hit limit=which(A_LIMIT);slide(limit,limit.x+limit.w/2);int manual=cfg.limit;
 uxSelect(A_AUTO);CHECK(!cfg.limit&&!which(A_LIMIT).id);
 uxSelect(A_AUTO);CHECK(cfg.limit==manual);
 uxSelect(A_SIDE);CHECK(!cfg.side&&cfg.limit==manual);uxSelect(A_AUTO);
 uxSelect(A_TAB+PG_GAME);CHECK(previewInGame()&&!which(A_PREVIEW).id);
 uxSelect(A_GAME_BIND);CHECK(ui.recording);
 MSG esc={.message=WM_KEYDOWN,.wParam=VK_ESCAPE};
 CHECK(uiKey(&esc)&&!ui.recording&&cfg.game.key==VK_F10);
 // Compare actual pixels in the sample row, excluding the tabs and mini-map.
 U64 pos[6];
 for(int i=0;i<6;i++){
  uxSelect(A_ANCHOR+i);pos[i]=sampleFingerprint();
  for(int j=0;j<i;j++)CHECK(pos[j]!=pos[i]);
 }
 Hit sx=uxControl(A_GAME_X),sy=uxControl(A_GAME_Y),alpha=uxControl(A_GAME_BG),size=uxControl(A_GAME_SIZE);
 slide(sx,sx.x+sx.w-1);drawSettings();U64 moved=sampleFingerprint();CHECK(moved!=pos[5]);
 slide(sy,sy.x+sy.w-1);drawSettings();CHECK(sampleFingerprint()!=moved);
 bmp(&ui.buffer,L"previews\\game-moved.bmp");
 uxSelect(A_GAME_ZERO);CHECK(sampleFingerprint()==pos[5]);
 slide(alpha,alpha.x+alpha.w);drawSettings();CHECK(sampleFingerprint()!=pos[5]&&!cfg.game.opacity&&cfg.opacity==76);
 U64 clear=sampleFingerprint();slide(size,size.x+size.w/4);drawSettings();
 CHECK(sampleFingerprint()!=clear&&cfg.game.fontSize!=cfg.fontSize);
 uxSelect(A_GAME_ROWS+1);CHECK(cfg.game.rows==2&&cfg.lines==0);
 uxSelect(A_TAB+PG_LOOK);CHECK(previewInGame()&&!which(A_GAME_BG).id);
 uxSelect(A_SECTION+PG_FONTS);CHECK(previewInGame());
 uxSelect(A_PREVIEW);CHECK(!previewInGame());
 int index=ui.fontIndex;
 settingsProc(NULL,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA),MAKELPARAM(sc(80),sc(200)));
 CHECK(ui.fontIndex==index);
 settingsProc(NULL,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA),MAKELPARAM(sc(940),sc(490)));
 CHECK(ui.fontIndex==index);
 int count=ui.count;
 Hit controls[COUNT(ui.hits)];memcpy(controls,ui.hits,count*sizeof(Hit));
 GdiFlush();
 int bodyOffset=sc(ROW_TOP+ROW_H)*ui.buffer.w;
 size_t bodyBytes=(ui.buffer.w*ui.buffer.h-bodyOffset)*sizeof(DWORD);
 void *body=malloc(bodyBytes);CHECK(body);
 memcpy(body,ui.buffer.bits+bodyOffset,bodyBytes);
 DWORD before=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
 for(int i=0;i<100;i++){data.fps=90+i;drawSettingsPart(TRUE);}
 GdiFlush();
 CHECK(!ui.previewOnly&&ui.count==count&&!memcmp(controls,ui.hits,count*sizeof(Hit)));
 CHECK(!memcmp(body,ui.buffer.bits+bodyOffset,bodyBytes));free(body);
 CHECK(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<=before+1);
 uxSelect(A_TAB+PG_METERS);uxSelect(A_PICK+BLOCK_FPS);uxSelect(A_TOGGLE+BLOCK_FPS);
 CHECK(!shownFrameMode());
 uxSelect(A_GO_INPUT);CHECK(ui.page==PG_INPUT&&!shownFrameMode());
 uxSelect(A_SOURCE+QUALITY_OS);CHECK(shownFrameMode()==QUALITY_OS&&cfg.enabled[BLOCK_FPS]);
 data=example(TRUE);drawSettings();
 int withFrames=ui.preview.w;U64 withChart=sampleFingerprint();
 uxSelect(A_SOURCE+QUALITY_OFF);CHECK(!shownFrameMode());
 CHECK(ui.preview.w<withFrames&&ui.live.w==ui.preview.w&&ui.generated.w==ui.preview.w);
 CHECK(sampleFingerprint()!=withChart);
 uxSelect(A_TAB+PG_METERS);uxSelect(A_TOGGLE+BLOCK_FPS);CHECK(shownFrameMode()==QUALITY_OS);
 for(int page=0;page<PG_COUNT;page++){
  showPage(page);drawSettings();
  CHECK(!!which(A_RESET).id==(page==PG_PROFILES));
  for(int j=0;j<ui.count;j++){
   uxControl(ui.hits[j].id);
   for(int k=0;k<j;k++)CHECK(ui.hits[k].id!=ui.hits[j].id);
  }
 }
 testStyles();
 cfg=configBefore;data=dataBefore;
 puts("Visible pixel changes: all six anchors, X/Y, size, transparency. Three samples + 100 isolated partial redraws OK");
}
