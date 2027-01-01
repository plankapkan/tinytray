// Evaluated only on new readings. A deadline exists only during a pending
// transition. An established threshold has no lifetime or periodic timeout.
typedef struct {
 AlertOptions rules;
 unsigned strict,matched,active;
 U64 due[TI_COUNT];
} ThresholdState;
static ThresholdState thresholds;
static unsigned activeAlertBits(void){return thresholds.active;}
static void resetLimits(void){
 thresholds=(ThresholdState){.rules=cfg.alerts};
}
static BOOL syncLimitRules(void){
 AlertOptions a=cfg.alerts;
 // Moving or resizing an active alert must never restart its delays.
 thresholds.rules.place=a.place;thresholds.rules.onlyBlocks=a.onlyBlocks;
 if(!memcmp(&thresholds.rules,&a,sizeof a))return FALSE;
 // Editing another row or adjusting the delays should not blank a
 // currently valid block and then make it wait to appear again.
 const AlertOptions *old=&thresholds.rules;
 unsigned keep=limitMetrics(old)&limitMetrics(&a);
 for(int i=0;i<TI_COUNT;i++)if(old->limit[i]!=a.limit[i]||old->margin[i]!=a.margin[i])keep&=~TI_BIT(i);
 if(!keep||a.requireAll!=old->requireAll||
    (a.requireAll&&(keep!=a.limitMask||keep!=old->limitMask))){
  resetLimits();return TRUE;
 }
 thresholds.strict&=keep;thresholds.matched&=keep;thresholds.active&=keep;
 for(int i=0;i<TI_COUNT;i++)if((!a.requireAll&&!(keep&TI_BIT(i)))||
    old->showDelay!=a.showDelay||old->hideDelay!=a.hideDelay)thresholds.due[i]=0;
 thresholds.rules=a;return TRUE;
}
static void clearFrameLimit(void){
 unsigned bit=TI_BIT(TI_FPS);
 if(!(limitMetrics(&cfg.alerts)&bit))return;
 thresholds.strict&=~bit;thresholds.matched&=~bit;
 if(cfg.alerts.requireAll){
  thresholds.matched=thresholds.strict;
  thresholds.active=0;thresholds.due[0]=0;
 }else{
  thresholds.active&=~bit;thresholds.due[TI_FPS]=0;
 }
}
static int limitReading(int i){
 if((i==TI_CPU&&!cpuSampleValid)||(i==TI_PEAK&&!peakSampleValid))return -1;
 return metricValue(i,&data);
}
static BOOL limitReached(int i,int value){
 if(value<0||(i==TI_FPS&&!value))return FALSE;
 const AlertOptions *a=&cfg.alerts;
 int limit=a->limit[i],margin=a->margin[i];
 // The release margin applies only after the condition has actually
 // qualified. Partial crossings in "all" cannot accumulate into a match.
 if((thresholds.active&TI_BIT(i))&&margin)
  return i==TI_FPS?value<limit+margin:value>limit-margin;
 return i==TI_FPS?value<=limit:value>=limit;
}
static void qualifyLimit(unsigned mask,int slot,BOOL matched,U64 now){
 BOOL visible=!!(thresholds.active&mask);
 U64 *due=&thresholds.due[slot];
 // Check the fresh reading before any deadline. Even a late timer tick
 // cannot hide a live alert if the value has already recovered.
 if(visible==!!matched){*due=0;return;}
 int delay=matched?cfg.alerts.showDelay:cfg.alerts.hideDelay;
 if(delay){
  if(!*due)*due=now+(U64)delay*1000;
  if(now<*due)return;
 }
 *due=0;
 if(matched)thresholds.active|=mask;else thresholds.active&=~mask;
}
static void sampleLimits(BOOL hardware,BOOL framesReady,U64 now){
 syncLimitRules();
 unsigned mask=limitMetrics(&cfg.alerts);
 if(!mask)return;
 if(framesReady&&(mask&TI_BIT(TI_FPS))){
  DWORD active=0;HWND w=GetForegroundWindow();
  if(w&&!IsIconic(w))GetWindowThreadProcessId(w,&active);
  if(!active||active!=(DWORD)target){
   clearFrameLimit();framesReady=FALSE;
  }
 }
 unsigned updated=0;
 for(int i=0;i<TI_COUNT;i++){
  unsigned bit=TI_BIT(i);
  if(!(mask&bit)||!(i==TI_FPS?framesReady:hardware))continue;
  int value=i==TI_FPS&&!frameSource?-1:limitReading(i);
  BOOL reached=limitReached(i,value);
  BOOL strict=i==TI_FPS?value>0&&value<=cfg.alerts.limit[i]:value>=cfg.alerts.limit[i];
  updated|=bit;
  if(strict)thresholds.strict|=bit;else thresholds.strict&=~bit;
  if(reached)thresholds.matched|=bit;else thresholds.matched&=~bit;
  if(!cfg.alerts.requireAll)qualifyLimit(bit,i,reached,now);
 }
 if(updated&&cfg.alerts.requireAll){
  qualifyLimit(mask,0,thresholds.matched==mask,now);
  // A faster source (FPS) may be sampled between hardware polls. Once
  // hidden, never let a previous margin count toward a new appearance.
  if(!thresholds.active)thresholds.matched=thresholds.strict;
 }
}
