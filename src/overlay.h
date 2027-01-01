// An independent click-through top-level surface. No game code or keyboard hooks.
#define OVERLAY_CLASS L"TinyTray.Overlay.7"
#define ALERT_CLASS L"TinyTray.Alert.1"
static BOOL alertOverlaps(POINT pos,int w,int h);
#define GAME_MOVED (WM_APP+13)
#define GAME_KEY_A 101
#define GAME_KEY_B 102
#define TIMER_SHORTCUT 4
static struct {
 HWND hwnd;
 HWINEVENTHOOK focus,move;
 Surface pixels;
 int keyId,mods,key,width,height,retries;
 BOOL pending;
 DWORD keyError;
} hud;

static void shortcutName(WCHAR *s,int mods,int key){
 s[0]=0;
 if(mods&MOD_CONTROL)lstrcatW(s,L"Ctrl+");
 if(mods&MOD_SHIFT)lstrcatW(s,L"Shift+");
 if(mods&MOD_ALT)lstrcatW(s,L"Alt+");
 WCHAR name[40]={0};
 if(key>=VK_F1&&key<=VK_F24)wsprintfW(name,L"F%d",key-VK_F1+1);
 else if((key>='A'&&key<='Z')||(key>='0'&&key<='9')){name[0]=(WCHAR)key;name[1]=0;}
 else if(key>=VK_NUMPAD0&&key<=VK_NUMPAD9)wsprintfW(name,L"Num %d",key-VK_NUMPAD0);
 else if(key==VK_INSERT)lstrcpyW(name,L"Insert");
 else if(key==VK_HOME)lstrcpyW(name,L"Home");
 else if(key==VK_END)lstrcpyW(name,L"End");
 else if(key==VK_PAUSE)lstrcpyW(name,L"Pause");
 else if(key==VK_SCROLL)lstrcpyW(name,L"Scroll Lock");
 else if(!GetKeyNameTextW((LONG)(MapVirtualKeyW(key,MAPVK_VK_TO_VSC)<<16),name,COUNT(name)))wsprintfW(name,L"VK %u",key);
 lstrcatW(s,name);
}
static BOOL matchesKey(const GameOptions *g){
 return hud.keyId&&hud.mods==g->modifiers&&hud.key==g->key;
}
static BOOL registerShortcut(const GameOptions *g){
 if(g->enabled&&matchesKey(g)){hud.keyError=0;return TRUE;}
 int next=0;
 if(g->enabled){
  next=hud.keyId==GAME_KEY_A?GAME_KEY_B:GAME_KEY_A;
  // Claim the new shortcut first so a conflict cannot remove the user's old key.
  if(!RegisterHotKey(host,next,g->modifiers|MOD_NOREPEAT,g->key)){
   hud.keyError=GetLastError();return FALSE;
  }
 }
 if(hud.keyId)UnregisterHotKey(host,hud.keyId);
 hud.keyId=next;hud.keyError=0;hud.mods=g->modifiers;hud.key=g->key;
 if(host)SetPropW(host,L"TinyTray.Shortcut",(HANDLE)(INT_PTR)(next?MAKELONG(g->modifiers,g->key):0));
 return TRUE;
}
static void shortcutTip(void){
 WCHAR key[72];
 if(hud.keyId){
  shortcutName(key,hud.mods,hud.key);
  wsprintfW(ni.szTip,L"TinyTray  ·  Оверлей в игре  %s",key);
 }else lstrcpyW(ni.szTip,hud.keyError?L"TinyTray  ·  Выберите другую клавишу оверлея":L"TinyTray  ·  Настройки");
}
static void startShortcut(void){
 if(!registerShortcut(&cfg.game)&&hud.keyError==ERROR_HOTKEY_ALREADY_REGISTERED){
  // A program exiting at sign-in or during an update may still own the key.
  hud.retries=12;SetTimer(host,TIMER_SHORTCUT,5000,NULL);
 }
 shortcutTip();
}
static void retryShortcut(void){
 if(!hud.keyId&&committed.game.enabled&&hud.retries>0&&registerShortcut(&committed.game)){
  shortcutTip();refreshAppTip();
  if(settings)InvalidateRect(settings,NULL,FALSE);
 }
 if(hud.keyId||!committed.game.enabled||--hud.retries<=0){
  KillTimer(host,TIMER_SHORTCUT);hud.retries=0;
 }
}
static LRESULT CALLBACK overlayProc(HWND h,UINT msg,WPARAM w,LPARAM l){
 if(msg==WM_NCHITTEST)return HTTRANSPARENT;
 if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
 if(msg==WM_ERASEBKGND)return 1;
 if(msg==WM_DESTROY && hud.hwnd==h)hud.hwnd=NULL;
 return DefWindowProcW(h,msg,w,l);
}
static void overlayRegister(void){
 WNDCLASSW wc={.lpfnWndProc=overlayProc,.lpszClassName=OVERLAY_CLASS,.hInstance=instance};
 RegisterClassW(&wc);wc.lpszClassName=ALERT_CLASS;RegisterClassW(&wc);
}
static void CALLBACK gameEvent(HWINEVENTHOOK hook,DWORD ev,HWND wnd,LONG obj,LONG child,DWORD tid,DWORD time){
 if(!host||!gameWindow||hud.pending)return;
 if(ev!=EVENT_SYSTEM_FOREGROUND&&(wnd!=gameWindow||obj!=OBJID_WINDOW))return;
 hud.pending=PostMessageW(host,GAME_MOVED,0,0);
}
static void stopGame(void){
 gameWindow=NULL;gamePid=0;
 if(hud.focus)UnhookWinEvent(hud.focus);
 if(hud.move)UnhookWinEvent(hud.move);
 hud.focus=hud.move=NULL;
 if(hud.hwnd)DestroyWindow(hud.hwnd);
 hud.hwnd=NULL;hud.pending=FALSE;
 dropSurface(&hud.pixels);
 if(host&&!cfg.tray.panel)postRefresh();
}
static void shutdownOverlay(void){
 stopGame();
 if(hud.keyId)UnregisterHotKey(host,hud.keyId);
 hud.keyId=0;
}
static BOOL gameClient(HWND window,RECT *result){
 RECT client;
 if(!window||!IsWindowVisible(window)||IsIconic(window)||!GetClientRect(window,&client))return FALSE;
 POINT origin={0,0};
 if(!ClientToScreen(window,&origin))return FALSE;
 OffsetRect(&client,origin.x,origin.y);
 MONITORINFO mi={.cbSize=sizeof(mi)};
 HMONITOR display=MonitorFromRect(&client,MONITOR_DEFAULTTONULL);
 return display&&GetMonitorInfoW(display,&mi)&&IntersectRect(result,&client,&mi.rcMonitor)
   &&result->right-result->left>=96&&result->bottom-result->top>=32;
}
static RECT gameArea(RECT bounds){
 int col=cfg.game.anchor%3;
 int dx=min(cfg.game.offsetX,max(0,bounds.right-bounds.left-96));
 int dy=min(cfg.game.offsetY,max(0,bounds.bottom-bounds.top-32));
 if(col==0)bounds.left+=dx;
 else if(col==2)bounds.right-=dx;
 if(cfg.game.anchor<3)bounds.top+=dy;
 else bounds.bottom-=dy;
 return bounds;
}
static POINT gamePoint(RECT r,int w,int h){
 int col=cfg.game.anchor%3;
 int x=col==0?r.left:col==2?r.right-w:r.left+(r.right-r.left-w)/2;
 if(col==1)x=bound(x+cfg.game.offsetX,r.left,r.right-w);
 int y=cfg.game.anchor<3?r.top:r.bottom-h;
 return (POINT){x,y};
}
static BOOL prepareGameStrip(const Metrics *m,Surface *s,int width,int height,BOOL waiting){
 // Rendering runs entirely on the UI thread. The tray retains its own layout.
 int side=cfg.side,lines=cfg.lines,size=cfg.fontSize,alpha=cfg.opacity;
 cfg.side=0;cfg.lines=cfg.game.rows;cfg.fontSize=cfg.game.fontSize;cfg.opacity=cfg.game.opacity;
 // Keep the requested FPS label visible while the first sample arrives.
 // Never put this placeholder into measurements, charts or the taskbar.
 Metrics pending;
 if(waiting&&m==&data&&!m->fps&&cfg.quality&&cfg.enabled[BLOCK_FPS]&&cfg.show[O_FPS]){
  pending=*m;pending.fps=target&&emptySamples<3?-1:-2;m=&pending;
 }
 BOOL ok=prepare(m,s,(Slot){0,width,height});
 cfg.side=side;cfg.lines=lines;cfg.fontSize=size;cfg.opacity=alpha;
 return ok;
}
static BOOL prepareGame(const Metrics *m,Surface *s,int width,int height){
 return prepareGameStrip(m,s,width,height,TRUE);
}
static void hideGame(void){
 if(hud.hwnd&&IsWindowVisible(hud.hwnd))ShowWindow(hud.hwnd,SW_HIDE);
}
static void updateGame(HWND active,BOOL redraw){
 if(!gameWindow)return;
 DWORD pid=0;
 if(!GetWindowThreadProcessId(gameWindow,&pid)||pid!=gamePid){stopGame();return;}
 RECT r;
 if(active!=gameWindow||!gameClient(gameWindow,&r)){hideGame();return;}
 if(framesWanted()&&cfg.selection!=GAME_PIN){
  syncDisplay(gameWindow);
  // A different foreground program may have become the frame source while away.
  if((DWORD)target!=pid){
   setTarget(pid);
   if(session)traceProcess(pid);
   osFPS();
  }
 }
 r=gameArea(r);
 int w=r.right-r.left,h=r.bottom-r.top;
 BOOL shown=hud.hwnd&&IsWindowVisible(hud.hwnd);
 BOOL paint=redraw||!shown||hud.width!=w||hud.height!=h;
 if(paint){
  if(!prepareGame(&data,&hud.pixels,w,h)){hideGame();return;}
  hud.width=w;hud.height=h;
 }
 if(!hud.hwnd){
  hud.hwnd=CreateWindowExW(WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,
     OVERLAY_CLASS,L"TinyTray",WS_POPUP,0,0,1,1,NULL,NULL,instance,NULL);
  if(!hud.hwnd)return;
 }
 POINT pos=gamePoint(r,hud.pixels.w,hud.pixels.h);
 if(alertOverlaps(pos,hud.pixels.w,hud.pixels.h)){hideGame();return;}
 if(paint){
  POINT src={0};
  SIZE size={hud.pixels.w,hud.pixels.h};
  BLENDFUNCTION blendFn={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
  if(!UpdateLayeredWindow(hud.hwnd,NULL,&pos,&size,hud.pixels.dc,&src,0,&blendFn,ULW_ALPHA)){
   hideGame();return;
  }
 }
 if(!shown||!paint||GetWindow(gameWindow,GW_HWNDPREV)==NULL)
  SetWindowPos(hud.hwnd,HWND_TOPMOST,pos.x,pos.y,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_SHOWWINDOW);
}
static void toggleGame(HWND active){
 if(active==gameWindow&&gameWindow){stopGame();return;}
 RECT client;
 if(shellWindow(active)||!gameClient(active,&client))return;
 DWORD pid=0,tid=GetWindowThreadProcessId(active,&pid);
 if(!pid||!tid)return;
 stopGame();gameWindow=active;gamePid=pid;
 hud.focus=SetWinEventHook(EVENT_SYSTEM_FOREGROUND,EVENT_SYSTEM_FOREGROUND,NULL,gameEvent,0,0,WINEVENT_OUTOFCONTEXT);
 hud.move=SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE,EVENT_OBJECT_LOCATIONCHANGE,NULL,gameEvent,pid,tid,WINEVENT_OUTOFCONTEXT);
 if(!cfg.tray.panel)postRefresh();
 updateGame(active,TRUE);
}
