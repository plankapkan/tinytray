static void testBoardControl(void){
 FanPort p;
 CHECK(!fanPort(FAN_PUMP,&p)&&!fanPort(-1,&p)&&!fanPort(FAN_GPU,&p));
 CHECK(!setBoardFan(FAN_PUMP,100,FALSE)&&!setBoardFan(FAN_PUMP,-1,TRUE));
 for(int ch=0;ch<FAN_GPU;ch++)if(ch!=FAN_PUMP){
  ZeroMemory(&fanStub,sizeof fanStub);fanStub.reg[EC_STATUS]=0x60;
  CHECK(fanPort(ch,&p));int old=255^p.bit;
  fanStub.reg[p.mode]=old;
  CHECK(p.target==(ch==0?0xa28:0x265-(ch-2)));
  CHECK(!setBoardFan(ch,fanFloor(ch)-1,FALSE)&&!setBoardFan(ch,101,FALSE));
  CHECK(setBoardFan(ch,60,FALSE)&&fanRegister(p.target)==153&&fanRegister(p.mode)==255);
  CHECK(!setBoardFan(ch,40,FALSE)&&fanRegister(p.target)==153);
  CHECK(setBoardFan(ch,80,TRUE)&&fanRegister(p.target)==204&&fanRegister(p.mode)==255);
  CHECK(setBoardFan(ch,-1,TRUE)&&fanRegister(p.mode)==old);
  CHECK(!fanStub.changed[0xa29]&&!fanStub.pump);
  for(int addr=0;addr<COUNT(fanStub.reg);addr++)if(fanStub.changed[addr])
   CHECK(addr==p.mode||addr==p.target||addr==EC_REQUEST);
 }
 ZeroMemory(&fanStub,sizeof fanStub);
 CHECK(!setBoardFan(FAN_CPU,75,FALSE)&&!fanStub.changed[EC_REQUEST]);
 fanStub.reg[EC_STATUS]=0x60;fanStub.busy=TRUE;
 CHECK(!setBoardFan(FAN_CPU,75,FALSE)&&!fanStub.changed[0xa28]&&!fanStub.changed[EC_CPU_MODE]);
 fanStub.reg[EC_REQUEST]=0;fanStub.busy=FALSE;fanStub.failed=0xa28;
 CHECK(!setBoardFan(FAN_CPU,75,FALSE)&&fanStub.reg[EC_STATUS]==0x60&&!fanStub.changed[EC_CPU_MODE]);
 fanStub.failed=0;fanStub.bad=TRUE;
 CHECK(!setBoardFan(FAN_CPU,75,FALSE));
 ZeroMemory(&fanStub,sizeof fanStub);
 puts("Simulated board: only 7 mapped targets, exact mode bits, no pump, contention, timeouts, staging and firmware rejection OK");
}
static unsigned driverMode,driverTarget,driverSet;
static int driverPolicy(void *d,unsigned i,unsigned *out){*out=driverMode;return i>1;}
static int driverRead(void *d,unsigned i,unsigned *out){*out=driverTarget;return i>1;}
static int driverWrite(void *d,unsigned i,unsigned target){
 driverSet++;
 if(i==1)return 1;
 driverMode=1;if(target!=81)driverTarget=target;return 0;
}
static int driverReturn(void *d,unsigned i){driverMode=0;return i>1;}
static void testGpuControl(void){
 NvFans saved=nvFans;
 nvFans=(NvFans){.policy=driverPolicy,.target=driverRead,.set=driverWrite,.automatic=driverReturn,
                  .low=30,.high=100,.compatible=TRUE,.count=2};
 LONG leased=0;driverMode=driverSet=0;driverTarget=47;
 CHECK(!setGpuFan(2,60,FALSE,&leased)&&!setGpuFan(0,29,FALSE,&leased));
 CHECK(!setGpuFan(0,43,FALSE,&leased)&&!setGpuFan(0,70,FALSE,NULL));
 CHECK(!leased&&!driverSet);
 CHECK(setGpuFan(0,60,FALSE,&leased)&&driverMode&&driverTarget==60&&leased==FAN_BIT(FAN_GPU));
 CHECK(!setGpuFan(0,90,FALSE,&leased)&&driverSet==1);
 CHECK(setGpuFan(0,70,TRUE,&leased)&&driverTarget==70&&driverSet==2);
 CHECK(!setGpuFan(0,81,TRUE,&leased)&&driverTarget==70&&driverSet==3);
 CHECK(setGpuFan(0,-1,TRUE,NULL)&&!driverMode);
 CHECK(!setGpuFan(1,60,FALSE,&leased)&&leased==FAN_BIT(FAN_GPU)&&driverSet==3);
 CHECK(!setGpuFan(1,76,FALSE,&leased)&&leased==FAN_GPU_BITS&&driverSet==4);
 CHECK(setGpuFan(1,-1,TRUE,NULL)&&!driverMode);
 nvFans=saved;
 puts("Simulated NVIDIA driver: target, duty and policy checks, stale readback, denied command and auto restoration OK");
}
static void testFanWatch(void){
 CHECK(fanWatchMain(L"0")==ERROR_INVALID_PARAMETER&&fanWatchMain(L"7z")==ERROR_INVALID_PARAMETER);
 for(int i=0;i<2;i++){
  CHECK(startWatch()&&watchReady()&&!watch.lease->mask);
  HANDLE copy=NULL;DWORD code=STILL_ACTIVE;
  CHECK(DuplicateHandle(GetCurrentProcess(),watch.process,GetCurrentProcess(),&copy,0,FALSE,DUPLICATE_SAME_ACCESS));
  unsigned mask=FAN_BIT(FAN_CPU)|FAN_BIT(FAN_GPU+1)|FAN_BIT(FAN_PUMP)|FAN_BIT(18);
  if(i){
   InterlockedExchange(&watch.lease->mask,mask);
   InterlockedExchange(&watch.lease->beat,(LONG)(GetTickCount()-WATCH_TIMEOUT-10));
  }else finishWatch();
  CHECK(WaitForSingleObject(copy,3500)==WAIT_OBJECT_0&&GetExitCodeProcess(copy,&code));
  CHECK(code==(i?(0x10000u|(mask&FAN_OUTPUT_BITS)):0));
  CHECK(!watchReady());finishWatch();CloseHandle(copy);
 }
 puts("Second-process watchdog: real handle inheritance, normal shutdown and simulated parent timeout, mask filtering OK");
}
static void testManualControl(void){
 CHECK(!fanRunning&&!watchReady()&&!fanStub.writes);
 CHECK(!armFans(FAN_BIT(FAN_PUMP))&&!armFans(FAN_BIT(24))&&!fanStub.pump);
 lastFanSample=GetTickCount64();
 int previous=board.id;board.id=0;
 CHECK(!armFans(FAN_BIT(FAN_CPU))&&!fanStub.writes);board.id=previous;
 lastFanSample=GetTickCount64()-5000;
 CHECK(!armFans(FAN_BIT(FAN_CPU))&&!fanStub.writes);
 lastFanSample=GetTickCount64();
 fanStub.mode[FAN_CPU]=1;
 CHECK(!armFans(FAN_BIT(FAN_CPU))&&!fanStub.writes&&!fanStub.restores);fanStub.mode[FAN_CPU]=0;
 unsigned cpu=FAN_BIT(FAN_CPU),gpu=FAN_BIT(FAN_GPU);
 fanStub.mode[FAN_GPU]=1;CHECK(!armFans(cpu|gpu)&&!fanStub.writes&&!fanStub.restores);
 fanStub.mode[FAN_GPU]=0;
 data.cpuTemp=50;data.gpuTemp=49;data.duty[FAN_CPU]=55;
 cfg.period=4;
 CHECK(readPeriod()==5000&&armFans(cpu|gpu)&&fanRunning==(cpu|gpu)&&readPeriod()==1000);
 CHECK(fanStub.duty[FAN_CPU]==55&&fanStub.mode[FAN_GPU]&&watch.lease->mask==(LONG)(cpu|gpu));
 CHECK(!armFans(cpu)&&fanSensorInputs==3&&sampledFans()==(cpu|gpu));
 Config silent=cfg;silent.tray.panel=0;silent.tray.enabled=0;silent.game.enabled=0;silent.alerts.enabled=0;
 CHECK(wantedSensors(&silent)==(S_BOARD_RPM|S_GPU_RPM|S_TEMP|S_GPU_TEMP));
 cfg.fans.rule[FAN_CPU].floor=89;
 CHECK(editedSessions()==cpu&&fanSessions[FAN_CPU].rule.floor==fanFloor(FAN_CPU));
 data.cpuTemp=78;controlFans();CHECK(fanStub.duty[FAN_CPU]==90);
 data.cpuTemp=81;controlFans();CHECK(fanStub.duty[FAN_CPU]==100);
 data.gpuTemp=-1;controlFans();CHECK(fanRunning==cpu&&watchReady()&&!fanStub.mode[FAN_GPU]);
 CHECK(fanSensorInputs==1&&sampledFans()==cpu&&wantedSensors(&silent)==(S_BOARD_RPM|S_TEMP));
 data.rpm[FAN_CPU]=0;controlFans();CHECK(!fanRunning&&!watchReady()&&!fanStub.mode[FAN_CPU]);
 CHECK(!armFans(cpu)&&!fanSensorInputs);data.rpm[FAN_CPU]=990;data.gpuTemp=42;
 data.cpuTemp=-1;CHECK(!armFans(cpu));
 data.cpuTemp=45;fanStub.blocked=gpu;lastFanSample=GetTickCount64();
 CHECK(!armFans(cpu|gpu)&&!fanRunning&&!watchReady()&&!fanRestoreFailed&&!fanStub.mode[FAN_CPU]);
 fanStub.blocked=0;
 CHECK(armFans(cpu));InterlockedExchange(&watch.lease->beat,(LONG)(GetTickCount()-WATCH_TIMEOUT-1));
 controlFans();CHECK(!fanRunning&&!watchReady()&&!fanStub.mode[FAN_CPU]);
 lastFanSample=GetTickCount64();CHECK(armFans(gpu));fanStub.duty[FAN_GPU]=99;
 controlFans();CHECK(!fanRunning&&!watchReady()&&!fanStub.mode[FAN_GPU]);
 lastFanSample=GetTickCount64();CHECK(armFans(gpu));fanStub.unrestorable=gpu;
 stopFans(fanRunning);CHECK(!watchReady()&&!fanRunning&&fanRestoreFailed==gpu&&!armFans(cpu));
 CHECK(!fanStub.pump);
 fanRestoreFailed=fanFaults=0;ZeroMemory(&fanStub,sizeof fanStub);
 puts("Simulated sessions: opt-in, already-owned rejection, group rollback, no startup dip, 90/100%, hot/cold data loss, stall and failed restore OK");
}
