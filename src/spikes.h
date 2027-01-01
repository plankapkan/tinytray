// All detector state belongs to the UI thread. Only completed samples can
// change a baseline. No log, worker or continuous timer is needed.
#define SPIKE_SAMPLES 24  // 10 seconds at the fastest 500 ms polling rate, plus jitter.
typedef struct {
 struct {DWORD ms;int value;} points[SPIKE_SAMPLES];
 int next,count,last,held,reference;
 U64 expires;
} SpikeTrack;
typedef struct {
 SpikeTrack tracks[TI_COUNT];
 AlertOptions options;
 int period,source;
 DWORD pid;
 U64 allowedAt,timerAt;
 unsigned causes,latched,sustained;
} SpikeMonitor;
static SpikeMonitor spikes;
static unsigned activeAlertBits(void){return spikes.causes|spikes.sustained;}
static void setLimitState(int i,int value){
 const AlertOptions *a=&cfg.alerts;
 unsigned bit=TI_BIT(i);
 int limit=a->limit[i],margin=a->margin[i];
 BOOL on=FALSE;
 if(value>=0&&(i!=TI_FPS||value>0)){
  on=i==TI_FPS?value<=limit:value>=limit;
  // Hysteresis starts only once the strip actually qualified. In "all"
  // mode, unrelated partial crossings must never accumulate into a match.
  if((spikes.sustained&bit)&&margin)on|=i==TI_FPS?value<limit+margin:value>limit-margin;
 }
 if(on)spikes.latched|=bit;else spikes.latched&=~bit;
}
static void combineLimits(void){
 const AlertOptions *a=&cfg.alerts;
 unsigned bits=a->sustain?(spikes.latched&a->limitMask):0;
 spikes.sustained=a->requireAll&&bits!=a->limitMask?0:bits;
}

static int spikeLevel(const AlertOptions *a,int i,int value,int sum,int count){
 if(value<0||!count)return 0;
 // Loads use percentage points, temperatures use degrees Celsius. FPS uses a
 // relative drop from the previous mean, without rounding at the thresholds.
 LONGLONG amount=(LONGLONG)value*count-sum,unit=count;
 if(i==TI_FPS){
  if(value==0||sum<=0)return 0;
  amount=-100*amount;unit=sum;
 }
 for(int level=3;level;--level)if(amount>=unit*a->steps[i][level-1])return level;
 return 0;
}
static void forgetSpike(int i){
 spikes.tracks[i]=(SpikeTrack){0};data.level[i]=0;
}
static void clearFrameSpike(void){
 forgetSpike(TI_FPS);spikes.pid=0;spikes.source=FPS_NONE;
 spikes.latched&=~TI_BIT(TI_FPS);combineLimits();
 spikes.causes&=~TI_BIT(TI_FPS);if(!spikes.causes)alertUntil=0;
}
static void resetSpikes(void){
 ZeroMemory(&spikes.tracks,sizeof spikes.tracks);ZeroMemory(data.level,sizeof data.level);
 spikes.options=cfg.alerts;spikes.period=cfg.period;
 spikes.pid=0;spikes.source=FPS_NONE;spikes.causes=spikes.latched=spikes.sustained=0;
 alertUntil=spikes.allowedAt=0;
}
static void checkSpikeConfig(void){
 if(spikes.period!=cfg.period||memcmp(&spikes.options,&cfg.alerts,sizeof cfg.alerts))resetSpikes();
}
// Return the severity only on a rising edge. Repeated high samples do not
// restart the popup. A missing reading breaks the comparison explicitly.
static int pushSpike(SpikeTrack *t,const AlertOptions *a,int i,int value,U64 now,int period){
 if(value<0||(i==TI_FPS&&!value)){*t=(SpikeTrack){0};return 0;}
 int sum=0,count=0;
 for(int k=0;k<t->count;k++){
  int j=(t->next+SPIKE_SAMPLES-1-k)%SPIKE_SAMPLES;
  DWORD elapsed=(DWORD)now-t->points[j].ms;
  if(!k&&elapsed>(DWORD)(period+period/2+150)){*t=(SpikeTrack){0};break;}
  if(k&&elapsed>(DWORD)a->window*1000+100)break;
  sum+=t->points[j].value;count++;
 }
 int level=spikeLevel(a,i,value,sum,count);
 int edge=level>t->last?level:0;
 t->last=level;
 if(t->held&&(now>=t->expires||(i==TI_FPS?value>=t->reference:value<=t->reference))){
  t->held=0;t->expires=0;
 }
 if(level&&level>=t->held){
  t->held=level;t->reference=(sum+count/2)/count;t->expires=now+a->hold*1000;
 }
 t->points[t->next].ms=(DWORD)now;t->points[t->next].value=value;
 t->next=(t->next+1)%SPIKE_SAMPLES;t->count=min(SPIKE_SAMPLES,t->count+1);
 return edge;
}
static void requestAlert(unsigned events,U64 now){
 const AlertOptions *a=&cfg.alerts;
 events&=a->popup?a->triggerMask:0;
 if(!events||alertDemoUntil)return;
 if(now<alertUntil){spikes.causes|=events;return;}
 if(now<spikes.allowedAt)return;
 spikes.causes=events;alertUntil=now+1000*a->duration;
 spikes.allowedAt=alertUntil+1000*a->quiet;
}
static void sampleSpikes(BOOL hardware,BOOL framesReady,U64 now){
 const AlertOptions *a=&cfg.alerts;
 checkSpikeConfig();
 // Standalone tray icons have their own color rules. Without a strip or
 // popup there is no reason to accumulate or expire transient text colors.
 unsigned colors=a->highlight&&(stripNeeded(&cfg)||popupMetrics(a))?a->colorMask:0;
 unsigned wanted=colors|popupMetrics(a),events=0;
 if(!wanted)return;
 if(framesReady&&(wanted&TI_BIT(TI_FPS))){
  DWORD active=0;HWND w=GetForegroundWindow();
  if(w&&!IsIconic(w))GetWindowThreadProcessId(w,&active);
  if(!active||active!=(DWORD)target||!frameSource||data.fps<=0){
   clearFrameSpike();framesReady=FALSE;
  }else if(active!=spikes.pid||frameSource!=spikes.source){
   clearFrameSpike();spikes.pid=active;spikes.source=frameSource;
  }
 }
 for(int i=0;i<TI_COUNT;i++){
  unsigned bit=TI_BIT(i);
  if(!(wanted&bit)||!(i==TI_FPS?framesReady:hardware))continue;
  int value=metricValue(i,&data);
  if((i==TI_CPU&&!cpuSampleValid)||(i==TI_PEAK&&!peakSampleValid))value=-1;
  if(a->sustain&&(a->limitMask&bit))setLimitState(i,value);
  if(!((colors|(a->popup?a->triggerMask:0))&bit))continue;
  SpikeTrack *t=&spikes.tracks[i];
  int edge=pushSpike(t,a,i,value,now,i==TI_FPS?1000:periods[cfg.period]);
  data.level[i]=(colors&bit)?t->held:0;
  if(edge>=a->minimum)events|=bit;
 }
 combineLimits();
 if(events)requestAlert(events,now);
}
// A one-shot wake-up expires short highlights and popups even if the user
// samples every five seconds. At rest the only timer is the original poll.
static BOOL expireSpikes(U64 now){
 BOOL changed=FALSE;
 if(alertUntil&&now>=alertUntil){alertUntil=0;spikes.causes=0;changed=TRUE;}
 if(alertDemoUntil&&now>=alertDemoUntil){
  alertDemoUntil=0;changed=TRUE;
  if(settings)InvalidateRect(settings,NULL,FALSE);
 }
 U64 next=alertDemoUntil&&(!alertUntil||alertDemoUntil<alertUntil)?alertDemoUntil:alertUntil;
 for(int i=0;i<TI_COUNT;i++)if(data.level[i]){
  SpikeTrack *t=&spikes.tracks[i];
  if(now>=t->expires){t->held=0;t->expires=0;data.level[i]=0;changed=TRUE;}
  else if(!next||t->expires<next)next=t->expires;
 }
 if(host&&next!=spikes.timerAt){
  if(spikes.timerAt)KillTimer(host,TIMER_ALERT);
  spikes.timerAt=0;
  if(next&&SetTimer(host,TIMER_ALERT,(UINT)max(1ull,next-now),NULL))spikes.timerAt=next;
 }
 return changed;
}
