// One rule matrix. The switches at the top arm each column independently.
// Checked metrics remain editable while a column is off.
static const int alertOrder[]={TI_CPU,TI_CPU_TEMP,TI_GPU,TI_GPU_TEMP,TI_RAM,TI_VRAM,TI_PEAK,TI_FPS};
static const WCHAR *alertNames[]={L"Температура CPU",L"Температура GPU",L"Загрузка CPU",L"Загрузка GPU",
 L"Занято RAM",L"Занято VRAM",L"Пик ядра CPU",L"",L"Падение FPS"};
static BOOL alertLimitTab(void){return ui.alertPage==1||(ui.alertPage==2&&cfg.alerts.sustain&&!cfg.alerts.popup);}
static PCWSTR alertUnits(int i,BOOL change){
 if(TI_BIT(i)&TI_TEMPS)return L" °C";
 if(i==TI_FPS)return change?L"%":L" FPS";
 return change?L" п. п.":L"%";
}
static void toggleAlertColumn(int *enabled,unsigned bits,int page){
 ui.alertPage=page;
 if(!bits&&!*enabled){lstrcpyW(ui.notice,L"Сначала отметьте хотя бы один показатель в этом столбце.");return;}
 *enabled^=1;
}
static void alertAction(int id){
 AlertOptions *a=&cfg.alerts;
 if(id==A_AL_TEST){
  if(alertDemoUntil)endAlertDemo();
  else{
   alertView.example=ui.alertIndex;alertView.limitExample=alertLimitTab();
   alertDemoUntil=GetTickCount64()+6000;
   if(!paintAlert()){
    endAlertDemo();lstrcpyW(ui.notice,L"Не удалось показать пример на экране.");
   }
  }
  return;
 }
 if(id==A_AL_COLOR)toggleAlertColumn(&a->highlight,a->colorMask,0);
 else if(id==A_AL_POPUP)toggleAlertColumn(&a->popup,a->triggerMask,0);
 else if(id==A_AL_SUSTAIN)toggleAlertColumn(&a->sustain,a->limitMask,1);
 else if(id>=A_AL_VIEW&&id<A_AL_VIEW+3)ui.alertPage=id-A_AL_VIEW;
 else if(id>=A_AL_PLACE&&id<A_AL_PLACE+3)a->place=id-A_AL_PLACE;
 else if(id>=A_AL_ONLY&&id<A_AL_ONLY+2)a->onlyBlocks=id-A_AL_ONLY;
 else if(id>=A_AL_COMBINE&&id<A_AL_COMBINE+2)a->requireAll=id-A_AL_COMBINE;
 else if(id>=A_AL_MIN&&id<A_AL_MIN+3)a->minimum=1+id-A_AL_MIN;
 else if(id>=A_AL_INK&&id<A_AL_INK+3)colorDialog(&a->ink[id-A_AL_INK]);
 else if(id>=A_AL_EDIT&&id<A_AL_EDIT+TI_COUNT&&(ALERT_ALL&TI_BIT(id-A_AL_EDIT))){
  ui.alertPage=1;ui.alertIndex=id-A_AL_EDIT;
 }else if(id==A_AL_RESET){
  int i=ui.alertIndex;AlertOptions defaults=alertDefaults();
  if(ui.alertPage==1){a->limit[i]=defaults.limit[i];a->margin[i]=defaults.margin[i];}
  else CopyMemory(a->steps[i],defaults.steps[i],sizeof a->steps[i]);
 }else if(id>=A_AL_PICK&&id<A_AL_FIXED+TI_COUNT){
  int column=(id-A_AL_PICK)/10,i=(id-A_AL_PICK)%10;
  if(!(ALERT_ALL&TI_BIT(i)))return;
  ui.alertIndex=i;
  if(column){
   unsigned *mask=column==1?&a->colorMask:column==2?&a->triggerMask:&a->limitMask;
   int *enabled=column==1?&a->highlight:column==2?&a->popup:&a->sustain;
   *mask^=TI_BIT(i);
   if(!*mask)*enabled=0;
   else if(!*enabled)lstrcpyW(ui.notice,L"Выбор сохранится. Для работы включите переключатель над этим столбцом.");
   ui.alertPage=column==3;
  }else if(ui.alertPage==2)ui.alertPage=a->sustain&&!a->popup;
 }
 if(alertDemoUntil){alertView.example=ui.alertIndex;alertView.limitExample=alertLimitTab();}
}
// The top three strips show exactly which number changes. The fixed-threshold
// preview also shows the release point and never labels example values as live.
static void drawAlertExamples(void){
 int i=ui.alertIndex;
 BOOL fixed=alertLimitTab();
 int key=i+fixed*TI_COUNT;
 Surface *rows[]={&ui.live,&ui.preview,&ui.generated};
 RECT screen=alertScreen();Slot area=alertSlot(screen.right-screen.left);
 ui.sampleValid=FALSE;
 if(!ui.alertCache||ui.alertCacheIndex!=key||memcmp(&ui.sampleConfig,&cfg,sizeof cfg)||
    !EqualRect(&ui.bounds,&screen)||memcmp(&ui.tray,&area,sizeof area)){
  ui.alertCache=TRUE;ui.alertCacheIndex=key;ui.sampleConfig=cfg;ui.bounds=screen;ui.tray=area;
  for(int k=0;k<3;k++){
   Metrics model=alertExample(i,k+1,fixed);
   if(!prepareAlert(&model,TI_BIT(i),rows[k],screen,area))dropSurface(rows[k]);
  }
 }
 int x=UI_X+126,w=UI_R-x,maxW=sc(w-24),maxH=sc(ROW_H-11),zoom=1000;
 for(int k=0;k<3;k++)if(rows[k]->dc)
  zoom=min(zoom,min(1000*maxW/rows[k]->w,1000*maxH/rows[k]->h));
 box(0,NAV_H,UI_W,PREVIEW_HEIGHT-NAV_H,0,UI_PANEL);
 for(int k=0;k<3;k++){
  int top=ROW_TOP+ROW_H*k;
  WCHAR label[56];
  if(fixed)lstrcpyW(label,k==0?L"Появление":k==1?L"Показ":L"Скрытие");
  else wsprintfW(label,L"%s%d%s",i==TI_FPS?L"−":L"+",cfg.alerts.steps[i][k],alertUnits(i,TRUE));
  COLORREF color=fixed?(k==2?UI_SUB:UI_LIME):cfg.alerts.ink[k];
  box(UI_X,top+20,8,8,4,color);
  txt(U_SM_BOLD,UI_X+17,top,106,ROW_H-1,color,label,DT_LEFT);
  box(x,top+2,w,ROW_H-5,6,RGB(43,49,58));
  Surface *s=rows[k];
  if(fixed&&k==2){
   WCHAR message[128];
   wsprintfW(message,L"%s   ·   %d%s   ·   Условие больше не выполнено",alertNames[i],releaseValue(i),alertUnits(i,FALSE));
   txt(U_SMALL,x+13,top,w-26,ROW_H,UI_SUB,message,DT_LEFT);
  }else if(s->dc){
   int width=max(1,MulDiv(s->w,zoom,1000)),height=max(1,MulDiv(s->h,zoom,1000));
   int align=cfg.alerts.place==ALERT_LEFT?0:cfg.alerts.place==ALERT_RIGHT?maxW-width:(maxW-width)/2;
   blendSample(s,sc(x+12)+align,sc(top+5)+(maxH-height)/2,width,height);
  }
 }
 rule(0,PREVIEW_HEIGHT-1,UI_W);
}
static void alertHeading(int id,int x,int y,int w,PCWSTR label,BOOL enabled){
 if(isHot(id))box(x+1,y,w-2,36,6,UI_CARD);
 txt(U_SM_BOLD,x+3,y,w-53,36,enabled?UI_LIME:UI_SUB,label,DT_RIGHT);
 sw(id,x+w-42,y+8,enabled);hit(id,x,y,w,36);
}
static void alertCheck(int id,int x,int y,int w,BOOL enabled,BOOL checked,PCWSTR value){
 int a=x+(w-(value?97:18))/2;
 if(isHot(id))box(x+4,y+2,w-8,32,6,UI_LIFT);
 COLORREF color=enabled?UI_LIME:RGB(113,131,150);
 outline(a,y+9,18,18,5,checked?color:isHot(id)?UI_LIME:UI_LOW,checked?color:UI_DARK);
 if(checked)txt(U_ICON,a-1,y,20,36,UI_DARK,L"\uE73E",DT_CENTER);
 if(value){
  int edit=A_AL_EDIT+id-A_AL_FIXED;
  if(isHot(edit))box(a+23,y+2,79,32,5,UI_LIFT);
  txt(U_SMALL,a+27,y,78,36,isHot(edit)?UI_LIME:enabled&&checked?UI_FG:UI_SUB,value,DT_LEFT);
  hit(id,x,y,a+23-x,36);hit(edit,a+23,y,x+w-a-23,36);
 }else hit(id,x,y,w,36);
}
static void alertTable(int x,int y,int w){
 AlertOptions *a=&cfg.alerts;
 int name=w-343;
 section(x,y+6,name,L"Показатель");
 alertHeading(A_AL_COLOR,x+name,y,99,L"Цвет",a->highlight);
 alertHeading(A_AL_POPUP,x+name+99,y,114,L"Скачок",a->popup);
 alertHeading(A_AL_SUSTAIN,x+name+213,y,130,L"Порог",a->sustain);
 rule(x,y+39,w);
 for(int k=0;k<COUNT(alertOrder);k++){
  int i=alertOrder[k],top=y+43+k*38;
  BOOL selected=i==ui.alertIndex;unsigned bit=TI_BIT(i);
  if(selected||isHot(A_AL_PICK+i))box(x-5,top,w+5,36,6,selected?UI_ACCENT:UI_CARD);
  if(selected)box(x-4,top+7,3,22,1,UI_LIME);
  txt(U_TEXT,x+8,top,name-9,36,selected?UI_LIME:UI_FG,alertNames[i],DT_LEFT);
  hit(A_AL_PICK+i,x,top,name,36);
  alertCheck(A_AL_TINT+i,x+name,top,99,a->highlight,a->colorMask&bit,NULL);
  alertCheck(A_AL_TRIGGER+i,x+name+99,top,114,a->popup,a->triggerMask&bit,NULL);
  WCHAR limit[40];wsprintfW(limit,L"%s%d%s",i==TI_FPS?L"≤ ":L"≥ ",a->limit[i],alertUnits(i,FALSE));
  alertCheck(A_AL_FIXED+i,x+name+213,top,130,a->sustain,a->limitMask&bit,limit);
 }
 if(!cfg.quality&&((popupMetrics(a)&TI_BIT(TI_FPS))||ui.alertIndex==TI_FPS))
  hint(x,y+352,w,50,L"Сбор FPS отключён. Для оповещений о падении FPS выберите «Windows» или «ETW» на вкладке «Сбор данных».");
 else hint(x,y+352,w,50,L"Цвет выделяет цифры, «Скачок» показывает строку на время, «Порог» — пока условие выполняется. Нажмите на число для настройки.");
}
static void alertRuleTitle(int x,int y,int w,int i){
 section(x,y+5,w-146,alertNames[i]);
 button(A_AL_RESET,x+w-134,y,134,32,L"По умолчанию",FALSE);
}
static void alertJumpEditor(int x,int y,int w,int i){
 AlertOptions *a=&cfg.alerts;
 alertRuleTitle(x,y,w,i);
 for(int k=0;k<3;k++){
  int top=y+44+k*57,id=A_AL_INK+k;
  outline(x,top+6,32,32,7,isHot(id)?UI_FG:UI_EDGE,a->ink[k]);
  hit(id,x,top+1,36,43);
  WCHAR name[64];wsprintfW(name,L"Уровень %d   ·   %s",k+1,i==TI_FPS?L"снижение на":L"рост на");
  slider(A_AL_STEP+k,x+46,top,w-46,name,&a->steps[i][k],1,maxAlertStep(i),alertUnits(i,TRUE));
 }
 rule(x,y+221,w);
 int half=(w-26)/2;
 slider(A_AL_WINDOW,x,y+234,half,L"Среднее за",&a->window,1,10,L" с");
 slider(A_AL_HOLD,x+w-half,y+234,half,L"Цвет на",&a->hold,1,10,L" с");
 hint(x,y+297,w,55,i==TI_FPS?
  L"Сравниваем FPS со средним в том же окне. Цвета и время общие для всех показателей. Чтобы изменить цвет, нажмите на квадрат.":
  (TI_BIT(i)&TI_TEMPS)?
  L"Рост считаем от среднего в °C. Цвета и время общие для всех показателей. Нажмите на квадрат для смены цвета.":
  L"Рост с 20% до 55% составляет 35 п. п. Цвета и время общие для всех показателей. Нажмите на квадрат для смены цвета.");
}
static void alertLimitEditor(int x,int y,int w,int i){
 AlertOptions *a=&cfg.alerts;
 alertRuleTitle(x,y,w,i);
 slider(A_AL_LIMIT,x,y+46,w,i==TI_FPS?L"Показывать при FPS до":L"Показывать при значении от",
  &a->limit[i],1,maxAlertLimit(i),alertUnits(i,FALSE));
 slider(A_AL_MARGIN,x,y+109,w,L"Запас для скрытия",&a->margin[i],0,maxAlertMargin(i,a->limit[i]),
  i==TI_FPS?L" FPS":alertUnits(i,TRUE));
 WCHAR explanation[160];PCWSTR unit=alertUnits(i,FALSE);
 wsprintfW(explanation,L"Показ при %d%s и %s. Скрытие при %d%s и %s.",
  a->limit[i],unit,i==TI_FPS?L"ниже":L"выше",releaseValue(i),unit,i==TI_FPS?L"выше":L"ниже");
 hint(x,y+167,w,44,explanation);
 rule(x,y+211,w);
 section(x,y+223,w,L"Если выбрано несколько порогов");
 const WCHAR *choices[]={L"Любое условие",L"Все одновременно"};
 segments(A_AL_COMBINE,x,y+255,w,38,choices,2,a->requireAll);
 hint(x,y+304,w,54,a->requireAll?
  L"Панель видна, пока выполняются все отмеченные условия. Если датчик недоступен, его условие не выполняется.":
  L"Панель видна, пока выполняется хотя бы одно отмеченное условие. Длительность и пауза на этот режим не влияют.");
}
static void alertPlacement(int x,int y,int w){
 AlertOptions *a=&cfg.alerts;
 const WCHAR *places[]={L"Слева внизу",L"У часов",L"Сверху"};
 const WCHAR *parts[]={L"Вся строка",L"Сработавшие блоки"};
 const WCHAR *minima[]={L"С 1-го",L"Со 2-го",L"Только 3-й"};
 for(int k=0;k<3;k++){
  int width=(w-20)/3,left=x+(width+10)*k,id=A_AL_PLACE+k;
  BOOL selected=k==a->place;
  outline(left,y,width,78,8,selected?UI_LIME:isHot(id)?UI_SUB:UI_EDGE,selected?UI_ACCENT:UI_CARD);
  box(left+11,y+10,width-22,34,4,UI_DARK);
  box(left+15,y+35,width-30,5,2,UI_LIFT);
  int len=(width-32)/2,start=k==0?left+15:k==1?left+width-len-15:left+(width-len)/2;
  box(start,y+(k==2?15:33),len,8,2,selected?UI_LIME:UI_SUB);
  txt(U_SM_BOLD,left,y+45,width,31,selected?UI_LIME:UI_FG,places[k],DT_CENTER);
  hit(id,left,y,width,78);
 }
 segments(A_AL_ONLY,x,y+91,w,39,parts,2,a->onlyBlocks);
 rule(x,y+146,w);
 txt(U_MED,x,y+157,176,39,UI_FG,L"При скачке",DT_LEFT);
 segments(A_AL_MIN,x+165,y+157,w-165,39,minima,3,a->minimum-1);
 slider(A_AL_DURATION,x,y+211,w,L"Время показа",&a->duration,2,30,L" с");
 slider(A_AL_QUIET,x,y+270,w,L"Пауза после показа",&a->quiet,0,120,L" с");
 hint(x,y+332,w,28,L"Внизу используется оформление панели задач, сверху — игры.");
}
static void pageAlerts(void){
 int x=UI_SECOND,y=UI_Y,w=UI_COL;
 alertTable(UI_X,y,w);
 const WCHAR *tabs[]={L"Скачок",L"Порог",L"Вид панели"};
 segments(A_AL_VIEW,x,y,w,38,tabs,3,ui.alertPage);
 if(ui.alertPage==0)alertJumpEditor(x,y+49,w,ui.alertIndex);
 else if(ui.alertPage==1)alertLimitEditor(x,y+49,w,ui.alertIndex);
 else alertPlacement(x,y+49,w);
}
