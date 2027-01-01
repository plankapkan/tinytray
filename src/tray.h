// Notification icon and the taskbar strip share one native context menu.
enum { MENU_VISIBILITY=3, MENU_FPS, MENU_ETW, MENU_EXIT, MENU_SETTINGS,
       MENU_RYZEN=9, MENU_GAME, MENU_STOP_GAME, MENU_ICONS, MENU_STARTUP, MENU_ALERTS, MENU_FANS, MENU_AUTO };
static BOOL editingBlocked(void){
 return settings&&(ui.modal||!IsWindowEnabled(settings));
}
static void trayCommand(int id){
 if(!id||!host)return;
 if(id==MENU_AUTO){returnAutomatic(FAN_OUTPUT_BITS);return;}
 if(id==MENU_STOP_GAME){stopGame();return;}
 if(editingBlocked()){
  SetForegroundWindow(GetLastActivePopup(settings));return;
 }
 if(id==MENU_SETTINGS){openSettings();return;}
 if(id==MENU_ICONS){openIconSettings(-1);return;}
 if(id==MENU_FANS){
  openSettings();if(settings){showPage(PG_FANS);invalidateUI();postRefresh();}return;
 }
 if(id==MENU_ALERTS){
  openSettings();if(settings){showPage(PG_ALERTS);invalidateUI();}return;
 }
 if(id==MENU_STARTUP){
  openSettings();
  if(settings){showPage(PG_INPUT);ui.focus=FAILED(ui.startupStatus)?A_STARTUP_RETRY:A_STARTUP;ui.keyboard=TRUE;invalidateUI();}
  return;
 }
 if(id==MENU_VISIBILITY){
  if(settings){act(A_PANEL_ENABLE);return;}
  Config before=cfg;cfg.tray.panel^=1;
  if(!applyConfig(TRUE))cfg=before;
  postRefresh();return;
 }
 if(id==MENU_GAME){openGameSettings();return;}
 if(id==MENU_EXIT){
  if(settings&&(ui.trying||changedSettings())){
   openSettings();
   if(MessageBoxW(settings,L"Выйти из TinyTray без сохранения изменений?",
      L"TinyTray",MB_YESNO|MB_DEFBUTTON2|MB_ICONWARNING)!=IDYES)return;
  }
  DestroyWindow(host);return;
 }
 if(id==MENU_RYZEN){
  if(settings){openSettings();act(A_SENSOR);}
  else enableRyzen();
  return;
 }
 if(id!=MENU_FPS&&id!=MENU_ETW)return;
 int mode=frameMode(&cfg);
 BOOL fine=mode==QUALITY_FINE;
 int next=id==MENU_FPS?(mode?QUALITY_OFF:QUALITY_OS):(fine?QUALITY_OS:QUALITY_FINE);
 // Never persist an unrelated edit or a profile trial through a quick action.
 if(settings){
  openSettings();showPage(PG_INPUT);act(A_SOURCE+next);
  lstrcpyW(ui.notice,L"Режим FPS изменён. Нажмите «Сохранить», чтобы применить.");
  invalidateUI();return;
 }
 Config before=cfg;
 setFrameMode(next);
 if(!applyConfig(TRUE)){cfg=before;postRefresh();}
}
static void showMenu(void){
 if(menuBusy){reopenMenu=TRUE;EndMenu();return;}
 if(!host)return;
 HMENU m=CreatePopupMenu();if(!m)return;
 POINT pt={0};GetCursorPos(&pt);
 UINT edit=editingBlocked()?MF_GRAYED:0;
 AppendMenuW(m,0,MENU_SETTINGS,L"Настройки…");SetMenuDefaultItem(m,MENU_SETTINGS,FALSE);
 WCHAR key[72],item[120];
 if(hud.keyId)shortcutName(key,hud.mods,hud.key);
 else lstrcpyW(key,hud.keyError?L"Сочетание занято":L"Выкл.");
 wsprintfW(item,L"Оверлей в игре…\t%s",key);
 AppendMenuW(m,edit,MENU_GAME,item);
 if(gameWindow)AppendMenuW(m,0,MENU_STOP_GAME,L"Выключить оверлей в игре");
 AppendMenuW(m,edit,MENU_ICONS,L"Значки в трее…");
 AppendMenuW(m,edit,MENU_ALERTS,L"Оповещения…");
 AppendMenuW(m,edit,MENU_FANS,L"Охлаждение…");
 if(fanRunning)AppendMenuW(m,0,MENU_AUTO,L"Вернуть штатное охлаждение");
 AppendMenuW(m,MF_SEPARATOR,0,NULL);
 AppendMenuW(m,edit,MENU_VISIBILITY,cfg.tray.panel?L"Скрыть строку":L"Показать строку");
 AppendMenuW(m,MF_SEPARATOR,0,NULL);
 int mode=frameMode(&cfg);
 BOOL fine=mode==QUALITY_FINE;
 AppendMenuW(m,edit|(mode?MF_CHECKED:0),MENU_FPS,L"Показывать FPS");
 AppendMenuW(m,edit|(fine?MF_CHECKED:0),MENU_ETW,L"Покадровый режим ETW…");
 if(sensor.state==RYZEN_NEEDS_ADMIN)AppendMenuW(m,edit,MENU_RYZEN,L"Включить датчик Ryzen от администратора…");
 AppendMenuW(m,MF_SEPARATOR,0,NULL);
 AppendMenuW(m,edit,MENU_STARTUP,L"Автозапуск с Windows…");
 AppendMenuW(m,edit,MENU_EXIT,L"Выход");
 SetForegroundWindow(host);
 trayCommand(trackMenu(host,m,pt));
}
