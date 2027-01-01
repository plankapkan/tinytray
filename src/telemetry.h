// Hardware telemetry: Windows performance counters and the installed NVIDIA driver.
static PDH_HQUERY query;
static PDH_HCOUNTER perf,utility,thermal,cores[64],clocks[64];
static int coreCount;
static BOOL thermalTried;
// Bind only the sources required by a visible metric. A switch between
// presets can release a query/driver entirely, without restarting the app.
enum {
 S_CPU=1, S_CORES=2, S_CLOCK=4, S_FASTEST=8, S_TEMP=16,
 S_GPU=32, S_GPU_TEMP=64, S_VRAM=128, S_RAM=256, S_BOARD_RPM=512, S_GPU_RPM=1024,
 S_CPU_ALL=S_CPU|S_CORES|S_CLOCK|S_FASTEST|S_TEMP,
 S_GPU_ALL=S_GPU|S_GPU_TEMP|S_VRAM
};
static unsigned sensorMask;
static unsigned metricSensors(unsigned chosen){
 static const unsigned masks[TI_COUNT]={S_TEMP,S_GPU_TEMP,S_CPU,S_GPU,S_RAM,S_VRAM,
                                        S_CPU|S_CORES,S_CLOCK,0,0};
 unsigned bits=0;
 for(int i=0;chosen&&i<TI_COUNT;i++)if(chosen&TI_BIT(i))bits|=masks[i];
 return bits;
}
static unsigned iconSensors(const Config *c){
 unsigned chosen=selectedIcons(c),bits=metricSensors(chosen);
 for(int i=0;chosen&&i<TI_COUNT;i++)if(chosen&TI_BIT(i)){
  int mode=c->tray.style[i].mode;
  if(mode==TINT_CPU)bits|=S_TEMP;
  if(mode==TINT_GPU)bits|=S_GPU_TEMP;
 }
 return bits;
}
static unsigned stripSensors(const Config *c){
 const int *on=c->show;
 unsigned bits=0;
 if(c->enabled[BLOCK_CPU]){
  if(c->fans.strip&FAN_BOARD_BITS)bits|=S_BOARD_RPM;
  if(on[O_CPU]||on[O_PEAK])bits|=S_CPU;
  if(on[O_CORES]||on[O_PEAK])bits|=S_CORES;
  if(on[O_FREQ]||on[O_FREQMAX])bits|=S_CLOCK;
  if(on[O_FREQMAX])bits|=S_FASTEST;
  if(on[O_CPUTEMP])bits|=S_TEMP;
 }
 if(c->enabled[BLOCK_GPU]){
  if(c->fans.strip&FAN_GPU_BITS)bits|=S_GPU_RPM;
  if(on[O_GPU]||c->plots[PLOT_GPU].enabled)bits|=S_GPU;
  if(on[O_GPUTEMP])bits|=S_GPU_TEMP;
  if(on[O_USEDVRAM]||on[O_TOTALVRAM])bits|=S_VRAM;
 }
 if(c->enabled[BLOCK_RAM]&&(on[O_USEDMEM]||on[O_TOTALMEM]||on[O_MEMPERCENT]||c->plots[PLOT_RAM].enabled))bits|=S_RAM;
 return bits;
}
static unsigned wantedSensors(const Config *c){
 unsigned bits=iconSensors(c)|metricSensors(limitMetrics(&c->alerts));
 if(stripNeeded(c))bits|=stripSensors(c);
 else if(activeAlertBits()){
  unsigned extra=stripSensors(c);
  if(c->alerts.onlyBlocks){
   unsigned groups=alertGroups(activeAlertBits());
   if(!(groups&(1u<<BLOCK_CPU)))extra&=~(S_CPU_ALL|S_BOARD_RPM);
   if(!(groups&(1u<<BLOCK_GPU)))extra&=~(S_GPU_ALL|S_GPU_RPM);
   if(!(groups&(1u<<BLOCK_RAM)))extra&=~S_RAM;
  }
  bits|=extra;
 }
 // The number picker shows live values even for metrics hidden in the strip.
 if(iconPickerVisible())bits|=S_CPU|S_CORES|S_CLOCK|S_TEMP|S_GPU_ALL|S_RAM;
 if(fanPageVisible())bits|=S_CPU|S_TEMP|S_GPU|S_GPU_TEMP|S_BOARD_RPM|S_GPU_RPM;
 else if(fanRunning){
  if(fanRunning&FAN_BOARD_BITS)bits|=S_BOARD_RPM;
  if(fanRunning&FAN_GPU_BITS)bits|=S_GPU_RPM;
  if(fanSensorInputs&FAN_BIT(FS_CPU_TEMP))bits|=S_TEMP;
  if(fanSensorInputs&FAN_BIT(FS_GPU_TEMP))bits|=S_GPU_TEMP;
  if(fanSensorInputs&FAN_BIT(FS_CPU_LOAD))bits|=S_CPU;
  if(fanSensorInputs&FAN_BIT(FS_GPU_LOAD))bits|=S_GPU;
 }
 return bits;
}
// Reuse the hardware poll. A repaint or a drag must never add a sample.
static void updateLoads(BOOL newSample){
 if(!cfg.plots[PLOT_GPU].enabled&&!cfg.plots[PLOT_RAM].enabled&&
    !data.loads[PLOT_GPU].count&&!data.loads[PLOT_RAM].count)return;
 BOOL visible=stripNeeded(&cfg);
 unsigned groups=alertGroups(activeAlertBits());
 DWORD second=(DWORD)(GetTickCount64()/1000);
 for(int i=0;i<LOAD_PLOTS;i++){
  LoadHistory *s=&data.loads[i];
  BOOL active=visible||(groups&&(!cfg.alerts.onlyBlocks||(groups&(1u<<(BLOCK_GPU+i)))));
  if(!active||!loadPlotEnabled(&cfg,i)){s->count=s->next=0;continue;}
  if(newSample||!s->count){
   int value=i==PLOT_GPU?data.gpu:data.ramTotal?data.ramPct:-1;
   pushLoad(s,second,value);
  }
 }
}
static void *dev;
static HMODULE nvModule;
static int (*utilNv)(void*,unsigned*),(*tempNv)(void*,unsigned,unsigned*),
           (*memNv)(void*,unsigned*),(*shutdownNv)(void);
static void closeNv(void){
 if(shutdownNv)shutdownNv();
 if(nvModule)FreeLibrary(nvModule);
 nvModule=NULL;dev=NULL;
 shutdownNv=NULL;utilNv=NULL;tempNv=NULL;memNv=NULL;
}
static void initNv(void){
 nvModule=LoadLibraryExW(L"nvapi64.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!nvModule)return;
 void *(*get)(unsigned)=(void*)GetProcAddress(nvModule,"nvapi_QueryInterface");
 if(!get){closeNv();return;}
 int (*init)(void)=get(0x0150e828);
 if(!init||init()){closeNv();return;}
 int (*list)(void**,unsigned*)=get(0xe5ac921f);
 void *cards[64];unsigned count=0;
 shutdownNv=get(0xd22bdd7e);
 utilNv=get(0x60ded2ed);tempNv=get(0xe3640a56);memNv=get(0x07f9b368);
 if(list && !list(cards,&count) && count)dev=cards[0];
 else closeNv();
}
static double reading(PDH_HCOUNTER c,double fallback){
 PDH_FMT_COUNTERVALUE v;
 if(c && !PdhGetFormattedCounterValue(c,PDH_FMT_DOUBLE|PDH_FMT_NOCAP100,NULL,&v)
    && v.CStatus<=1 && v.doubleValue>=0 && v.doubleValue<1000)return v.doubleValue;
 return fallback;
}
static ULONGLONG idleTicks,lastTicks;
static BOOL cpuSampleValid,peakSampleValid;
static void closeCounters(void){
 if(query)PdhCloseQuery(query);
 query=NULL;perf=utility=thermal=NULL;coreCount=0;thermalTried=FALSE;
 ZeroMemory(cores,sizeof cores);ZeroMemory(clocks,sizeof clocks);
 idleTicks=lastTicks=0;cpuSampleValid=peakSampleValid=FALSE;
}
static void addThermal(void){
 if(!query||thermalTried)return;
 thermalTried=TRUE;
 PdhAddEnglishCounterW(query,L"\\Thermal Zone Information(*)\\Temperature",0,&thermal);
}
static void openCounters(unsigned mask){
 if(!(mask&S_CPU_ALL)||PdhOpenQueryW(NULL,0,&query))return;
 if(mask&S_CLOCK)PdhAddEnglishCounterW(query,L"\\Processor Information(_Total)\\% Processor Performance",0,&perf);
 if(mask&S_CPU)PdhAddEnglishCounterW(query,L"\\Processor Information(_Total)\\% Processor Utility",0,&utility);
 if((mask&S_TEMP)&&!(sensor.io.device&&sensor.io.mutex))addThermal();
 if(!(mask&(S_CORES|S_FASTEST)))return;
 coreCount=(int)min(64u,GetActiveProcessorCount(0));
 for(int i=0;i<coreCount;i++){
  WCHAR path[128];
  if(mask&S_CORES){
   wsprintfW(path,L"\\Processor Information(0,%d)\\%% Processor Utility",i);
   PdhAddEnglishCounterW(query,path,0,&cores[i]);
  }
  if(mask&S_FASTEST){
   wsprintfW(path,L"\\Processor Information(0,%d)\\%% Processor Performance",i);
   PdhAddEnglishCounterW(query,path,0,&clocks[i]);
  }
 }
}
static void configureSensors(unsigned mask){
 unsigned changed=mask^sensorMask;
 if(!changed)return;
 if((mask&S_GPU_ALL)&&!(sensorMask&S_GPU_ALL))initNv();
 if(!(mask&S_GPU_ALL)&&(sensorMask&S_GPU_ALL))closeNv();
 if(changed&S_BOARD_RPM){
  if(mask&S_BOARD_RPM)openBoard();else closeBoard();
 }
 if(changed&S_GPU_RPM){
  if(mask&S_GPU_RPM)openGpuFans();else closeGpuFans();
 }
 if(changed&S_TEMP){
  if(mask&S_TEMP)initRyzen();
  else{releaseRyzen();tempSource[0]=0;}
 }
 if(changed&S_CPU_ALL){closeCounters();openCounters(mask);}
 sensorMask=mask;
}
static void initSensors(void){
 blank(&data);configureSensors(wantedSensors(&cfg));
}
static int readCPUTemperature(void){
 // Do not mistake unrelated ACPI zones, GPU or board readings for the processor.
 tempSource[0]=0;
 if(!(sensorMask&S_TEMP))return -1;
 int package=ryzenTemperature();
 if(package>0){lstrcpyW(tempSource,L"Ryzen · Tctl/Tdie");return package;}
 if(!thermal){addThermal();return -1;}
 union {ULONGLONG align;BYTE bytes[4096];} scratch;
 DWORD len=sizeof scratch.bytes,count=0;
 PDH_FMT_COUNTERVALUE_ITEM_W *list=(void*)scratch.bytes;
 if(PdhGetFormattedCounterArrayW(thermal,PDH_FMT_DOUBLE|PDH_FMT_NOCAP100,&len,&count,list))return -1;
 for(DWORD i=0;i<count;i++){
  WCHAR zone[128];lstrcpynW(zone,list[i].szName,COUNT(zone));CharUpperBuffW(zone,lstrlenW(zone));
  if(!wcsstr(zone,L"CPU")&&!wcsstr(zone,L"TCTL")&&!wcsstr(zone,L"TDIE"))continue;
  double value=list[i].FmtValue.doubleValue-273.15;
  if(list[i].FmtValue.CStatus<=1&&value>0&&value<=125){
   lstrcpynW(tempSource,list[i].szName,COUNT(tempSource));return (int)(value+0.5);
  }
 }
 return -1;
}
static ULONGLONG ft(FILETIME t){return ((ULONGLONG)t.dwHighDateTime<<32)|t.dwLowDateTime;}
static int gib10(ULONGLONG bytes){return (int)((bytes*10+(1ull<<29))>>30);}
static U64 lastFanSample,lastCpuPoll;
static unsigned sampledFans(void){
 return fanPageVisible()?(FAN_BOARD_BITS|FAN_GPU_BITS):fanRunning|cfg.fans.strip;
}
static void sampleFans(void){
 for(int i=0;i<FAN_COUNT;i++)data.duty[i]=data.rpm[i]=-1;
 if(!(sensorMask&(S_BOARD_RPM|S_GPU_RPM))){lastFanSample=0;return;}
 unsigned channels=sampledFans();
 if((sensorMask&S_BOARD_RPM)&&board.state==BOARD_READY&&pawnLock(&board.io,8)){
  for(int i=0;i<FAN_GPU;i++)if(channels&FAN_BIT(i)){
   data.rpm[i]=boardRpm(i);
   if(fanPageVisible()||(fanRunning&FAN_BIT(i)))data.duty[i]=boardOutput(i);
  }
  ReleaseMutex(board.io.mutex);
 }
 if(sensorMask&S_GPU_RPM)for(int i=FAN_GPU;i<FAN_COUNT;i++)if(channels&FAN_BIT(i))
  gpuFanSample(i-FAN_GPU,&data.rpm[i],&data.duty[i]);
 lastFanSample=GetTickCount64();
}
static void sample(void){
 configureSensors(wantedSensors(&cfg));
 int load=-1;cpuSampleValid=peakSampleValid=FALSE;
 FILETIME i,k,u;
 if((sensorMask&S_CPU)&&GetSystemTimes(&i,&k,&u)){
  ULONGLONG total=ft(k)+ft(u),dt=total-lastTicks,di=ft(i)-idleTicks;
  if(lastTicks&&dt&&dt>=di)load=(int)(((dt-di)*100+dt/2)/dt);
  lastTicks=total;idleTicks=ft(i);
 }
 if(query&&(utility||perf||thermal||coreCount))PdhCollectQueryData(query);
 struct {DWORD id,maxMHz,current,limit,maxIdle,idle;} info[256];
 DWORD count=(sensorMask&S_CLOCK)?GetActiveProcessorCount(ALL_PROCESSOR_GROUPS):0;
 int maxClock=0,avg=0;
 if(count && count<=256 && !CallNtPowerInformation(ProcessorInformation,NULL,0,info,count*sizeof(*info))){
  maxClock=info[0].maxMHz;
  for(DWORD j=0;j<count;j++)avg+=info[j].current;
  avg=(avg/(int)count+5)/10;
  double ratio=reading(perf,0);
  if(ratio>0 && ratio<300)avg=(int)(maxClock*ratio/1000+0.5);
 }
 double cpuValue=reading(utility,load);
 cpuSampleValid=cpuValue>=0;
 data.cpu=cpuSampleValid?(int)(cpuValue+0.5):0;data.peak=data.cpu;
 data.clock=data.fastest=avg;data.num=(sensorMask&S_CORES)?coreCount:0;
 for(int n=0;n<coreCount;n++){
  double core=reading(cores[n],-1);
  if(core>=0)peakSampleValid=TRUE;
  int use=core>=0?(int)(core+0.5):0;data.cores[n]=use;
  if(use>data.peak)data.peak=use;
  double ratio=reading(clocks[n],0);
  if(maxClock && ratio>0 && ratio<300){
   int speed=(int)(maxClock*ratio/1000+0.5);
   if(speed>data.fastest)data.fastest=speed;
  }
 }
 lastCpuPoll=GetTickCount64();data.cpuTemp=readCPUTemperature();
 MEMORYSTATUSEX ms={sizeof(ms)};
 if((sensorMask&S_RAM)&&GlobalMemoryStatusEx(&ms)){
  data.ram=gib10(ms.ullTotalPhys-ms.ullAvailPhys);
  data.ramTotal=gib10(ms.ullTotalPhys);data.ramPct=ms.dwMemoryLoad;
 }else data.ramTotal=0;
 // NV_GPU_DYNAMIC_PSTATES_INFO_EX v1, NV_GPU_THERMAL_SETTINGS v2, NV_DISPLAY_DRIVER_MEMORY_INFO v2.
 unsigned a[18]={sizeof a|1<<16},t[17]={sizeof t|2<<16},m[6]={sizeof m|2<<16};
 data.gpu=data.gpuTemp=data.vram=-1;
 if((sensorMask&S_GPU) && dev && utilNv && !utilNv(dev,a) && (a[2]&1)&&a[3]<=100)data.gpu=a[3];
 if((sensorMask&S_GPU_TEMP) && dev && tempNv && !tempNv(dev,0,t) && t[1])data.gpuTemp=t[5];
 if((sensorMask&S_VRAM) && dev && memNv && !memNv(dev,m) && m[5]<=m[2]){
  data.vram=gib10((ULONGLONG)(m[2]-m[5])*1024);
  data.vramTotal=gib10((ULONGLONG)m[1]*1024);
 }
 sampleFans();updateLoads(TRUE);
}
static void refreshSensors(void){
 if(sensorMask!=wantedSensors(&cfg))sample();
}
static void closeSensors(void){
 configureSensors(0);
}
