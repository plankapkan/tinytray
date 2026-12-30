// Exercise rendered hit regions, without opening native dialogs or changing HKCU.
static Hit uxControl(int id){
 Hit item=which(id);
 CHECK(item.id==id&&at(item.x+item.w/2,item.y+item.h/2).id==id);
 return item;
}
static void uxSelect(int id){
 act(uxControl(id).id);
 drawSettings();
}
static void validateUX(void){
 Config configBefore=cfg;
 Metrics dataBefore=data;
 cfg=preset(0);ui.before=cfg;ui.scale=110;ui.demo=0;
 ui.keyboard=ui.recording=FALSE;ui.previewTarget=1;ui.hot=ui.focus=ui.pressed=0;
 data=example(FALSE);showPage(PG_METERS);drawSettings();
 uxControl(A_EXPORT);uxControl(A_LOAD);uxControl(A_GO_INPUT);
 uxSelect(A_QUICK_RIGHT);CHECK(cfg.side==1&&ui.page==PG_METERS);
 cfg.limit=770;cfg.dx=-10;uxSelect(A_QUICK_RIGHT);
 CHECK(cfg.limit==770&&cfg.dx==-10);
 uxSelect(A_QUICK_LEFT);CHECK(!cfg.side&&!cfg.limit&&!cfg.dx);
 uxSelect(A_QUICK_CLEAR);CHECK(!cfg.opacity&&cfg.game.opacity==76);
 uxSelect(A_QUICK_BIND);CHECK(ui.page==PG_GAME&&ui.recording&&previewInGame());
 MSG esc={.message=WM_KEYDOWN,.wParam=VK_ESCAPE};
 CHECK(uiKey(&esc)&&!ui.recording&&cfg.game.key==VK_F10);
 uxSelect(A_TAB+PG_LOOK);
 CHECK(uxControl(A_GAME_BG).slider==&cfg.game.opacity);
 cfg.game.opacity=43;uxSelect(A_CLEAR);CHECK(!cfg.game.opacity&&!cfg.opacity);
 uxSelect(A_CLEAR);CHECK(cfg.game.opacity==43&&!cfg.opacity);
 uxSelect(A_PREVIEW);CHECK(uxControl(A_BG).slider==&cfg.opacity);
 uxSelect(A_TAB+PG_FONTS);CHECK(uxControl(A_SIZE).slider==&cfg.fontSize);
 uxSelect(A_PREVIEW_GAME);CHECK(uxControl(A_GAME_SIZE).slider==&cfg.game.fontSize);
 int index=ui.fontIndex;
 settingsProc(NULL,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA),MAKELPARAM(sc(80),sc(200)));
 CHECK(ui.fontIndex==index);
 settingsProc(NULL,WM_MOUSEWHEEL,MAKEWPARAM(0,-WHEEL_DELTA),MAKELPARAM(sc(940),sc(490)));
 CHECK(ui.fontIndex==index);
 // A live timer must leave the settings controls and the rest of the bitmap intact.
 int count=ui.count;
 Hit controls[COUNT(ui.hits)];memcpy(controls,ui.hits,count*sizeof(Hit));
 GdiFlush();
 int bodyOffset=sc(PREVIEW_HEIGHT)*ui.buffer.w;
 size_t bodyBytes=(ui.buffer.w*ui.buffer.h-bodyOffset)*sizeof(DWORD);
 void *body=malloc(bodyBytes);CHECK(body);
 memcpy(body,ui.buffer.bits+bodyOffset,bodyBytes);
 DWORD before=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
 for(int i=0;i<100;i++){data.fps=90+i;drawSettingsPart(TRUE);}
 GdiFlush();
 CHECK(!ui.previewOnly&&ui.count==count&&!memcmp(controls,ui.hits,count*sizeof(Hit)));
 CHECK(!memcmp(body,ui.buffer.bits+bodyOffset,bodyBytes));free(body);
 CHECK(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<=before+1);
 uxSelect(A_TAB+PG_METERS);uxSelect(A_TOGGLE+BLOCK_FPS);
 CHECK(!shownFrameMode());
 uxSelect(A_GO_INPUT);CHECK(ui.page==PG_INPUT&&!shownFrameMode());
 uxSelect(A_SOURCE+QUALITY_OS);CHECK(shownFrameMode()==QUALITY_OS&&cfg.enabled[BLOCK_FPS]);
 uxSelect(A_SOURCE+QUALITY_OFF);CHECK(!shownFrameMode());
 uxSelect(A_TAB+PG_METERS);uxSelect(A_TOGGLE+BLOCK_FPS);CHECK(shownFrameMode()==QUALITY_OS);
 for(int page=0;page<PG_COUNT;page++){
  uxSelect(A_TAB+page);uxControl(A_EXPORT);uxControl(A_LOAD);
  CHECK(!!which(A_RESET).id==(page==PG_PROFILES));
 }
 cfg=configBefore;data=dataBefore;
 puts("Quick actions, per-view editing, wheel scope, FPS state and 100 partial redraws OK");
}
