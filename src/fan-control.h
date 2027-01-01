// Manual sessions are deliberately separate from cfg, settings previews and
// history. Saving a profile can never arm an output on another machine.
#include "fan-output.h"
#include "fan-watch.h"
static const WCHAR *fanNames[FAN_COUNT]={
 L"CPU_FAN1",L"PUMP_SYS1",L"SYS_FAN1",L"SYS_FAN2",L"SYS_FAN3",L"SYS_FAN4",L"SYS_FAN5",L"SYS_FAN6",L"GPU 1",L"GPU 2"};
typedef struct {
 FanRule rule;
 FanTransition motion;
 BOOL gpuPresent;
 int sent;
} FanSession;
static FanSession fanSessions[FAN_COUNT];
static unsigned fanFaults,fanRestoreFailed;
static int hardwareFloor(int ch){
 return ch>=FAN_GPU&&nvFans.compatible?max(fanFloor(ch),(int)nvFans.low):fanFloor(ch);
}
static FanInputs fanValues(void){
 FanInputs in={{data.cpuTemp,data.gpuTemp,cpuSampleValid?data.cpu:-1,data.gpu}};
 // Do not feed the display's cached package temperature to a controller.
 if(sensor.io.device&&(!sensor.updated||sensor.updated<lastCpuPoll||GetTickCount64()-sensor.updated>1250))in.v[FS_CPU_TEMP]=-1;
 return in;
}
static BOOL fanIsSafe(int ch,const FanRule *r,BOOL gpuPresent,U64 now){
 if((unsigned)ch>=FAN_COUNT||ch==FAN_PUMP||!lastFanSample||now-lastFanSample>2000)return FALSE;
 if(ch<FAN_GPU){
  if(!boardVerified()||data.rpm[ch]<=0)return FALSE;
 }else if(!nvFans.compatible||(unsigned)(ch-FAN_GPU)>=nvFans.count||data.rpm[ch]<=0)return FALSE;
 if(data.duty[ch]<0||data.duty[ch]>100)return FALSE;
 FanInputs inputs=fanValues();
 return fanAim(r,ch,&inputs,gpuPresent,hardwareFloor(ch)).valid;
}
static void notifyFanFailure(void){
 if(!host||ni.hWnd!=host)return;
 NOTIFYICONDATAW msg={.cbSize=sizeof msg,.hWnd=host,.uID=ni.uID,.uFlags=NIF_INFO,.dwInfoFlags=NIIF_WARNING};
 if(!mainIconActive)for(int i=0;i<TI_COUNT;i++)if(sentIcons[i].active){msg.uID=FIRST_METRIC_ID+i;break;}
 lstrcpyW(msg.szInfoTitle,L"TinyTray · Охлаждение");
 lstrcpyW(msg.szInfo,fanRestoreFailed?L"Возврат штатного режима не подтверждён. Проверьте охлаждение и завершите нагрузку.":
   L"Кривая остановлена, включён штатный режим. Проверьте датчики на вкладке «Охлаждение».");
 Shell_NotifyIconW(NIM_MODIFY,&msg);
}
static BOOL restoreFan(int ch){
 for(int i=0;i<3;i++)if(setFanHardware(ch,-1,TRUE,NULL)){
  if(watch.lease)InterlockedAnd(&watch.lease->mask,~(LONG)FAN_BIT(ch));
  fanRestoreFailed&=~FAN_BIT(ch);return TRUE;
 }
 fanRestoreFailed|=FAN_BIT(ch);
 return FALSE;
}
static void fanNeeds(void){
 fanSensorInputs=0;
 for(int ch=0;ch<FAN_COUNT;ch++)if(fanRunning&FAN_BIT(ch))
  fanSensorInputs|=fanRequired(ch,&fanSessions[ch].rule,fanSessions[ch].gpuPresent);
}
static void coolingChanged(void){
 fanNeeds();
 if(host&&IsWindow(host)){
  if(fanRunning)SetPropW(host,L"TinyTray.Cooling.Active",(HANDLE)(ULONG_PTR)fanRunning);
  else RemovePropW(host,L"TinyTray.Cooling.Active");
  syncTimers();postRefresh();
 }
}
static void stopFans(unsigned mask){
 unsigned selected=mask&fanRunning;
 if(!selected)return;
 for(int ch=0;ch<FAN_COUNT;ch++)if(selected&FAN_BIT(ch)){
  restoreFan(ch);fanRunning&=~FAN_BIT(ch);fanSessions[ch]=(FanSession){0};
 }
 // An unconfirmed return is also retried out of process. Stop the rest
 // rather than continuing a partially failed session without a guard.
 if(fanRestoreFailed&&fanRunning){stopFans(fanRunning);return;}
 if(!fanRunning)finishWatch();
 coolingChanged();
}
static BOOL commandFan(int ch,int percent,BOOL owned){
 if(!watchReady()||ch==FAN_PUMP||(unsigned)ch>=FAN_COUNT||percent<hardwareFloor(ch)||percent>100)return FALSE;
 if(ch>=FAN_GPU&&memcmp(nvFans.uuid,watch.lease->gpu,sizeof nvFans.uuid))return FALSE;
 // Publish before the first write, including the small window between
 // acquiring the manual bit and receiving the device's acknowledgment.
 return setFanHardware(ch,percent,owned,&watch.lease->mask)&&watchReady();
}
static BOOL beginFan(int ch,const FanRule *r){
 U64 now=GetTickCount64();
 BOOL gpuPresent=dev!=NULL||nvFans.device!=NULL;
 if(fanRestoreFailed||!fanIsSafe(ch,r,gpuPresent,now)||fanPolicy(ch)!=0)return FALSE;
 if(!startWatch())return FALSE;
 BOOL ok=FALSE;
 if(ch>=FAN_GPU&&!(fanRunning&FAN_GPU_BITS))memcpy(watch.lease->gpu,nvFans.uuid,sizeof nvFans.uuid);
 FanInputs in=fanValues();
 FanAim aim=fanAim(r,ch,&in,gpuPresent,hardwareFloor(ch));
 if(aim.valid&&fanIsSafe(ch,r,gpuPresent,GetTickCount64())&&watchReady()){
  // Never start lower than the observed output. The configured fall delay
  // and ramp apply even to the first switch from firmware control.
  int pct=max(data.duty[ch],aim.target);
  if(ch>=FAN_GPU){
   int prior=gpuFanTarget(ch-FAN_GPU);
   pct=max(pct,prior);
  }
  ok=commandFan(ch,pct,FALSE);
  if(ok){
   fanSessions[ch]=(FanSession){.rule=*r,.motion={.applied=pct},.sent=pct,.gpuPresent=gpuPresent};
   fanRunning|=FAN_BIT(ch);fanFaults&=~FAN_BIT(ch);
  }else if(watch.lease->mask&FAN_BIT(ch))restoreFan(ch);
 }
 if(!fanRunning)finishWatch();
 return ok;
}
static BOOL armFans(unsigned selected){
 if(!selected||(selected&~FAN_OUTPUT_BITS)||(selected&fanRunning))return FALSE;
 // Check the whole selection before any output is claimed. Each channel
 // is checked again inside beginFan in case the machine changed meanwhile.
 for(int i=0;i<FAN_COUNT;i++)if(selected&FAN_BIT(i)){
  if(fanRestoreFailed||!fanIsSafe(i,&cfg.fans.rule[i],dev||nvFans.device,GetTickCount64())||fanPolicy(i)!=0){
   fanFaults|=FAN_BIT(i);return FALSE;
  }
 }
 unsigned before=fanRunning;
 for(int i=0;i<FAN_COUNT;i++)if(selected&FAN_BIT(i)){
  if(!beginFan(i,&cfg.fans.rule[i])){
   fanFaults|=FAN_BIT(i);
   stopFans(fanRestoreFailed?fanRunning:(fanRunning&~before));
   return FALSE;
  }
 }
 coolingChanged();
 return TRUE;
}
static void controlFans(void){
 if(!fanRunning)return;
 unsigned broken=0;U64 now=GetTickCount64();
 if(!watchReady()||leaseExpired((DWORD)watch.lease->beat,GetTickCount()))broken=fanRunning;
 else{
  InterlockedExchange(&watch.lease->beat,(LONG)GetTickCount());
  FanInputs inputs=fanValues();
  for(int ch=0;ch<FAN_COUNT;ch++)if(fanRunning&FAN_BIT(ch)){
   FanSession *s=&fanSessions[ch];
   if(!fanIsSafe(ch,&s->rule,s->gpuPresent,now)||!fanStillOwned(ch,s->sent)){
    broken|=FAN_BIT(ch);continue;
   }
   FanAim a=fanAim(&s->rule,ch,&inputs,s->gpuPresent,hardwareFloor(ch));
   int pct=fanStep(&s->motion,&s->rule,a,now);
   if(pct<0||(pct!=s->sent&&!commandFan(ch,pct,TRUE)))broken|=FAN_BIT(ch);
   else s->sent=pct;
  }
 }
 if(broken){fanFaults|=broken;stopFans(broken);notifyFanFailure();}
}
