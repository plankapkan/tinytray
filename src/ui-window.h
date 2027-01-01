static int groupPage(int page){
 if(page==PG_FONTS||page==PG_COLOR)return PG_LOOK;
 if(page==PG_PLOTS||page==PG_ALERTS)return PG_METERS;
 return page;
}
static void navigation(void){
 static const int order[]={PG_PLACE,PG_ICONS,PG_GAME,PG_METERS,PG_FANS,PG_LOOK,PG_INPUT,PG_PROFILES};
 static const WCHAR *icons[]={L"\uE7F4",L"\uE71D",L"\uE7FC",L"\uE9D9",L"\uE9CA",L"\uE790",L"\uE950",L"\uE8B7"};
 static const int widths[]={158,112,101,146,153,149,150,123};
 int x=UI_X;
 rule(0,NAV_H-1,UI_W);
 for(int k=0;k<COUNT(order);k++){
  int extra=UI_W-UI_MIN_W;
  int page=order[k],w=widths[k]+(extra*(k+1))/COUNT(order)-(extra*k)/COUNT(order),id=A_TAB+page;
  BOOL active=page==groupPage(ui.page);
  COLORREF fg=active||isHot(id)?UI_FG:UI_SUB;
  if(active||isHot(id))box(x+3,8,w-6,40,5,active?UI_SELECTED:UI_CARD);
  SIZE size={0};HGDIOBJ old=SelectObject(ui.dc,ui.fonts[U_MED]);
  GetTextExtentPoint32W(ui.dc,pages[page],lstrlenW(pages[page]),&size);SelectObject(ui.dc,old);
  int pad=max(5,(w-28-size.cx)/2);
  txt(U_ICON,x+pad,0,24,NAV_H,active?UI_ACCENT:fg,icons[k],DT_CENTER);
  txt(U_MED,x+pad+28,0,w-pad-31,NAV_H,fg,pages[page],DT_LEFT);
  if(active)box(x+w/2-12,45,24,3,2,UI_ACCENT);
  hit(id,x,0,w,NAV_H);
  x+=w;
 }
}
static void subpages(const int *order,const WCHAR **text,int n){
 int x=UI_X,y=PREVIEW_HEIGHT+14,w=n*141;
 box(x,y,w,38,7,UI_DARK);
 for(int j=0;j<n;j++){
  int a=x+141*j,id=A_SECTION+order[j];BOOL selected=ui.page==order[j];
  if(selected||isHot(id))box(a+3,y+3,135,32,5,selected?UI_SELECTED:UI_CARD);
  txt(U_SM_BOLD,a,y,141,38,selected?UI_ACCENT:UI_SUB,text[j],DT_CENTER);
  hit(id,a,y,141,38);
 }
}
static void headings(void){
 int page=groupPage(ui.page),y=PREVIEW_HEIGHT+14;
 if(page==PG_METERS){
  const int order[]={PG_METERS,PG_PLOTS,PG_ALERTS};
  const WCHAR *names[]={L"Состав строки",L"Графики",L"Оповещения"};
  subpages(order,names,3);
  if(ui.page==PG_ALERTS){
   txt(U_SMALL,UI_X+444,y,UI_R-UI_X-681,38,UI_SUB,L"Автопоказ по порогу",DT_LEFT);
   button(A_AL_TEST,UI_R-219,y,219,38,alertDemo?L"Скрыть пример":L"Показать пример",!!alertDemo);
   return;
  }
 }else if(page==PG_LOOK){
  const int order[]={PG_LOOK,PG_FONTS,PG_COLOR};
  const WCHAR *names[]={L"Общее",L"Шрифты",L"Цвета"};
  subpages(order,names,3);
 }else if(page==PG_GAME)modeSwitch(A_GAME_ENABLE,y,L"Игровой оверлей",cfg.game.enabled);
 else if(page==PG_PLACE)modeSwitch(A_PANEL_ENABLE,y,L"Строка на панели задач",cfg.tray.panel);
 else txt(U_TITLE,UI_X,y,480,38,UI_FG,L"Источники показателей",DT_LEFT);
 int right=UI_R;
 if(page==PG_GAME||page==PG_PLACE){
  BOOL showing=page==PG_GAME?ui.sampleWindow!=NULL:traySample;
  button(A_NATIVE,right-202,y,202,38,showing?L"Скрыть образец 1:1":
    page==PG_GAME?L"Показать образец 1:1":L"Образец на панели 1:1",showing);
  right-=220;
 }else{
  const WCHAR *targets[]={L"Панель задач",L"В игре"};
  segments(A_PREVIEW,right-258,y,258,38,targets,2,previewInGame());
  right-=278;
  txt(U_SMALL,right-102,y,102,38,UI_SUB,L"Просмотр",DT_RIGHT);
  right-=120;
 }
 if(ui.exampleVisible&&(page==PG_GAME||page==PG_PLACE)){
  WCHAR note[128];
  if(ui.zoom==1000)wsprintfW(note,L"Размер образца    %d × %d пкс",ui.preview.w,ui.preview.h);
  else wsprintfW(note,L"Образец   %d × %d пкс   ·   масштаб %d%%",ui.preview.w,ui.preview.h,(ui.zoom+5)/10);
  txt(U_SMALL,right-395,y,395,38,UI_SUB,note,DT_RIGHT);
 }else if(page==PG_LOOK||page==PG_METERS){
  int x=UI_X+438;
  txt(U_SMALL,x,y,right-x,38,UI_SUB,L"Общие для панели и игры",DT_LEFT);
 }
}
static void drawFocus(void){
 if(ui.keyboard&&ui.focus){
  Hit a=which(ui.focus);
  if(a.id){
   RECT rc={a.x,a.y,a.x+a.w,a.y+a.h};SetTextColor(ui.dc,UI_FG);DrawFocusRect(ui.dc,&rc);
  }
 }
}
static void footer(void){
 box(0,UI_BOTTOM,UI_W,UI_H-UI_BOTTOM,0,UI_BG);rule(0,UI_BOTTOM,UI_W);
 int x=UI_X;
 BOOL changed=changedSettings();
 if(ui.trying){
  button(A_UNDO,x,UI_BOTTOM+13,202,39,L"Отменить примерку",FALSE);
  x+=218;
 }
 PCWSTR status=ui.notice[0]?ui.notice:
  ui.fanArm?L"После сохранения подтвердите запуск выбранных кривых. До подтверждения обороты не изменятся.":
  ui.page==PG_FANS?fanFooter():
  alertDemo?L"На экране пример. Нажмите Esc, чтобы вернуться к текущим показаниям.":traySample?L"Образец на панели виден 10 секунд. Esc вернёт текущие данные.":
  ui.sampleWindow?L"Образец на экране в масштабе 1:1. Нажмите Esc, чтобы скрыть.":ui.trying?L"После сохранения прежний вид останется в истории.":
  startupEdit()>0?L"При сохранении TinyTray настроит запуск с правами администратора.":
  startupEdit()<0?L"Нажмите «Сохранить», чтобы отключить автозапуск.":
  changed?L"Изменения видны сразу. Нажмите «Сохранить», чтобы оставить их.":
  L"Esc  —  отмена      ·      Ctrl + Enter  —  сохранить";
 RECT r={x,UI_BOTTOM+8,UI_R-304,UI_H-8};
 HGDIOBJ old=SelectObject(ui.dc,ui.fonts[U_SMALL]);SetTextColor(ui.dc,ui.notice[0]||changed?UI_ACCENT:UI_SUB);
 RECT bounds=r;DrawTextW(ui.dc,status,-1,&bounds,DT_LEFT|DT_WORDBREAK|DT_CALCRECT|DT_NOPREFIX);
 r.top+=max(0,(r.bottom-bounds.bottom)/2);
 DrawTextW(ui.dc,status,-1,&r,DT_LEFT|DT_WORDBREAK|DT_NOPREFIX);SelectObject(ui.dc,old);
 button(A_CANCEL,UI_R-273,UI_BOTTOM+13,122,39,L"Отмена",FALSE);
 button(A_SAVE,UI_R-139,UI_BOTTOM+13,139,39,L"Сохранить",TRUE);
}
static void drawSettingsPart(BOOL previewOnly){
 int w=sc(UI_W),h=sc(UI_H);
 if(ui.page==PG_FANS)previewOnly=FALSE;
 if(previewOnly&&(!ui.buffer.dc||ui.buffer.w!=w||ui.buffer.h!=h))previewOnly=FALSE;
 if(!surface(&ui.buffer,w,h))return;
 ui.dc=ui.buffer.dc;ui.previewOnly=previewOnly;
 int saved=SaveDC(ui.dc);
 SetMapMode(ui.dc,MM_ANISOTROPIC);SetWindowExtEx(ui.dc,UI_W,UI_H,NULL);SetViewportExtEx(ui.dc,w,h,NULL);
 if(previewOnly){
  if(ui.page==PG_ICONS)drawIconValues();
  else if(ui.page==PG_ALERTS)drawLiveLimits();
  else if(ui.page!=PG_PROFILES)drawPreview();
 }else{
  ui.count=0;box(0,0,UI_W,UI_H,0,UI_BG);
  navigation();
  if(ui.page==PG_ALERTS){drawAlertExamples();headings();}
  else if(ui.page!=PG_PROFILES&&ui.page!=PG_ICONS&&ui.page!=PG_FANS){drawPreview();headings();}
  else{ui.sampleValid=FALSE;ui.tray=slot();ui.baseTray=slotAt(0,0);ui.bounds=previewBounds();}
  switch(ui.page){
   case PG_METERS:pageMeters();break;
   case PG_FONTS:pageFonts();break;
   case PG_LOOK:pageLook();break;
   case PG_COLOR:pageColor();break;
   case PG_PLOTS:pagePlots();break;
   case PG_ALERTS:pageAlerts();break;
   case PG_PLACE:pagePlace();break;
   case PG_INPUT:pageInput();break;
   case PG_PROFILES:pageProfiles();break;
   case PG_GAME:pageGame();break;
   case PG_ICONS:pageIcons();break;
   case PG_FANS:pageFans();break;
  }
  footer();drawFocus();
 }
 RestoreDC(ui.dc,saved);ui.previewOnly=FALSE;
}
static void drawSettings(void){drawSettingsPart(FALSE);}
