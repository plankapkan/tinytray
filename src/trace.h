static GUID dx={0xca11c036,0x0102,0x4a2d,{0xa6,0xad,0xf0,0x3c,0xfe,0xd5,0xd3,0xc9}};
static GUID d3d9={0x783aca0a,0x790e,0x4d7f,{0x84,0x51,0xaa,0x85,0x05,0x11,0xc6,0xb9}};
static GUID dxg={0x802ec45a,0x1e99,0x4b83,{0x99,0x20,0x87,0xc9,0x82,0x77,0xba,0x9d}};
static GUID pcl={0x0d216f06,0x82a6,0x4d49,{0xbc,0x4f,0x8f,0x38,0xae,0x56,0xef,0xab}};
static TRACEHANDLE session,consumer=INVALID_PROCESSTRACE_HANDLE;
static struct {EVENT_TRACE_PROPERTIES p; WCHAR name[128];} props;
static WCHAR traceName[64];
static DWORD traceError,providerPid,providerError,kernelError;
static BOOL kernelActive;
static LONGLONG enabledAt;
static int primarySamples;

static HANDLE thread;
static SRWLOCK lock=SRWLOCK_INIT;
typedef struct {U64 chain; LONGLONG first,last;int count;LONGLONG shortest,longest;int source;} Stream;
typedef struct {DWORD pid;Stream swap[8],base,oob;LONGLONG second;Stream kernel[4];} Sample;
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
static void recordChain(Stream *streams,int n,U64 key,int source,LONGLONG now){
 for(int i=0;i<n;i++){
  Stream *s=&streams[i];
  if(!s->count||(s->chain==key&&s->source==source)){
   s->chain=key;s->source=source;record(s,now);return;
  }
 }
}
static void WINAPI event(PEVENT_RECORD e){
 DWORD pid=e->EventHeader.ProcessId;
 if(!pid||pid!=(DWORD)target)return;
 int marker=-1,source=FPS_NONE;
 int ptr=(e->EventHeader.Flags&EVENT_HEADER_FLAG_32_BIT_HEADER)?4:8;
 USHORT id=e->EventHeader.EventDescriptor.Id;
 BYTE *payload=e->UserData;
 U64 chain=0;
 if(IsEqualGUID(&e->EventHeader.ProviderId,&dx))source=FPS_DXGI;
 else if(IsEqualGUID(&e->EventHeader.ProviderId,&d3d9))source=FPS_D3D9;
 if(source){
  if((source==FPS_DXGI?(id!=42&&id!=55):id!=1)||!payload||e->UserDataLength<ptr+4)return;
  DWORD flags;CopyMemory(&flags,payload+ptr,4);
  if(flags&(source==FPS_DXGI?1u:4u))return; // DXGI_PRESENT_TEST / D3DPRESENT_DONOTFLIP
  CopyMemory(&chain,payload,ptr);
 }else if(IsEqualGUID(&e->EventHeader.ProviderId,&dxg)){
  // DxgKrnl Present_Info: context, window, source, interval, flags, NTSTATUS.
  if(id!=184||!payload||e->UserDataLength<ptr+20)return;
  LONG status;CopyMemory(&status,payload+ptr+16,4);
  if(status<0)return;
  CopyMemory(&chain,payload+4,ptr);source=FPS_KERNEL;
 }else if(IsEqualGUID(&e->EventHeader.ProviderId,&pcl)){
  PROPERTY_DATA_DESCRIPTOR p={(ULONGLONG)L"Marker",ULONG_MAX,0};
  if(TdhGetProperty(e,0,NULL,1,&p,4,(BYTE*)&marker)||(marker!=0&&marker!=11))return;
 }else return;
 LONGLONG now=e->EventHeader.TimeStamp.QuadPart,second=now/ticks.QuadPart;
 AcquireSRWLockExclusive(&lock);
 // Buffered events from the previous focus period must not reappear after Alt+Tab.
 if(pid!=(DWORD)target||now<enabledAt){ReleaseSRWLockExclusive(&lock);return;}
 Sample *bucket=&buckets[second&3];
 if(bucket->pid!=pid||bucket->second!=second){
  ZeroMemory(bucket,sizeof *bucket);bucket->pid=pid;bucket->second=second;
 }
 if(marker==0)record(&bucket->base,now);
 else if(marker==11)record(&bucket->oob,now);
 else if(source==FPS_KERNEL)recordChain(bucket->kernel,COUNT(bucket->kernel),chain,source,now);
 else recordChain(bucket->swap,COUNT(bucket->swap),chain,source,now);
 ReleaseSRWLockExclusive(&lock);
}
static DWORD WINAPI consume(void *p){return ProcessTrace(&consumer,1,NULL,NULL);}
#ifndef EVENT_FILTER_TYPE_PID
#define EVENT_FILTER_TYPE_PID 0x80000004
#endif
#ifndef EVENT_FILTER_TYPE_EVENT_ID
#define EVENT_FILTER_TYPE_EVENT_ID 0x80000200
#endif
// Kernel providers do not support PID scope filters. Request only event 184
// and discard unrelated PIDs before inspecting any payload. Use this extra
// source only while a selected game has no usable user-mode frame stream.
static void kernelPresent(BOOL enable){
 if(!session||kernelActive==enable)return;
 if(enable){
  struct {BYTE include,reserved;USHORT count,id;} ids={1,0,1,184};
  EVENT_FILTER_DESCRIPTOR filter={.Ptr=(ULONGLONG)(UINT_PTR)&ids,.Size=sizeof(ids),.Type=EVENT_FILTER_TYPE_EVENT_ID};
  ENABLE_TRACE_PARAMETERS params={.Version=ENABLE_TRACE_PARAMETERS_VERSION_2,.EnableFilterDesc=&filter,.FilterDescCount=1};
  kernelError=EnableTraceEx2(session,&dxg,EVENT_CONTROL_CODE_ENABLE_PROVIDER,TRACE_LEVEL_INFORMATION,
                             0x08000000,0x08000000,0,&params);
 }else kernelError=EnableTraceEx2(session,&dxg,EVENT_CONTROL_CODE_DISABLE_PROVIDER,0,0,0,0,NULL);
 if(kernelError==ERROR_SUCCESS)kernelActive=enable;
}
static DWORD traceProcess(DWORD pid){
 if(!session||providerPid==pid)return ERROR_SUCCESS;
 kernelPresent(FALSE);
 primarySamples=0;kernelError=providerError=0;
 AcquireSRWLockExclusive(&lock);
 LARGE_INTEGER now;QueryPerformanceCounter(&now);enabledAt=now.QuadPart;
 ZeroMemory(buckets,sizeof buckets);
 ReleaseSRWLockExclusive(&lock);
 if(!pid){
  EnableTraceEx2(session,&dx,EVENT_CONTROL_CODE_DISABLE_PROVIDER,0,0,0,0,NULL);
  EnableTraceEx2(session,&d3d9,EVENT_CONTROL_CODE_DISABLE_PROVIDER,0,0,0,0,NULL);
  EnableTraceEx2(session,&pcl,EVENT_CONTROL_CODE_DISABLE_PROVIDER,0,0,0,0,NULL);
  providerPid=0;return ERROR_SUCCESS;
 }
 EVENT_FILTER_DESCRIPTOR filter={.Ptr=(ULONGLONG)(UINT_PTR)&pid,.Size=sizeof(pid),.Type=EVENT_FILTER_TYPE_PID};
 ENABLE_TRACE_PARAMETERS params={.Version=ENABLE_TRACE_PARAMETERS_VERSION_2,.EnableFilterDesc=&filter,.FilterDescCount=1};
 providerError=EnableTraceEx2(session,&dx,EVENT_CONTROL_CODE_ENABLE_PROVIDER,TRACE_LEVEL_VERBOSE,2,0,0,&params);
 EnableTraceEx2(session,&d3d9,EVENT_CONTROL_CODE_ENABLE_PROVIDER,TRACE_LEVEL_VERBOSE,2,0,0,&params);
 EnableTraceEx2(session,&pcl,EVENT_CONTROL_CODE_ENABLE_PROVIDER,0,0,0,0,&params);
 providerPid=pid;
 if(providerError)kernelPresent(TRUE);
 return ERROR_SUCCESS;
}
static void stopTrace(void){
 providerPid=0;kernelActive=FALSE;primarySamples=0;
 if(session){ControlTraceW(session,NULL,&props.p,EVENT_TRACE_CONTROL_STOP);session=0;}
 if(consumer!=INVALID_PROCESSTRACE_HANDLE){CloseTrace(consumer);consumer=INVALID_PROCESSTRACE_HANDLE;}
 if(thread){WaitForSingleObject(thread,INFINITE);CloseHandle(thread);thread=NULL;}
}
static void startTrace(void){
 if(session)return;
 QueryPerformanceFrequency(&ticks);ZeroMemory(buckets,sizeof buckets);
 wsprintfW(traceName,L"TinyTray-%u-%u",GetCurrentProcessId(),GetTickCount());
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

static Stream largestStream(const Stream *streams,int n){
 Stream best={0};
 for(int j=0;j<n;j++)if(streams[j].count>best.count)best=streams[j];
 return best;
}
static Stream mainStream(const Sample *snap){return largestStream(snap->swap,COUNT(snap->swap));}
static Stream kernelStream(const Sample *snap){return largestStream(snap->kernel,COUNT(snap->kernel));}
static void applySample(const Sample *snap,const Sample *prior,int basicFPS){
 Stream best=mainStream(snap);
 int presents=rate(best),base=rate(snap->base),oob=rate(snap->oob);
 int prev=data.generated;
 Stream kernel=kernelStream(snap);
 // These feeds describe overlapping presentations. Select one, never sum them.
 data.fps=base?base:presents?presents:kernel.count?kernel.count:basicFPS;
 frameSource=base?FPS_REFLEX:presents?(best.source?best.source:FPS_DXGI):
             kernel.count?FPS_KERNEL:basicFPS?FPS_WDDM:FPS_NONE;
 emptySamples=data.fps?0:min(emptySamples+1,60);
 data.high=data.low=0;
 // An upscaler DLL alone is not evidence that extra frames are being produced.
 data.generated=base&&oob&&presents>base*13/10?presents:0;
 if(data.generated&&!prev)identify(snap->pid,data.tech);
 if(base||presents||kernel.count){
  Stream current=base?snap->base:presents?best:kernel;
  Stream last=base?prior->base:presents?mainStream(prior):kernelStream(prior);
  if(last.count && prior->pid==snap->pid && last.chain==current.chain && last.source==current.source && prior->second+1==snap->second){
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
 if(session){
  BOOL primary=snap.base.count||mainStream(&snap).count;
  primarySamples=primary?min(primarySamples+1,3):0;
  if(primarySamples>=2&&kernelActive)kernelPresent(FALSE);
  if(!kernelActive&&!kernelError&&!primary&&emptySamples>=2&&
     ((DWORD)target==gamePid||cfg.selection==GAME_PIN))kernelPresent(TRUE);
 }
}
