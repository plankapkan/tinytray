// Driver-only NVML, from System32. NVAPI's legacy single tachometer does
// not expose the two independent channels found on e.g. an RTX 4090.
typedef struct {unsigned version,fan,rpm;} NvFanReading;
typedef int (*NvFanQuery)(void*,unsigned,unsigned*);
typedef struct {
 HMODULE lib;
 void *device;
 int (*shutdown)(void);
 int (*rpm)(void*,NvFanReading*);
 NvFanQuery percent,policy,target;
 int (*set)(void*,unsigned,unsigned);
 int (*automatic)(void*,unsigned);
 unsigned count,low,high;
 char uuid[96];
 BOOL started,compatible;
} NvFans;
static NvFans nvFans;
static void closeGpuFans(void){
 if(nvFans.started)nvFans.shutdown();
 if(nvFans.lib)FreeLibrary(nvFans.lib);
 nvFans=(NvFans){0};
}
static void openGpuFans(void){
 closeGpuFans();
#ifdef TINYTRAY_FAN_TEST
 return;
#endif
 NvFans *n=&nvFans;
 n->lib=LoadLibraryExW(L"nvml.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!n->lib)return;
 #define NVML(name) (void*)GetProcAddress(n->lib,"nvml" #name)
 int (*init)(void)=NVML(Init_v2);
 int (*cards)(unsigned*)=NVML(DeviceGetCount_v2);
 int (*device)(unsigned,void**)=NVML(DeviceGetHandleByIndex_v2);
 int (*num)(void*,unsigned*)=NVML(DeviceGetNumFans);
 int (*limits)(void*,unsigned*,unsigned*)=NVML(DeviceGetMinMaxFanSpeed);
 int (*uuid)(void*,char*,unsigned)=NVML(DeviceGetUUID);
 int (*temp)(void*,unsigned,unsigned*)=NVML(DeviceGetTemperatureThreshold);
 n->shutdown=NVML(Shutdown);
 n->rpm=NVML(DeviceGetFanSpeedRPM);
 n->percent=NVML(DeviceGetFanSpeed_v2);
 n->target=NVML(DeviceGetTargetFanSpeed);
 n->policy=NVML(DeviceGetFanControlPolicy_v2);
 n->set=NVML(DeviceSetFanSpeed_v2);
 n->automatic=NVML(DeviceSetDefaultFanSpeed_v2);
 #undef NVML
 if(!init||!n->shutdown||!cards||!device||!num||!n->rpm||init()){closeGpuFans();return;}
 n->started=TRUE;
 // Do not assume matching NVAPI and NVML indices on multi-GPU systems.
 unsigned total=0,maxTemp=0;
 if(cards(&total)||total!=1||device(0,&n->device)||!n->device||
    num(n->device,&n->count)||!n->count){closeGpuFans();return;}
 // Restrict manual control to a thermally compatible device with known
 // limits, stable identity, read-back, and automatic-mode restoration.
 n->compatible=n->count<=2&&n->set&&n->automatic&&n->policy&&n->percent&&n->target&&
  uuid&&!uuid(n->device,n->uuid,sizeof n->uuid)&&n->uuid[0]&&
  limits&&!limits(n->device,&n->low,&n->high)&&n->high==100&&n->low<100&&
  temp&&!temp(n->device,3,&maxTemp)&&maxTemp>=85&&maxTemp<=110;
}
static int gpuFanPolicy(int i){
 unsigned mode;
 return (unsigned)i<nvFans.count&&nvFans.policy&&!nvFans.policy(nvFans.device,i,&mode)&&mode<=1?(int)mode:-1;
}
static int gpuFanTarget(int i){
 unsigned target;
 return (unsigned)i<nvFans.count&&nvFans.target&&!nvFans.target(nvFans.device,i,&target)&&target<=100?(int)target:-1;
}
static BOOL gpuFanSample(int i,int *rpm,int *duty){
 *rpm=*duty=-1;
 if((unsigned)i>=nvFans.count)return FALSE;
 NvFanReading reading={sizeof(NvFanReading)|(1u<<24),(unsigned)i,0};
 unsigned pct;
 if(nvFans.percent&&!nvFans.percent(nvFans.device,i,&pct)&&pct<=100)*duty=(int)pct;
 if(nvFans.rpm(nvFans.device,&reading)||reading.rpm>20000)return FALSE;
 *rpm=(int)reading.rpm;return TRUE;
}
