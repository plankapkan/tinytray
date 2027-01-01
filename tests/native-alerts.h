// All windows are on the disposable non-input desktop, including the
// click-through alert and its full-size example. No global input is sent.
static void checkAlertWindow(void){
 HWND h=alertView.hwnd;RECT r;
 ASSERT_OK(h&&IsWindowVisible(h)&&GetWindowRect(h,&r)&&EqualRect(&r,&alertView.bounds));
 RECT screen=alertScreen();
 Slot area=alertSlot(screen.right-screen.left);
 POINT p=alertPoint(screen,area,alertView.pixels.w,alertView.pixels.h);
 ASSERT_OK(p.x==r.left&&p.y==r.top&&r.left>=screen.left&&r.right<=screen.right);
 ASSERT_OK(r.top>=screen.top&&r.bottom<=screen.bottom);
 if(cfg.alerts.place==ALERT_LEFT)ASSERT_OK(r.left<screen.left+(screen.right-screen.left)/2);
 if(cfg.alerts.place==ALERT_RIGHT)ASSERT_OK(r.right>screen.left+(screen.right-screen.left)/2);
 if(cfg.alerts.place==ALERT_TOP)ASSERT_OK(r.top==screen.top+cfg.game.offsetY);
 DWORD bits=WS_EX_TRANSPARENT|WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE;
 ASSERT_OK(((DWORD)GetWindowLongPtrW(h,GWL_EXSTYLE)&bits)==bits&&GetActiveWindow()!=h);
 ASSERT_OK(SendMessageW(h,WM_NCHITTEST,0,MAKELPARAM(p.x+5,p.y+5))==HTTRANSPARENT);
 ASSERT_OK(SendMessageW(h,WM_MOUSEACTIVATE,0,0)==MA_NOACTIVATE);
 ASSERT_OK(WindowFromPoint((POINT){r.left+5,r.top+5})!=h);
 ASSERT_OK(!GetParent(h)&&h!=panel&&h!=hud.hwnd&&FindWindowW(ALERT_CLASS,NULL)==h);
}
static void nativeAlertEditor(void){
 Config draft=cfg;
 clickControl(A_TAB+PG_METERS);clickControl(A_SECTION+PG_ALERTS);
 ASSERT_OK(!cfg.alerts.sustain&&!cfg.alerts.popup&&!cfg.alerts.highlight);
 clickControl(A_AL_EDIT+TI_GPU_TEMP);
 ASSERT_OK(ui.alertPage==1&&ui.alertIndex==TI_GPU_TEMP&&!memcmp(&draft,&cfg,sizeof draft));
 dragToEnd(A_AL_LIMIT);ASSERT_OK(cfg.alerts.limit[TI_GPU_TEMP]==125);
 clickControl(A_AL_RESET);clickControl(A_AL_COMBINE+1);
 clickControl(A_AL_SUSTAIN);ASSERT_OK(cfg.alerts.sustain&&cfg.alerts.requireAll);
 clickControl(A_AL_SUSTAIN);clickControl(A_AL_COLOR);clickControl(A_AL_POPUP);
 clickControl(A_AL_VIEW+2);clickControl(A_AL_ONLY+1);
 for(int i=0;i<3;i++){
  clickControl(A_AL_PLACE+i);clickControl(A_AL_TEST);pump(32);
  ASSERT_OK(alertDemoUntil&&!gameWindow&&!ui.sampleWindow);
  checkAlertWindow();
  MSG esc={.hwnd=settings,.message=WM_KEYDOWN,.wParam=VK_ESCAPE};
  ASSERT_OK(uiKey(&esc));pump(24);
  ASSERT_OK(!alertDemoUntil&&!alertView.hwnd&&settings&&ui.page==PG_ALERTS);
 }
 clickControl(A_AL_TEST);pump(20);checkAlertWindow();
 clickControl(A_TAB+PG_PLACE);pump(24);
 ASSERT_OK(!alertDemoUntil&&!alertView.hwnd&&!alertView.pixels.dc);
 cfg=draft;refresh();
 puts("Native alert controls: thresholds, full-size example in all positions, Esc and tab cleanup OK");
}
static void nativeAlertDesktop(void){
 Config draft=cfg;Metrics prior=data;
 cfg=preset(0);cfg.quality=QUALITY_OFF;cfg.tray.panel=cfg.game.enabled=0;
 AlertOptions *a=&cfg.alerts;a->sustain=a->onlyBlocks=1;
 a->limitMask=TI_BIT(TI_RAM);a->limit[TI_RAM]=1;a->margin[TI_RAM]=0;
 activeFixture=NULL;resetSpikes();refresh();syncTimers();
 ASSERT_OK(!panel&&!gameWindow&&!trackFrames&&sensorMask==S_RAM&&!alertView.hwnd);
 for(int i=0;i<3;i++){
  a->place=i;SendMessageW(host,WM_TIMER,TIMER_SENSORS,0);pump(45);
  ASSERT_OK(activeAlertBits()==TI_BIT(TI_RAM)&&!alertUntil&&!gameWindow&&!panel);
  checkAlertWindow();HWND alert=alertView.hwnd;
  activeFixture=fixture;refresh();checkAlertWindow();ASSERT_OK(alert==alertView.hwnd);
  activeFixture=NULL;
  sampleSpikes(TRUE,FALSE,GetTickCount64());refresh();checkAlertWindow();
 }
 a->sustain=0;refresh();
 ASSERT_OK(!alertView.hwnd&&!alertView.pixels.dc&&!sensorMask&&!spikes.timerAt);
 a->popup=1;a->triggerMask=TI_BIT(TI_RAM);a->highlight=1;refresh();
 U64 now=GetTickCount64();
 data.ramPct=12;sampleSpikes(TRUE,FALSE,now-1000);
 data.ramPct=50;sampleSpikes(TRUE,FALSE,now);refresh();checkAlertWindow();
 ASSERT_OK(data.level[TI_RAM]==3&&activeAlertBits()==TI_BIT(TI_RAM)&&spikes.timerAt);
 alertUntil=now+120;spikes.tracks[TI_RAM].expires=now+100;expireSpikes(now);pump(275);
 ASSERT_OK(!alertView.hwnd&&!spikes.timerAt&&!activeAlertBits()&&!data.level[TI_RAM]);
 DWORD gdi=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS),user=GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS);
 for(int n=0;n<24;n++){
  U64 stamp=GetTickCount64();spikes.allowedAt=0;requestAlert(TI_BIT(TI_RAM),stamp);
  refresh();checkAlertWindow();expireSpikes(stamp+30001);refresh();
  ASSERT_OK(!alertView.hwnd&&!alertView.pixels.dc);
 }
 ASSERT_OK(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<=gdi+1);
 ASSERT_OK(GetGuiResources(GetCurrentProcess(),GR_USEROBJECTS)<=user+1);
 cfg=draft;data=prior;activeFixture=fixture;resetSpikes();refresh();syncTimers();
 puts("No taskbar or active game: real RAM threshold, click-through, timer expiry and 24 leak-free cycles OK");
}
// Move a disposable taskbar on this private desktop between the visible
// position and Windows' two-pixel auto-hide edge. Never touch Explorer.
static void nativeAutoHide(void){
 Config draft=cfg;Metrics prior=data;HWND originalBar=bar;
 ASSERT_OK(!panel&&!gameWindow&&!alertView.hwnd);
 cfg=preset(0);cfg.game.enabled=0;cfg.quality=QUALITY_OFF;
 cfg.enabled[BLOCK_CPU]=cfg.enabled[BLOCK_GPU]=cfg.enabled[BLOCK_FPS]=0;
 cfg.alerts.limitMask=TI_BIT(TI_RAM);cfg.alerts.limit[TI_RAM]=1;cfg.alerts.margin[TI_RAM]=0;
 int w=GetSystemMetrics(SM_CXSCREEN),h=GetSystemMetrics(SM_CYSCREEN),height=53;
 bar=CreateWindowExW(WS_EX_TOOLWINDOW,L"STATIC",L"Test strip",WS_POPUP,0,h-height,w,height,NULL,NULL,instance,NULL);
 ASSERT_OK(bar);ShowWindow(bar,SW_SHOWNOACTIVATE);
 panel=CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_LAYERED,L"TinyTray.Test",L"",WS_CHILD,0,0,1,1,bar,NULL,instance,NULL);
 ASSERT_OK(panel);panelRequested=TRUE;
 for(int k=0;k<2;k++){
  cfg.side=cfg.alerts.place=k;
  cfg.alerts.sustain=0;refresh();
  RECT normal;ASSERT_OK(IsWindowVisible(panel)&&GetWindowRect(panel,&normal));
  ASSERT_OK(SetWindowPos(bar,NULL,0,h-2,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOZORDER));
  refresh();ASSERT_OK(!IsWindowVisible(panel)&&!alertView.hwnd);
  cfg.alerts.sustain=1;sampleSpikes(TRUE,FALSE,GetTickCount64());refresh();
  checkAlertWindow();ASSERT_OK(!IsWindowVisible(panel)&&EqualRect(&alertView.bounds,&normal));
  ASSERT_OK(SetWindowPos(bar,NULL,0,h-height,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_NOZORDER));
  refresh();ASSERT_OK(!IsWindowVisible(panel)&&IsWindowVisible(alertView.hwnd));
  cfg.alerts.sustain=0;refresh();ASSERT_OK(IsWindowVisible(panel)&&!alertView.hwnd);
 }
 panelRequested=FALSE;DestroyWindow(bar);bar=originalBar;ASSERT_OK(!panel);
 cfg=draft;data=prior;resetSpikes();refresh();
 puts("Private auto-hide fixture: identical screen coordinates left/right, no duplicate, original strip restored OK");
}
static void nativeAlertGame(void){
 Config draft=cfg;Metrics prior=data;int source=frameSource;
 cfg.game.anchor=1;cfg.game.offsetY=cfg.game.offsetX=0;
 cfg.alerts.place=ALERT_TOP;cfg.alerts.highlight=cfg.alerts.popup=1;
 cfg.alerts.triggerMask=TI_BIT(TI_FPS);cfg.alerts.onlyBlocks=1;
 cfg.enabled[BLOCK_FPS]=cfg.show[O_FPS]=1;resetSpikes();refresh();state(TRUE);
 HWND manual=hud.hwnd;int hotkey=hud.keyId;
 ASSERT_OK((DWORD)target==child.dwProcessId);
 U64 now=GetTickCount64();
 frameSource=FPS_DXGI;data.fps=144;sampleSpikes(FALSE,TRUE,now-1000);
 data.fps=72;sampleSpikes(FALSE,TRUE,now);
 ASSERT_OK(activeAlertBits()==TI_BIT(TI_FPS)&&data.level[TI_FPS]==3);
 refresh();checkAlertWindow();
 ASSERT_OK(!IsWindowVisible(manual)&&hud.hwnd==manual&&gameWindow==fixture&&hud.keyId==hotkey);
 frameSource=FPS_WDDM;data.fps=25;sampleSpikes(FALSE,TRUE,now+1000);refresh();
 ASSERT_OK(!activeAlertBits()&&!data.level[TI_FPS]&&!alertView.hwnd);state(TRUE);
 activeFixture=host;data.fps=5;sampleSpikes(FALSE,TRUE,now+2000);
 ASSERT_OK(!activeAlertBits()&&!data.level[TI_FPS]&&!spikes.tracks[TI_FPS].count);
 activeFixture=fixture;cfg=draft;data=prior;frameSource=source;resetSpikes();refresh();state(TRUE);
 ASSERT_OK(hud.hwnd==manual&&hud.keyId==hotkey);
 puts("Foreground Direct3D: FPS drop, source switch, alt-tab, single top strip and original hotkey restored OK");
}
