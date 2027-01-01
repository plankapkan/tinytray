// Use the very same layout, text, frame graph and alpha as both live surfaces.
static RECT previewBounds(void){
 RECT r={0};
 if(gameWindow&&gameClient(gameWindow,&r))return r;
 MONITORINFO mi={.cbSize=sizeof(mi)};
 if(GetMonitorInfoW(MonitorFromWindow(settings,MONITOR_DEFAULTTOPRIMARY),&mi))return mi.rcMonitor;
 return (RECT){0,0,GetSystemMetrics(SM_CXSCREEN),GetSystemMetrics(SM_CYSCREEN)};
}
static BOOL preparePreview(const Metrics *m,Surface *s,RECT bounds,Slot tray){
 if(!previewInGame())return prepare(m,s,tray);
 RECT r=gameArea(bounds);
 return prepareGame(m,s,r.right-r.left,r.bottom-r.top);
}
static void closeSample(void){
 HWND sample=ui.sampleWindow;ui.sampleWindow=NULL;
 if(sample)DestroyWindow(sample);
}
// Explicit opt-in, owned by settings. Never changes the selected game or hotkey.
static BOOL updateSample(void){
 if(!ui.exampleVisible||!settings||!previewInGame())return FALSE;
 RECT r=gameArea(previewBounds());
 Surface *s=&ui.preview;
 POINT pt=gamePoint(r,s->w,s->h),src={0};
 SIZE size={s->w,s->h};
 BLENDFUNCTION blendFn={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
 if(!ui.sampleWindow)ui.sampleWindow=CreateWindowExW(
  WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TOPMOST,
  OVERLAY_CLASS,L"TinyTray · Пример",WS_POPUP,0,0,1,1,settings,NULL,instance,NULL);
 if(!ui.sampleWindow||!UpdateLayeredWindow(ui.sampleWindow,NULL,&pt,&size,s->dc,&src,0,&blendFn,ULW_ALPHA)){
  closeSample();return FALSE;
 }
 ShowWindow(ui.sampleWindow,SW_SHOWNOACTIVATE);return TRUE;
}
static void blendSample(const Surface *s,int x,int y,int w,int h){
 if(w<1||h<1)return;
 int point=SaveDC(ui.dc);SetMapMode(ui.dc,MM_TEXT);
 BLENDFUNCTION bf={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
 if((w<s->w||h<s->h)&&scaleSurface(&ui.scaled,s,w,h))s=&ui.scaled;
 AlphaBlend(ui.dc,x,y,w,h,s->dc,0,0,s->w,s->h,bf);
 RestoreDC(ui.dc,point);
}
static SIZE sampleSize(const Surface *s,int maxW,int maxH){
 int w=s->w,h=s->h;
 if(w>maxW){h=max(1,MulDiv(h,maxW,w));w=maxW;}
 if(h>maxH){w=max(1,MulDiv(w,maxH,h));h=maxH;}
 return (SIZE){w,h};
}
static int relativePosition(int span,int pos,int maxPos){
 return maxPos>0?MulDiv(bound(pos,0,maxPos),span,maxPos):span/2;
}
static BOOL sameGeometry(RECT bounds,Slot tray,Slot base){
 return EqualRect(&ui.bounds,&bounds)&&!memcmp(&ui.tray,&tray,sizeof tray)&&!memcmp(&ui.baseTray,&base,sizeof base);
}
static void syncPreviewBounds(void){
 if(!settings||IsIconic(settings)||ui.page==PG_FANS)return;
 if(ui.page==PG_ALERTS){
  RECT screen=alertScreen();Slot area=alertSlot(screen.right-screen.left);
  if(!EqualRect(&ui.bounds,&screen)||memcmp(&ui.tray,&area,sizeof area))invalidateUI();
  return;
 }
 if(!sameGeometry(previewBounds(),slot(),slotAt(0,0)))invalidateUI();
}
static void prepareStrip(const Metrics *m,Surface *s){
 if(!preparePreview(m,s,ui.bounds,ui.tray))dropSurface(s);
}
static int stripZoom(const Surface *s){
 if(!s->dc)return 1000;
 int width=sc(UI_R-UI_X-126-54),height=sc(ROW_H-11-(previewInGame()?6:0));
 return min(1000,min(width*1000/s->w,height*1000/s->h));
}
static void updateStrips(void){
 RECT bounds=previewBounds();Slot tray=slot(),base=slotAt(0,0);
 BOOL changed=!ui.sampleValid||ui.wasGame!=previewInGame()||
  memcmp(&ui.sampleConfig,&cfg,sizeof cfg)||!sameGeometry(bounds,tray,base);
 if(changed){
  ui.sampleConfig=cfg;ui.bounds=bounds;ui.tray=tray;ui.baseTray=base;ui.wasGame=previewInGame();
  Metrics model=example(FALSE);prepareStrip(&model,&ui.preview);
  model=example(TRUE);prepareStrip(&model,&ui.generated);
  ui.exampleVisible=ui.preview.dc!=NULL;ui.sampleValid=TRUE;
  if(!ui.exampleVisible&&traySample){traySample=FALSE;postRefresh();}
  if(ui.sampleWindow&&!updateSample())closeSample();
  if(ui.previewOnly)invalidateUI();
 }
 if(changed||memcmp(&data,&ui.liveData,sizeof data)){
  ui.liveData=data;prepareStrip(&data,&ui.live);
 }
 // Keep a single preview scale. A shorter live line must not make its font
 // appear larger than the simulated game data in the following rows.
 int scale=min(stripZoom(&ui.preview),stripZoom(&ui.generated));
 if(ui.previewOnly&&scale!=ui.zoom)invalidateUI();
 ui.zoom=scale;
}
static void previewRow(int i){
 int top=ROW_TOP+ROW_H*i;
 int x=UI_X+126,w=UI_R-x;
 BOOL game=previewInGame();
 Surface *s=i==1?&ui.preview:i==2?&ui.generated:&ui.live;
 BOOL visible=s->dc!=NULL;
 box(UI_X,top,UI_R-UI_X,ROW_H-1,0,UI_BG);
 if(i==0)box(UI_X+1,top+21,7,7,4,visible?UI_ACCENT:UI_LOW);
 txt(U_SM_BOLD,UI_X+(i?0:15),top,122,ROW_H-1,i?UI_SUB:UI_ACCENT,
     i==0?L"Сейчас":i==1?L"Образец":L"С генерацией",DT_LEFT);
 box(x,top+2,w,ROW_H-5,6,UI_CARD);
 if(!visible||(i==2&&(!shownFrameMode()||!cfg.show[O_FG]))){
  txt(U_SMALL,x+13,top,w-26,ROW_H,UI_SUB,i==0?L"Нет текущих данных":
   i==2&&(!shownFrameMode()||!cfg.show[O_FG])?L"Отображение генерации выключено":L"Выберите показатели для отображения",DT_LEFT);
  return;
 }
 int width=sc(w-24),height=sc(ROW_H-11);
 int zoom=min(ui.zoom,stripZoom(s));
 SIZE size={max(1,MulDiv(s->w,zoom,1000)),max(1,MulDiv(s->h,zoom,1000))};
 int dx=width-size.cx,dy=height-size.cy;
 int left=sc(x+12),y=sc(top+5);
 if(game){
  RECT bounds=ui.bounds;
  POINT pt=gamePoint(gameArea(bounds),s->w,s->h);
  left+=relativePosition(dx,pt.x-bounds.left,bounds.right-bounds.left-s->w);
  y+=relativePosition(dy,pt.y-bounds.top,bounds.bottom-bounds.top-s->h);
 }else{
  POINT pt=trayPoint(ui.tray,s->w,s->h);
  int start=ui.baseTray.left;
  int shift=ui.baseTray.alignRight?ui.baseTray.right-pt.x-s->w:pt.x-start;
  // Preserve the side even when the real tray has only a few spare pixels.
  int space=max(400,ui.baseTray.right-start-s->w);
  int offset=shift<0?max(-sc(10),shift):relativePosition(dx,shift,space);
  left+=ui.tray.alignRight?dx-offset:offset;
  y+=relativePosition(dy,pt.y,ui.tray.height+2-s->h);
 }
 blendSample(s,left,y,size.cx,size.cy);
}
static void drawPreview(void){
 updateStrips();
 if(ui.previewOnly){previewRow(0);return;}
 box(0,NAV_H,UI_W,PREVIEW_HEIGHT-NAV_H,0,UI_BG);
 for(int i=0;i<3;i++)previewRow(i);
 rule(0,PREVIEW_HEIGHT-1,UI_W);
}
static void dropPreviews(void){
 closeSample();dropSurface(&ui.scaled);dropSurface(&ui.preview);
 dropSurface(&ui.generated);dropSurface(&ui.live);dropSurface(&ui.style);
 for(int i=0;i<TI_COUNT;i++)dropSurface(&ui.numbers[i]);
 dropSurface(&ui.buffer);
}
