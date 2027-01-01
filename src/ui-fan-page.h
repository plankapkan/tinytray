static PCWSTR boardNotice(void){
 switch(board.state){
  case BOARD_ADMIN:return L"Для датчиков платы запустите TinyTray от имени администратора.";
  case BOARD_DRIVER:return L"Для вентиляторов платы нужен подписанный драйвер PawnIO.";
  case BOARD_BUSY:return L"Контроллер занят. Повторите попытку после закрытия других мониторов.";
  case BOARD_OTHER:case BOARD_CHIP:return L"У этой платы нет проверенной схемы разъёмов. Управление платой недоступно.";
  case BOARD_READY:return L"«В строке» добавляет об/мин в блок CPU или GPU. Выберите канал слева, чтобы открыть его кривую.";
  default:return L"Читаем показания вентиляторов…";
 }
}
static void fanList(void){
 int x=UI_X,w=fanPane();
 txt(U_TITLE,x,68,w,35,UI_FG,L"Вентиляторы",DT_LEFT);
 if(fanRunning)button(A_FAN_STOP,x+w-153,70,153,33,L"Вернуть все в авто",FALSE);
 txt(U_SMALL,x+13,109,w-227,30,UI_SUB,L"Канал",DT_LEFT);
 txt(U_SMALL,x+w-232,109,66,30,UI_SUB,L"об/мин",DT_RIGHT);
 txt(U_SMALL,x+w-162,109,67,30,UI_SUB,L"Сигнал",DT_RIGHT);
 txt(U_SMALL,x+w-81,109,78,30,UI_SUB,L"В строке",DT_CENTER);
 for(int i=0;i<FAN_COUNT;i++){
  int y=145+i*46,id=A_FAN_SELECT+i,strip=A_FAN_STRIP+i;
  BOOL selected=ui.fanChannel==i,arm=ui.fanArm&FAN_BIT(i),active=fanRunning&FAN_BIT(i);
  COLORREF fg=selected?UI_FG:UI_SUB;
  box(x,y,w,43,5,selected?UI_SELECTED:isHot(id)||isHot(strip)?UI_LIFT:UI_CARD);
  if(selected)box(x,y+11,3,21,2,UI_ACCENT);
  txt(U_SM_BOLD,x+13,y,w-251,43,fg,fanNames[i],DT_LEFT);
  if(arm||active||((fanFaults|fanRestoreFailed)&FAN_BIT(i)))
   box(x+w-248,y+18,8,8,4,active?UI_ACCENT:arm?UI_FG:UI_WARN);
  WCHAR value[24]=L"—";
  if(data.rpm[i]>=0)wsprintfW(value,L"%d",data.rpm[i]);
  txt(U_MED,x+w-233,y,67,43,data.rpm[i]>0?UI_FG:UI_LOW,value,DT_RIGHT);
  if(data.duty[i]>=0)wsprintfW(value,L"%d %%",data.duty[i]);
  else lstrcpyW(value,L"—");
  txt(U_TEXT,x+w-165,y,70,43,data.duty[i]<0?UI_LOW:fg,value,DT_RIGHT);
  hit(id,x,y,w-77,43);sw(strip,x+w-61,y+11,!!(cfg.fans.strip&FAN_BIT(i)));
  hit(strip,x+w-77,y,77,43);
 }
 hint(x+2,618,w-4,56,boardNotice());
 if(fanRunning||ui.fanArm){
  box(x+3,680,8,8,4,UI_ACCENT);lineText(U_SMALL,x+18,672,w/2-18,UI_SUB,L"Работает");
  box(x+w/2,680,8,8,4,UI_FG);lineText(U_SMALL,x+w/2+15,672,w/2-15,UI_SUB,L"Ждёт запуска");
 }else lineText(U_SMALL,x+2,670,w-4,UI_LOW,L"Прочерк — нет данных. Ноль — нет сигнала RPM.");
}
static void fanSources(FanRule *r,FanInputs in){
 static PCWSTR names[]={L"CPU · °C",L"GPU · °C",L"CPU · %",L"GPU · %"};
 static PCWSTR mix[]={L"ИЛИ  ·  максимум",L"И  ·  минимум",L"Среднее"};
 int x=fanLeft(),w=UI_R-x;
 for(int i=0;i<FS_COUNT;i++){
  int a=x+(w+8)*i/4,b=x+(w+8)*(i+1)/4-8;
  int edit=A_FAN_INPUT+i,use=A_FAN_USE+i;
  BOOL enabled=r->inputs&FAN_BIT(i),selected=i==ui.fanSource;
  COLORREF bg=selected?UI_SELECTED:isHot(edit)||isHot(use)?UI_LIFT:UI_CARD;
  box(a,145,b-a,61,6,bg);
  if(selected)box(a+11,203,b-a-22,3,2,UI_ACCENT);
  outline(a+11,165,20,20,4,enabled?UI_ACCENT:isHot(use)?UI_FG:UI_LOW,enabled?UI_ACCENT:bg);
  if(enabled)txt(U_ICON,a+10,164,22,22,UI_INK,L"\uE73E",DT_CENTER);
  txt(U_SM_BOLD,a+41,149,b-a-44,23,enabled||selected?UI_FG:UI_SUB,names[i],DT_LEFT);
  WCHAR a1[40]=L"Нет данных";
  if(in.v[i]>=0)wsprintfW(a1,L"%d%s  →  %d%%",in.v[i],fanUnit(i),fanCurve(r->knots[i],in.v[i]));
  txt(U_SMALL,a+41,172,b-a-44,24,enabled?UI_SUB:UI_LOW,a1,DT_LEFT);
  hit(use,a,145,38,61);hit(edit,a+38,145,b-a-38,61);
 }
 txt(U_TEXT,x,214,146,34,UI_SUB,L"Связь датчиков",DT_LEFT);
 segments(A_FAN_MIX,x+145,214,w-145,35,mix,3,r->combine);
}
static PCWSTR fanStatus(int ch,BOOL available){
 if(fanRestoreFailed)return L"Проверьте охлаждение. Возврат штатного режима не подтверждён.";
 if(fanRunning&FAN_BIT(ch))return L"Управляет TinyTray. Правки вступят в силу после подтверждения.";
 if(ui.fanArm&FAN_BIT(ch))return L"Кривая ждёт сохранения и подтверждения запуска.";
 if(fanFaults&FAN_BIT(ch))return L"Кривая остановлена. Проверьте датчики и доступ к управлению.";
 if(data.rpm[ch]==0)return L"Нет вращения или канал пуст. Для запуска нужен ненулевой сигнал оборотов.";
 if(data.rpm[ch]<0)return L"Нет показаний оборотов. Можно подготовить и сохранить кривую.";
 if(!available)return L"Запуск недоступен. Проверьте температуру, выбранные датчики и контроллер.";
 return L"Галочка включает датчик. Нажмите на его название, чтобы изменить кривую.";
}
static void pageFans(void){
 fanList();
 int x=fanLeft(),w=UI_R-x,ch=ui.fanChannel;
 WCHAR title[96];
 if(ch==FAN_PUMP){
  txt(U_BIG,x,68,w,35,UI_FG,L"Помпа   ·   PUMP_SYS1",DT_LEFT);
  box(x,145,w,153,8,UI_CARD);
  txt(U_MED,x+24,161,w-48,32,UI_FG,L"Только наблюдение",DT_LEFT);
  hint(x+24,201,w-48,78,L"Для помпы доступен только показ оборотов и текущего выхода. TinyTray не меняет режим этого разъёма. Настройте вентиляторы радиатора на CPU_FAN1.");
  return;
 }
 FanRule *r=&cfg.fans.rule[ch];
 BOOL active=fanRunning&FAN_BIT(ch),pending=ui.fanArm&FAN_BIT(ch);
 BOOL available=!fanRestoreFailed&&fanIsSafe(ch,r,dev!=NULL,GetTickCount64());
 if(active)wsprintfW(title,L"%s   ·   TinyTray %d %%",fanNames[ch],fanSessions[ch].sent);
 else wsprintfW(title,L"Кривая   ·   %s",fanNames[ch]);
 txt(U_BIG,x,68,w-240,35,UI_FG,title,DT_LEFT);
 if(active||pending||available)button(A_FAN_ARM,UI_R-227,70,227,35,
    active?L"Вернуть штатный режим":pending?L"Отменить запуск":L"Запустить при сохранении",pending);
 else{
  box(UI_R-227,70,227,35,5,UI_CARD);
  txt(U_SM_BOLD,UI_R-227,70,227,35,UI_LOW,L"Запуск недоступен",DT_CENTER);
 }
 txt(U_SMALL,x,108,w,30,(fanRestoreFailed||fanFaults&FAN_BIT(ch))?UI_WARN:UI_SUB,fanStatus(ch,available),DT_LEFT);
 FanInputs in=fanValues();
 fanSources(r,in);drawFanCurve(r,in);
 int s=ui.fanSource;
 wsprintfW(title,L"Проба   ·   %s %s",s<2?L"температура":L"нагрузка",s%2?L"GPU":L"CPU");
 slider(A_FAN_TEST_VALUE,x,479,w-179,title,&ui.fanTestValue,fanLow(s),100,fanUnit(s));
 button(A_FAN_TEST,UI_R-154,488,154,35,ui.testingFan?L"К датчикам":L"Проверить",ui.testingFan);
 int half=(w-32)/2,col=UI_R-half;
 slider(A_FAN_FLOOR,x,537,half,L"Минимум",&r->floor,fanFloor(ch),100,L" %");
 slider(A_FAN_SMOOTH,col,537,half,L"Плавный переход",&r->smooth,0,15,L" с");
 slider(A_FAN_RISE,x,595,half,L"Задержка разгона",&r->rise,0,10,L" с");
 slider(A_FAN_FALL,col,595,half,L"Задержка снижения",&r->fall,0,60,L" с");
 button(A_FAN_DEFAULT,x,657,149,35,L"По умолчанию",FALSE);
 button(A_FAN_COPY,x+160,657,119,35,L"Копировать",FALSE);
 if(ui.hasFanCopy)button(A_FAN_PASTE,x+290,657,108,35,L"Вставить",FALSE);
 txt(U_SMALL,x+405,657,w-405,35,UI_SUB,L"Точки можно перетаскивать",DT_RIGHT);
}
