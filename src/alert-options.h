// Shared delays apply to each selected threshold, or to the combined
// condition when all measurements must be high at the same time.
#define ALERT_ALL (TI_TEMPS|TI_BIT(TI_CPU)|TI_BIT(TI_GPU)|TI_BIT(TI_RAM)|TI_BIT(TI_VRAM)|TI_BIT(TI_PEAK)|TI_BIT(TI_FPS))
#define MAX_ALERT_DELAY 60
enum { ALERT_LEFT,ALERT_RIGHT,ALERT_TOP };
typedef struct {
 int enabled,place,requireAll,onlyBlocks;
 unsigned limitMask;
 int limit[TI_COUNT],margin[TI_COUNT];
 int showDelay,hideDelay;
} AlertOptions;
static AlertOptions alertDefaults(void){
 return (AlertOptions){
  .limitMask=TI_TEMPS|TI_BIT(TI_CPU)|TI_BIT(TI_GPU),
  .limit={[TI_CPU]=90,[TI_GPU]=95,[TI_CPU_TEMP]=85,[TI_GPU_TEMP]=80,
          [TI_RAM]=90,[TI_VRAM]=90,[TI_PEAK]=95,[TI_FPS]=30},
  .margin={[TI_CPU]=3,[TI_GPU]=3,[TI_CPU_TEMP]=2,[TI_GPU_TEMP]=2,
           [TI_RAM]=2,[TI_VRAM]=2,[TI_PEAK]=3,[TI_FPS]=3},
  .showDelay=0,.hideDelay=3
 };
}
static int maxAlertLimit(int i){
 return TI_BIT(i)&TI_TEMPS?125:i==TI_FPS?360:i==TI_CPU||i==TI_PEAK?150:100;
}
static int maxAlertMargin(int i,int limit){
 return i==TI_FPS?60:min(20,limit);
}
static BOOL validAlerts(const AlertOptions *a){
 if((unsigned)a->enabled>1||(unsigned)a->place>ALERT_TOP||
    (unsigned)a->requireAll>1||(unsigned)a->onlyBlocks>1||
    (unsigned)a->showDelay>MAX_ALERT_DELAY||(unsigned)a->hideDelay>MAX_ALERT_DELAY||
    (a->limitMask&~ALERT_ALL)||(a->enabled&&!a->limitMask))return FALSE;
 for(int i=0;i<TI_COUNT;i++)if(ALERT_ALL&TI_BIT(i)){
  if(a->limit[i]<1||a->limit[i]>maxAlertLimit(i)||a->margin[i]<0||
     a->margin[i]>maxAlertMargin(i,a->limit[i]))return FALSE;
 }
 return TRUE;
}
static unsigned limitMetrics(const AlertOptions *a){return a->enabled?a->limitMask:0;}
static unsigned alertGroups(unsigned causes){
 unsigned groups=0;
 if(causes&TI_BIT(TI_FPS))groups|=1u<<BLOCK_FPS;
 if(causes&(TI_BIT(TI_CPU)|TI_BIT(TI_PEAK)|TI_BIT(TI_CPU_TEMP)))groups|=1u<<BLOCK_CPU;
 if(causes&(TI_BIT(TI_GPU)|TI_BIT(TI_GPU_TEMP)|TI_BIT(TI_VRAM)))groups|=1u<<BLOCK_GPU;
 if(causes&TI_BIT(TI_RAM))groups|=1u<<BLOCK_RAM;
 return groups;
}
