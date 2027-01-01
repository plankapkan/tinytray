// UI state and the active control sessions have disjoint lifetimes.
// A checked source edits the draft only. A preview never calls an actuator.
static BOOL fanPageVisible(void){
 return settings&&(ui.fanArm||(ui.page==PG_FANS&&!IsIconic(settings)));
}
static int fanPane(void){return 373+(UI_W-UI_MIN_W)/4;}
static int fanLeft(void){return UI_X+fanPane()+29;}
static RECT fanPlot(void){return (RECT){fanLeft()+54,308,UI_R-29,438};}
static int inputX(int value){
 RECT p=fanPlot();int lo=fanLow(ui.fanSource);
 return p.left+MulDiv(bound(value,lo,100)-lo,p.right-p.left,100-lo);
}
static int outputY(int pct){
 RECT p=fanPlot();return p.bottom-MulDiv(pct,p.bottom-p.top,100);
}
static BOOL fanPointId(int id){return id>=A_FAN_POINT&&id<A_FAN_POINT+FAN_POINTS;}
static void fanChooseSource(int s){
 ui.fanSource=s;ui.testingFan=FALSE;ui.fanTestValue=75;ui.fanPoint=3;
}
static void fanChoose(int ch){
 ui.fanChannel=ch;
 int inputs=cfg.fans.rule[ch].inputs;
 for(int s=0;s<FS_COUNT;s++)if(inputs&FAN_BIT(s)){fanChooseSource(s);break;}
}
static void moveFanPoint(int j,int x,int y){
 if(ui.page!=PG_FANS||(unsigned)j>=FAN_POINTS||ui.fanChannel==FAN_PUMP)return;
 FanPoint *p=cfg.fans.rule[ui.fanChannel].knots[ui.fanSource];
 ui.fanPoint=j;
 if(j&&j<FAN_POINTS-1)p[j].x=bound(x,p[j-1].x+3,p[j+1].x-3);
 p[j].y=bound(y,j?p[j-1].y:0,j<FAN_POINTS-1?p[j+1].y:100);
 ui.notice[0]=0;invalidateUI();
}
static void dragFanPoint(int id,int x,int y){
 RECT p=fanPlot();int lo=fanLow(ui.fanSource);
 moveFanPoint(id-A_FAN_POINT,lo+MulDiv(x-p.left,100-lo,p.right-p.left),MulDiv(p.bottom-y,100,p.bottom-p.top));
}
static void adjustFanPoint(int id,int dx,int dy){
 int j=id-A_FAN_POINT;
 FanPoint p=cfg.fans.rule[ui.fanChannel].knots[ui.fanSource][j];
 moveFanPoint(j,p.x+dx,p.y+dy);
}
static unsigned editedSessions(void){
 unsigned edits=0;
 for(int i=0;i<FAN_COUNT;i++)if((fanRunning&FAN_BIT(i))&&
   memcmp(&cfg.fans.rule[i],&fanSessions[i].rule,sizeof(FanRule)))edits|=FAN_BIT(i);
 return edits;
}
static PCWSTR fanFooter(void){
 if(fanRestoreFailed)return L"Автоматический режим не подтверждён. Завершите нагрузку и проверьте охлаждение.";
 if(editedSessions())return ui.trying?L"После сохранения профиля изменённые каналы вернутся в штатный режим.":
  L"Запущенная кривая продолжает работать по старым точкам. Для обновления сохраните и подтвердите изменения.";
 if(ui.testingFan)return L"Проба меняет только расчёт. С 78 °C разгон идёт без задержки, с 81 °C защита требует 100 %.";
 if(ui.fanChannel==FAN_PUMP)return L"Обороты помпы можно вывести в строку. Управление помпой всегда остаётся у платы.";
 if(fanRunning)return L"Кривые работают до сна или выхода из TinyTray. Вернуть штатное управление можно и через меню в трее.";
 return L"Сохранение кривой не меняет обороты. Для управления выберите «Запустить при сохранении» и подтвердите запуск.";
}
static void returnAutomatic(unsigned selected){
 if(settings)ui.fanArm&=~selected;
 stopFans(selected);
 if(settings){ui.notice[0]=0;invalidateUI();postRefresh();}
 if(fanRestoreFailed)notifyFanFailure();
}
static void fanAction(int id){
 int ch=ui.fanChannel;
 FanRule *r=&cfg.fans.rule[ch];
 if(id>=A_FAN_SELECT&&id<A_FAN_SELECT+FAN_COUNT){fanChoose(id-A_FAN_SELECT);return;}
 if(id>=A_FAN_STRIP&&id<A_FAN_STRIP+FAN_COUNT){
  int i=id-A_FAN_STRIP;unsigned bit=FAN_BIT(i);
  cfg.fans.strip^=bit;
  if(cfg.fans.strip&bit)cfg.enabled[i>=FAN_GPU?BLOCK_GPU:BLOCK_CPU]=TRUE;
  return;
 }
 if(id==A_FAN_STOP){returnAutomatic(FAN_OUTPUT_BITS);return;}
 if(ch==FAN_PUMP)return;
 if(id>=A_FAN_INPUT&&id<A_FAN_INPUT+FS_COUNT)fanChooseSource(id-A_FAN_INPUT);
 else if(id>=A_FAN_USE&&id<A_FAN_USE+FS_COUNT){
  int s=id-A_FAN_USE;
  if((unsigned)r->inputs==FAN_BIT(s)){
   lstrcpyW(ui.notice,L"Оставьте хотя бы один источник. Сначала включите другой датчик.");return;
  }
  r->inputs^=FAN_BIT(s);
  if(r->inputs&FAN_BIT(s))fanChooseSource(s);
  else if(s==ui.fanSource)fanChoose(ch);
 }else if(id>=A_FAN_MIX&&id<A_FAN_MIX+3)r->combine=id-A_FAN_MIX;
 else if(fanPointId(id))ui.fanPoint=id-A_FAN_POINT;
 else if(id==A_FAN_TEST)ui.testingFan=!ui.testingFan;
 else if(id==A_FAN_DEFAULT){*r=fanDefaults(ch);fanChoose(ch);}
 else if(id==A_FAN_COPY){ui.fanCopy=*r;ui.hasFanCopy=TRUE;lstrcpyW(ui.notice,L"Все четыре кривые и задержки скопированы. Выберите канал и нажмите «Вставить».");}
 else if(id==A_FAN_PASTE&&ui.hasFanCopy){
  *r=ui.fanCopy;r->floor=max(r->floor,fanFloor(ch));fanChoose(ch);
 }else if(id==A_FAN_ARM){
  if(fanRunning&FAN_BIT(ch))returnAutomatic(FAN_BIT(ch));
  else if(ui.fanArm&FAN_BIT(ch))ui.fanArm&=~FAN_BIT(ch);
  else if(!fanRestoreFailed&&fanIsSafe(ch,r,dev!=NULL,GetTickCount64()))ui.fanArm|=FAN_BIT(ch);
  else lstrcpyW(ui.notice,L"Для запуска нужны свежие показания, ненулевые обороты и доступный контроллер.");
 }
}
// No approval is persisted. Re-read all sensors and check ownership after
// the confirmation dialog, which may have been open for a long time.
static BOOL confirmFans(unsigned edited){
 unsigned changes=edited|ui.fanArm;
 if(!changes)return TRUE;
 if(ui.fanArm&&startupEdit()){
  lstrcpyW(ui.notice,L"Сохраните автозапуск отдельно. Снимите отметки запуска кривых или отмените изменение автозапуска.");return FALSE;
 }
 WCHAR note[1024]=L"";
 if(ui.fanArm||(edited&&!ui.trying)){
  lstrcpyW(note,L"Включить экспериментальное управление до сна или выхода из TinyTray?\n\n");
  for(int i=0;i<FAN_COUNT;i++)if((ui.fanArm|(ui.trying?0:edited))&FAN_BIT(i)){
   lstrcatW(note,fanNames[i]);lstrcatW(note,L"    ");
  }
  lstrcatW(note,L"\n\nУбедитесь, что на выбранных каналах нет помпы и вентиляторы вращаются на заданном минимуме. Не запускайте другие программы управления. При сбое возврат штатного режима может не сработать. Следите за температурой.\n\n");
 }
 if(ui.trying&&edited){
  lstrcatW(note,L"У профиля другие кривые. Вернуть штатный режим для каналов?\n\n");
  for(int i=0;i<FAN_COUNT;i++)if(edited&FAN_BIT(i)){lstrcatW(note,fanNames[i]);lstrcatW(note,L"    ");}
 }
 return MessageBoxW(settings,note,L"TinyTray · Управление вентиляторами",MB_ICONWARNING|MB_YESNO|MB_DEFBUTTON2)==IDYES;
}
static void applyFans(unsigned edited){
 unsigned pending=ui.fanArm;
 if(!edited&&!pending)return;
 if(ui.trying)stopFans(edited);
 // Keep the pending bits in wantedSensors until the handoff is complete.
 if(!ui.trying)for(int i=0;i<FAN_COUNT;i++)if(edited&fanRunning&FAN_BIT(i)){
  fanSessions[i].rule=cfg.fans.rule[i];fanSessions[i].motion.direction=0;
 }
 fanNeeds();sample();sensorStatus();controlFans();
 BOOL ok=!pending||armFans(pending);
 ui.fanArm=0;
 if(!ok||fanRestoreFailed)MessageBoxW(settings,fanRestoreFailed?
   L"Возврат штатного режима не подтверждён. Завершите нагрузку и проверьте охлаждение.":
   L"Настройки сохранены. Новые кривые не запущены. Проверьте датчики, права и приложения, которые уже управляют вентиляторами.",
   L"TinyTray · Охлаждение",MB_OK|MB_ICONWARNING);
}
#include "ui-fan-plot.h"
#include "ui-fan-page.h"
