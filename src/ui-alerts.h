// One page for thresholds. Only current readings and the live row are
// repainted on a sensor tick. The two examples never change monitor state.
static const int alertOrder[]={TI_CPU,TI_CPU_TEMP,TI_GPU,TI_GPU_TEMP,TI_RAM,TI_VRAM,TI_PEAK,TI_FPS};
static const WCHAR *alertNames[]={L"Температура CPU",L"Температура GPU",L"Загрузка CPU",L"Загрузка GPU",
 L"Занято RAM",L"Занято VRAM",L"Пик ядра CPU",L"",L"Частота кадров"};
static PCWSTR alertUnits(int i,BOOL margin){
 if(TI_BIT(i)&TI_TEMPS)return L" °C";
 if(i==TI_FPS)return L" FPS";
 return margin?L" п. п.":L"%";
}
static int selectedExample(void){
 unsigned mask=cfg.alerts.limitMask;
 if(mask&&!(mask&TI_BIT(ui.alertIndex)))
  for(int k=0;k<COUNT(alertOrder);k++)if(mask&TI_BIT(alertOrder[k]))return alertOrder[k];
 return ui.alertIndex;
}
static void alertAction(int id){
 AlertOptions *a=&cfg.alerts;
 if(id==A_AL_TEST){
  if(alertDemo)endAlertDemo();
  else{
   alertView.example=selectedExample();alertDemo=TRUE;
   if(!paintAlert()){
    endAlertDemo();lstrcpyW(ui.notice,L"Не удалось показать пример на экране.");
   }
  }
  return;
 }
 if(id==A_AL_ENABLE){
  if(!a->limitMask){lstrcpyW(ui.notice,L"Сначала отметьте хотя бы один показатель.");return;}
  a->enabled^=1;
 }else if(id>=A_AL_PLACE&&id<A_AL_PLACE+3)a->place=id-A_AL_PLACE;
 else if(id>=A_AL_ONLY&&id<A_AL_ONLY+2)a->onlyBlocks=id-A_AL_ONLY;
 else if(id>=A_AL_COMBINE&&id<A_AL_COMBINE+2)a->requireAll=id-A_AL_COMBINE;
 else if(id==A_AL_RESET){
  int i=ui.alertIndex;AlertOptions defaults=alertDefaults();
  a->limit[i]=defaults.limit[i];a->margin[i]=defaults.margin[i];
 }else if(id>=A_AL_PICK&&id<A_AL_FIXED+TI_COUNT){
  BOOL check=id>=A_AL_FIXED;
  int i=id-(check?A_AL_FIXED:A_AL_PICK);
  if(!(ALERT_ALL&TI_BIT(i)))return;
  ui.alertIndex=i;
  if(check){
   a->limitMask^=TI_BIT(i);
   if(!a->limitMask)a->enabled=0;
   else if(!a->enabled)lstrcpyW(ui.notice,L"Чтобы панель появлялась по порогу, включите «Автопоказ».");
  }
 }
 if(alertDemo)alertView.example=selectedExample();
}
static void alertPreviewRow(int k,const WCHAR *label,const Surface *s,const WCHAR *message){
 int x=UI_X+126,w=UI_R-x,top=ROW_TOP+ROW_H*k;
 COLORREF color=k?UI_SUB:s&&s->dc?UI_ACCENT:UI_FG;
 box(UI_X,top,UI_R-UI_X,ROW_H-1,0,UI_BG);
 if(!k)box(UI_X+1,top+21,7,7,4,s&&s->dc?UI_ACCENT:UI_LOW);
 txt(U_SM_BOLD,UI_X+(k?0:15),top,k?121:110,ROW_H-1,color,label,DT_LEFT);
 box(x,top+2,w,ROW_H-5,6,UI_CARD);
 if(!s||!s->dc){
  txt(U_SMALL,x+13,top,w-26,ROW_H,UI_SUB,message,DT_LEFT);
  return;
 }
 int maxW=sc(w-24),maxH=sc(ROW_H-11);
 SIZE size=sampleSize(s,maxW,maxH);
 int align=cfg.alerts.place==ALERT_LEFT?0:cfg.alerts.place==ALERT_RIGHT?maxW-size.cx:(maxW-size.cx)/2;
 blendSample(s,sc(x+12)+align,sc(top+5)+(maxH-size.cy)/2,size.cx,size.cy);
}
static void drawCurrentLimit(void){
 AlertOptions *a=&cfg.alerts;
 unsigned bits=activeAlertBits()&limitMetrics(a);
 WCHAR msg[152],caption[48]=L"Сейчас";
 int count=0,matched=0;U64 due=0;
 for(int i=0;i<TI_COUNT;i++){
  if(a->limitMask&TI_BIT(i)){count++;if(thresholds.matched&TI_BIT(i))matched++;}
  U64 deadline=thresholds.due[i];
  if(deadline&&(!due||deadline<due)&&(!bits||(bits&TI_BIT(i))||a->requireAll))due=deadline;
 }
 U64 now=GetTickCount64();
 int remaining=due>now?(int)((due-now+999)/1000):0;
 if(!a->enabled)lstrcpyW(msg,L"Автопоказ выключен. Ниже — примеры для выбранных порогов.");
 else if(bits&&remaining)wsprintfW(caption,L"Спад · %d с",remaining);
 else if(remaining)wsprintfW(msg,L"Условие выполнено. До показа осталось %d с.",remaining);
 else if(due)lstrcpyW(msg,L"Проверяем условие при следующем замере.");
 else if(a->requireAll)wsprintfW(msg,L"Выполнено условий — %d из %d. Для показа нужны все одновременно.",matched,count);
 else lstrcpyW(msg,L"Ни одно из выбранных условий пока не выполнено.");
 if(bits)lstrcpyW(msg,L"Нет свежих данных для строки.");
 const Surface *live=motion.paired&&motion.expanded?&picture:&alertView.pixels;
 alertPreviewRow(0,caption,bits&&!alertDemo?live:NULL,
                 alertDemo?L"На экране пример. Нажмите Esc для возврата к текущим показаниям.":msg);
}
static void drawAlertExamples(void){
 int i=ui.alertIndex;
 RECT screen=alertScreen();Slot area=alertSlot(screen.right-screen.left);
 ui.sampleValid=FALSE;
 if(!ui.alertCache||ui.alertCacheIndex!=i||memcmp(&ui.sampleConfig,&cfg,sizeof cfg)||
    !EqualRect(&ui.bounds,&screen)||memcmp(&ui.tray,&area,sizeof area)){
  ui.alertCache=TRUE;ui.alertCacheIndex=i;ui.sampleConfig=cfg;ui.bounds=screen;ui.tray=area;
  unsigned one=TI_BIT(i),all=cfg.alerts.limitMask;
  Metrics demo=alertExample(one);
  if(!prepareAlert(&demo,one,&ui.preview,screen,area))dropSurface(&ui.preview);
  demo=alertExample(all);
  if(!all||!prepareAlert(&demo,all,&ui.generated,screen,area))dropSurface(&ui.generated);
 }
 box(0,NAV_H,UI_W,PREVIEW_HEIGHT-NAV_H,0,UI_BG);
 drawCurrentLimit();
 alertPreviewRow(1,L"Один порог",&ui.preview,L"Недостаточно места для примера.");
 alertPreviewRow(2,L"Все пороги",&ui.generated,L"Отметьте показатели для общего примера.");
 rule(0,PREVIEW_HEIGHT-1,UI_W);
}
#define LIMIT_ROW_Y (UI_Y+94)
#define LIMIT_ROW_H 37
static void drawLimitValue(int k){
 int i=alertOrder[k],value=limitReading(i);
 unsigned bit=TI_BIT(i);
 int top=LIMIT_ROW_Y+k*LIMIT_ROW_H,x=UI_X+UI_COL-224;
 BOOL selected=i==ui.alertIndex;
 COLORREF bg=selected?UI_SELECTED:isHot(A_AL_PICK+i)?UI_CARD:UI_BG;
 box(x,top+2,104,LIMIT_ROW_H-6,0,bg);
 WCHAR number[48];
 if(value>=0)wsprintfW(number,L"%d%s",value,alertUnits(i,FALSE));
 else lstrcpyW(number,L"—");
 if(activeAlertBits()&bit)box(x+1,top+14,7,7,4,UI_ACCENT);
 txt(U_TEXT,x+12,top,87,LIMIT_ROW_H-2,value<0?UI_LOW:UI_SUB,number,DT_RIGHT);
}
static void drawLiveLimits(void){
 drawCurrentLimit();
 for(int k=0;k<COUNT(alertOrder);k++)drawLimitValue(k);
}
static void alertTable(int x,int y,int w){
 AlertOptions *a=&cfg.alerts;
 int choice=min(365,w-182);
 sw(A_AL_ENABLE,x,y+9,a->enabled);
 txt(U_MED,x+48,y,w-choice-55,38,a->enabled?UI_FG:UI_SUB,L"Автопоказ",DT_LEFT);
 hit(A_AL_ENABLE,x-4,y,w-choice-4,38);
 const WCHAR *combine[]={L"Любое условие",L"Все одновременно"};
 segments(A_AL_COMBINE,x+w-choice,y,choice,38,combine,2,a->requireAll);
 PCWSTR note=a->requireAll?L"Все отмеченные условия должны выполняться одновременно.":
  L"Для показа достаточно одного отмеченного условия.";
 if(!cfg.quality&&((a->limitMask&TI_BIT(TI_FPS))||ui.alertIndex==TI_FPS))
  note=L"Для FPS выберите Windows или ETW в разделе «Сбор данных».";
 txt(U_SMALL,x,y+41,w,26,UI_SUB,note,DT_LEFT);
 txt(U_SM_BOLD,x+38,y+68,w-265,23,UI_SUB,L"Показатель",DT_LEFT);
 txt(U_SM_BOLD,x+w-224,y+68,99,23,UI_SUB,L"Сейчас",DT_RIGHT);
 txt(U_SM_BOLD,x+w-116,y+68,103,23,UI_SUB,L"Порог",DT_RIGHT);
 for(int k=0;k<COUNT(alertOrder);k++){
  int i=alertOrder[k],top=LIMIT_ROW_Y+k*LIMIT_ROW_H;
  BOOL checked=!!(a->limitMask&TI_BIT(i)),selected=i==ui.alertIndex;
  selectionRow(x-5,top,w+5,LIMIT_ROW_H-2,selected,isHot(A_AL_PICK+i));
  COLORREF border=checked||isHot(A_AL_FIXED+i)?UI_ACCENT:UI_LOW;
  outline(x+6,top+8,18,18,5,border,checked?UI_ACCENT:UI_DARK);
  if(checked)txt(U_ICON,x+5,top-1,20,36,UI_DARK,L"\uE73E",DT_CENTER);
  hit(A_AL_FIXED+i,x-5,top,38,LIMIT_ROW_H-2);
  txt(U_TEXT,x+38,top,w-267,LIMIT_ROW_H-2,UI_FG,alertNames[i],DT_LEFT);
  WCHAR limit[40];wsprintfW(limit,L"%s %d%s",i==TI_FPS?L"≤":L"≥",a->limit[i],alertUnits(i,FALSE));
  txt(U_SM_BOLD,x+w-116,top,103,LIMIT_ROW_H-2,checked?UI_FG:UI_SUB,limit,DT_RIGHT);
  hit(A_AL_PICK+i,x+33,top,w-33,LIMIT_ROW_H-2);
  drawLimitValue(k);
 }
}
static void alertPlacement(int x,int y,int w){
 AlertOptions *a=&cfg.alerts;
 const WCHAR *places[]={L"Слева внизу",L"У часов",L"Сверху"};
 const WCHAR *parts[]={L"Вся строка",L"Сработавшие блоки"};
 for(int k=0;k<3;k++){
  int width=(w-20)/3,left=x+(width+10)*k,id=A_AL_PLACE+k;
  BOOL selected=k==a->place;
  outline(left,y,width,68,8,selected?UI_ACCENT:isHot(id)?UI_SUB:UI_EDGE,selected?UI_SELECTED:UI_CARD);
  box(left+11,y+9,width-22,29,4,UI_DARK);
  box(left+15,y+30,width-30,4,2,UI_LIFT);
  int len=(width-32)/2,start=k==0?left+15:k==1?left+width-len-15:left+(width-len)/2;
  box(start,y+(k==2?13:27),len,7,2,selected?UI_ACCENT:UI_SUB);
  txt(U_SM_BOLD,left,y+38,width,28,selected?UI_ACCENT:UI_FG,places[k],DT_CENTER);
  hit(id,left,y,width,68);
 }
 segments(A_AL_ONLY,x,y+79,w,40,parts,2,a->onlyBlocks);
}
static void pageAlerts(void){
 int x=UI_SECOND,y=UI_Y,w=UI_COL,i=ui.alertIndex,half=(w-28)/2,x2=x+w-half;
 AlertOptions *a=&cfg.alerts;
 alertTable(UI_X,y,w);
 section(x,y+5,w-146,alertNames[i]);
 button(A_AL_RESET,x+w-134,y,134,32,L"По умолчанию",FALSE);
 slider(A_AL_LIMIT,x,y+41,half,L"Порог",&a->limit[i],1,maxAlertLimit(i),alertUnits(i,FALSE));
 slider(A_AL_MARGIN,x2,y+41,half,L"Запас для скрытия",&a->margin[i],0,maxAlertMargin(i,a->limit[i]),alertUnits(i,TRUE));
 WCHAR explanation[160];PCWSTR unit=alertUnits(i,FALSE);
 wsprintfW(explanation,L"Показ при %d%s и %s. Скрытие при %d%s и %s.",
  a->limit[i],unit,i==TI_FPS?L"ниже":L"выше",releaseValue(i),unit,i==TI_FPS?L"выше":L"ниже");
 txt(U_SMALL,x,y+93,w,26,UI_SUB,explanation,DT_LEFT);
 rule(x,y+127,w);
 section(x,y+138,w,L"Задержки для всех порогов");
 slider(A_AL_SHOW_DELAY,x,y+169,half,L"До появления",&a->showDelay,0,MAX_ALERT_DELAY,L" с");
 slider(A_AL_HIDE_DELAY,x2,y+169,half,L"До скрытия",&a->hideDelay,0,MAX_ALERT_DELAY,L" с");
 txt(U_SMALL,x,y+222,w,25,UI_SUB,L"Возврат к прежним значениям отменяет отсчёт.",DT_LEFT);
 rule(x,y+255,w);
 alertPlacement(x,y+270,w);
}
