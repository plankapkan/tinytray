static void pageMeters(void){
 int x=UI_X,y=UI_Y,w=UI_COL;
 section(x,y,w,L"Порядок блоков");
 for(int i=0;i<4;i++){
  int id=cfg.order[i],top=y+40+i*72;
  BOOL selected=id==ui.selected;
  outline(x,top,w,62,9,selected?UI_LIME:UI_EDGE,selected?RGB(36,51,50):isHot(A_PICK+id)?UI_LIFT:UI_CARD);
  box(x+16,top+14,4,34,2,cfg.color[FPS_COLOR+id]);
  lineText(U_MED,x+34,top+8,205,cfg.color[FPS_COLOR+id],groups[id]);
  lineText(U_SMALL,x+34,top+30,215,UI_SUB,groupNames[id]);
  hit(A_PICK+id,x,top,w-150,62);
  for(int j=0;j<2;j++){
   int key=(j?A_DOWN:A_UP)+id,pos=x+w-148+j*37;
   BOOL enabled=(j?i!=3:i!=0);
   if(enabled && isHot(key))box(pos,top+15,32,32,6,UI_HOVER);
   txt(U_ICON,pos,top+14,32,34,enabled?UI_FG:UI_EDGE,j?L"\uE70D":L"\uE70E",DT_CENTER);
   if(enabled)hit(key,pos,top+14,32,34);
  }
  sw(A_TOGGLE+id,x+w-53,top+21,id==BLOCK_FPS?shownFrameMode()!=QUALITY_OFF:cfg.enabled[id]);hit(A_TOGGLE+id,x+w-61,top,61,62);
 }
 hint(x,y+342,w,50,L"Выберите блок для настройки. Стрелки меняют порядок, переключатель скрывает блок целиком.");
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
 int x=UI_X,w=UI_COL,y=UI_Y;
 section(x,y,w,L"Текст и интервалы");
 slider(A_FG,x,y+43,w,L"Непрозрачность текста",&cfg.textOpacity,10,100,L"%");
 slider(A_GAP,x,y+119,w,L"Расстояние между значениями",&cfg.gap,1,20,L" пкс");
 slider(A_PAD,x,y+195,w,L"Поля по краям",&cfg.padding,0,12,L" пкс");
 hint(x,y+278,w,72,L"Оформление общее для двух режимов. Размер шрифта и прозрачность фона можно настроить отдельно на вкладках «Панель задач» и «В игре».");
 x=UI_SECOND;w=UI_R-x;
 section(x,y,w,L"Подписи и единицы");
 int opts[]={O_LABEL,O_SEP,O_UNIT,O_SMALL,O_LATIN,O_FAHRENHEIT,O_ALIGN,O_WARN};
 for(int i=0;i<COUNT(opts);i++){
  toggle(opts[i],x,y+32+i*43,w,43);
  if(i==1||i==5)rule(x,y+32+i*43+43,w);
 }
}
static void pageColor(void){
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
 int x=UI_X,y=UI_Y,w=UI_COL;
 section(x,y,w,L"Частота кадров");
 slider(A_SECONDS,x,y+43,w,L"Длина истории",&cfg.seconds,10,180,L" с");
 slider(A_GWIDTH,x,y+112,w,L"Ширина графика FPS",&cfg.graphWidth,36,260,L" пкс");
 slider(A_THRESH,x,y+181,w,L"Порог просадки от среднего FPS",&cfg.threshold,10,90,L"%");
 slider(A_GHEIGHT,x,y+250,w,L"Высота обоих графиков",&cfg.graphHeight,8,36,L" пкс");
 hint(x,y+310,w,86,L"Если минимальный FPS за секунду падает ниже порога, на графике появляется красная отметка. Для этого нужны покадровые данные ETW.");
 x=UI_SECOND;w=UI_R-x;
 section(x,y,w,L"Ядра процессора");
 slider(A_CWIDTH,x,y+43,w,L"Ширина столбика",&cfg.barWidth,1,6,L" пкс");
 slider(A_CMAX,x,y+112,w,L"Верхняя граница загрузки",&cfg.barScale,80,200,L"%");
 toggle(O_SORT,x,y+185,w,39);
 hint(x,y+247,w,86,L"При частоте выше базовой Windows может показать больше 100%. Увеличьте верхнюю границу, чтобы различать такие пики.");
}
static int availableWidth(void){
 Slot area=currentSlot(0);return max(0,area.right-area.left);
}
static void pagePlace(void){
 int x=UI_X,y=UI_Y,w=UI_COL;
 section(x,y,w,L"Положение");
 for(int i=0;i<2;i++){
  int width=(w-12)/2,a=x+(width+12)*i,k=A_SIDE+i;
  BOOL selected=i==cfg.side;
  outline(a,y+35,width,89,8,selected?UI_LIME:isHot(k)?UI_SUB:UI_EDGE,selected?RGB(31,49,48):UI_CARD);
  box(a+13,y+49,width-26,27,4,UI_DARK);
  for(int j=-2;j<3;j++)box(a+width/2-5+15*j,y+57,10,10,2,j?UI_LIFT:RGB(91,140,188));
  box(a+width-36,y+58,16,3,1,UI_LOW);box(a+width-33,y+64,13,3,1,UI_LOW);
  int pos=i?a+width-85:a+20,len=i?43:53;
  box(pos,y+55,len,15,3,UI_ACCENT);
  for(int j=0;j<3;j++)box(pos+4+j*(len-6)/3,y+60,(len-11)/3,5,1,cfg.color[CPU_COLOR+j]);
  txt(U_SM_BOLD,a,y+80,width,34,selected?UI_LIME:UI_FG,i?L"У часов":L"Слева от «Пуска»",DT_CENTER);
  hit(k,a,y+35,width,89);
 }
 section(x,y+152,w,L"Количество рядов");
 const WCHAR *rows[]={L"Авто",L"Один ряд",L"Два ряда"};
 segments(A_LINES,x,y+187,w,41,rows,3,cfg.lines);
 int room=availableWidth();
 section(x,y+254,w-118,L"Ширина");
 txt(U_TEXT,x+w-134,y+250,86,32,UI_FG,L"Авто",DT_RIGHT);
 sw(A_AUTO,x+w-36,y+256,!cfg.limit);hit(A_AUTO,x+w-110,y+246,110,40);
 if(cfg.limit){
  slider(A_LIMIT,x,y+289,w,L"Ограничить до",&cfg.limit,96,max(2200,min(8192,max(room,cfg.limit))),L" пкс");
 }
 WCHAR help[190];
 if(!cfg.tray.panel)lstrcpyW(help,L"Строка выключена. Включите её переключателем у заголовка или проверьте образец 1:1.");
 else if(room<96)lstrcpyW(help,L"На панели задач мало места. Попробуйте другую сторону.");
 else if(ui.tray.alignRight!=cfg.side)
  wsprintfW(help,L"На выбранной стороне нет места. Строка появится %s, доступно %d пкс.",ui.tray.alignRight?L"у часов":L"слева от «Пуска»",room);
 else if(ui.exampleVisible&&ui.preview.fontSize<cfg.fontSize)
  wsprintfW(help,L"Доступно %d пкс. Чтобы образец поместился, шрифт уменьшен с %d до %d пкс.",room,cfg.fontSize,ui.preview.fontSize);
 else if(ui.exampleVisible)
  wsprintfW(help,L"Образец занимает %d из %d доступных пикселей. Размер шрифта %d пкс.",ui.preview.w,room,ui.preview.fontSize);
 else wsprintfW(help,L"На этой стороне панели доступно %d пкс.",room);
 hint(x,y+(cfg.limit?349:298),w,54,help);
 x=UI_SECOND;
 section(x,y,w,L"Вид строки");
 slider(A_SIZE,x,y+34,w,L"Размер шрифта",&cfg.fontSize,10,36,L" пкс");
 slider(A_BG,x,y+103,w,L"Прозрачность фона",&cfg.opacity,0,100,L"%");
 section(x,y+189,w-160,L"Смещение");
 if(cfg.dx||cfg.dy)button(A_ZERO,x+w-111,y+184,111,35,L"Обнулить",FALSE);
 BOOL right=ui.baseTray.alignRight;
 int travel=bound(ui.baseTray.right-ui.baseTray.left-96,0,400);
 slider(A_DX,x,y+233,w,L"По горизонтали",&cfg.dx,right?-travel:-10,right?0:travel,L" пкс");
 int space=ui.live.dc?ui.tray.height+2-ui.live.h:ui.exampleVisible?ui.tray.height+2-ui.preview.h:32;
 slider(A_DY,x,y+304,w,L"По вертикали",&cfg.dy,-bound(space/2,0,16),bound((space+1)/2,0,16),L" пкс");
}
static void startupRow(int x,int y,int w){
 int id=FAILED(ui.startupStatus)?A_STARTUP_RETRY:A_STARTUP;
 if(isHot(id))box(x-7,y,w+14,38,7,UI_CARD);
 txt(U_MED,x,y,w-154,38,UI_FG,L"Запускать с Windows",DT_LEFT);
 if(id==A_STARTUP_RETRY){
  button(id,x+w-136,y,136,36,L"Проверить ещё",FALSE);
  hint(x,y+42,w,48,L"Не удалось проверить задание TinyTray в Планировщике Windows.");
  return;
 }
 sw(id,x+w-36,y+9,ui.startupWanted);hit(id,x-7,y,w+14,38);
 PCWSTR help=startupEdit()<0?L"Автозапуск отключится после сохранения. TinyTray продолжит работать до выхода.":
  ui.startupSaved?L"При входе в вашу учётную запись TinyTray запускается с правами администратора для доступа к датчику Ryzen и ETW.":
  L"Для доступа к датчику Ryzen и ETW TinyTray будет запускаться с правами администратора. Защищённая копия хранится в Program Files.";
 hint(x,y+42,w,58,help);
}
static PCWSTR frameStatusText(int mode,WCHAR *value){
 if(!mode)return L"Отключено";
 if(mode==QUALITY_FINE&&!session){
  if(frameMode(&ui.before)!=QUALITY_FINE)return L"ETW после сохранения";
  if(traceError==ERROR_ACCESS_DENIED)return L"ETW · нужны права администратора";
  if(traceError){wsprintfW(value,L"ETW · ошибка %lu",traceError);return value;}
 }
 if(!target)return L"Ожидание игры";
 if(data.fps>0){
  const WCHAR *names[]={L"FPS",L"WDDM",L"DXGI",L"Reflex",L"DxgKrnl",L"Direct3D 9"};
  wsprintfW(value,L"%s  ·  %d FPS",names[frameSource],data.fps);return value;
 }
 if(emptySamples<3)return L"Идёт первый замер…";
 if(mode==QUALITY_OS)return L"Нет кадров · попробуйте ETW";
 if(kernelActive&&emptySamples<6)return L"Проверка резервного источника…";
 return L"Нет данных о кадрах";
}
static void pageInput(void){
 int modeFPS=frameMode(&cfg);
 unsigned sources=wantedSensors(&cfg);
 int x=UI_X,y=UI_Y,w=UI_COL;
 section(x,y,w,L"Режим FPS");
 const WCHAR *source[]={L"Выкл.",L"Windows",L"ETW"};
 segments(A_SOURCE,x,y+35,w,40,source,3,modeFPS);
 const WCHAR *detail[]={
  L"Сбор кадров отключён. Остаются только выбранные датчики компьютера.",
  L"Средний FPS и график без прав администратора. Общий счётчик Windows не разделяет кадры игры и генерацию.",
  L"Покадровый замер и оценка генерации кадров. Если игра не передаёт события DXGI, TinyTray проверит события графической системы Windows."};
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
 lineText(U_SMALL,x,y+80,w,UI_SUB,L"График FPS обновляется раз в секунду.");
 section(x,y+119,w,L"Состояние источников");
 const WCHAR *names[]={L"FPS",L"Загрузка CPU",L"Температура CPU",L"Видеокарта",L"Оперативная память"};
 BOOL cpuTemp=(sources&S_TEMP)!=0;
 BOOL missingETW=modeFPS==QUALITY_FINE&&!session&&frameMode(&ui.before)==QUALITY_FINE&&traceError!=0;
 BOOL noFrames=modeFPS&&target&&!data.fps&&emptySamples>=6;
 WCHAR fpsText[96];
 BOOL gpu=(sources&S_GPU_ALL)!=0,hasGpu=data.gpu>=0||data.gpuTemp>=0||data.vram>=0;
 WCHAR temperature[180]={0};
 if(cpuTemp&&data.cpuTemp>=0)wsprintfW(temperature,L"%s  ·  %d °C",tempSource[0]?tempSource:L"Данные доступны",data.cpuTemp);
 const WCHAR *states[]={
  frameStatusText(modeFPS,fpsText),
  !(sources&(S_CPU|S_CORES))?L"Отключено":utility?L"Windows · PDH":L"Windows",
  !cpuTemp?L"Отключено":data.cpuTemp>=0?temperature:sensor.state==RYZEN_NEEDS_ADMIN?L"Нужны права администратора":sensor.state==RYZEN_UNAVAILABLE?L"Датчик недоступен":L"Нет данных",
  !gpu?L"Отключено":hasGpu?L"NVIDIA":L"Нет данных",(sources&S_RAM)?L"Windows":L"Отключено"};
 for(int j=0;j<5;j++){
  int top=y+150+j*29;
  lineText(U_TEXT,x,top,171,UI_FG,names[j]);
  if(j==2&&cpuTemp&&data.cpuTemp<0&&sensor.state==RYZEN_NEEDS_ADMIN)
   button(A_SENSOR,x+w-234,top-1,234,26,L"Разрешить на этот запуск…",FALSE);
  else txt(U_SMALL,x+169,top,w-169,24,(j==0&&(missingETW||noFrames))||(j==2&&cpuTemp&&data.cpuTemp<0)||(j==3&&gpu&&!hasGpu)?UI_WARN:UI_SUB,states[j],DT_RIGHT);
  if(j<4)rule(x,top+26,w);
 }
 rule(x,y+298,w);
 startupRow(x,y+304,w);
}
static void pageGame(void){
 int x=UI_X,y=UI_Y,w=UI_COL;
 const GameOptions *g=&cfg.game;
 section(x,y,w,L"Горячая клавиша");
 WCHAR key[72];shortcutName(key,g->modifiers,g->key);
 button(A_GAME_BIND,x,y+34,w-122,40,ui.recording?L"Нажмите сочетание…":key,ui.recording);
 button(A_GAME_RESET,x+w-112,y+34,112,40,L"Сбросить",FALSE);
 if(ui.recording){
  hint(x,y+86,w,58,L"Подойдут F1–F11, Insert, Home или сочетание с Ctrl, Shift либо Alt. Esc отменяет ввод.");
 }else if(!g->enabled){
  hint(x,y+86,w,58,L"Оверлей выключен. После сохранения горячая клавиша будет свободна.");
 }else if(hud.keyError&&!matchesKey(g)&&g->key==ui.before.game.key&&g->modifiers==ui.before.game.modifiers){
  lineText(U_MED,x,y+84,w,UI_WARN,L"Сочетание занято. Выберите другое.");
 }else{
  hint(x,y+86,w,58,L"Нажмите сочетание в игре, чтобы показать или скрыть строку. Нажмите на него здесь, чтобы изменить.");
 }
 section(x,y+142,w,L"Положение в игре");
 const WCHAR *anchors[]={L"Слева вверху",L"По центру вверху",L"Справа вверху",
                        L"Слева внизу",L"По центру внизу",L"Справа внизу"};
 txt(U_SMALL,x+184,y+142,w-184,24,UI_LIME,anchors[g->anchor],DT_RIGHT);
 int top=y+178,h=154;
 outline(x,top,w,h,8,UI_EDGE,UI_DARK);
 for(int i=0;i<6;i++){
  int a=x+6+(w-12)*(i%3)/3,b=top+6+(h-12)*(i/3)/2,id=A_ANCHOR+i;
  int cw=(w-12)*(i%3+1)/3-(a-x-6),ch=(h-12)/2;
  if(isHot(id))box(a,b,cw,ch,5,UI_CARD);
  int dot=a+12+(cw-31)*(i%3)/2;
  box(dot,b+(i<3?11:ch-18),7,7,4,g->anchor==i?UI_LIME:UI_LIFT);
  hit(id,a,b,cw,ch);
 }
 // Map the physical position into the miniature, including the actual margins.
 RECT bounds=previewBounds();int dw=bounds.right-bounds.left,dh=bounds.bottom-bounds.top;
 int mw=ui.exampleVisible?ui.preview.w:dw/4,mh=ui.exampleVisible?ui.preview.h:20;
 POINT pt=gamePoint(gameArea(bounds),mw,mh);
 int len=bound(MulDiv(mw,w-36,dw),48,w-36),thick=bound(MulDiv(mh,h-34,dh),9,22);
 int bx=x+17+relativePosition(w-34-len,pt.x-bounds.left,dw-mw);
 int by=top+15+relativePosition(h-30-thick,pt.y-bounds.top,dh-mh);
 box(bx,by,len,thick,3,UI_LIME);
 if(by+thick<top+64||by>top+90)txt(U_SMALL,x+14,top+55,w-28,44,UI_SUB,L"Выберите место на экране",DT_CENTER);
 hint(x,y+346,w,55,L"Подходит для оконных игр и режима без рамки. Клики проходят сквозь строку в игру.");
 x=UI_SECOND;
 section(x,y,w,L"Вид строки");
 const WCHAR *rows[]={L"Один ряд",L"Два ряда"};
 segments(A_GAME_ROWS,x,y+34,w,40,rows,2,g->rows-1);
 slider(A_GAME_SIZE,x,y+92,w,L"Размер шрифта",&cfg.game.fontSize,10,36,L" пкс");
 slider(A_GAME_BG,x,y+155,w,L"Прозрачность фона",&cfg.game.opacity,0,100,L"%");
 section(x,y+226,w-150,L"Смещение");
 if(g->offsetX||g->offsetY)button(A_GAME_ZERO,x+w-111,y+221,111,35,L"Обнулить",FALSE);
 slider(A_GAME_X,x,y+267,w,g->anchor%3==1?L"По горизонтали":L"От бокового края",&cfg.game.offsetX,g->anchor%3==1?-400:0,400,L" пкс");
 slider(A_GAME_Y,x,y+332,w,g->anchor<3?L"От верхнего края":L"От нижнего края",&cfg.game.offsetY,0,400,L" пкс");
}

static void styleStrip(const Config *c,int x,int y,int w,int h){
 Config saved=cfg;
 cfg=*c;
 Metrics sample=example(FALSE);
 BOOL visible=preparePreview(&sample,&ui.style,previewBounds(),slot());
 cfg=saved;
 box(x,y,w,h,6,RGB(43,49,58));
 if(!visible){txt(U_SMALL,x,y,w,h,UI_SUB,L"Нет выбранных показателей",DT_CENTER);return;}
 SIZE size=sampleSize(&ui.style,sc(w-22),sc(h-6));
 blendSample(&ui.style,sc(x+11),sc(y)+(sc(h)-size.cy)/2,size.cx,size.cy);
}
static void pageProfiles(void){
 readHistory();
 int x=UI_X,w=UI_R-x;
 const WCHAR *types[]={L"Готовые стили",L"История"};
 segments(A_STYLES,x,76,306,39,types,2,ui.historyMode);
 const WCHAR *targets[]={L"Панель задач",L"В игре"};
 txt(U_SMALL,UI_R-376,76,98,39,UI_SUB,L"Просмотр",DT_RIGHT);
 segments(A_PREVIEW,UI_R-258,76,258,39,targets,2,previewInGame());
 section(x,137,w,ui.trying?L"Примерка":L"Ваши настройки");
 txt(U_SMALL,x+175,137,w-175,24,UI_SUB,L"Образец с одинаковыми данными для сравнения",DT_RIGHT);
 styleStrip(&cfg,x,170,w,54);
 if(!ui.historyMode){
  const WCHAR *names[]={L"Steam",L"Компактный",L"Минимум"};
  const WCHAR *detail[]={
   L"Все показатели, графики и цветные подписи",
   L"Короткие подписи, меньше отступов и вторичных значений",
   L"Только FPS, загрузка CPU, GPU и RAM"};
  for(int i=0;i<3;i++){
   Config c=styleConfig(i);
   int top=240+106*i,id=A_PRESET+i;
   BOOL active=ui.trying&&ui.trial==id&&!memcmp(&c,&cfg,sizeof c);
   lineText(U_MED,x,top+6,150,active?UI_LIME:UI_FG,names[i]);
   lineText(U_SMALL,x+150,top+6,w-300,UI_SUB,detail[i]);
   button(id,UI_R-128,top+1,128,34,active?L"Выбран":L"Примерить",active);
   styleStrip(&c,x,top+43,w,49);
  }
  lineText(U_SMALL,x,565,w,UI_SUB,L"До сохранения можно отменить примерку. После сохранения предыдущий вид останется в истории.");
 }else if(!ui.history.count){
  txt(U_BIG,x,328,w,44,UI_FG,ui.historyError?L"Не удалось прочитать историю":L"Здесь будут предыдущие настройки",DT_CENTER);
  txt(U_TEXT,x,375,w,35,UI_SUB,ui.historyError?L"Проверьте доступ к профилю Windows.":L"При сохранении нового стиля, импорте или сбросе сохраним до пяти версий.",DT_CENTER);
 }else{
  for(int i=0;i<ui.history.count;i++){
   RestorePoint *item=&ui.history.items[i];
   FILETIME local;SYSTEMTIME t={0};WCHAR stamp[48];
   if(FileTimeToLocalFileTime(&item->time,&local))FileTimeToSystemTime(&local,&t);
   wsprintfW(stamp,L"%02d.%02d.%04d",t.wDay,t.wMonth,t.wYear);
   int top=243+69*i;
   lineText(U_SM_BOLD,x,top+1,112,UI_FG,stamp);
   wsprintfW(stamp,L"%02d:%02d:%02d",t.wHour,t.wMinute,t.wSecond);
   lineText(U_SMALL,x,top+23,112,UI_SUB,stamp);
   styleStrip(&item->config,x+112,top,w-255,50);
   button(A_RECALL+i,UI_R-128,top+6,128,38,L"Примерить",FALSE);
  }
 }
 rule(x,603,w);
 section(x,621,w,L"Профиль в файле");
 lineText(U_SMALL,x,651,w-625,UI_SUB,L"Файл .tinytray можно перенести на другой компьютер.");
 button(A_EXPORT,x+450,632,155,39,L"Экспорт…",FALSE);
 button(A_LOAD,x+617,632,155,39,L"Импорт…",FALSE);
 if(isHot(A_RESET))box(UI_R-223,632,223,39,7,UI_CARD);
 txt(U_SMALL,UI_R-223,632,217,39,isHot(A_RESET)?UI_WARN:UI_SUB,L"Исходные настройки",DT_RIGHT);
 hit(A_RESET,UI_R-223,632,223,39);
}
