static GUID dx={0xca11c036,0x0102,0x4a2d,{0xa6,0xad,0xf0,0x3c,0xfe,0xd5,0xd3,0xc9}};
static GUID pcl={0x0d216f06,0x82a6,0x4d49,{0xbc,0x4f,0x8f,0x38,0xae,0x56,0xef,0xab}};
static TRACEHANDLE session,consumer=INVALID_PROCESSTRACE_HANDLE;
static struct {EVENT_TRACE_PROPERTIES p; WCHAR name[128];} props;
static WCHAR traceName[64];
static DWORD traceError,providerPid;

static HANDLE thread;
static SRWLOCK lock=SRWLOCK_INIT;
typedef struct {U64 chain; LONGLONG first,last;int count;LONGLONG shortest,longest;} Stream;
typedef struct {DWORD pid;Stream swap[8],base,oob;LONGLONG second;} Sample;
static Sample buckets[4];
static LARGE_INTEGER ticks;
static void record(Stream *s,LONGLONG now){
 if(!s->count)s->first=now;
 else {
  LONGLONG gap=now-s->last;
  if(gap>0 && (!s->shortest||gap<s->shortest))s->shortest=gap;
  if(gap>s->longest)s->longest=gap;
 }
 s->last=now;s->count++;
}
static void WINAPI event(PEVENT_RECORD e){
 DWORD pid=e->EventHeader.ProcessId;
 if(!pid || pid!=(DWORD)target)return;
 int marker=-1;
 U64 chain=0;
 if(IsEqualGUID(&e->EventHeader.ProviderId,&dx)){
  int ptr=(e->EventHeader.Flags & EVENT_HEADER_FLAG_32_BIT_HEADER)?4:8;
  if(e->EventHeader.EventDescriptor.Id!=42 || e->UserDataLength<ptr+4)return;
  DWORD flags;CopyMemory(&flags,(BYTE*)e->UserData+ptr,4);
  if(flags&1)return;
  CopyMemory(&chain,e->UserData,ptr);
 }else if(IsEqualGUID(&e->EventHeader.ProviderId,&pcl)){
  PROPERTY_DATA_DESCRIPTOR p={(ULONGLONG)L"Marker",ULONG_MAX,0};
  if(TdhGetProperty(e,0,NULL,1,&p,4,(BYTE*)&marker) || (marker!=0 && marker!=11))return;
 }else return;
 LONGLONG now=e->EventHeader.TimeStamp.QuadPart,second=now/ticks.QuadPart;
 AcquireSRWLockExclusive(&lock);
 Sample *bucket=&buckets[second&3];
 if(bucket->pid!=pid || bucket->second!=second){
  ZeroMemory(bucket,sizeof *bucket);bucket->pid=pid;bucket->second=second;
 }
 if(marker==0)record(&bucket->base,now);
 else if(marker==11)record(&bucket->oob,now);
 else for(int i=0;i<8;i++){
  Stream *s=&bucket->swap[i];
  if(!s->count||s->chain==chain){s->chain=chain;record(s,now);break;}
 }
 ReleaseSRWLockExclusive(&lock);
}
static DWORD WINAPI consume(void *p){return ProcessTrace(&consumer,1,NULL,NULL);}
#ifndef EVENT_FILTER_TYPE_PID
#define EVENT_FILTER_TYPE_PID 0x80000004
#endif
// Restrict both providers at the source. When there is no selected process,
// no DXGI or Reflex provider needs to send events to this session.
static DWORD traceProcess(DWORD pid){
 if(!session||providerPid==pid)return ERROR_SUCCESS;
 if(!pid){
  EnableTraceEx2(session,&dx,EVENT_CONTROL_CODE_DISABLE_PROVIDER,0,0,0,0,NULL);
  EnableTraceEx2(session,&pcl,EVENT_CONTROL_CODE_DISABLE_PROVIDER,0,0,0,0,NULL);
  providerPid=0;return ERROR_SUCCESS;
 }
 EVENT_FILTER_DESCRIPTOR filter={.Ptr=(ULONGLONG)(UINT_PTR)&pid,.Size=sizeof(pid),.Type=EVENT_FILTER_TYPE_PID};
 ENABLE_TRACE_PARAMETERS params={.Version=ENABLE_TRACE_PARAMETERS_VERSION_2,.EnableFilterDesc=&filter,.FilterDescCount=1};
 DWORD err=EnableTraceEx2(session,&dx,EVENT_CONTROL_CODE_ENABLE_PROVIDER,0,2,0,0,&params);
 if(err!=ERROR_SUCCESS)return err;
 // Reflex is optional. DXGI alone can still provide real per-frame timings.
 EnableTraceEx2(session,&pcl,EVENT_CONTROL_CODE_ENABLE_PROVIDER,0,0,0,0,&params);
 providerPid=pid;return ERROR_SUCCESS;
}
static void stopTrace(void){
 providerPid=0;
 if(session){ControlTraceW(session,NULL,&props.p,EVENT_TRACE_CONTROL_STOP);session=0;}
 if(consumer!=INVALID_PROCESSTRACE_HANDLE){CloseTrace(consumer);consumer=INVALID_PROCESSTRACE_HANDLE;}
 if(thread){WaitForSingleObject(thread,INFINITE);CloseHandle(thread);thread=NULL;}
}
static void startTrace(void){
 if(session)return;
 QueryPerformanceFrequency(&ticks);ZeroMemory(buckets,sizeof buckets);
 wsprintfW(traceName,L"TinyTray-%u",GetCurrentProcessId());
 ZeroMemory(&props,sizeof props);
 props.p.Wnode.BufferSize=sizeof props;props.p.Wnode.Flags=WNODE_FLAG_TRACED_GUID;
 props.p.Wnode.ClientContext=1;props.p.LoggerNameOffset=sizeof props.p;
 props.p.LogFileMode=EVENT_TRACE_REAL_TIME_MODE|EVENT_TRACE_NO_PER_PROCESSOR_BUFFERING;
 props.p.BufferSize=16;props.p.MinimumBuffers=4;props.p.MaximumBuffers=16;props.p.FlushTimer=1;
 traceError=StartTraceW(&session,traceName,&props.p);
 if(traceError){session=0;return;}
 traceError=traceProcess((DWORD)target);
 if(traceError){stopTrace();return;}
 EVENT_TRACE_LOGFILEW log={0};log.LoggerName=traceName;
 log.ProcessTraceMode=PROCESS_TRACE_MODE_REAL_TIME|PROCESS_TRACE_MODE_EVENT_RECORD|PROCESS_TRACE_MODE_RAW_TIMESTAMP;
 log.EventRecordCallback=event;consumer=OpenTraceW(&log);
 if(consumer==INVALID_PROCESSTRACE_HANDLE){traceError=GetLastError();stopTrace();return;}
 thread=CreateThread(NULL,0,consume,NULL,0,NULL);
 if(!thread){traceError=GetLastError();stopTrace();}
}
// Each finished bucket spans exactly one second. Counting events also counts
// the idle tail after a stall, unlike extrapolating the first/last interval.
static int rate(Stream s){return s.count;}
#include <tlhelp32.h>

static void identify(DWORD pid,WCHAR *tech){
 lstrcpyW(tech,L"FG");
 HANDLE h=CreateToolhelp32Snapshot(TH32CS_SNAPMODULE|TH32CS_SNAPMODULE32,pid);
 if(h==INVALID_HANDLE_VALUE)return;
 MODULEENTRY32W mod={sizeof mod};int nv=0,amd=0;
 if(Module32FirstW(h,&mod))do{
  if(!lstrcmpiW(mod.szModule,L"nvngx_dlssg.dll"))nv=1;
  if(!lstrcmpiW(mod.szModule,L"amd_fidelityfx_framegeneration_dx12.dll"))amd=1;
 }while(Module32NextW(h,&mod));
 CloseHandle(h);
 if(nv!=amd)lstrcpyW(tech,nv?L"DLSS":L"FSR");
}

static Stream mainStream(const Sample *snap){
 Stream best={0};
 for(int j=0;j<COUNT(snap->swap);j++)if(snap->swap[j].count>best.count)best=snap->swap[j];
 return best;
}
static void applySample(const Sample *snap,const Sample *prior,int basicFPS){
 Stream best=mainStream(snap);
 int presents=rate(best),base=rate(snap->base),oob=rate(snap->oob);
 int prev=data.generated;
 data.fps=base?base:presents?presents:basicFPS;
 data.high=data.low=0;
 // An upscaler DLL alone is not evidence that extra frames are being produced.
 data.generated=base&&oob&&presents>base*13/10?presents:0;
 if(data.generated&&!prev)identify(snap->pid,data.tech);
 if(base||presents){
  Stream current=base?snap->base:best;
  Stream last=base?prior->base:mainStream(prior);
  if(last.count && prior->pid==snap->pid && last.chain==current.chain && prior->second+1==snap->second){
   LONGLONG diff=current.first-last.last;
   if(diff>current.longest)current.longest=diff;
   if(diff>0 && (!current.shortest||diff<current.shortest))current.shortest=diff;
  }
  if(current.longest>0)data.low=(int)((ticks.QuadPart+current.longest/2)/current.longest);
  if(current.shortest>0)data.high=(int)((ticks.QuadPart+current.shortest/2)/current.shortest);
 }
 history(&data);
}
static void frames(void){
 if(!framesWanted()){if(target)setTarget(0);traceProcess(0);return;}
 DWORD next=chooseTarget();
 if(next!=(DWORD)target)setTarget(next);
 if(session&&(traceError=traceProcess((DWORD)target))!=ERROR_SUCCESS)stopTrace();
 if(!target)return;
 int basic=osFPS();
 Sample snap={0},prior={0};
 if(session){
  LARGE_INTEGER now;QueryPerformanceCounter(&now);
  // One extra second covers ETW's asynchronous buffer flush.
  LONGLONG second=now.QuadPart/ticks.QuadPart-2;
  AcquireSRWLockShared(&lock);
  Sample *s=&buckets[second&3];
  if(s->pid==(DWORD)target && s->second==second){
   snap=*s;prior=buckets[(second-1)&3];
  }
  ReleaseSRWLockShared(&lock);
 }
 applySample(&snap,&prior,basic);
}
