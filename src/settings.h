#include <dwmapi.h>
#include "ui-base.h"
#include "ui-fonts.h"
#include "ui-history.h"
#include "ui-preview.h"
#include "ui-pages.h"
static void showPage(int page);
static void endTraySample(void);
#include "ui-icons.h"
#include "ui-alerts.h"
#include "ui-fans.h"
#include "ui-window.h"
static BOOL iconPickerVisible(void){return settings&&ui.page==PG_ICONS&&!IsIconic(settings);}
#define TIMER_TRAY_SAMPLE 20
static void endTraySample(void){
 if(!traySample)return;
 traySample=FALSE;
 if(settings)KillTimer(settings,TIMER_TRAY_SAMPLE);
 invalidateUI();postRefresh();
}
static int popup(int id,const WCHAR **items,int count,int selected){
 Hit a=which(id);POINT p={sc(a.x),sc(a.y+a.h)};ClientToScreen(settings,&p);
 HMENU menu=CreatePopupMenu();
 for(int i=0;i<count;i++)AppendMenuW(menu,(i==selected?MF_CHECKED:0)|MF_STRING,i+1,items[i]);
 return trackMenu(settings,menu,p)-1;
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
   Config tmp;BYTE raw[PROFILE_CAPACITY];
   DWORD size=GetFileSize(file,NULL);
   ok=size<=sizeof raw&&ReadFile(file,raw,sizeof raw,&n,NULL)&&n==size&&readProfileBytes(&tmp,raw,n,FALSE);
   if(ok)tryProfile(cleanProfile(&tmp),A_LOAD);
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
static BOOL validateEdits(void){
 if(cfg.tray.enabled&&!cfg.tray.selected){
  ui.page=PG_ICONS;
  lstrcpyW(ui.notice,L"Выберите хотя бы один значок или отключите показ значков в трее.");return FALSE;
 }
 if((cfg.tray.panel||cfg.game.enabled)&&!stripFrames(&cfg)&&!stripSensors(&cfg)){
  showPage(PG_METERS);
  lstrcpyW(ui.notice,L"Выберите показатели для строки или выключите панель и игровой оверлей.");return FALSE;
 }
 if(!registerShortcut(&cfg.game)){
  ui.page=PG_GAME;ui.previewTarget=2;
  lstrcpyW(ui.notice,L"Windows не приняла сочетание. Задайте другое или выключите его.");
  return FALSE;
 }
 return TRUE;
}
static void saveWithSensor(void){
 if(startupEdit()){
  lstrcpyW(ui.notice,L"Сначала сохраните или отмените изменение автозапуска.");return;
 }
 if(sensor.state!=RYZEN_NEEDS_ADMIN)return;
 if((ui.trying||memcmp(&cfg,&ui.before,sizeof cfg))&&
    MessageBoxW(settings,L"Сохранить изменения и перезапустить TinyTray для доступа к датчику Ryzen?",
      L"TinyTray",MB_OKCANCEL|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDOK)return;
 if(!validateEdits())return;
 enableRyzen();
 if(settings)registerShortcut(&ui.before.game);
}
static void queryStartup(void){
 if(startupEdit())return;
 ui.startupStatus=STARTUP_STATUS();
 ui.startupSaved=ui.startupWanted=ui.startupStatus==S_OK;
}
static BOOL commitStartup(int change){
 HRESULT hr=STARTUP_CHANGE(settings,change>0);
 if(hr!=S_OK){
  if(hr==HRESULT_FROM_WIN32(ERROR_CANCELLED))
   lstrcpyW(ui.notice,L"Запрос Windows отменён. Автозапуск не изменён.");
  else if(hr==HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS))
   lstrcpyW(ui.notice,L"Это имя в Планировщике уже занято. Чужое задание оставлено без изменений.");
  else wsprintfW(ui.notice,L"Не удалось изменить автозапуск. Проверьте права и Планировщик Windows. Код 0x%08X.",(DWORD)hr);
  invalidateUI();return FALSE;
 }
 ui.startupSaved=ui.startupWanted=change>0;
 ui.startupStatus=ui.startupSaved?S_OK:S_FALSE;
 return TRUE;
}
static void saveSettings(void){
 unsigned edited=editedSessions();
 if(!validateEdits())return;
 if(!confirmFans(edited)){registerShortcut(&ui.before.game);return;}
 if(!applyConfig(TRUE)){
  registerShortcut(&ui.before.game);
  return;
 }
 if(host&&settings){
  applyFans(edited);
  if(!cfg.game.enabled)stopGame();
  shortcutTip();refreshAppTip();
  DestroyWindow(settings);
 }
}
static void showPage(int page){
 if(page!=PG_ALERTS)endAlertDemo();
 ui.alertCache=FALSE;
 if(page!=PG_GAME)closeSample();
 if(page!=PG_PLACE)endTraySample();
 BOOL fanChange=(ui.page==PG_FANS)!=(page==PG_FANS);
 ui.page=page;ui.wheel=ui.wheelTarget=0;
 if(page==PG_FANS&&fanChange)fanChoose(ui.fanChannel);
 if(fanChange&&settings){syncTimers();postRefresh();}
 if(page==PG_ALERTS)ui.alertIndex=selectedExample();
 if(page==PG_INPUT)queryStartup();
 if(page==PG_GAME)ui.previewTarget=2;
 if(page==PG_PLACE)ui.previewTarget=1;
 if(pickingFont()){initFamilies();selectCurrentFace();}
}
static void act(int id){
 if(!id||ui.modal)return;
 ui.notice[0]=0;ui.modal=1;
 if(id!=A_GAME_BIND)ui.recording=FALSE;
 if(id>=A_TAB&&id<A_TAB+PG_COUNT)showPage(id-A_TAB);
 else if(id==A_PREVIEW||id==A_PREVIEW_GAME)ui.previewTarget=id==A_PREVIEW_GAME?2:1;
 else if(id>=A_SECTION&&id<A_SECTION+PG_COUNT)showPage(id-A_SECTION);
 else if(id==A_GO_INPUT){showPage(PG_INPUT);ui.focus=A_TAB+PG_INPUT;}
 else if(id>=A_FAN_SELECT&&id<A_FAN_END)fanAction(id);
 else if(id>=A_AL_ENABLE&&id<A_AL_FIXED+TI_COUNT)alertAction(id);
 else if(id>=A_FAMILY&&id<A_FAMILY+VISIBLE_FACES)selectFace(ui.fontTop+id-A_FAMILY,FALSE);
 else if(id>=A_SCOPE&&id<A_SCOPE+3){ui.fontScope=id-A_SCOPE;selectCurrentFace();}
 else if(id>=A_TITLEWT&&id<A_TITLEWT+4){cfg.titleWeight=weights[id-A_TITLEWT];cfg.show[O_BOLD]=cfg.titleWeight>=600;}
 else if(id>=A_VALUEWT&&id<A_VALUEWT+4){cfg.valueWeight=weights[id-A_VALUEWT];cfg.show[O_BOLDVALUE]=cfg.valueWeight>=600;}
 else if(id>=A_PICK&&id<A_PICK+4)ui.selected=id-A_PICK;
 else if(id==A_PLOT_OPEN){showPage(PG_PLOTS);ui.focus=A_PICK+ui.selected;}
 else if(id>=A_PLOT_ENABLE&&id<A_PLOT_ENABLE+BLOCKS){
  ui.selected=id-A_PLOT_ENABLE;
  BOOL enable=!plotShown(ui.selected);
  *plotSwitch(ui.selected)=enable;
  if(enable&&!plotGroupShown(ui.selected)){
   cfg.enabled[ui.selected]=1;
   if(ui.selected==BLOCK_FPS&&cfg.quality==QUALITY_OFF)cfg.quality=QUALITY_OS;
   wsprintfW(ui.notice,L"Вместе с графиком включён блок %s.",groups[ui.selected]);
  }
 }else if(ui.selected>=BLOCK_GPU&&ui.selected<BLOCKS&&id>=A_PLOT_STYLE&&id<=A_PLOT_SCALE){
  LoadPlot *plot=&cfg.plots[ui.selected-BLOCK_GPU];
  if(id==A_PLOT_SCALE)plot->scale^=1;
  else if(id<=A_PLOT_STYLE+PLOT_BARS)plot->style=id-A_PLOT_STYLE;
  else if(id>=A_PLOT_TINT&&id<=A_PLOT_TINT+PLOT_CUSTOM){
   if(id!=A_PLOT_TINT+PLOT_CUSTOM||colorDialog(&plot->color))plot->tint=id-A_PLOT_TINT;
  }
 }else if(id>=A_TOGGLE&&id<A_TOGGLE+4){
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
  colorDialog(&cfg.color[id-A_COLOR]);
 }else if(id>=A_SIDE&&id<A_SIDE+2){
  if(cfg.side!=id-A_SIDE){cfg.side=id-A_SIDE;cfg.dx=cfg.dy=0;}
  ui.previewTarget=1;
 }
 else if(id>=A_LINES&&id<A_LINES+3){cfg.lines=id-A_LINES;ui.previewTarget=1;}
 else if(id>=A_GAME_ROWS&&id<A_GAME_ROWS+2){cfg.game.rows=1+id-A_GAME_ROWS;ui.previewTarget=2;}
 else if(id>=A_ANCHOR&&id<A_ANCHOR+6){
  cfg.game.anchor=id-A_ANCHOR;ui.previewTarget=2;
  if(cfg.game.anchor%3!=1&&cfg.game.offsetX<0)cfg.game.offsetX=-cfg.game.offsetX;
 }
 else if(id>=A_SOURCE&&id<A_SOURCE+3){
  setFrameMode(id-A_SOURCE);
 }else if(id==A_PICKAPP||id==A_TARGET+2)selectApplication(id);
 else if(id==A_TARGET||id==A_TARGET+1)cfg.selection=id-A_TARGET;
 else if(id>=A_PRESET&&id<A_PRESET+3)tryProfile(styleConfig(id-A_PRESET),id);
 else if(id>=A_RECALL&&id<A_RECALL+ui.history.count)tryProfile(ui.history.items[id-A_RECALL].config,id);
 else{
 switch(id){
 case A_NATIVE:
  if(ui.page==PG_PLACE){
   if(traySample)endTraySample();
   else if(ui.exampleVisible&&settings)traySample=SetTimer(settings,TIMER_TRAY_SAMPLE,10000,NULL)!=0;
   else lstrcpyW(ui.notice,L"Образец недоступен. Проверьте выбранные показатели.");
  }else if(ui.sampleWindow)closeSample();
  else if(!updateSample())lstrcpyW(ui.notice,L"Образец недоступен. Проверьте выбранные показатели.");
  break;
 case A_ZERO:cfg.dx=cfg.dy=0;break;
 case A_GAME_ZERO:cfg.game.offsetX=cfg.game.offsetY=0;break;
 case A_AUTO:
  if(cfg.limit){ui.manualWidth=cfg.limit;cfg.limit=0;}
  else cfg.limit=ui.manualWidth?ui.manualWidth:bound(availableWidth(),96,8192);
  break;
 case A_UNDO:undoTrial();break;
 case A_STYLES:case A_HISTORY:ui.historyMode=id==A_HISTORY;break;
 case A_GAME_ENABLE:cfg.game.enabled^=1;break;
 case A_GAME_BIND:ui.recording=!ui.recording;break;
 case A_GAME_RESET:acceptGameKey(MOD_CONTROL|MOD_SHIFT,VK_F10);break;
 case A_SAVE:saveSettings();break;
 case A_CANCEL:cancelSettings();break;
 case A_RESET:{
  Config c=preset(0);c.opacity=0;tryProfile(c,A_RESET);
  lstrcpyW(ui.notice,L"Исходные настройки в режиме примерки. «Отмена» вернёт ваш профиль.");break;
 }
 case A_PALETTE:CopyMemory(cfg.color,palette,sizeof palette);break;
 case A_PERIOD:{int i=popup(id,periodNames,COUNT(periodNames),cfg.period);if(i>=0)cfg.period=i;break;}
 case A_EXPORT:profileFile(TRUE);break;
 case A_LOAD:profileFile(FALSE);break;
 case A_SENSOR:saveWithSensor();break;
 case A_STARTUP:if(SUCCEEDED(ui.startupStatus))ui.startupWanted=!ui.startupWanted;break;
 case A_STARTUP_RETRY:queryStartup();break;
 default:handleIconAction(id);break;
 }
 }
 ui.modal=0;ui.hot=0;
 if(settings){invalidateUI();postRefresh();}
}
static void previewSlider(int id){
 if(id==A_BG||id==A_DX||id==A_DY||id==A_LIMIT||id==A_SIZE)ui.previewTarget=1;
 if(id==A_GAME_X||id==A_GAME_Y||id==A_GAME_SIZE||id==A_GAME_BG)ui.previewTarget=2;
}
static void changeSlider(Hit a,int value){
 IconStyle *style=&cfg.tray.style[ui.iconIndex];
 value=bound(value,a.lo,a.hi);
 if(a.id==A_AL_LIMIT){
  int i=ui.alertIndex;
  cfg.alerts.margin[i]=min(cfg.alerts.margin[i],maxAlertMargin(i,value));
 }
 if(a.id==A_WARM)value=min(value,style->hot-1);
 if(a.id==A_HOT)value=max(value,style->warm+1);
 if(*a.slider==value&&(a.id!=A_FAN_TEST_VALUE||ui.testingFan))return;
 if(a.id==A_FAN_TEST_VALUE)ui.testingFan=TRUE;
 previewSlider(a.id);*a.slider=value;ui.notice[0]=0;invalidateUI();
 if(ui.page!=PG_FANS)postRefresh();
}
static void slide(Hit a,int x){
 if(!a.slider)return;
 int value=a.lo+MulDiv(bound(x-a.x-7,0,a.w-14),a.hi-a.lo,a.w-14);
 if(a.id==A_BG||a.id==A_GAME_BG)value=100-value;
 if(a.id==A_LIMIT&&value!=a.hi)value=bound((value+5)/10*10,a.lo,a.hi);
 changeSlider(a,value);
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
 if(pickingFont()){
  int delta=m->wParam==VK_UP?-1:m->wParam==VK_DOWN?1:m->wParam==VK_PRIOR?-VISIBLE_FACES:m->wParam==VK_NEXT?VISIBLE_FACES:0;
  if(delta||m->wParam==VK_HOME||m->wParam==VK_END){
   selectFace(delta?ui.fontIndex+delta:m->wParam==VK_HOME?0:familyCount-1,TRUE);return TRUE;
  }
 }
 if(m->wParam==VK_ESCAPE){
  if(ui.sampleWindow||traySample||alertDemo){endAlertDemo();endTraySample();closeSample();invalidateUI();}
  else if(ui.trying)act(A_UNDO);
  else cancelSettings();
  return TRUE;
 }
 if(m->wParam==VK_TAB && ui.count){
  int i=0;while(i<ui.count&&ui.hits[i].id!=ui.focus)i++;
  int next=GetKeyState(VK_SHIFT)<0?-1:1;
  if(i==ui.count && next>0)i=-1;
  ui.focus=ui.hits[(i+ui.count+next)%ui.count].id;ui.keyboard=TRUE;
  invalidateUI();return TRUE;
 }
 if(m->wParam==VK_RETURN || m->wParam==VK_SPACE){
  if(m->wParam==VK_RETURN&&GetKeyState(VK_CONTROL)<0)act(A_SAVE);
  else if(ui.keyboard&&which(ui.focus).id)act(ui.focus);
  return TRUE;
 }
 Hit a=which(ui.focus);
 if(fanPointId(a.id)&&m->wParam>=VK_LEFT&&m->wParam<=VK_DOWN){
  int step=GetKeyState(VK_SHIFT)<0?5:1;
  adjustFanPoint(a.id,(m->wParam==VK_RIGHT?step:m->wParam==VK_LEFT?-step:0),
                 (m->wParam==VK_UP?step:m->wParam==VK_DOWN?-step:0));return TRUE;
 }
 if(a.slider&&ui.keyboard&&(m->wParam==VK_LEFT||m->wParam==VK_RIGHT)){
  int step=a.id==A_LIMIT?10:1;
  if(GetKeyState(VK_SHIFT)<0)step*=5;
  if(a.id==A_BG||a.id==A_GAME_BG)step=-step;
  int val=*a.slider+(m->wParam==VK_LEFT?-step:step);
  changeSlider(a,val);return TRUE;
 }
 return FALSE;
}
static LRESULT CALLBACK settingsProc(HWND h,UINT msg,WPARAM w,LPARAM l){
 int x=logical(GET_X_LPARAM(l)),y=logical(GET_Y_LPARAM(l));
 switch(msg){
 case WM_ERASEBKGND:return 1;
 case WM_TIMER:
  if(w==TIMER_TRAY_SAMPLE){KillTimer(h,TIMER_TRAY_SAMPLE);endTraySample();return 0;}
  break;
 case WM_SIZE:
  if(w==SIZE_MINIMIZED){endAlertDemo();endTraySample();closeSample();}
  postRefresh();break;
 case WM_PAINT:{
  PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);
  BOOL partial=ui.page==PG_ICONS?
   ps.rcPaint.top>=sc(128)&&ps.rcPaint.bottom<=sc(ICON_AREA_END):
   ui.page==PG_ALERTS?ps.rcPaint.top>=sc(ROW_TOP)&&ps.rcPaint.bottom<=sc(UI_BOTTOM):
   ps.rcPaint.top>=sc(ROW_TOP)&&ps.rcPaint.bottom<=sc(ROW_TOP+ROW_H);
  drawSettingsPart(partial);
  RECT r=ps.rcPaint;
  BitBlt(dc,r.left,r.top,r.right-r.left,r.bottom-r.top,ui.buffer.dc,r.left,r.top,SRCCOPY);
  EndPaint(h,&ps);return 0;
 }
 case WM_CHAR:if(pickingFont()&&w>=32)typeFace((WCHAR)w);return 0;
 case WM_MOUSEWHEEL:{
  POINT pos={GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&pos);
  int px=logical(pos.x),py=logical(pos.y);
  Hit a=at(px,py);
  BOOL fonts=pickingFont()&&overFamilies(px,py);
  if(!fonts&&!a.slider&&!fanPointId(a.id))return 0;
  int wheelTarget=fonts?A_FONTTRACK:a.id;
  if(ui.wheelTarget!=wheelTarget){ui.wheelTarget=wheelTarget;ui.wheel=0;}
  ui.wheel+=GET_WHEEL_DELTA_WPARAM(w);
  int steps=ui.wheel/WHEEL_DELTA;ui.wheel-=steps*WHEEL_DELTA;
  if(!steps)return 0;
  if(fanPointId(a.id)){adjustFanPoint(a.id,0,steps);return 0;}
  if(fonts){
   ui.keyboard=FALSE;selectFace(ui.fontIndex-steps,TRUE);return 0;
  }
  if(a.slider){
   int inc=a.id==A_LIMIT?10:(a.id==A_BG||a.id==A_GAME_BG)?-1:1;
   changeSlider(a,*a.slider+steps*inc);
  }
  return 0;
 }
 case WM_MOUSEMOVE:{
  Hit a=at(x,y);
  if(fanPointId(ui.drag.id))dragFanPoint(ui.drag.id,x,y);
  else if(ui.drag.id==A_FONTTRACK)fontScrollAt(y);else if(ui.drag.slider)slide(ui.drag,x);
  if(a.id!=ui.hot){ui.hot=a.id;invalidateUI();}
  TRACKMOUSEEVENT t={sizeof t,TME_LEAVE,h,0};TrackMouseEvent(&t);
  SetCursor(LoadCursorW(NULL,fanPointId(ui.drag.id)||fanPointId(a.id)?IDC_SIZEALL:a.slider?IDC_SIZEWE:a.id?IDC_HAND:IDC_ARROW));return 0;
 }
 case WM_MOUSELEAVE:ui.hot=0;invalidateUI();return 0;
 case WM_LBUTTONDOWN:{
  Hit a=at(x,y);
  if(ui.recording&&a.id!=A_GAME_BIND){ui.recording=FALSE;ui.notice[0]=0;invalidateUI();}
  ui.keyboard=FALSE;ui.pressed=ui.focus=a.id;ui.drag=a;
  if(fanPointId(a.id))ui.fanPoint=a.id-A_FAN_POINT;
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
  if(alertDemo){endAlertDemo();invalidateUI();}
  if(ui.sampleWindow){closeSample();invalidateUI();}
  if(ui.recording){ui.recording=FALSE;ui.notice[0]=0;invalidateUI();}
  break;
 case WM_CLOSE:cancelSettings();return 0;
 case WM_DESTROY:
  for(int i=0;i<U_FONTS;i++)DeleteObject(ui.fonts[i]);
  endAlertDemo();traySample=FALSE;freeFamilies();dropPreviews();
  settings=NULL;if(host){if(ui.page==PG_FANS||ui.fanArm)syncTimers();postRefresh();}return 0;
 }
 return DefWindowProcW(h,msg,w,l);
}
static void uiRegister(void){
 WNDCLASSW wc={.lpfnWndProc=settingsProc,.lpszClassName=UI_CLASS,.hInstance=instance,.hCursor=LoadCursorW(NULL,IDC_ARROW),.hIcon=ni.hIcon};
 RegisterClassW(&wc);
}
static int windowWidth(int screen,int scale){
 int room=MulDiv(screen-64,100,scale);
 return bound(min(room,254+MulDiv(1350,100,scale)),UI_MIN_W,1480)&~1;
}
static void openSettings(void){
 if(settings){ShowWindow(settings,SW_RESTORE);SetForegroundWindow(settings);return;}
 RECT r;SystemParametersInfoW(SPI_GETWORKAREA,0,&r,0);
 int maxScale=min((r.right-r.left-36)*100/UI_MIN_W,(r.bottom-r.top-66)*100/UI_H);
 ZeroMemory(&ui,sizeof ui);ui.alertIndex=TI_CPU;ui.scale=bound(MulDiv(GetDpiForSystem(),100,96),60,max(60,maxScale));
 // On large displays the reference strip can usually be shown at 1:1.
 ui.width=windowWidth(r.right-r.left,ui.scale);
 ui.before=cfg;ui.manualWidth=cfg.limit;
 showPage(cfg.tray.panel?PG_PLACE:cfg.tray.enabled?PG_ICONS:cfg.game.enabled?PG_GAME:PG_PLACE);initUIFonts();
 DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX;
 RECT box={0,0,sc(UI_W),sc(UI_H)};AdjustWindowRectExForDpi(&box,style,FALSE,0,GetDpiForSystem());
 int w=box.right-box.left,h=box.bottom-box.top;
 settings=CreateWindowExW(0,UI_CLASS,L"TinyTray   ·   Настройки",style,(r.left+r.right-w)/2,(r.top+r.bottom-h)/2,
  w,h,NULL,NULL,instance,NULL);
 if(!settings){for(int i=0;i<U_FONTS;i++)DeleteObject(ui.fonts[i]);return;}
 HMODULE dwm=LoadLibraryExW(L"dwmapi.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(dwm){
  HRESULT (WINAPI *set)(HWND,DWORD,LPCVOID,DWORD)=(void*)GetProcAddress(dwm,"DwmSetWindowAttribute");
  if(set){
   BOOL dark=TRUE;COLORREF caption=UI_BG;
   set(settings,DWMWA_USE_IMMERSIVE_DARK_MODE,&dark,sizeof dark);
   set(settings,DWMWA_CAPTION_COLOR,&caption,sizeof caption);
  }
  FreeLibrary(dwm);
 }
 ShowWindow(settings,SW_SHOWNORMAL);if(!IsWindowVisible(settings))ShowWindow(settings,SW_SHOW);SetForegroundWindow(settings);UpdateWindow(settings);postRefresh();
}
static void openGameSettings(void){
 openSettings();showPage(PG_GAME);invalidateUI();
}
static void updateSettings(void){
 if(!settings||IsIconic(settings))return;
 if(ui.page==PG_INPUT||ui.page==PG_FANS){invalidateUI();return;}
 if(ui.page==PG_PROFILES)return;
 if(ui.page==PG_ALERTS){
  RECT live={0,sc(ROW_TOP),sc(UI_W),sc(ROW_TOP+ROW_H)};
  RECT values={sc(UI_X+UI_COL-225),sc(LIMIT_ROW_Y),sc(UI_X+UI_COL-119),sc(UI_BOTTOM)};
  InvalidateRect(settings,&live,FALSE);InvalidateRect(settings,&values,FALSE);return;
 }
 if(ui.page==PG_ICONS){
  int i=ui.iconIndex;
  int mode=cfg.tray.style[i].mode;
  int reference=mode==TINT_CPU?TI_CPU_TEMP:mode==TINT_GPU?TI_GPU_TEMP:i;
  if(!ui.iconFonts&&((ui.readings[i].value<0)!=(metricValue(i,&data)<0)||
     (ui.readings[reference].value<0)!=(metricValue(reference,&data)<0))){invalidateUI();return;}
  RECT icons={0,sc(128),sc(UI_W),sc(ui.iconFonts?192:ICON_AREA_END)};
  InvalidateRect(settings,&icons,FALSE);return;
 }
 RECT preview={0,sc(ROW_TOP),sc(UI_W),sc(ROW_TOP+ROW_H)};
 InvalidateRect(settings,&preview,FALSE);
}
