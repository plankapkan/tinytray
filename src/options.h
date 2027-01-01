// Stored locally under HKCU. Exported profiles contain only display choices.
enum { BLOCK_FPS, BLOCK_CPU, BLOCK_GPU, BLOCK_RAM, BLOCKS };
enum { VALUE, SECONDARY, UNIT, SEPARATOR, BACKGROUND, GENERATION, FPS_COLOR,
       CPU_COLOR, GPU_COLOR, RAM_COLOR, AVERAGE, STUTTER, BAR_LOW, BAR_MID, BAR_HIGH, COLORS };
enum { O_FPS, O_FG, O_EXTREMA, O_HISTORY, O_SCALE, O_CPU, O_PEAK, O_CORES, O_CPUTEMP,
       O_FREQ, O_FREQMAX, O_GPU, O_GPUTEMP, O_USEDVRAM, O_TOTALVRAM, O_USEDMEM,
       O_TOTALMEM, O_MEMPERCENT, O_LABEL, O_UNIT, O_SEP, O_SMALL, O_SORT, O_WARN,
       O_BOLD, O_BOLDVALUE, O_FAHRENHEIT, O_LATIN, O_ALIGN, OPTIONS };
enum { GAME_AUTO, GAME_ACTIVE, GAME_PIN };
enum { QUALITY_OFF, QUALITY_OS, QUALITY_FINE };

typedef struct {
 int enabled,modifiers,key,anchor,offsetX,offsetY,opacity,fontSize,rows;
} GameOptions;
static GameOptions gameDefaults(int size){
 return (GameOptions){1,MOD_CONTROL|MOD_SHIFT,VK_F10,1,0,0,76,size,1};
}
static BOOL gameKeyAllowed(int mods,int key){
 if(mods&~(MOD_CONTROL|MOD_SHIFT|MOD_ALT))return FALSE;
 if((key>=VK_F1&&key<=VK_F11)||(key>=VK_F13&&key<=VK_F24))return !(mods==MOD_ALT&&key==VK_F4);
 if(key==VK_INSERT||key==VK_HOME||key==VK_END||key==VK_PAUSE||key==VK_SCROLL)return TRUE;
 return (mods&(MOD_CONTROL|MOD_ALT))&&((key>='A'&&key<='Z')||(key>='0'&&key<='9')||(key>=VK_NUMPAD0&&key<=VK_NUMPAD9)
        ||key==VK_OEM_3||key==VK_OEM_MINUS||key==VK_OEM_PLUS||key==VK_SPACE);
}
// Keep notification IDs and bits stable across upgrades. The last two
// symbols use the same frame stream as the panel and in-game overlay.
enum { TI_CPU_TEMP, TI_GPU_TEMP, TI_CPU, TI_GPU, TI_RAM, TI_VRAM, TI_PEAK,
       TI_CLOCK, TI_FPS, TI_GENERATED, TI_COUNT };
enum { TINT_FIXED, TINT_CPU, TINT_GPU, TINT_USAGE };
enum { MARK_NONE, MARK_TOP, MARK_BOTTOM, MARK_LEFT, MARK_RIGHT, MARK_COUNT };
enum { MARK_THIN, MARK_MEDIUM, MARK_THICK, MARK_WEIGHTS };
#define TI_BIT(i) (1u<<(i))
#define TI_TEMPS (TI_BIT(TI_CPU_TEMP)|TI_BIT(TI_GPU_TEMP))
#define TI_FRAMES (TI_BIT(TI_FPS)|TI_BIT(TI_GENERATED))
typedef struct {
 int mode,warm,hot;
 COLORREF fixed,level[3];
 int mark;
 COLORREF marker;
} IconStyle;
typedef struct {
 WCHAR face[LF_FACESIZE];
 int weight,percent,outline;
} NumberFont;
typedef struct {
 int panel,enabled,appIcon;
 unsigned selected;
 IconStyle style[TI_COUNT];
 NumberFont font;
 unsigned units,compactTemps;
 int markWeight[TI_COUNT];
} TrayOptions;
static BOOL percentMetric(int i){return i>=TI_CPU&&i<=TI_PEAK;}
static int maxThreshold(int i,int mode){
 return mode==TINT_USAGE&&i!=TI_CPU&&i!=TI_PEAK?100:120;
}
// GDI exposes the optical sizes as distinct families. The unsuffixed
// variable-family name can silently fall back to another font.
#define NUMBER_SYSTEM_FACE L"Segoe UI Variable Small"
static NumberFont defaultNumberFont(void){
 return (NumberFont){NUMBER_SYSTEM_FACE,FW_NORMAL,100,1};
}
static TrayOptions trayDefaults(void){
 TrayOptions t={.panel=1,.appIcon=1,.selected=TI_TEMPS,.compactTemps=TI_TEMPS};
 t.font=defaultNumberFont();
 const COLORREF colors[TI_COUNT]={
  RGB(142,237,182),RGB(123,209,255),RGB(252,214,124),RGB(133,233,163),RGB(209,171,255),
  RGB(103,217,232),RGB(253,183,120),RGB(238,240,245),RGB(255,176,168),RGB(255,119,153)};
 for(int i=0;i<TI_COUNT;i++){
  t.markWeight[i]=MARK_MEDIUM;
  t.style[i]=(IconStyle){i==TI_CPU_TEMP?TINT_CPU:i==TI_GPU_TEMP?TINT_GPU:TINT_FIXED,
   i==TI_GPU_TEMP?65:70,i==TI_GPU_TEMP?80:85,colors[i],
   {colors[i],RGB(255,197,86),RGB(255,95,98)},
   i==TI_CPU_TEMP?MARK_BOTTOM:i==TI_GPU_TEMP?MARK_TOP:MARK_NONE,
   i==TI_CPU_TEMP?RGB(255,209,94):colors[i]};
 }
 return t;
}
// These are display preferences. The time series below never goes into a profile.
#define LOAD_CAPACITY 180
enum { PLOT_GPU,PLOT_RAM,LOAD_PLOTS };
enum { PLOT_LINE,PLOT_BARS };
enum { PLOT_BLOCK_COLOR,PLOT_BY_LOAD,PLOT_CUSTOM };
typedef struct {
 int enabled,style,scale,seconds,width,height,tint;
 COLORREF color;
} LoadPlot;
#include "alert-options.h"
#include "fan-curves.h"
typedef struct {
 DWORD version;
 int enabled[BLOCKS], order[BLOCKS], show[OPTIONS];
 COLORREF color[COLORS];
 int side, lines, dx, dy, limit, fontSize, gap, opacity, textOpacity, padding;
 int seconds, graphWidth, graphHeight, threshold, barWidth, barScale;
 int period, quality, selection;
 WCHAR face[LF_FACESIZE], application[MAX_PATH];
 // Keep the 872-byte v5 prefix so existing profiles and settings migrate intact.
 WCHAR titleFace[LF_FACESIZE];
 int titleWeight,valueWeight,storedOpacity;
 GameOptions game;
 TrayOptions tray;
 LoadPlot plots[LOAD_PLOTS];
 AlertOptions alerts;
 FanOptions fans;
} Config;
static unsigned selectedIcons(const Config *c){return c->tray.enabled?c->tray.selected:0;}

static Config cfg;
static const WCHAR regPath[]=L"Software\\TinyTray";
static const WCHAR *groups[]={L"FPS",L"CPU",L"GPU",L"RAM"};
static const int periods[]={500,1000,2000,3000,5000};
static const COLORREF palette[]={
 RGB(186,186,186), RGB(168,168,168), RGB(177,177,177), RGB(94,94,94), RGB(0,0,0),
 RGB(247,82,108), RGB(193,124,124), RGB(193,193,124), RGB(81,164,101), RGB(162,133,197),
 RGB(54,184,84), RGB(215,60,55), RGB(54,184,84), RGB(186,188,45), RGB(207,75,59)
};
#define CONFIG_VERSION 0x5454000eu
#define V13_SIZE offsetof(Config,fans)
_Static_assert(V13_SIZE==1656,"v13 profile compatibility");
// v12 used a different layout after the v11 prefix.
#define V12_SIZE 1816u
#define PROFILE_CAPACITY (sizeof(Config)>V12_SIZE?sizeof(Config):V12_SIZE)
typedef struct {
 int unused[2],place,padding[5],enabled,requireAll,onlyBlocks;
 unsigned unusedMasks[2],limitMask;
 int limit[TI_COUNT],margin[TI_COUNT];
} ThresholdsV12;
_Static_assert(sizeof(ThresholdsV12)==136,"v12 threshold offsets");
#define V11_SIZE offsetof(Config,alerts)
_Static_assert(V11_SIZE==1548,"v11 profile compatibility");
#define V10_SIZE offsetof(Config,plots)
_Static_assert(V10_SIZE==1484,"v10 profile compatibility");
#define V9_SIZE offsetof(Config,tray.markWeight)
_Static_assert(V9_SIZE==1444,"v9 profile compatibility");
#define V8_SIZE offsetof(Config,tray.units)
_Static_assert(V8_SIZE==1436,"v8 profile compatibility");
#define V7_SIZE offsetof(Config,tray)
_Static_assert(V7_SIZE==984,"v7 profile compatibility");
#define V6_SIZE offsetof(Config,game)
_Static_assert(V6_SIZE==948,"v6 profile compatibility");
#define V5_SIZE offsetof(Config,titleFace)
_Static_assert(V5_SIZE==872,"Profile compatibility");
#define COUNT(a) ((int)(sizeof(a)/sizeof((a)[0])))
static int bound(int x,int a,int b){return x<a?a:x>b?b:x;}
static void defaultPlots(Config *c){
 for(int i=0;i<LOAD_PLOTS;i++){
  c->plots[i]=(LoadPlot){.width=min(c->graphWidth,90),.height=c->graphHeight,.seconds=c->seconds,
                         .color=c->color[GPU_COLOR+i]};
 }
}
static BOOL loadPlotEnabled(const Config *c,int i){
 return c->enabled[BLOCK_GPU+i]&&c->plots[i].enabled;
}
static Config preset(int type){
 Config c={0};
 c.version=CONFIG_VERSION;
 for(int k=0;k<BLOCKS;k++){c.enabled[k]=1;c.order[k]=k;}
 for(int i=0;i<OPTIONS;i++)c.show[i]=1;
 c.show[O_MEMPERCENT]=c.show[O_BOLDVALUE]=c.show[O_FAHRENHEIT]=c.show[O_LATIN]=0;
 CopyMemory(c.color,palette,sizeof palette);
 c.fontSize=22;c.gap=7;c.padding=4;c.opacity=76;c.textOpacity=100;
 c.seconds=90;c.graphWidth=104;c.graphHeight=19;c.threshold=50;c.barWidth=2;c.barScale=100;
 c.period=1;c.quality=QUALITY_OS;c.selection=GAME_AUTO;
 lstrcpyW(c.face,L"Segoe UI");lstrcpyW(c.titleFace,c.face);
 c.titleWeight=900;c.valueWeight=400;c.storedOpacity=c.opacity;
 if(type==1){
  c.fontSize=17;c.gap=5;c.graphWidth=70;c.graphHeight=15;c.barWidth=1;
  c.show[O_TOTALVRAM]=c.show[O_TOTALMEM]=c.show[O_FREQMAX]=c.show[O_PEAK]=0;
 }else if(type==2){
  c.fontSize=18;c.period=3;
  for(int i=0;i<OPTIONS;i++)c.show[i]=0;
  c.show[O_FPS]=c.show[O_CPU]=c.show[O_GPU]=c.show[O_MEMPERCENT]=1;
  c.show[O_LABEL]=c.show[O_SEP]=c.show[O_BOLD]=1;
 }
 c.game=gameDefaults(c.fontSize);c.tray=trayDefaults();defaultPlots(&c);c.alerts=alertDefaults();defaultFans(&c.fans);
 return c;
}
static BOOL valid(const Config *p){
 if(!p->titleFace[0]||p->titleFace[LF_FACESIZE-1])return FALSE;
 if(p->version!=CONFIG_VERSION || !p->face[0] || p->face[LF_FACESIZE-1] || p->application[MAX_PATH-1])return FALSE;
 unsigned seen=0;
 for(int j=0;j<BLOCKS;j++){
  if((unsigned)p->order[j]>=BLOCKS || (unsigned)p->enabled[j]>1)return FALSE;
  seen|=1u<<p->order[j];
 }
 if(seen!=15||!validAlerts(&p->alerts)||!validFans(&p->fans))return FALSE;
 if((unsigned)p->tray.panel>1||(unsigned)p->tray.enabled>1||(unsigned)p->tray.appIcon>1||
    (p->tray.compactTemps&~TI_TEMPS)||(p->tray.selected|p->tray.units)>=TI_BIT(TI_COUNT)||(p->tray.enabled&&!p->tray.selected))return FALSE;
 const NumberFont *font=&p->tray.font;
 if(!font->face[0]||font->face[LF_FACESIZE-1]||font->percent<70||font->percent>100||
    (unsigned)font->outline>1||(font->weight!=400&&font->weight!=600&&font->weight!=700&&font->weight!=900))return FALSE;
 for(int i=0;i<TI_COUNT;i++){
  const IconStyle *s=&p->tray.style[i];
  if((unsigned)p->tray.markWeight[i]>=MARK_WEIGHTS||
     (unsigned)s->mode>TINT_USAGE||(s->mode==TINT_USAGE&&!percentMetric(i))||
     s->warm<1||s->warm>=s->hot||s->hot>maxThreshold(i,s->mode)||s->fixed>0xffffff||
     (unsigned)s->mark>=MARK_COUNT||s->marker>0xffffff)return FALSE;
  for(int j=0;j<3;j++)if(s->level[j]>0xffffff)return FALSE;
 }
 for(int i=0;i<LOAD_PLOTS;i++){
  const LoadPlot *plot=&p->plots[i];
  if((unsigned)plot->enabled>1||(unsigned)plot->style>PLOT_BARS||(unsigned)plot->scale>1||
     (unsigned)plot->tint>PLOT_CUSTOM||plot->color>0xffffff||
     plot->seconds<10||plot->seconds>LOAD_CAPACITY||plot->width<36||plot->width>260||
     plot->height<8||plot->height>36)return FALSE;
 }
 for(int j=0;j<OPTIONS;j++)if((unsigned)p->show[j]>1)return FALSE;
 for(int j=0;j<COLORS;j++)if(p->color[j]>0xffffff)return FALSE;
 #define RANGE(n,lo,hi) (p->n>=(lo)&&p->n<=(hi))
 return RANGE(side,0,1)&&RANGE(lines,0,2)&&RANGE(dx,-400,400)&&RANGE(dy,-16,16)
  &&RANGE(limit,0,8192)&&RANGE(fontSize,10,36)&&RANGE(gap,1,20)&&RANGE(opacity,0,100)
  &&RANGE(textOpacity,10,100)&&RANGE(padding,0,12)&&RANGE(seconds,10,180)
  &&RANGE(graphWidth,36,260)&&RANGE(graphHeight,8,36)&&RANGE(threshold,10,90)
  &&RANGE(barWidth,1,6)&&RANGE(barScale,80,200)&&RANGE(period,0,4)
  &&RANGE(quality,0,2)&&RANGE(selection,0,2)&&RANGE(storedOpacity,1,100)
  &&RANGE(titleWeight,100,900)&&RANGE(valueWeight,100,900)
  &&RANGE(game.enabled,0,1)&&gameKeyAllowed(p->game.modifiers,p->game.key)&&RANGE(game.anchor,0,5)
  &&RANGE(game.offsetX,p->game.anchor%3==1?-400:0,400)&&RANGE(game.offsetY,0,400)&&RANGE(game.opacity,0,100)
  &&RANGE(game.fontSize,10,36)&&RANGE(game.rows,1,2);
 #undef RANGE
}
static BOOL decodeConfig(Config *c,DWORD n,BOOL installed){
 if(n==V5_SIZE && c->version==0x54540005u && !c->face[LF_FACESIZE-1]){
  c->version=CONFIG_VERSION;lstrcpynW(c->titleFace,c->face,LF_FACESIZE);
  c->titleWeight=c->show[O_BOLD]?900:400;c->valueWeight=c->show[O_BOLDVALUE]?600:400;
  c->storedOpacity=c->opacity>0?c->opacity:76;
  if(installed){
   c->opacity=0;
   c->titleWeight=900;c->valueWeight=400;
   c->show[O_BOLD]=1;c->show[O_BOLDVALUE]=0;
  }
 }else if(n==V6_SIZE && c->version==0x54540006u){
  c->version=CONFIG_VERSION;
 }else if(n==V7_SIZE&&c->version==0x54540007u){
  c->version=CONFIG_VERSION;
 }else if(n==V8_SIZE&&c->version==0x54540008u){
  c->version=CONFIG_VERSION;
  c->tray.units=0;c->tray.compactTemps=TI_TEMPS;
 }else if(n==V9_SIZE&&c->version==0x54540009u){
  c->version=CONFIG_VERSION;
 }else if(n==V10_SIZE&&c->version==0x5454000au){
  c->version=CONFIG_VERSION;
 }else if(n==V11_SIZE&&c->version==0x5454000bu){
  c->version=CONFIG_VERSION;
 }else if(n==V13_SIZE&&c->version==0x5454000du){
  c->version=CONFIG_VERSION;
 }else if(n!=sizeof(*c))return FALSE;
 if(n<=V13_SIZE)defaultFans(&c->fans);
 if(n<=V11_SIZE)c->alerts=alertDefaults();
 if(n<=V10_SIZE)defaultPlots(c);
 if(n==V5_SIZE||n==V6_SIZE)c->game=gameDefaults(c->fontSize);
 if(n<=V7_SIZE)c->tray=trayDefaults();
 else if(n<=V9_SIZE)for(int i=0;i<TI_COUNT;i++)c->tray.markWeight[i]=MARK_MEDIUM;
 return valid(c);
}
// The registry, exported profiles and all five history slots share this decoder.
static BOOL readProfileBytes(Config *out,const BYTE *bytes,DWORD n,BOOL installed){
 if(n<sizeof(DWORD)||n>PROFILE_CAPACITY)return FALSE;
 if(n==V12_SIZE){
  Config c={0};ThresholdsV12 legacy;
  memcpy(&c,bytes,V11_SIZE);
  if(c.version!=0x5454000cu)return FALSE;
  memcpy(&legacy,bytes+V11_SIZE,sizeof legacy);
  c.version=CONFIG_VERSION;c.alerts=alertDefaults();defaultFans(&c.fans);
  c.alerts.enabled=legacy.enabled;c.alerts.place=legacy.place;
  c.alerts.onlyBlocks=legacy.onlyBlocks;c.alerts.requireAll=legacy.requireAll;
  c.alerts.limitMask=legacy.limitMask;
  memcpy(c.alerts.limit,legacy.limit,sizeof legacy.limit);
  memcpy(c.alerts.margin,legacy.margin,sizeof legacy.margin);
  if(!valid(&c))return FALSE;
  *out=c;return TRUE;
 }
 if(n>sizeof *out)return FALSE;
 Config c={0};memcpy(&c,bytes,n);
 if(!decodeConfig(&c,n,installed))return FALSE;
 *out=c;return TRUE;
}
static void setTransparent(BOOL transparent){
 if(transparent){
  if(cfg.opacity>0)cfg.storedOpacity=cfg.opacity;
  cfg.opacity=0;
 }else if(!cfg.opacity)cfg.opacity=cfg.storedOpacity;
}
// A shorter replacement string may leave bytes of an older value after NUL.
// Keep exported profiles deterministic and free of this stale information.
static void eraseTail(WCHAR *s,int capacity){
 int n=0;while(n<capacity&&s[n])n++;
 if(n<capacity)ZeroMemory(s+n,(capacity-n)*sizeof(*s));
}
static Config cleanProfile(const Config *profile){
 Config c=*profile;
 if(c.selection!=GAME_PIN)c.application[0]=0;
 eraseTail(c.application,COUNT(c.application));
 eraseTail(c.face,COUNT(c.face));
 eraseTail(c.titleFace,COUNT(c.titleFace));
 eraseTail(c.tray.font.face,COUNT(c.tray.font.face));
 return c;
}
static BOOL storeProfile(const Config *profile){
 if(!valid(profile))return FALSE;
 Config c=cleanProfile(profile);
 return RegSetKeyValueW(HKEY_CURRENT_USER,regPath,L"Profile",REG_BINARY,&c,sizeof c)==ERROR_SUCCESS;
}
static BOOL saveConfig(void){return storeProfile(&cfg);}
static void loadConfig(void){
 BYTE raw[PROFILE_CAPACITY];DWORD n=sizeof raw;
 if(RegGetValueW(HKEY_CURRENT_USER,regPath,L"Profile",RRF_RT_REG_BINARY,NULL,raw,&n)==ERROR_SUCCESS
    && readProfileBytes(&cfg,raw,n,TRUE)){cfg=cleanProfile(&cfg);return;}
 cfg=preset(0);setTransparent(TRUE);
 DWORD v=0;n=sizeof v;
 if(!RegGetValueW(HKEY_CURRENT_USER,regPath,L"Right",RRF_RT_REG_DWORD,NULL,&v,&n))cfg.side=!!v;
 if(!RegGetValueW(HKEY_CURRENT_USER,regPath,L"Slow",RRF_RT_REG_DWORD,NULL,&v,&n)&&v)cfg.period=3;
}
#include "load-history.h"
typedef struct {
 int cpu, peak, num, cores[64], clock, fastest, cpuTemp;
 int gpu, gpuTemp, vram, vramTotal, ram, ramTotal, ramPct;
 int fps, low, high, generated, count;
 WCHAR tech[12];
 int values[180], lows[180];
 LoadHistory loads[LOAD_PLOTS];
 int rpm[FAN_COUNT],duty[FAN_COUNT];
} Metrics;
static Metrics data;
static WCHAR tempSource[128];
static void blank(Metrics *m){
 ZeroMemory(m,sizeof(*m));
 m->cpuTemp=m->gpuTemp=m->gpu=m->vram=-1;
 for(int i=0;i<FAN_COUNT;i++)m->rpm[i]=m->duty[i]=-1;
}
static void history(Metrics *m){
 if(m->count==180){
  memmove(m->values,m->values+1,sizeof(int)*179);
  memmove(m->lows,m->lows+1,sizeof(int)*179);
  m->count--;
 }
 m->values[m->count]=m->fps;
 m->lows[m->count++]=m->low;
}
// Only for the labelled preview in Settings and regression tests.
static Metrics example(BOOL withFG){
 Metrics m={.cpu=77,.peak=95,.num=16,.cores={95,92,91,90,84,83,79,78,78,77,76,71,68,66,63,61},
  .clock=520,.fastest=521,.cpuTemp=63,.gpu=80,.gpuTemp=49,.vram=77,.vramTotal=236,
  .ram=274,.ramTotal=473,.ramPct=58,.fps=144,.low=139,.high=149,.count=28};
 for(int i=0;i<m.count;i++){m.values[i]=144;m.lows[i]=137+i%5;}
 m.values[16]=119;m.values[17]=20;m.values[18]=144;m.values[20]=37;m.values[21]=3;
 m.values[22]=42;m.lows[16]=2;m.lows[19]=12;m.lows[22]=3;
 if(withFG){m.generated=288;lstrcpyW(m.tech,L"DLSS");}
 const int rpm[FAN_COUNT]={1060,2100,840,750,530,530,0,0,1420,1430};
 const int duty[FAN_COUNT]={32,50,37,35,30,30,0,0,46,46};
 memcpy(m.rpm,rpm,sizeof rpm);memcpy(m.duty,duty,sizeof duty);
 exampleLoads(m.loads);
 return m;
}
