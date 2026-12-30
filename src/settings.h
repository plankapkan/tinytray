#include "ui-base.h"
#include "ui-fonts.h"
#include "ui-pages.h"
#define PREVIEW_HEIGHT 127
static void drawPreview(void){
 box(0,0,UI_W,PREVIEW_HEIGHT,0,UI_PANEL);
 lineText(U_MED,27,15,144,UI_FG,L"Предпросмотр");
 const WCHAR *targets[]={L"Панель задач",L"В игре"};
 segments(A_PREVIEW,177,9,248,36,targets,2,previewInGame());
 const WCHAR *modes[]={L"Сейчас",L"Образец",L"С генерацией"};
 segments(A_DEMO,UI_W-391,9,365,36,modes,3,ui.demo);
 int px=25,py=53,pw=UI_W-50,ph=60;
 outline(px,py,pw,ph,7,UI_EDGE,RGB(39,44,52));
 // The preview has a fine checker so that zero background opacity is visible.
 if(ui.page==PG_LOOK||ui.page==PG_COLOR||previewInGame()){
  for(int j=0;j<5;j++)for(int k=j%2;k<92;k+=2)
   box(px+3+k*12,py+2+j*11,12,11,0,RGB(51,58,68));
 }
 Metrics model;if(ui.demo)model=example(ui.demo==2);
 const Metrics *metrics=ui.demo?&model:&data;
 BOOL visible=previewInGame()?
  prepareGame(metrics,&ui.preview,max(96,GetSystemMetrics(SM_CXSCREEN)-(cfg.game.anchor%3==1?0:cfg.game.offsetX)),220):
  prepare(metrics,&ui.preview,slot());
 if(!visible){
  txt(U_TEXT,px,py,pw,ph,UI_SUB,ui.demo?L"Выберите хотя бы один показатель.":L"Пока нет данных. Выберите «Образец», чтобы настроить оформление.",DT_CENTER);
 }else{
  int maxW=sc(pw-20),maxH=sc(ph-6),a=ui.preview.w,b=ui.preview.h;
  if(a>maxW){b=MulDiv(b,maxW,a);a=maxW;}
  if(b>maxH){a=MulDiv(a,maxH,b);b=maxH;}
  int x=sc(px)+(sc(pw)-a)/2,y=sc(py)+(sc(ph)-b)/2;
  int point=SaveDC(ui.dc);SetMapMode(ui.dc,MM_TEXT);
  BLENDFUNCTION bf={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
  const Surface *image=&ui.preview;
  if((a<image->w||b<image->h)&&scaleSurface(&ui.scaled,image,a,b))image=&ui.scaled;
  AlphaBlend(ui.dc,x,y,a,b,image->dc,0,0,image->w,image->h,bf);RestoreDC(ui.dc,point);
  WCHAR status[140];wsprintfW(status,L"%d × %d пкс   ·   %s",ui.preview.w,ui.preview.h,ui.demo?L"Пример данных":L"Текущие показания");
  lineText(U_SMALL,446,15,312,UI_SUB,status);
 }
 rule(0,PREVIEW_HEIGHT-1,UI_W);
}
static void navigation(void){
 box(0,PREVIEW_HEIGHT,231,UI_BOTTOM-PREVIEW_HEIGHT,0,UI_PANEL);
 box(231,PREVIEW_HEIGHT,1,UI_BOTTOM-PREVIEW_HEIGHT,0,UI_EDGE);
 const int order[]={PG_METERS,PG_GAME,PG_PLACE,PG_LOOK,PG_FONTS,PG_COLOR,PG_PLOTS,PG_INPUT,PG_PROFILES};
 int y=137;
 for(int k=0;k<COUNT(order);k++){
  int i=order[k],id=A_TAB+i,h=i==PG_GAME?58:38;
  BOOL selected=ui.page==i;
  if(selected||isHot(id))box(13,y,205,h,7,selected?UI_ACCENT:UI_CARD);
  txt(U_ICON,22,y,28,h,selected?UI_LIME:UI_SUB,pageIcons[i],DT_CENTER);
  txt(selected?U_MED:U_TEXT,58,y+(i==PG_GAME?6:0),i==PG_GAME?128:151,i==PG_GAME?23:h,
      selected?UI_LIME:UI_FG,pages[i],DT_LEFT);
  hit(id,13,y,i==PG_GAME?168:205,h);
  if(i==PG_GAME){
   WCHAR key[72];shortcutName(key,cfg.game.modifiers,cfg.game.key);
   BOOL conflict=hud.keyError&&!matchesKey(&cfg.game)&&cfg.game.key==ui.before.game.key&&
                 cfg.game.modifiers==ui.before.game.modifiers;
   txt(U_SMALL,58,y+29,122,22,conflict&&cfg.game.enabled?UI_WARN:UI_SUB,
       !cfg.game.enabled?L"Выключен":conflict?L"Клавиша занята":key,DT_LEFT);
   if(isHot(A_QUICK_BIND))box(182,y+13,32,32,6,UI_HOVER);
   txt(U_ICON,181,y,35,h,isHot(A_QUICK_BIND)?UI_FG:UI_LIME,L"\uE70F",DT_CENTER);
   hit(A_QUICK_BIND,181,y,37,h);
  }
  y+=h+2;
 }
 rule(21,523,189);
 lineText(U_SM_BOLD,22,530,186,UI_SUB,L"Панель задач");
 const WCHAR *places[]={L"У «Пуска»",L"У часов"};
 segments(A_QUICK_LEFT,16,557,199,37,places,2,cfg.side);
 if(isHot(A_QUICK_CLEAR))box(15,599,201,35,6,UI_LIFT);
 txt(U_TEXT,22,599,151,35,UI_FG,L"Прозрачный фон",DT_LEFT);
 sw(A_QUICK_CLEAR,174,607,!cfg.opacity);hit(A_QUICK_CLEAR,15,599,201,35);
}
static void drawFocus(void){
 if(ui.keyboard&&ui.focus){
  Hit a=which(ui.focus);
  if(a.id&&(!ui.previewOnly||a.y<PREVIEW_HEIGHT)){
   RECT rc={a.x,a.y,a.x+a.w,a.y+a.h};SetTextColor(ui.dc,UI_FG);DrawFocusRect(ui.dc,&rc);
  }
 }
}
static void drawSettingsPart(BOOL previewOnly){
 int w=sc(UI_W),h=sc(UI_H);
 if(previewOnly&&(!ui.buffer.dc||ui.buffer.w!=w||ui.buffer.h!=h))previewOnly=FALSE;
 if(!surface(&ui.buffer,w,h))return;
 ui.dc=ui.buffer.dc;
 ui.previewOnly=previewOnly;
 if(!previewOnly)ui.count=0;
 int saved=SaveDC(ui.dc);
 SetMapMode(ui.dc,MM_ANISOTROPIC);SetWindowExtEx(ui.dc,UI_W,UI_H,NULL);SetViewportExtEx(ui.dc,w,h,NULL);
 drawPreview();
 if(previewOnly){
  drawFocus();RestoreDC(ui.dc,saved);ui.previewOnly=FALSE;return;
 }
 box(231,PREVIEW_HEIGHT,UI_W-231,UI_BOTTOM-PREVIEW_HEIGHT,0,UI_BG);
 navigation();
 switch(ui.page){
 case PG_METERS:pageMeters();break;case PG_FONTS:pageFonts();break;case PG_LOOK:pageLook();break;
 case PG_COLOR:pageColor();break;case PG_PLOTS:pagePlots();break;
 case PG_PLACE:pagePlace();break;case PG_INPUT:pageInput();break;case PG_PROFILES:pageProfiles();break;case PG_GAME:pageGame();break;
 }
 box(0,UI_BOTTOM,UI_W,UI_H-UI_BOTTOM,0,UI_PANEL);rule(0,UI_BOTTOM,UI_W);
 button(A_EXPORT,25,UI_BOTTOM+16,164,39,L"Экспорт профиля…",FALSE);
 button(A_LOAD,199,UI_BOTTOM+16,164,39,L"Импорт профиля…",FALSE);
 BOOL changed=memcmp(&cfg,&ui.before,sizeof cfg)!=0;
 if(ui.notice[0]){
  RECT r={381,UI_BOTTOM+10,841,UI_BOTTOM+61};
  HGDIOBJ old=SelectObject(ui.dc,ui.fonts[U_SMALL]);SetTextColor(ui.dc,UI_LIME);
  RECT bounds=r;DrawTextW(ui.dc,ui.notice,-1,&bounds,DT_LEFT|DT_WORDBREAK|DT_CALCRECT|DT_NOPREFIX);
  r.top+=max(0,(r.bottom-bounds.bottom)/2);
  DrawTextW(ui.dc,ui.notice,-1,&r,DT_LEFT|DT_WORDBREAK|DT_NOPREFIX);SelectObject(ui.dc,old);
 }else lineText(U_SMALL,381,UI_BOTTOM+23,460,changed?UI_LIME:UI_SUB,
  changed?L"Изменения ещё не сохранены.":L"Esc — отмена    ·    Tab — переход    ·    ← → — настройка");
 button(A_CANCEL,UI_W-302,UI_BOTTOM+16,122,39,L"Отмена",FALSE);
 button(A_SAVE,UI_W-167,UI_BOTTOM+16,141,39,L"Сохранить",TRUE);
 drawFocus();RestoreDC(ui.dc,saved);
}
static void drawSettings(void){drawSettingsPart(FALSE);}
static int popup(int id,const WCHAR **items,int count,int selected){
 Hit a=which(id);POINT p={sc(a.x),sc(a.y+a.h)};ClientToScreen(settings,&p);
 HMENU menu=CreatePopupMenu();
 for(int i=0;i<count;i++)AppendMenuW(menu,(i==selected?MF_CHECKED:0)|MF_STRING,i+1,items[i]);
 int n=TrackPopupMenu(menu,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,settings,NULL);
 DestroyMenu(menu);return n-1;
}
static void selectApplication(int id){
 appCount=0;EnumWindows(listApp,0);
 if(!appCount){lstrcpyW(ui.notice,L"Нет открытых приложений для выбора.");return;}
 const WCHAR *items[64];int selected=-1;
 for(int k=0;k<appCount;k++){
  items[k]=apps[k].name;
  if(!lstrcmpiW(items[k],cfg.application))selected=k;
 }
 int choice=popup(id,items,appCount,selected);
 if(choice>=0){
  cfg.selection=GAME_PIN;lstrcpynW(cfg.application,apps[choice].name,COUNT(cfg.application));
 }
}
static void profileFile(BOOL write){
 WCHAR path[MAX_PATH]={0};
 OPENFILENAMEW dialog={.lStructSize=sizeof(dialog),.hwndOwner=settings,.lpstrFile=path,.nMaxFile=COUNT(path),
  .lpstrFilter=L"Профиль TinyTray (*.tinytray)\0*.tinytray\0\0",.lpstrDefExt=L"tinytray",
  .Flags=OFN_EXPLORER|OFN_NOCHANGEDIR|OFN_PATHMUSTEXIST|(write?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST)};
 if(write)lstrcpyW(path,L"Мой профиль.tinytray");
 if(!(write?GetSaveFileNameW(&dialog):GetOpenFileNameW(&dialog)))return;
 HANDLE file=CreateFileW(path,write?GENERIC_WRITE:GENERIC_READ,FILE_SHARE_READ,NULL,write?CREATE_ALWAYS:OPEN_EXISTING,0,NULL);
 BOOL ok=FALSE;
 if(file!=INVALID_HANDLE_VALUE){
  DWORD n=0;
  if(write){
   Config clean=cleanProfile(&cfg);
   ok=WriteFile(file,&clean,sizeof clean,&n,NULL)&&n==sizeof clean;
  }
  else{
   Config tmp={0};
   ok=GetFileSize(file,NULL)<=sizeof tmp && ReadFile(file,&tmp,sizeof tmp,&n,NULL)&&decodeConfig(&tmp,n,FALSE);
   if(ok){
    cfg=cleanProfile(&tmp);ui.demo=1;
    if(ui.page==PG_FONTS){ui.fontScope=lstrcmpiW(cfg.face,cfg.titleFace)?2:0;selectCurrentFace();}
   }
  }
  CloseHandle(file);
 }
 if(ok)lstrcpyW(ui.notice,write?L"Профиль записан в файл.":L"Профиль открыт. Нажмите «Сохранить», чтобы применить.");
 else MessageBoxW(settings,write?L"Не удалось сохранить файл.":L"Не удалось открыть этот профиль TinyTray.",L"TinyTray",MB_OK|MB_ICONWARNING);
}
static void cancelSettings(void){
 cfg=ui.before;DestroyWindow(settings);postRefresh();
}
static void acceptGameKey(int mods,int key){
 if(!gameKeyAllowed(mods,key)){
  lstrcpyW(ui.notice,L"Выберите другую клавишу. Для букв и цифр добавьте Ctrl или Alt.");
 }else{
  ui.recording=FALSE;
  cfg.game.enabled=1;cfg.game.modifiers=mods;cfg.game.key=key;
  lstrcpyW(ui.notice,L"Новое сочетание начнёт действовать после сохранения.");
 }
 invalidateUI();
}
static void shortcutPressed(void){
 HWND active=GetForegroundWindow();
 if(settings&&active==settings){
  if(ui.recording)acceptGameKey(hud.mods,hud.key);
  else{lstrcpyW(ui.notice,L"Переключитесь в игру и нажмите сочетание там.");invalidateUI();}
  return;
 }
 if(!menuBusy)toggleGame(active);
}
static void saveSettings(void){
 if(!framesWanted()&&!wantedSensors(&cfg)){
  lstrcpyW(ui.notice,L"Включите хотя бы один показатель или скройте строку через меню.");return;
 }
 if(!registerShortcut(&cfg.game)){
  ui.page=PG_GAME;ui.previewTarget=2;
  lstrcpyW(ui.notice,L"Windows не приняла сочетание. Задайте другое или выключите его.");
  return;
 }
 if(!applyConfig(TRUE)){
  registerShortcut(&ui.before.game);
  return;
 }
 if(host&&settings){
  if(!cfg.game.enabled)stopGame();
  shortcutTip();Shell_NotifyIconW(NIM_MODIFY,&ni);
  DestroyWindow(settings);
 }
}
static void showPage(int page){
 ui.page=page;ui.wheel=ui.wheelTarget=0;
 if(page==PG_GAME)ui.previewTarget=2;
 if(page==PG_PLACE)ui.previewTarget=1;
 if(page==PG_FONTS){initFamilies();selectCurrentFace();}
}
static void act(int id){
 if(!id||ui.modal)return;
 ui.notice[0]=0;ui.modal=1;
 if(id!=A_GAME_BIND)ui.recording=FALSE;
 if(id>=A_TAB&&id<A_TAB+PG_COUNT)showPage(id-A_TAB);
 else if(id==A_PREVIEW||id==A_PREVIEW_GAME)ui.previewTarget=id==A_PREVIEW_GAME?2:1;
 else if(id==A_QUICK_BIND){showPage(PG_GAME);ui.recording=TRUE;ui.focus=A_GAME_BIND;}
 else if(id==A_GO_INPUT){showPage(PG_INPUT);ui.focus=A_TAB+PG_INPUT;}
 else if(id>=A_DEMO&&id<A_DEMO+3)ui.demo=id-A_DEMO;
 else if(id>=A_FAMILY&&id<A_FAMILY+VISIBLE_FACES)selectFace(ui.fontTop+id-A_FAMILY,FALSE);
 else if(id>=A_SCOPE&&id<A_SCOPE+3){ui.fontScope=id-A_SCOPE;selectCurrentFace();}
 else if(id>=A_TITLEWT&&id<A_TITLEWT+4){cfg.titleWeight=weights[id-A_TITLEWT];cfg.show[O_BOLD]=cfg.titleWeight>=600;}
 else if(id>=A_VALUEWT&&id<A_VALUEWT+4){cfg.valueWeight=weights[id-A_VALUEWT];cfg.show[O_BOLDVALUE]=cfg.valueWeight>=600;}
 else if(id>=A_PICK&&id<A_PICK+4)ui.selected=id-A_PICK;
 else if(id>=A_TOGGLE&&id<A_TOGGLE+4){
  int block=id-A_TOGGLE;ui.selected=block;
  if(block==BLOCK_FPS&&cfg.quality==QUALITY_OFF){cfg.quality=QUALITY_OS;cfg.enabled[block]=1;}
  else cfg.enabled[block]^=1;
 }else if((id>=A_UP&&id<A_UP+4)||(id>=A_DOWN&&id<A_DOWN+4)){
  int delta=id>=A_DOWN?1:-1,k=id-(delta>0?A_DOWN:A_UP);
  for(int i=0;i<4;i++)if(cfg.order[i]==k&&i+delta>=0&&i+delta<4){
   cfg.order[i]=cfg.order[i+delta];cfg.order[i+delta]=k;ui.selected=k;break;
  }
 }else if(id>=A_OPTION&&id<A_OPTION+OPTIONS)cfg.show[id-A_OPTION]^=1;
 else if(id>=A_COLOR&&id<A_COLOR+COLORS){
  static COLORREF custom[16];
  CHOOSECOLORW choice={.lStructSize=sizeof choice,.hwndOwner=settings,.rgbResult=cfg.color[id-A_COLOR],
    .lpCustColors=custom,.Flags=CC_RGBINIT|CC_FULLOPEN};
  if(ChooseColorW(&choice))cfg.color[id-A_COLOR]=choice.rgbResult;
 }else if((id>=A_SIDE&&id<A_SIDE+2)||id==A_QUICK_LEFT||id==A_QUICK_RIGHT){
  int side=id==A_SIDE+1||id==A_QUICK_RIGHT;
  if(side!=cfg.side){cfg.side=side;cfg.dx=cfg.dy=0;cfg.limit=0;}
  ui.previewTarget=1;
 }
 else if(id>=A_LINES&&id<A_LINES+3){cfg.lines=id-A_LINES;ui.previewTarget=1;}
 else if(id>=A_GAME_ROWS&&id<A_GAME_ROWS+2){cfg.game.rows=1+id-A_GAME_ROWS;ui.previewTarget=2;}
 else if(id>=A_ANCHOR&&id<A_ANCHOR+6){
  cfg.game.anchor=id-A_ANCHOR;ui.previewTarget=2;
  if(cfg.game.anchor%3!=1&&cfg.game.offsetX<0)cfg.game.offsetX=-cfg.game.offsetX;
 }
 else if(id>=A_SOURCE&&id<A_SOURCE+3){
  cfg.quality=id-A_SOURCE;if(cfg.quality)cfg.enabled[BLOCK_FPS]=1;
 }else if(id==A_PICKAPP||id==A_TARGET+2)selectApplication(id);
 else if(id==A_TARGET||id==A_TARGET+1)cfg.selection=id-A_TARGET;
 else if(id>=A_PRESET&&id<A_PRESET+3){
  Config c=preset(id-A_PRESET);
  c.game=cfg.game;
  c.side=cfg.side;c.dx=cfg.dx;c.dy=cfg.dy;c.lines=cfg.lines;c.limit=cfg.limit;
  c.quality=cfg.quality;c.selection=cfg.selection;lstrcpyW(c.application,cfg.application);
  cfg=c;ui.demo=1;lstrcpyW(ui.notice,L"Профиль выбран. Нажмите «Сохранить», чтобы применить.");
 }else{
 switch(id){
 case A_GAME_ENABLE:cfg.game.enabled^=1;break;
 case A_GAME_BIND:ui.recording=!ui.recording;break;
 case A_GAME_RESET:acceptGameKey(MOD_CONTROL|MOD_SHIFT,VK_F10);break;
 case A_SAVE:saveSettings();break;
 case A_CANCEL:cancelSettings();break;
 case A_RESET:
  cfg=preset(0);ui.selected=0;ui.demo=1;selectCurrentFace();
  lstrcpyW(ui.notice,L"Настройки сброшены. «Отмена» вернёт прежние значения.");break;
 case A_PALETTE:CopyMemory(cfg.color,palette,sizeof palette);break;
 case A_PERIOD:{int i=popup(id,periodNames,COUNT(periodNames),cfg.period);if(i>=0)cfg.period=i;break;}
 case A_EXPORT:profileFile(TRUE);break;
 case A_LOAD:profileFile(FALSE);break;
 case A_QUICK_CLEAR:case A_CLEAR:
  if(id==A_CLEAR&&previewInGame()){
   if(cfg.game.opacity){ui.gameBackground=cfg.game.opacity;cfg.game.opacity=0;}
   else cfg.game.opacity=ui.gameBackground?ui.gameBackground:76;
  }else{setTransparent(cfg.opacity!=0);ui.previewTarget=1;}
  break;
 case A_SENSOR:enableRyzen();break;
 }
 }
 ui.modal=0;ui.hot=0;
 if(settings){invalidateUI();postRefresh();}
}
static void previewSlider(int id){
 if(id==A_BG||id==A_DX||id==A_DY||id==A_LIMIT||id==A_SIZE)ui.previewTarget=1;
 if(id==A_GAME_X||id==A_GAME_Y||id==A_GAME_SIZE||id==A_GAME_BG)ui.previewTarget=2;
}
static void slide(Hit a,int x){
 if(!a.slider)return;
 int value=a.lo+MulDiv(bound(x-a.x-7,0,a.w-14),a.hi-a.lo,a.w-14);
 if(a.id==A_BG||a.id==A_GAME_BG)value=100-value;
 if(a.id==A_LIMIT)value=value<280?0:(value+5)/10*10;
 if(*a.slider!=value){previewSlider(a.id);*a.slider=value;ui.notice[0]=0;invalidateUI();postRefresh();}
}
static BOOL uiKey(MSG *m){
 if(m->hwnd!=settings||ui.modal)return FALSE;
 if(ui.recording&&(m->message==WM_KEYDOWN||m->message==WM_SYSKEYDOWN)){
  int k=(int)m->wParam;
  if((m->lParam&(1L<<30))||k==VK_SHIFT||k==VK_CONTROL||k==VK_MENU)return TRUE;
  if(k==VK_ESCAPE){ui.recording=FALSE;ui.notice[0]=0;invalidateUI();return TRUE;}
  int mods=(GetKeyState(VK_CONTROL)<0?MOD_CONTROL:0)|(GetKeyState(VK_SHIFT)<0?MOD_SHIFT:0)|
           (GetKeyState(VK_MENU)<0?MOD_ALT:0);
  if(GetKeyState(VK_LWIN)<0||GetKeyState(VK_RWIN)<0)mods|=MOD_WIN;
  acceptGameKey(mods,k);return TRUE;
 }
 if(m->message!=WM_KEYDOWN)return FALSE;
 if(ui.page==PG_FONTS){
  int delta=m->wParam==VK_UP?-1:m->wParam==VK_DOWN?1:m->wParam==VK_PRIOR?-VISIBLE_FACES:m->wParam==VK_NEXT?VISIBLE_FACES:0;
  if(delta||m->wParam==VK_HOME||m->wParam==VK_END){
   selectFace(delta?ui.fontIndex+delta:m->wParam==VK_HOME?0:familyCount-1,TRUE);return TRUE;
  }
 }
 if(m->wParam==VK_ESCAPE){cancelSettings();return TRUE;}
 if(m->wParam==VK_TAB && ui.count){
  int i=0;while(i<ui.count&&ui.hits[i].id!=ui.focus)i++;
  int next=GetKeyState(VK_SHIFT)<0?-1:1;
  if(i==ui.count && next>0)i=-1;
  ui.focus=ui.hits[(i+ui.count+next)%ui.count].id;ui.keyboard=TRUE;
  invalidateUI();return TRUE;
 }
 if(m->wParam==VK_RETURN || m->wParam==VK_SPACE){
  if(m->wParam==VK_RETURN&&(GetKeyState(VK_CONTROL)<0||!ui.keyboard))act(A_SAVE);
  else if(ui.keyboard)act(ui.focus);
  return TRUE;
 }
 Hit a=which(ui.focus);
 if(a.slider&&ui.keyboard&&(m->wParam==VK_LEFT||m->wParam==VK_RIGHT)){
  int step=a.id==A_LIMIT?10:1;
  if(GetKeyState(VK_SHIFT)<0)step*=5;
  if(a.id==A_BG||a.id==A_GAME_BG)step=-step;
  int val=*a.slider+(m->wParam==VK_LEFT?-step:step);
  if(a.id==A_LIMIT && val<280)val=m->wParam==VK_LEFT?0:280;
  previewSlider(a.id);*a.slider=bound(val,a.lo,a.hi);ui.notice[0]=0;invalidateUI();postRefresh();return TRUE;
 }
 return FALSE;
}
static LRESULT CALLBACK settingsProc(HWND h,UINT msg,WPARAM w,LPARAM l){
 int x=logical(GET_X_LPARAM(l)),y=logical(GET_Y_LPARAM(l));
 switch(msg){
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{
  PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);
  drawSettingsPart(ps.rcPaint.bottom<=sc(PREVIEW_HEIGHT));
  RECT r=ps.rcPaint;
  BitBlt(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,ui.buffer.dc,r.left,r.top,SRCCOPY);
  EndPaint(h,&ps);return 0;
 }
 case WM_CHAR:if(ui.page==PG_FONTS&&w>=32)typeFace((WCHAR)w);return 0;
 case WM_MOUSEWHEEL:{
  POINT pos={GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&pos);
  int px=logical(pos.x),py=logical(pos.y);
  Hit a=at(px,py);
  BOOL fonts=ui.page==PG_FONTS&&overFamilies(px,py);
  if(!fonts&&!a.slider)return 0;
  int wheelTarget=fonts?A_FONTTRACK:a.id;
  if(ui.wheelTarget!=wheelTarget){ui.wheelTarget=wheelTarget;ui.wheel=0;}
  ui.wheel+=GET_WHEEL_DELTA_WPARAM(w);
  int steps=ui.wheel/WHEEL_DELTA;ui.wheel-=steps*WHEEL_DELTA;
  if(!steps)return 0;
  if(fonts){
   ui.keyboard=FALSE;selectFace(ui.fontIndex-steps,TRUE);return 0;
  }
  if(a.slider){
   int inc=a.id==A_LIMIT?10:(a.id==A_BG||a.id==A_GAME_BG)?-1:1;
   int t=bound(*a.slider+steps*inc,a.lo,a.hi);
   if(a.id==A_LIMIT && t<280)t=steps>0?280:0;
   previewSlider(a.id);*a.slider=t;ui.notice[0]=0;invalidateUI();postRefresh();
  }
  return 0;
 }
 case WM_MOUSEMOVE:{
  Hit a=at(x,y);
  if(ui.drag.id==A_FONTTRACK)fontScrollAt(y);else if(ui.drag.slider)slide(ui.drag,x);
  if(a.id!=ui.hot){ui.hot=a.id;invalidateUI();}
  TRACKMOUSEEVENT t={sizeof t,TME_LEAVE,h,0};TrackMouseEvent(&t);
  SetCursor(LoadCursorW(NULL,a.slider?IDC_SIZEWE:a.id?IDC_HAND:IDC_ARROW));return 0;
 }
 case WM_MOUSELEAVE:ui.hot=0;invalidateUI();return 0;
 case WM_LBUTTONDOWN:{
  Hit a=at(x,y);
  if(ui.recording&&a.id!=A_GAME_BIND){ui.recording=FALSE;ui.notice[0]=0;invalidateUI();}
  ui.keyboard=FALSE;ui.pressed=ui.focus=a.id;ui.drag=a;
  if(a.id){SetCapture(h);if(a.id==A_FONTTRACK)fontScrollAt(y);else slide(a,x);invalidateUI();}
  return 0;
 }
 case WM_LBUTTONUP:{
  Hit a=at(x,y);int pressed=ui.pressed;
  ui.drag=(Hit){0};ui.pressed=0;if(GetCapture()==h)ReleaseCapture();
  if(pressed&&a.id==pressed&&!a.slider)act(a.id);else invalidateUI();
  return 0;
 }
 case WM_CAPTURECHANGED:ui.drag=(Hit){0};ui.pressed=0;invalidateUI();return 0;
 case WM_KILLFOCUS:
  if(ui.recording){ui.recording=FALSE;ui.notice[0]=0;invalidateUI();}
  break;
 case WM_CLOSE:cancelSettings();return 0;
 case WM_DESTROY:
  for(int i=0;i<U_FONTS;i++)DeleteObject(ui.fonts[i]);
  freeFamilies();dropSurface(&ui.scaled);dropSurface(&ui.preview);dropSurface(&ui.buffer);
  settings=NULL;return 0;
 }
 return DefWindowProcW(h,msg,w,l);
}
static void uiRegister(void){
 WNDCLASSW wc={.lpfnWndProc=settingsProc,.lpszClassName=UI_CLASS,.hInstance=instance,.hCursor=LoadCursorW(NULL,IDC_ARROW),.hIcon=ni.hIcon};
 RegisterClassW(&wc);
}
static void openSettings(void){
 if(settings){ShowWindow(settings,SW_RESTORE);SetForegroundWindow(settings);return;}
 RECT r;SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0);
 int maxScale=min((r.right-r.left-36)*100/UI_W,(r.bottom-r.top-66)*100/UI_H);
 ZeroMemory(&ui,sizeof ui);ui.scale=bound(MulDiv(GetDpiForSystem(),100,96),60,max(60,maxScale));
 ui.before=cfg;ui.demo=0;initUIFonts();
 DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
 RECT box={0,0,sc(UI_W),sc(UI_H)};AdjustWindowRectExForDpi(&box,style,FALSE,0,GetDpiForSystem());
 int w=box.right-box.left,h=box.bottom-box.top;
 settings=CreateWindowExW(0,UI_CLASS,L"TinyTray   ·   Настройки",style,(r.left+r.right-w)/2,(r.top+r.bottom-h)/2,
  w,h,NULL,NULL,instance,NULL);
 if(!settings)return;
 HMODULE dwm=LoadLibraryExW(L"dwmapi.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(dwm){
  HRESULT (WINAPI *set)(HWND,DWORD,LPCVOID,DWORD)=(void*)GetProcAddress(dwm,"DwmSetWindowAttribute");
  BOOL dark=TRUE;if(set)set(settings,20,&dark,sizeof dark);FreeLibrary(dwm);
 }
 ShowWindow(settings,SW_SHOWNORMAL);if(!IsWindowVisible(settings))ShowWindow(settings,SW_SHOW);SetForegroundWindow(settings);UpdateWindow(settings);
}
static void openGameSettings(void){
 openSettings();showPage(PG_GAME);invalidateUI();
}
static void updateSettings(void){
 if(!settings||IsIconic(settings))return;
 if(ui.page==PG_INPUT){invalidateUI();return;}
 if(!ui.demo){
  RECT preview={0,0,sc(UI_W),sc(PREVIEW_HEIGHT)};
  InvalidateRect(settings,&preview,FALSE);
 }
}
