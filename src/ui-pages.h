static void pageMeters(void){
 title(L"Выберите блок слева, чтобы настроить его содержимое. Стрелки меняют порядок в строке.");
 int x=UI_X,y=UI_Y,w=UI_COL;
 section(x,y,w,L"Порядок блоков");
 for(int i=0;i<4;i++){
  int id=cfg.order[i],top=y+40+i*72;
  BOOL selected=id==ui.selected;
  outline(x,top,w,62,9,selected?UI_LIME:UI_EDGE,selected?RGB(36,51,50):isHot(A_PICK+id)?UI_LIFT:UI_CARD);
  box(x+16,top+14,4,34,2,cfg.color[FPS_COLOR+id]);
  lineText(U_MED,x+34,top+8,205,cfg.color[FPS_COLOR+id],groups[id]);
  lineText(U_SMALL,x+34,top+30,215,UI_SUB,groupNames[id]);
  hit(A_PICK+id,x,top,w-57,62);
  for(int j=0;j<2;j++){
   int key=(j?A_DOWN:A_UP)+id,pos=x+266+j*35;
   BOOL enabled=(j?i!=3:i!=0);
   if(enabled && isHot(key))box(pos,top+15,32,32,6,UI_HOVER);
   txt(U_ICON,pos,top+14,32,34,enabled?UI_FG:UI_EDGE,j?L"\uE70D":L"\uE70E",DT_CENTER);
   if(enabled)hit(key,pos,top+14,32,34);
  }
  sw(A_TOGGLE+id,x+w-53,top+21,id==BLOCK_FPS?shownFrameMode()!=QUALITY_OFF:cfg.enabled[id]);hit(A_TOGGLE+id,x+w-61,top,61,62);
 }
 hint(x,y+342,w,50,L"Нажмите на переключатель, чтобы скрыть блок целиком. Его настройки сохранятся.");
 x=UI_SECOND;w=UI_R-x;
 int id=ui.selected;
 section(x,y,w,groupNames[id]);
 static const int spans[]={O_FPS,O_CPU,O_GPU,O_USEDMEM,O_LABEL};
 int pos=y+36;
 for(int k=spans[id];k<spans[id+1];k++){
  toggle(k,x,pos,w,44);pos+=44;
  if(k+1<spans[id+1])rule(x,pos,w);
 }
 if(id==BLOCK_FPS){
  PCWSTR help=!shownFrameMode()?L"Сбор кадров выключен. Включите блок FPS, чтобы увидеть статистику игры.":
    shownFrameMode()==QUALITY_FINE?L"Когда игра передаёт покадровые данные, здесь доступны минимум, максимум и оценка генерации кадров.":
    L"FPS появится, когда игра начнёт выводить кадры. Если FPS нет или нужны минимум, максимум и оценка генерации, попробуйте ETW.";
  hint(x,pos+13,w,62,help);
  button(A_GO_INPUT,x,pos+88,193,36,L"Настроить сбор FPS",FALSE);
 }else if(id==BLOCK_CPU){
  hint(x,pos+11,w,52,L"Столбики показывают загрузку логических процессоров. Температура доступна при наличии датчика.");
  button(A_GO_INPUT,x,pos+66,193,36,L"Проверить датчики",FALSE);
 }else hint(x,pos+18,w,90,id==BLOCK_GPU?
   L"Драйвер NVIDIA сообщает загрузку, температуру и объём памяти. Недоступные данные скрываются.":
   L"Можно показать занятую и полную память в гигабайтах или оставить только процент загрузки.");
}
static void pageLook(void){
 BOOL game=previewInGame();
 title(L"При прозрачности фона 100% видны только показатели. Непрозрачность текста общая для панели задач и игры.");
 int x=UI_X,w=UI_COL,y=UI_Y;
 section(x,y,w,game?L"Фон в игре":L"Фон на панели задач");
 if(isHot(A_CLEAR))box(x-7,y+31,w+14,38,7,UI_LIFT);
 txt(U_TEXT,x,y+30,w-48,40,UI_FG,L"Прозрачный фон",DT_LEFT);
 sw(A_CLEAR,x+w-36,y+40,game?!cfg.game.opacity:!cfg.opacity);hit(A_CLEAR,x-7,y+30,w+14,40);
 slider(game?A_GAME_BG:A_BG,x,y+81,w,L"Прозрачность фона",game?&cfg.game.opacity:&cfg.opacity,0,100,L"%");
 slider(A_FG,x,y+141,w,L"Непрозрачность текста",&cfg.textOpacity,10,100,L"%");
 section(x,y+211,w,L"Интервалы");
 slider(A_GAP,x,y+250,w,L"Расстояние между значениями",&cfg.gap,1,20,L" пкс");
 slider(A_PAD,x,y+311,w,L"Поля по краям",&cfg.padding,0,12,L" пкс");
 x=UI_SECOND;w=UI_R-x;
 section(x,y,w,L"Подписи и единицы");
 int opts[]={O_LABEL,O_SEP,O_UNIT,O_SMALL,O_LATIN,O_FAHRENHEIT,O_ALIGN,O_WARN};
 for(int i=0;i<COUNT(opts);i++){
  toggle(opts[i],x,y+32+i*43,w,43);
  if(i==1||i==5)rule(x,y+32+i*43+43,w);
 }
}
static void pageColor(void){
 title(L"Нажмите на образец, чтобы выбрать цвет или задать его точные значения RGB.");
 int w=(UI_R-UI_X-28)/3;
 for(int i=0;i<COLORS;i++){
  int x=UI_X+(w+14)*(i%3),y=UI_Y+i/3*64;
  int key=A_COLOR+i;
  outline(x,y,w,54,8,isHot(key)?UI_LIME:UI_EDGE,UI_CARD);
  outline(x+12,y+11,32,32,6,UI_LIFT,cfg.color[i]);
  txt(U_TEXT,x+55,y,w-138,54,UI_FG,colorNames[i],DT_LEFT);
  WCHAR hex[16];COLORREF c=cfg.color[i];
  wsprintfW(hex,L"#%02X%02X%02X",GetRValue(c),GetGValue(c),GetBValue(c));
  txt(U_MONO,x+w-90,y,77,54,UI_SUB,hex,DT_RIGHT);
  hit(key,x,y,w,54);
 }
 button(A_PALETTE,UI_X,UI_Y+338,221,37,L"Вернуть цвета Steam",FALSE);
}
static void pagePlots(void){
 title(L"История FPS обновляется раз в секунду. Высота столбиков CPU показывает загрузку каждого потока.");
 int x=UI_X,y=UI_Y,w=UI_COL;
 section(x,y,w,L"Частота кадров");
 toggle(O_HISTORY,x,y+32,w,39);toggle(O_SCALE,x,y+71,w,39);
 slider(A_SECONDS,x,y+120,w,L"История",&cfg.seconds,10,180,L" с");
 slider(A_GWIDTH,x,y+183,w,L"Ширина графика FPS",&cfg.graphWidth,36,260,L" пкс");
 slider(A_THRESH,x,y+246,w,L"Порог просадки от среднего FPS",&cfg.threshold,10,90,L"%");
 hint(x,y+310,w,86,L"Если минимальный FPS за секунду падает ниже порога, на графике появляется красная отметка. Для этого нужны покадровые данные ETW.");
 x=UI_SECOND;w=UI_R-x;
 section(x,y,w,L"Ядра процессора");
 toggle(O_CORES,x,y+32,w,39);toggle(O_SORT,x,y+71,w,39);
 slider(A_CWIDTH,x,y+120,w,L"Ширина столбика",&cfg.barWidth,1,6,L" пкс");
 slider(A_CMAX,x,y+183,w,L"Верхняя граница загрузки",&cfg.barScale,80,200,L"%");
 slider(A_GHEIGHT,x,y+246,w,L"Высота обоих графиков",&cfg.graphHeight,8,36,L" пкс");
 hint(x,y+310,w,86,L"При частоте выше базовой Windows может показать больше 100%. Увеличьте верхнюю границу, чтобы различать такие пики.");
}
static void pagePlace(void){
 title(L"Строка остаётся внутри основной панели задач и скрывается вместе с ней.");
 int x=UI_X,y=UI_Y,w=UI_R-x;
 section(x,y,w,L"Позиция");
 for(int i=0;i<2;i++){
  int a=x+i*(UI_SECOND-UI_X),k=A_SIDE+i;int col=i?UI_R-UI_SECOND:UI_COL;
  BOOL selected=i==cfg.side;
  outline(a,y+36,col,108,9,selected?UI_LIME:isHot(k)?UI_SUB:UI_EDGE,selected?RGB(32,48,48):UI_CARD);
  box(a+17,y+57,col-34,35,5,UI_DARK);
  for(int j=-2;j<3;j++)box(a+col/2-7+21*j,y+67,14,14,3,j?UI_LIFT:RGB(91,140,188));
  box(a+col-53,y+70,23,3,1,UI_LOW);box(a+col-48,y+76,18,3,1,UI_LOW);
  int pos=i?a+col-143:a+25,len=i?78:109;
  box(pos,y+66,len,17,3,UI_ACCENT);
  for(int j=0;j<3;j++)box(pos+6+j*(len-8)/3,y+72,(len-16)/3-2,5,1,cfg.color[CPU_COLOR+j]);
  txt(U_MED,a,y+100,col,31,selected?UI_LIME:UI_FG,i?L"Справа у часов":L"Слева от «Пуска»",DT_CENTER);
  hit(k,a,y+36,col,108);
 }
 const WCHAR *rows[]={L"Авто",L"Один ряд",L"Два ряда"};
 section(x,y+165,UI_COL,L"Количество рядов");
 segments(A_LINES,x,y+200,UI_COL,41,rows,3,cfg.lines);
 slider(A_LIMIT,x,y+265,UI_COL,L"Максимальная ширина",&cfg.limit,0,2200,L" пкс");
 hint(x,y+326,UI_COL,62,L"Ноль включает автоматическую ширину. При малой ширине размер надписей подстраивается.");
 slider(A_DX,UI_SECOND,y+165,UI_R-UI_SECOND,L"Смещение по горизонтали",&cfg.dx,-400,400,L" пкс");
 slider(A_DY,UI_SECOND,y+234,UI_R-UI_SECOND,L"Смещение по вертикали",&cfg.dy,-16,16,L" пкс");
 hint(UI_SECOND,y+301,UI_R-UI_SECOND,78,L"Положительные значения сдвигают строку вправо и вниз. Если мешают значки программ, уменьшите ширину или измените смещение.");
}
static void pageInput(void){
 title(L"Данные поступают из Windows и драйверов. Если в игре нет FPS, попробуйте режим ETW.");
 int modeFPS=shownFrameMode();
 unsigned sources=wantedSensors(&cfg);
 int x=UI_X,y=UI_Y,w=UI_COL;
 section(x,y,w,L"Режим FPS");
 const WCHAR *source[]={L"Выкл.",L"Windows",L"ETW"};
 segments(A_SOURCE,x,y+35,w,40,source,3,modeFPS);
 const WCHAR *detail[]={
  L"Сбор кадров отключён. Остаются только выбранные датчики компьютера.",
  L"Средний FPS и график без прав администратора. Общий счётчик Windows не разделяет кадры игры и генерацию.",
  L"События DXGI и Reflex для точных интервалов и оценки FG. После сохранения Windows может запросить права администратора."};
 hint(x,y+87,w,75,detail[modeFPS]);
 section(x,y+170,w,L"Отслеживаемое приложение");
 const WCHAR *mode[]={L"Авто",L"Активное",L"Выбрать…"};
 segments(A_TARGET,x,y+202,w,40,mode,3,cfg.selection);
 if(cfg.selection==GAME_PIN)chooser(A_PICKAPP,x,y+255,w,cfg.application[0]?cfg.application:L"Выбрать окно…");
 else if(cfg.selection==GAME_ACTIVE){
  hint(x,y+258,w,66,L"Считать кадры активного окна. Открытие «Пуска» не меняет выбранную цель.");
 }else if(cfg.game.enabled){
  WCHAR key[72],note[230];shortcutName(key,cfg.game.modifiers,cfg.game.key);
  wsprintfW(note,L"Полноэкранная игра выбирается автоматически. Чтобы выбрать окно игры и показать оверлей, нажмите в нём %s.",key);
  hint(x,y+258,w,78,note);
 }else hint(x,y+258,w,78,L"Полноэкранная игра выбирается автоматически. Для игры в окне нажмите «Выбрать…».");
 WCHAR status[380];
 wsprintfW(status,L"Сейчас  ·  %s",!modeFPS?L"сбор FPS отключён":targetName[0]?targetName:L"ожидание приложения");
 lineText(U_SMALL,x,y+341,w,UI_LIME,status);
 x=UI_SECOND;w=UI_R-x;
 section(x,y,w,L"Интервал опроса датчиков");
 chooser(A_PERIOD,x,y+35,w,periodNames[cfg.period]);
 hint(x,y+87,w,67,L"Редкие обновления снижают фоновую нагрузку. Для графика FPS используется отдельный интервал в одну секунду.");
 section(x,y+170,w,L"Состояние источников");
 const WCHAR *names[]={L"FPS",L"Загрузка CPU",L"Температура CPU",L"Видеокарта",L"Оперативная память"};
 BOOL cpuTemp=(sources&S_TEMP)!=0;
 BOOL missingETW=modeFPS==QUALITY_FINE&&!session&&ui.before.enabled[BLOCK_FPS]&&ui.before.quality==QUALITY_FINE;
 BOOL gpu=(sources&S_GPU_ALL)!=0,hasGpu=data.gpu>=0||data.gpuTemp>=0||data.vram>=0;
 const WCHAR *states[]={
  !modeFPS?L"Отключено":modeFPS==QUALITY_FINE?(session?L"ETW + Windows":missingETW?L"Windows · ETW недоступен":L"ETW после сохранения"):L"Windows · WDDM",
  !(sources&(S_CPU|S_CORES))?L"Отключено":utility?L"Windows · PDH":L"Windows",
  !cpuTemp?L"Отключено":data.cpuTemp>=0?tempSource:sensor.state==RYZEN_NEEDS_ADMIN?L"Нужны права администратора":sensor.state==RYZEN_UNAVAILABLE?L"Датчик недоступен":L"Нет данных",
  !gpu?L"Отключено":hasGpu?L"NVIDIA":L"Нет данных",(sources&S_RAM)?L"Windows":L"Отключено"};
 for(int j=0;j<5;j++){
  int top=y+199+j*30;
  lineText(U_TEXT,x,top,171,UI_FG,names[j]);
  txt(U_SMALL,x+169,top,w-169,24,(j==0&&missingETW)||(j==2&&cpuTemp&&data.cpuTemp<0)||(j==3&&gpu&&!hasGpu)?UI_WARN:UI_SUB,states[j],DT_RIGHT);
  if(j<4)rule(x,top+26,w);
 }
 if(cpuTemp&&sensor.state==RYZEN_NEEDS_ADMIN)button(A_SENSOR,x,y+355,w,37,L"Включить датчик Ryzen от администратора…",FALSE);
 else if(cpuTemp&&data.cpuTemp>=0){
  WCHAR info[128];wsprintfW(info,L"Температура процессора    %d °C",data.cpuTemp);
  lineText(U_MED,x,y+355,w,UI_LIME,info);
 }
}
static void pageProfiles(void){
 title(L"Готовые стили меняют оформление и состав строки. Положение и выбранное приложение сохраняются.");
 int x=UI_X,y=UI_Y,w=UI_R-x;
 const WCHAR *names[]={L"Steam",L"Компактный",L"Минимум"};
 const WCHAR *detail[]={
  L"Цветные подписи, графики FPS и загрузки ядер, частоты и память.",
  L"Меньше шрифт и интервалы. Только текущие значения без общих объёмов памяти.",
  L"Только FPS, загрузка CPU и GPU, процент занятой памяти. Опрос датчиков раз в 3 секунды."};
 for(int i=0;i<3;i++){
  int a=y+78*i;
  box(x,a,w,67,8,UI_CARD);lineText(U_MED,x+17,a+8,w-200,UI_FG,names[i]);
  lineText(U_SMALL,x+17,a+33,w-166,UI_SUB,detail[i]);
  button(A_PRESET+i,UI_R-134,a+15,117,36,L"Выбрать",FALSE);
 }
 section(x,y+243,w,L"Перенос на другой компьютер");
 hint(x,y+276,w,55,L"Настройки сохраняются в реестре текущего пользователя Windows. Нажмите «Экспорт профиля…» внизу, скопируйте файл .tinytray на другой ПК, выберите «Импорт профиля…» и нажмите «Сохранить».");
 rule(x,y+337,w);
 lineText(U_SMALL,x,y+357,w-190,UI_SUB,L"Сброс вернёт исходные настройки панели задач, игры и горячей клавиши.");
 button(A_RESET,UI_R-166,y+350,166,38,L"Сбросить всё",FALSE);
}

static void pageGame(void){
 title(L"Нажмите сочетание в игре, чтобы показать или скрыть строку. При переключении на другое окно она исчезнет.");
 int x=UI_X,y=UI_Y,w=UI_COL;
 const GameOptions *g=&cfg.game;
 section(x,y,w,L"Горячая клавиша");
 sw(A_GAME_ENABLE,x+w-36,y+2,g->enabled);hit(A_GAME_ENABLE,x,y,w,26);
 WCHAR key[72];shortcutName(key,g->modifiers,g->key);
 button(A_GAME_BIND,x,y+34,w-122,40,ui.recording?L"Нажмите сочетание…":key,ui.recording);
 button(A_GAME_RESET,x+w-112,y+34,112,40,L"Сбросить",FALSE);
 if(ui.recording){
  hint(x,y+86,w,58,L"Подойдут F1–F11, Insert, Home или сочетание с Ctrl, Shift либо Alt. Esc отменяет ввод.");
 }else if(!g->enabled){
  hint(x,y+86,w,58,L"После сохранения TinyTray освободит сочетание и скроет оверлей. Строка в трее останется на месте.");
 }else if(hud.keyError&&!matchesKey(g)&&g->key==ui.before.game.key&&g->modifiers==ui.before.game.modifiers){
  lineText(U_MED,x,y+84,w,UI_WARN,L"Сочетание занято. Выберите другое.");
 }else{
  hint(x,y+86,w,58,L"Нажмите на сочетание, чтобы задать своё. Оверлей пропускает щелчки мыши в игру.");
 }
 section(x,y+151,w,L"Положение в окне");
 const WCHAR *anchors[]={L"Слева вверху",L"По центру вверху",L"Справа вверху",
                        L"Слева внизу",L"По центру внизу",L"Справа внизу"};
 txt(U_SMALL,x+184,y+151,w-184,24,UI_LIME,anchors[g->anchor],DT_RIGHT);
 for(int i=0;i<6;i++){
  int a=x+140*(i%3),b=y+186+66*(i/3),id=A_ANCHOR+i;
  BOOL selected=i==g->anchor;
  outline(a,b,133,59,7,selected?UI_LIME:isHot(id)?UI_SUB:UI_EDGE,selected?RGB(32,48,48):UI_CARD);
  box(a+8,b+8,117,43,4,UI_DARK);
  int bx=a+13+26*(i%3),by=b+(i<3?13:35);
  box(bx,by,55,11,2,selected?UI_ACCENT:UI_LIFT);
  for(int j=0;j<4;j++)box(bx+4+j*12,by+4,10,3,1,cfg.color[FPS_COLOR+j]);
  hit(id,a,b,133,59);
 }
 hint(x,y+330,w,72,L"Подходит для оконного режима и окна без рамки. Если игра занимает весь экран и строка не видна, выберите «Без рамки» в настройках игры.");
 x=UI_SECOND;w=UI_R-x;
 section(x,y,w,L"Оформление в игре");
 const WCHAR *rows[]={L"Один ряд",L"Два ряда"};
 segments(A_GAME_ROWS,x,y+34,w,40,rows,2,g->rows-1);
 slider(A_GAME_SIZE,x,y+89,w,L"Размер шрифта",&cfg.game.fontSize,10,36,L" пкс");
 slider(A_GAME_BG,x,y+150,w,L"Прозрачность фона",&cfg.game.opacity,0,100,L"%");
 slider(A_GAME_X,x,y+211,w,g->anchor%3==1?L"Сдвиг по горизонтали":L"Отступ от бокового края",&cfg.game.offsetX,g->anchor%3==1?-400:0,400,L" пкс");
 slider(A_GAME_Y,x,y+272,w,g->anchor<3?L"Отступ сверху":L"Отступ снизу",&cfg.game.offsetY,0,400,L" пкс");
 hint(x,y+330,w,69,L"Эти параметры действуют только в игре. Показатели, шрифты, графики и цвета общие с панелью задач.");
}
