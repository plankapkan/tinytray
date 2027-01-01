// The picker and the composition page edit the same switches.
static int *plotSwitch(int id){
 if(id==BLOCK_FPS)return &cfg.show[O_HISTORY];
 if(id==BLOCK_CPU)return &cfg.show[O_CORES];
 return &cfg.plots[id-BLOCK_GPU].enabled;
}
static BOOL plotGroupShown(int id){
 return id==BLOCK_FPS?shownFrameMode()!=QUALITY_OFF:cfg.enabled[id];
}
static BOOL plotShown(int id){return plotGroupShown(id)&&*plotSwitch(id);}
static void plotSample(int id,const Metrics *model,int x,int y,int w,int h){
 int saved=SaveDC(ui.dc);
 SetMapMode(ui.dc,MM_TEXT);
 Paint p={.dc=ui.dc,.m=model,.x=sc(x),.y=sc(y),.size=sc(22),.rowH=sc(h),.pass=1};
 int width=sc(w),height=sc(cfg.graphHeight);
 if(id==BLOCK_FPS)fpsHistory(&p,width,height,FALSE);
 else if(id==BLOCK_CPU){
  int span=model->num*(max(1,px(&p,cfg.barWidth))+1)-1;
  p.x+=(width-span)/2;coreBars(&p);
 }else{
  int i=id-BLOCK_GPU;
  height=sc(cfg.plots[i].height);
  drawLoadHistory(&p,i,p.x,p.y+(p.rowH-height)/2,width,height);
 }
 RestoreDC(ui.dc,saved);
}
static void plotPicker(int x,int y,int w){
 static const WCHAR *labels[]={L"Частота кадров",L"Загрузка по ядрам",L"Загрузка видеокарты",L"Занятая память"};
 Metrics model=example(FALSE);
 // Fill the thumbnail at every history length, independently of live sensors.
 for(int i=0;i<LOAD_CAPACITY;i++){
  model.values[i]=141+(i*7%6);
  model.lows[i]=137;
  if(i%27==19){model.values[i]=92;model.lows[i]=16;}
 }
 model.count=LOAD_CAPACITY;
 section(x,y,w,L"Графики в строке");
 for(int k=0;k<BLOCKS;k++){
  int id=cfg.order[k],top=y+40+k*72,key=A_PLOT_ENABLE+id;
  BOOL selected=id==ui.selected;
  outline(x,top,w,62,9,selected?UI_ACCENT:UI_EDGE,selected?UI_SELECTED:isHot(A_PICK+id)?UI_LIFT:UI_CARD);
  box(x+16,top+14,4,34,2,cfg.color[FPS_COLOR+id]);
  lineText(U_MED,x+34,top+8,w-250,cfg.color[FPS_COLOR+id],groups[id]);
  lineText(U_SMALL,x+34,top+30,w-250,UI_SUB,labels[id]);
  plotSample(id,&model,x+w-204,top+12,120,38);
  hit(A_PICK+id,x,top,w-64,62);
  sw(key,x+w-57,top+21,plotShown(id));hit(key,x+w-64,top,64,62);
 }
 hint(x,y+342,w,55,!plotGroupShown(ui.selected)?
      L"Блок скрыт. Если включить график, в строке также появятся выбранные показатели блока.":
      ui.selected>=BLOCK_GPU?
      L"На миниатюре показан пример. Реальная история заполняется после включения графика. Новые значения появляются справа.":
      L"Миниатюры показывают примеры. Выберите график для настройки и включите его переключателем.");
}
static void loadEditor(int i,int x,int y,int w){
 LoadPlot *plot=&cfg.plots[i];
 const WCHAR *styles[]={L"Линия",L"Столбики"};
 const WCHAR *tints[]={L"Как у блока",L"По нагрузке",L"Свой…"};
 section(x,y,w,i==PLOT_GPU?L"Загрузка видеокарты":L"Занятая оперативная память");
 txt(U_TEXT,x,y+37,73,38,UI_FG,L"Вид",DT_LEFT);
 segments(A_PLOT_STYLE,x+75,y+37,w-75,38,styles,2,plot->style);
 txt(U_TEXT,x,y+84,73,38,UI_FG,L"Цвет",DT_LEFT);
 segments(A_PLOT_TINT,x+75,y+84,w-75,38,tints,3,plot->tint);
 box(x+w-30,y+96,14,14,4,plot->color);
 slider(A_PLOT_SECONDS,x,y+141,w,L"Длина истории",&plot->seconds,10,LOAD_CAPACITY,L" с");
 slider(A_PLOT_WIDTH,x,y+206,w,L"Ширина графика",&plot->width,36,260,L" пкс");
 slider(A_PLOT_HEIGHT,x,y+271,w,L"Высота графика",&plot->height,8,36,L" пкс");
 if(isHot(A_PLOT_SCALE))box(x-7,y+331,w+14,41,6,UI_LIFT);
 txt(U_TEXT,x,y+330,w-50,43,UI_FG,L"Подписи шкалы от 0 до 100%",DT_LEFT);
 sw(A_PLOT_SCALE,x+w-40,y+341,plot->scale);hit(A_PLOT_SCALE,x-7,y+330,w+14,43);
}
static void pagePlots(void){
 int x=UI_SECOND,y=UI_Y,w=UI_COL;
 plotPicker(UI_X,y,w);
 if(ui.selected==BLOCK_FPS){
  section(x,y,w,L"Частота кадров");
  slider(A_SECONDS,x,y+40,w,L"Длина истории",&cfg.seconds,10,180,L" с");
  slider(A_GWIDTH,x,y+102,w,L"Ширина графика FPS",&cfg.graphWidth,36,260,L" пкс");
  slider(A_THRESH,x,y+164,w,L"Порог просадки от среднего FPS",&cfg.threshold,10,90,L"%");
  slider(A_GHEIGHT,x,y+226,w,L"Высота графиков FPS и CPU",&cfg.graphHeight,8,36,L" пкс");
  toggle(O_SCALE,x,y+280,w,40);
  hint(x,y+334,w,65,L"Если минимальный FPS за секунду падает ниже порога, на графике появляется красная отметка. Для этого нужны покадровые данные ETW.");
 }else if(ui.selected==BLOCK_CPU){
  section(x,y,w,L"Ядра процессора");
  slider(A_CWIDTH,x,y+40,w,L"Ширина столбика",&cfg.barWidth,1,6,L" пкс");
  slider(A_CMAX,x,y+109,w,L"Верхняя граница загрузки",&cfg.barScale,80,200,L"%");
  slider(A_GHEIGHT,x,y+178,w,L"Высота графиков FPS и CPU",&cfg.graphHeight,8,36,L" пкс");
  toggle(O_SORT,x,y+243,w,40);
  hint(x,y+304,w,86,L"При частоте выше базовой Windows может показать больше 100%. Увеличьте верхнюю границу, чтобы различать такие пики.");
 }else loadEditor(ui.selected-BLOCK_GPU,x,y,w);
}
