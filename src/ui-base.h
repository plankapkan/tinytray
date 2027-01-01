// Native, DPI-scaled settings window. No browser, frameworks or background UI process.
#define UI_CLASS L"TinyTray.Settings.6"
#define UI_MIN_W 1160
#define UI_W (ui.width?ui.width:UI_MIN_W)
#define UI_H 768
#define UI_X 34
#define UI_R (UI_W-UI_X)
#define UI_COL ((UI_W-2*UI_X-56)/2)
#define UI_Y 297
#define UI_BOTTOM 704
#define UI_SECOND (UI_R-UI_COL)
#define NAV_H 56
#define ROW_TOP 69
#define ROW_H 49
#define PREVIEW_HEIGHT (ROW_TOP+ROW_H*3+13)
#define HISTORY_COUNT 5
#define UI_LIME RGB(148,228,195)
#define UI_FG RGB(236,239,244)
#define UI_SUB RGB(160,172,189)
#define UI_LOW RGB(134,148,166)
#define UI_BG RGB(22,25,31)
#define UI_CARD RGB(32,37,45)
#define UI_EDGE RGB(53,61,73)
#define UI_ACCENT RGB(43,66,61)
#define UI_LIFT RGB(53,62,74)
#define UI_HOVER RGB(62,73,88)
#define UI_PANEL RGB(28,32,39)
#define UI_DARK RGB(15,18,24)
#define UI_WARN RGB(238,193,118)
enum { U_TEXT,U_SMALL,U_MED,U_TITLE,U_MONO,U_ICON,U_BIG,U_SM_BOLD,U_FONTS };
enum { PG_METERS, PG_FONTS, PG_LOOK, PG_COLOR, PG_PLOTS, PG_PLACE, PG_INPUT, PG_PROFILES, PG_GAME, PG_ICONS, PG_ALERTS, PG_COUNT };
enum {
 A_TAB=10,A_PICK=30,A_TOGGLE=40,A_UP=50,A_DOWN=60,A_OPTION=80,A_COLOR=130,
 A_SIZE=160,A_GAP,A_BG,A_FG,A_PAD,A_SECONDS,A_GWIDTH,A_GHEIGHT,A_THRESH,A_CWIDTH,A_CMAX,
 A_DX,A_DY,A_LIMIT,A_AUTO,A_SENSOR,A_PALETTE,A_PERIOD,A_PICKAPP,A_LOAD,A_EXPORT,A_RESET,A_SAVE,A_CANCEL,
 A_SIDE=210,A_LINES=220,A_SOURCE=230,A_TARGET=240,A_PRESET=250,A_TITLEWT=260,A_VALUEWT=270,A_SCOPE=280,A_FONTTRACK=289,A_FAMILY=300,
 A_GAME_ENABLE=320,A_GAME_BIND,A_GAME_RESET,A_GAME_X,A_GAME_Y,A_GAME_SIZE,A_GAME_BG,A_GAME_ROWS=330,A_ANCHOR=340,
 A_PREVIEW=350,A_PREVIEW_GAME,A_GO_INPUT,A_UNDO,A_STYLES,A_HISTORY,A_NATIVE,A_ZERO,A_GAME_ZERO,
 A_RECALL=370,A_SECTION=390,A_PANEL_ENABLE=405,A_TRAY_ENABLE,A_MAIN_ICON,A_ONLY_ICONS_GAME,
 A_ICON_PICK=410,A_ICON_TOGGLE=420,A_TINT=430,A_WARM=435,A_HOT,A_FIXED,A_LEVEL=440,A_SWATCH=450,
 A_ICON_VIEW=470,A_NUM_OUTLINE=472,A_NUM_SIZE,A_NUM_RESET,A_MARK_COLOR,A_ICON_UNIT,A_TEMP_UNIT=477,A_NUM_WINDOWS=479,A_MARK=480,A_NUM_WEIGHT=490,A_MARK_WEIGHT=500,A_STARTUP=510,A_STARTUP_RETRY,
 A_PLOT_ENABLE=520,A_PLOT_OPEN=524,A_PLOT_STYLE=530,A_PLOT_TINT=535,A_PLOT_SCALE=540,A_PLOT_SECONDS,A_PLOT_WIDTH,A_PLOT_HEIGHT,
 A_AL_COLOR=550,A_AL_POPUP,A_AL_TEST,A_AL_RESET,A_AL_WINDOW,A_AL_HOLD,A_AL_DURATION,A_AL_QUIET,
 A_AL_VIEW=560,A_AL_PLACE=563,A_AL_MIN=566,A_AL_INK=570,A_AL_STEP=573,
 A_AL_PICK=580,A_AL_TINT=590,A_AL_TRIGGER=600,A_AL_FIXED=610,
 A_AL_SUSTAIN=620,A_AL_LIMIT,A_AL_MARGIN,A_AL_COMBINE=624,A_AL_ONLY=627,A_AL_EDIT=630
};
typedef struct {int id,x,y,w,h,lo,hi;int *slider;} Hit;
typedef struct {FILETIME time; Config config;} RestorePoint;
typedef struct {int count; RestorePoint items[HISTORY_COUNT];} StyleHistory;
typedef struct {
 Config before,personal;
 StyleHistory history,previousHistory;
 BOOL trying,historyMode,historyLoaded,historyError,historyWritten;
 BOOL startupSaved,startupWanted;
 HRESULT startupStatus;
 int page,selected,hot,pressed,focus,trial,manualWidth,personalWidth;
 int count,scale,width,modal;
 BOOL keyboard,recording,previewOnly;
 int previewTarget,wheelTarget,iconIndex;
 int alertIndex,alertPage,alertCacheIndex;
 BOOL alertCache;
 BOOL iconFonts;
 int fontScope,fontIndex,fontTop,wheel,seekLength;
 ULONGLONG seekTime;
 WCHAR seek[LF_FACESIZE];
 Hit hits[128],drag;
 HFONT fonts[U_FONTS];
 HDC dc;
 HWND sampleWindow;
 Surface buffer,preview,live,generated,scaled,style;
 Surface numbers[TI_COUNT];IconReading readings[TI_COUNT];
 NumberFont iconFontCache;
 BOOL exampleVisible,sampleValid,wasGame;
 Config sampleConfig;
 Metrics liveData;
 RECT bounds;
 Slot tray,baseTray;
 int zoom;
 WCHAR notice[150];
} SettingsState;
static SettingsState ui;
// A machine privilege must never be enabled by importing a profile.
static int startupEdit(void){return ui.startupWanted-ui.startupSaved;}
static BOOL changedSettings(void){return startupEdit()||memcmp(&cfg,&ui.before,sizeof cfg);}

static const WCHAR *pages[]={L"Показатели",L"Шрифты",L"Оформление",L"Цвета",L"Графики",L"Панель задач",L"Сбор данных",L"Профили",L"В игре",L"Значки",L"Оповещения"};
static const WCHAR *periodNames[]={L"0,5 секунды",L"1 секунда",L"2 секунды",L"3 секунды",L"5 секунд"};
static const WCHAR *groupNames[]={L"Кадры в секунду",L"Процессор",L"Видеокарта",L"Оперативная память"};
static const WCHAR *optionNames[]={
 L"Частота кадров",L"Генерация · DLSS, FSR или FG",L"Минимум и максимум за секунду",
 L"График FPS",L"Подписи шкалы",L"Общая загрузка",L"Самое загруженное ядро",L"Загрузка по ядрам",
 L"Температура процессора",L"Средняя частота",L"Максимальная частота",
 L"Загрузка видеокарты",L"Температура видеокарты",L"Занято видеопамяти",L"Объём видеопамяти",
 L"Занято памяти",L"Объём памяти",L"Занято в процентах",L"Названия блоков",L"Единицы измерения",
 L"Разделители",L"Мелкие единицы сверху",L"Сначала загруженные ядра",
 L"Выделять переполнение памяти",L"Жирные заголовки",L"Жирные цифры",L"Фаренгейт вместо Цельсия",
 L"Латиница · GB, GHz",L"Резерв места под три цифры"
};
static const WCHAR *colorNames[]={L"Значения",L"Детали",L"Единицы",L"Разделители",L"Фон",L"Генерация",L"FPS",L"CPU",L"GPU",L"RAM",
 L"Линия FPS",L"Просадки",L"Ядра · низ",L"Ядра · середина",L"Ядра · верх"};
static int sc(int n){return MulDiv(n,ui.scale,100);}
static int logical(int n){return MulDiv(n,100,ui.scale);}
static void invalidateUI(void){if(settings)InvalidateRect(settings,NULL,FALSE);}
// Work in real display pixels. The straight spans are solid and the narrow
// curved boundary uses 8x8 subpixel coverage; GDI RoundRect has no antialiasing.
static DWORD rgbPixel(COLORREF c){
 return (GetRValue(c)<<16)|(GetGValue(c)<<8)|GetBValue(c);
}
static DWORD over64(DWORD dst,DWORD src,int coverage){
 DWORD inverse=64-coverage;
 DWORD rb=((dst&0xff00ff)*inverse+(src&0xff00ff)*coverage+0x200020)>>6;
 DWORD green=((dst&0x00ff00)*inverse+(src&0x00ff00)*coverage+0x002000)>>6;
 return (rb&0xff00ff)|(green&0x00ff00);
}
static int edgeCoverage(int x2,int y2,int diameter){
 int delta=x2*x2+y2*y2-diameter*diameter;
 if(delta < -3*diameter-2)return 64;
 if(delta > 3*diameter+2)return 0;
 int n=0,r2=diameter*diameter*64;
 for(int y=y2*8-7;y<=y2*8+7;y+=2){
  for(int x=x2*8-7;x<=x2*8+7;x+=2)n+=(x*x+y*y<=r2);
 }
 return n;
}
static void box(int x,int y,int w,int h,int radius,COLORREF color){
 if(w<=0||h<=0)return;
 if(radius<=0){fill(ui.dc,x,y,w,h,color);return;}
 Surface *s=&ui.buffer;
 int a=sc(x),b=sc(y),c=sc(x+w),d=sc(y+h);
 if(w==h&&radius*2>=w){c=a+sc(w);d=b+sc(h);}
 int diam=min(min(c-a,d-b),sc(radius*2));
 if(radius*2>=min(w,h))diam=min(c-a,d-b);
 if(diam<=0)return;
 DWORD pixel=rgbPixel(color);GdiFlush();
 int l=max(0,a),r=min(s->w,c),v=min(s->h,d);
 for(int j=max(b,0);j<v;j++){
  int dy=diam-min((j-b)*2+1,(d-j)*2-1);
  DWORD *row=s->bits+j*s->w;
  for(int i=l;i<r;i++){
   int dx=diam-min((i-a)*2+1,(c-i)*2-1);
   if(dy<=0||dx<=0){row[i]=pixel;continue;}
   int cov=edgeCoverage(dx,dy,diam);
   if(cov==64)row[i]=pixel;
   else if(cov)row[i]=over64(row[i],pixel,cov);
  }
 }
}
static void outline(int x,int y,int w,int h,int r,COLORREF stroke,COLORREF inside){
 box(x,y,w,h,r,stroke);box(x+1,y+1,w-2,h-2,max(r-1,0),inside);
}
static void txt(int font,int x,int y,int w,int h,COLORREF color,PCWSTR str,UINT align){
 if(w<=0||!str)return;
 RECT r={x,y,x+w,y+h};
 HGDIOBJ old=SelectObject(ui.dc,ui.fonts[font]);SetTextColor(ui.dc,color);
 DrawTextW(ui.dc,str,-1,&r,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS|align);
 SelectObject(ui.dc,old);
}
static void lineText(int f,int x,int y,int w,COLORREF c,PCWSTR str){txt(f,x,y,w,24,c,str,DT_LEFT);}
static void hint(int x,int y,int w,int h,PCWSTR str){
 RECT r={x,y,x+w,y+h};HGDIOBJ old=SelectObject(ui.dc,ui.fonts[U_SMALL]);SetTextColor(ui.dc,UI_SUB);
 DrawTextW(ui.dc,str,-1,&r,DT_WORDBREAK|DT_NOPREFIX|DT_LEFT);
 SelectObject(ui.dc,old);
}
static void initUIFonts(void){
 const int size[]={15,14,16,23,14,17,19,14};
 const int weight[]={400,400,600,600,400,400,700,600};
 for(int i=0;i<U_FONTS;i++){
  PCWSTR font=i==U_ICON?L"Segoe MDL2 Assets":i==U_MONO?L"Consolas":L"Segoe UI";
  ui.fonts[i]=CreateFontW(-size[i],0,0,0,weight[i],0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,font);
 }
}
static BOOL previewInGame(void){
 return ui.page==PG_GAME||(ui.page!=PG_PLACE&&ui.previewTarget==2);
}
static int shownFrameMode(void){
 return cfg.enabled[BLOCK_FPS]?cfg.quality:QUALITY_OFF;
}
static int frameMode(const Config *c){
 return (c->enabled[BLOCK_FPS]||(selectedIcons(c)&TI_FRAMES)||
         (popupMetrics(&c->alerts)&TI_BIT(TI_FPS)))?c->quality:QUALITY_OFF;
}
static void setFrameMode(int mode){
 cfg.quality=mode;
 if(mode&&!(selectedIcons(&cfg)&TI_FRAMES)&&!(popupMetrics(&cfg.alerts)&TI_BIT(TI_FPS)))cfg.enabled[BLOCK_FPS]=1;
}
static BOOL isHot(int id){return ui.hot==id || (ui.keyboard && ui.focus==id);}
static void hit(int id,int x,int y,int w,int h){
 if(ui.previewOnly||ui.count>=COUNT(ui.hits)||id<=0)return;
 ui.hits[ui.count++]=(Hit){id,x,y,w,h,0,0,NULL};
}
static Hit at(int x,int y){
 for(int i=ui.count-1;i>=0;i--){
  Hit a=ui.hits[i];if(x>=a.x&&x<a.x+a.w&&y>=a.y&&y<a.y+a.h)return a;
 }
 return (Hit){0};
}
static Hit which(int id){
 for(int i=0;i<ui.count;i++)if(ui.hits[i].id==id)return ui.hits[i];
 return (Hit){0};
}
static void button(int id,int x,int y,int w,int h,PCWSTR name,BOOL primary){
 BOOL focus=isHot(id);
 COLORREF color=primary?(focus?RGB(177,239,196):UI_LIME):(focus?UI_HOVER:UI_LIFT);
 if(ui.pressed==id)color=blend(color,UI_DARK,20);
 box(x,y,w,h,7,color);
 txt(U_SM_BOLD,x+3,y,w-6,h,primary?UI_DARK:UI_FG,name,DT_CENTER);
 hit(id,x,y,w,h);
}
static void segments(int first,int x,int y,int w,int h,const WCHAR **items,int n,int value){
 box(x,y,w,h,7,UI_DARK);
 for(int i=0;i<n;i++){
  int x1=x+w*i/n,x2=x+w*(i+1)/n;
  if(i==value||isHot(first+i))box(x1+3,y+3,x2-x1-6,h-6,5,i==value?UI_ACCENT:UI_CARD);
  txt(U_SM_BOLD,x1+3,y,x2-x1-6,h,i==value?UI_LIME:UI_SUB,items[i],DT_CENTER);
  hit(first+i,x1,y,x2-x1,h);
 }
}
static void sw(int id,int x,int y,BOOL on){
 box(x,y,36,20,10,on?(isHot(id)?RGB(184,242,199):UI_LIME):(isHot(id)?RGB(96,110,128):RGB(75,86,102)));
 box(x+(on?18:3),y+3,14,14,7,on?UI_DARK:UI_FG);
}
static void toggle(int idx,int x,int y,int w,int h){
 int id=A_OPTION+idx;
 if(isHot(id))box(x-7,y+1,w+14,h-2,6,UI_LIFT);
 txt(U_TEXT,x,y,w-47,h,UI_FG,optionNames[idx],DT_LEFT);
 sw(id,x+w-36,y+(h-20)/2,cfg.show[idx]);hit(id,x-7,y,w+14,h);
}
static void slider(int id,int x,int y,int w,PCWSTR name,int *value,int lo,int hi,PCWSTR unit){
 WCHAR s[80];
 int display=bound((id==A_BG||id==A_GAME_BG)?100-*value:*value,lo,hi);
 wsprintfW(s,L"%d%s",display,unit);
 lineText(U_TEXT,x,y,w-85,UI_FG,name);txt(U_SM_BOLD,x+w-90,y,90,24,UI_LIME,s,DT_RIGHT);
 int pos=x+7+MulDiv(display-lo,w-14,max(1,hi-lo));
 box(x+4,y+35,w-8,4,2,UI_LIFT);box(x+4,y+35,pos-x-3,4,2,UI_LIME);
 box(pos-7,y+30,14,14,7,isHot(id)?UI_FG:UI_LIME);
 hit(id,x,y+22,w,30);Hit *a=&ui.hits[ui.count-1];a->slider=value;a->lo=lo;a->hi=hi;
}
static void chooser(int id,int x,int y,int w,PCWSTR str){
 outline(x,y,w,38,7,isHot(id)?UI_LIME:UI_EDGE,UI_CARD);
 txt(U_TEXT,x+13,y,w-46,38,UI_FG,str,DT_LEFT);
 txt(U_ICON,x+w-33,y,26,38,UI_SUB,L"\uE70D",DT_CENTER);
 hit(id,x,y,w,38);
}
static void modeSwitch(int id,int y,PCWSTR label,BOOL enabled){
 int x=UI_X;
 sw(id,x,y+9,enabled);
 txt(U_TITLE,x+51,y,340,38,enabled?UI_FG:UI_SUB,label,DT_LEFT);
 hit(id,x-4,y,332,38);
}
static void section(int x,int y,int w,PCWSTR text){lineText(U_MED,x,y,w,UI_FG,text);}
static void rule(int x,int y,int w){box(x,y,w,1,0,UI_EDGE);}
