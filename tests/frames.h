// Reproduce real manifest payload layouts without starting a trace session.
static void fakePresent(const GUID *provider,USHORT id,DWORD pid,LONGLONG when,int ptr,U64 chain,DWORD flags){
 EVENT_RECORD e={0};
 BYTE bytes[64]={0};
 e.EventHeader.ProcessId=pid;e.EventHeader.ProviderId=*provider;
 e.EventHeader.EventDescriptor.Id=id;e.EventHeader.TimeStamp.QuadPart=when;
 if(ptr==4)e.EventHeader.Flags=EVENT_HEADER_FLAG_32_BIT_HEADER;
 if(IsEqualGUID(provider,&dxg)){
  CopyMemory(bytes+4,&chain,ptr);CopyMemory(bytes+ptr+16,&flags,4);
 }else{
  CopyMemory(bytes,&chain,ptr);CopyMemory(bytes+ptr,&flags,4);
 }
 e.UserDataLength=sizeof bytes;e.UserData=bytes;
 event(&e);
}
static void testFrameSources(void){
 Config config=cfg;Metrics before=data;
 CHECK(!target&&!session);
 QueryPerformanceFrequency(&ticks);
 LONGLONG t=ticks.QuadPart,start=100*t;
 // A selected window still supplies an ETW PID even when OpenProcess fails.
 DWORD pid=0xfffffffdU;
 setTarget(pid);
 CHECK(!targetProcess&&(DWORD)target==pid&&!osFPS()&&wddmStatus<0);
 enabledAt=start;
 ZeroMemory(buckets,sizeof buckets);
 fakePresent(&dx,42,pid,start-1,8,1,0);
 fakePresent(&dx,42,pid-1,start,8,1,0);
 fakePresent(&dx,42,pid,start,8,1,1);
 fakePresent(&d3d9,1,pid,start,4,1,4);
 fakePresent(&dxg,184,pid,start,8,1,0xc000000d);
 CHECK(!buckets[3].pid&&!buckets[0].pid);
 for(int i=0;i<60;i++){
  fakePresent(&dxg,184,pid,start+i*t/60,8,55,0);
  if(i<11)fakePresent(&dxg,184,pid,start+i*t/60,8,66,0);
 }
 Sample prior={0};Sample *s=&buckets[0];
 applySample(s,&prior,0);
 CHECK(frameSource==FPS_KERNEL&&data.fps==60&&data.low==60&&data.high==60&&!data.generated);
 for(int i=0;i<72;i++)fakePresent(&dx,55,pid,start+i*t/72,8,7,0);
 applySample(s,&prior,60);
 CHECK(frameSource==FPS_DXGI&&data.fps==72&&!data.generated);
 for(int i=0;i<95;i++)fakePresent(&dx,42,pid,start+i*t/95,4,8,0);
 applySample(s,&prior,72);
 CHECK(frameSource==FPS_DXGI&&data.fps==95&&!data.generated);
 for(int i=0;i<48;i++)fakePresent(&d3d9,1,pid,start+t+i*t/48,4,7,0);
 applySample(&buckets[1],s,0);
 CHECK(frameSource==FPS_D3D9&&data.fps==48&&data.low==48);
 applySample(&prior,&prior,39);
 CHECK(frameSource==FPS_WDDM&&data.fps==39&&!data.low&&!data.generated);
 applySample(&prior,&prior,0);
 CHECK(frameSource==FPS_NONE&&!data.fps&&emptySamples==1);
 cfg=preset(2);cfg.enabled[BLOCK_CPU]=cfg.enabled[BLOCK_GPU]=cfg.enabled[BLOCK_RAM]=0;
 Surface strip={0};
 CHECK(prepareGame(&data,&strip,3440,1440)&&strip.w>15&&!data.fps);
 dropSurface(&strip);
 cfg.quality=QUALITY_OFF;
 CHECK(!prepareGame(&data,&strip,3440,1440));
 dropSurface(&strip);
 setTarget(0);enabledAt=0;ZeroMemory(buckets,sizeof buckets);cfg=config;data=before;
 puts("Frames: inaccessible WDDM process, PID isolation, DXGI 32/64, MPO, D3D9, kernel fallback, no double count, waiting HUD OK");
}
