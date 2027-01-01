// An independent click-through top-level strip. It never shows, re-parents or
// moves the shell taskbar and never changes the foreground game or F3 binding.
static struct {HWND hwnd;Surface pixels;RECT bounds;int example;BOOL limitExample;} alertView;
static BOOL alertOverlaps(POINT pos,int w,int h){
 RECT box={pos.x,pos.y,pos.x+w,pos.y+h},cross;
 return alertView.hwnd&&IntersectRect(&cross,&box,&alertView.bounds);
}
static void closeAlertView(void){
 if(alertView.hwnd)DestroyWindow(alertView.hwnd);
 alertView.hwnd=NULL;SetRectEmpty(&alertView.bounds);dropSurface(&alertView.pixels);
}
static void endAlertDemo(void){
 if(!alertDemoUntil)return;
 alertDemoUntil=0;closeAlertView();postRefresh();
}
// Demonstrations use their own metrics. They never enter live history.
static int releaseValue(int i){
 int gap=max(1,cfg.alerts.margin[i]);
 return cfg.alerts.limit[i]+(i==TI_FPS?gap:-gap);
}
static Metrics alertExample(int metric,int level,BOOL fixed){
 Metrics m=example(FALSE);
 int step=cfg.alerts.steps[metric][level-1],peak=cfg.alerts.steps[metric][2];
 int v=min(20,max(0,100-peak))+step;
 if(fixed){
  v=cfg.alerts.limit[metric];
  if(level==2)v=(v+releaseValue(metric)+(metric!=TI_FPS))/2;
  if(level==3)v=releaseValue(metric);
 }else if(metric==TI_CPU_TEMP||metric==TI_GPU_TEMP)v=(metric==TI_CPU_TEMP?48:43)+step;
 else if(metric==TI_FPS)v=max(1,144*(100-step)/100);
 switch(metric){
 case TI_CPU:m.cpu=v;m.peak=max(m.peak,m.cpu);break;
 case TI_PEAK:m.cpu=min(15,v);m.peak=v;break;
 case TI_CPU_TEMP:m.cpuTemp=v;break;
 case TI_GPU:m.gpu=v;break;
 case TI_GPU_TEMP:m.gpuTemp=v;break;
 case TI_RAM:m.ramPct=v;m.ram=MulDiv(v,m.ramTotal,100);break;
 case TI_VRAM:m.vram=MulDiv(v,m.vramTotal,100);break;
 case TI_FPS:m.fps=v;m.low=max(1,v-3);m.high=v+4;break;
 }
 if(metric==TI_GPU||metric==TI_RAM)
  pushLoad(&m.loads[metric==TI_GPU?PLOT_GPU:PLOT_RAM],LOAD_CAPACITY-1,v);
 if(metric==TI_FPS){
  m.values[m.count-1]=m.fps;m.lows[m.count-1]=m.low;
 }
 if(!fixed)m.level[metric]=(BYTE)level;
 return m;
}
// Triggers can be armed even with all normal display modes disabled. Include
// the cause in this temporary strip without modifying the saved composition.
static void includeCauses(unsigned bits){
 static const int first[]={O_FPS,O_CPU,O_GPU,O_USEDMEM,O_LABEL};
 unsigned groups=alertGroups(bits);
 if(cfg.alerts.onlyBlocks)for(int k=0;k<BLOCKS;k++)if(!(groups&(1u<<k)))cfg.enabled[k]=0;
 for(int k=0;k<BLOCKS;k++)if((groups&(1u<<k))&&!cfg.enabled[k]){
  cfg.enabled[k]=1;
  for(int j=first[k];j<first[k+1];j++)cfg.show[j]=0;
  if(k>=BLOCK_GPU)cfg.plots[k-BLOCK_GPU].enabled=0;
 }
 if(bits&TI_BIT(TI_FPS)){cfg.show[O_FPS]=1;if(!cfg.quality)cfg.quality=QUALITY_OS;}
 if(bits&TI_BIT(TI_CPU))cfg.show[O_CPU]=1;
 if(bits&TI_BIT(TI_PEAK))cfg.show[O_PEAK]=1;
 if(bits&TI_BIT(TI_GPU))cfg.show[O_GPU]=1;
 if(bits&TI_BIT(TI_CPU_TEMP))cfg.show[O_CPUTEMP]=1;
 if(bits&TI_BIT(TI_GPU_TEMP))cfg.show[O_GPUTEMP]=1;
 if(bits&TI_BIT(TI_VRAM))cfg.show[O_USEDVRAM]=1;
 if((bits&TI_BIT(TI_RAM))&&!cfg.show[O_USEDMEM])cfg.show[O_MEMPERCENT]=1;
}
static RECT alertScreen(void){
 MONITORINFO mi={.cbSize=sizeof(mi)};
 HMONITOR display=cfg.alerts.place==ALERT_TOP?MonitorFromWindow(GetForegroundWindow(),MONITOR_DEFAULTTOPRIMARY):
    MonitorFromPoint((POINT){0,0},MONITOR_DEFAULTTOPRIMARY);
 if(GetMonitorInfoW(display,&mi))return mi.rcMonitor;
 return (RECT){0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
}
static Slot alertSlot(int width){
 BOOL right=cfg.alerts.place==ALERT_RIGHT;
 Slot s=slotAtSide(cfg.limit,right==cfg.side?cfg.dx:0,right);
 // Left-aligned Start can have no left slot. The transient strip is still
 // allowed at the requested edge of the desktop, unlike a taskbar child.
 if(s.alignRight!=right||s.right-s.left<96||s.left<0||s.right>width){
  int room=cfg.limit?min(width-20,max(96,cfg.limit)):width-20;
  s.left=right?width-10-room:10;s.right=s.left+room;s.alignRight=right;
 }
 if(s.height<16||s.height>180)s.height=MulDiv(48,GetDpiForSystem(),96)-2;
 return s;
}
static POINT alertPoint(RECT screen,Slot area,int w,int h){
 POINT pos;
 if(cfg.alerts.place==ALERT_TOP){
  int dx=cfg.game.anchor%3==1?cfg.game.offsetX:0;
  pos=(POINT){screen.left+(screen.right-screen.left-w)/2+dx,screen.top+cfg.game.offsetY};
 }else{
  pos=trayPoint(area,w,h);
  pos.x+=screen.left;pos.y+=screen.bottom-area.height-2;
 }
 pos.x=bound(pos.x,screen.left,screen.right-w);
 pos.y=bound(pos.y,screen.top,screen.bottom-h);
 return pos;
}
static BOOL prepareAlert(const Metrics *m,unsigned causes,Surface *s,RECT screen,Slot area){
 Config before=cfg;
 includeCauses(causes);
 BOOL ok=cfg.alerts.place==ALERT_TOP?
  prepareGameStrip(m,s,screen.right-screen.left,screen.bottom-screen.top,FALSE):prepare(m,s,area);
 cfg=before;return ok;
}
static BOOL paintAlert(void){
 RECT screen=alertScreen();
 Slot area=alertSlot(screen.right-screen.left);
 Surface *s=&alertView.pixels;
 Metrics demo;unsigned causes=activeAlertBits();
 if(alertDemoUntil){
  demo=alertExample(alertView.example,alertView.limitExample?1:3,alertView.limitExample);causes=TI_BIT(alertView.example);
 }
 if(!prepareAlert(alertDemoUntil?&demo:&data,causes,s,screen,area))return FALSE;
 POINT pos=alertPoint(screen,area,s->w,s->h),src={0};
 SIZE size={s->w,s->h};
 BLENDFUNCTION bf={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
 if(!alertView.hwnd)alertView.hwnd=CreateWindowExW(
   WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,
   ALERT_CLASS,L"TinyTray",WS_POPUP,0,0,1,1,NULL,NULL,instance,NULL);
 if(!alertView.hwnd||!UpdateLayeredWindow(alertView.hwnd,NULL,&pos,&size,s->dc,&src,0,&bf,ULW_ALPHA))return FALSE;
 alertView.bounds=(RECT){pos.x,pos.y,pos.x+s->w,pos.y+s->h};
 return SetWindowPos(alertView.hwnd,HWND_TOPMOST,pos.x,pos.y,0,0,SWP_NOACTIVATE|SWP_NOSIZE|SWP_SHOWWINDOW);
}
static void syncAlertView(void){
 if(!activeAlertBits()&&!alertDemoUntil){if(alertView.hwnd)closeAlertView();return;}
 if(!paintAlert())closeAlertView();
}
