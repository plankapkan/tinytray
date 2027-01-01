// Reuse the numeric metric IDs. All three masks are independent, including
// while their master switches are off. No readings or timestamps are stored.
#define ALERT_HW (TI_TEMPS|TI_BIT(TI_CPU)|TI_BIT(TI_GPU)|TI_BIT(TI_RAM)|TI_BIT(TI_VRAM)|TI_BIT(TI_PEAK))
#define ALERT_ALL (ALERT_HW|TI_BIT(TI_FPS))
enum { ALERT_LEFT,ALERT_RIGHT,ALERT_TOP };
typedef struct {
 int highlight,popup,place,duration,quiet,window,minimum,hold;
 int sustain,requireAll,onlyBlocks;
 unsigned colorMask,triggerMask,limitMask;
 int limit[TI_COUNT],margin[TI_COUNT];
 COLORREF ink[3];
 int steps[TI_COUNT][3];
} AlertOptions;
static AlertOptions alertDefaults(void){
 return (AlertOptions){
  .duration=6,.quiet=20,.window=3,.minimum=2,.hold=3,
  .colorMask=ALERT_ALL,.triggerMask=TI_TEMPS|TI_BIT(TI_CPU)|TI_BIT(TI_GPU),
  .limitMask=TI_TEMPS|TI_BIT(TI_CPU)|TI_BIT(TI_GPU),
  .limit={[TI_CPU]=90,[TI_GPU]=95,[TI_CPU_TEMP]=85,[TI_GPU_TEMP]=80,
          [TI_RAM]=90,[TI_VRAM]=90,[TI_PEAK]=95,[TI_FPS]=30},
  .margin={[TI_CPU]=3,[TI_GPU]=3,[TI_CPU_TEMP]=2,[TI_GPU_TEMP]=2,
           [TI_RAM]=2,[TI_VRAM]=2,[TI_PEAK]=3,[TI_FPS]=3},
  .ink={RGB(255,221,80),RGB(255,152,55),RGB(255,83,86)},
  .steps={[TI_CPU]={20,35,55},[TI_GPU]={20,35,55},[TI_PEAK]={30,50,70},
          [TI_CPU_TEMP]={5,10,15},[TI_GPU_TEMP]={5,10,15},
          [TI_RAM]={5,10,20},[TI_VRAM]={10,20,35},[TI_FPS]={15,30,50}}
 };
}
static int maxAlertStep(int i){
 return TI_BIT(i)&TI_TEMPS?50:i==TI_FPS?99:i==TI_PEAK||i==TI_CPU?150:100;
}
static int maxAlertLimit(int i){
 return TI_BIT(i)&TI_TEMPS?125:i==TI_FPS?360:i==TI_CPU||i==TI_PEAK?150:100;
}
static int maxAlertMargin(int i,int limit){
 return i==TI_FPS?60:min(20,limit);
}
static BOOL validAlerts(const AlertOptions *a){
 if((unsigned)a->highlight>1||(unsigned)a->popup>1||(unsigned)a->place>ALERT_TOP||
    a->duration<2||a->duration>30||a->quiet<0||a->quiet>120||a->window<1||a->window>10||
    a->minimum<1||a->minimum>3||a->hold<1||a->hold>10||
    (unsigned)a->sustain>1||(unsigned)a->requireAll>1||(unsigned)a->onlyBlocks>1||
    ((a->colorMask|a->triggerMask|a->limitMask)&~ALERT_ALL))return FALSE;
 for(int k=0;k<3;k++)if(a->ink[k]>0xffffff)return FALSE;
 for(int i=0;i<TI_COUNT;i++)if(ALERT_ALL&TI_BIT(i)){
  if(a->limit[i]<1||a->limit[i]>maxAlertLimit(i)||a->margin[i]<0||
     a->margin[i]>maxAlertMargin(i,a->limit[i]))return FALSE;
  const int *s=a->steps[i];
  if(s[0]<1||s[0]>=s[1]||s[1]>=s[2]||s[2]>maxAlertStep(i))return FALSE;
 }
 return TRUE;
}
static unsigned popupMetrics(const AlertOptions *a){
 return (a->popup?a->triggerMask:0)|(a->sustain?a->limitMask:0);
}
static unsigned alertGroups(unsigned causes){
 unsigned groups=0;
 if(causes&TI_BIT(TI_FPS))groups|=1u<<BLOCK_FPS;
 if(causes&(TI_BIT(TI_CPU)|TI_BIT(TI_PEAK)|TI_BIT(TI_CPU_TEMP)))groups|=1u<<BLOCK_CPU;
 if(causes&(TI_BIT(TI_GPU)|TI_BIT(TI_GPU_TEMP)|TI_BIT(TI_VRAM)))groups|=1u<<BLOCK_GPU;
 if(causes&TI_BIT(TI_RAM))groups|=1u<<BLOCK_RAM;
 return groups;
}
