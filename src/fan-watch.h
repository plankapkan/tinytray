// An independent, restore-only watchdog runs from this same EXE while a
// manual output is owned. No service, named IPC endpoint, user-supplied path,
// exported ownership state or extra process when cooling is automatic.
#define WATCH_MAGIC 0x54434631u
#define WATCH_TIMEOUT 4500u
enum { WATCH_NEW,WATCH_READY,WATCH_RECOVER };
typedef struct {
 DWORD magic,owner;
 volatile LONG state,quit,mask,beat;
 char gpu[96];
} FanLease;
typedef struct {HANDLE process;FanLease *lease;} FanWatch;
static FanWatch watch;
static BOOL leaseExpired(DWORD last,DWORD now){return (DWORD)(now-last)>WATCH_TIMEOUT;}
static int recoverOutputs(FanLease *p){
 unsigned bits=(unsigned)InterlockedCompareExchange(&p->mask,0,0)&FAN_OUTPUT_BITS;
 if(!bits)return 0;
#ifdef TINYTRAY_FAN_TEST
 // Tests never touch the machine's fan settings. Signal exactly which
 // channels were handed back when the parent simulated a hang.
 return (int)(0x10000u|bits);
#else
 for(int pass=0;bits&&pass<8;pass++){
  if(pass)Sleep(400);
  if((bits&FAN_BOARD_BITS)&&!boardVerified())openBoard();
  if((bits&FAN_GPU_BITS)&&!nvFans.device)openGpuFans();
  for(int i=0;i<FAN_COUNT;i++)if(bits&FAN_BIT(i)){
   if(i>=FAN_GPU&&(!p->gpu[0]||memcmp(nvFans.uuid,p->gpu,sizeof p->gpu)))continue;
   if(setFanHardware(i,-1,TRUE,NULL)){
    InterlockedAnd(&p->mask,~(LONG)FAN_BIT(i));bits&=~FAN_BIT(i);
   }
  }
  if(bits&FAN_GPU_BITS)closeGpuFans();
 }
 closeGpuFans();closeBoard();
 if(bits)MessageBoxW(NULL,L"Не удалось подтвердить возврат штатного охлаждения. Проверьте обороты, завершите нагрузку и перезапустите ПК.",
     L"TinyTray · Охлаждение",MB_OK|MB_ICONWARNING|MB_TOPMOST);
 return bits?ERROR_DEVICE_NOT_AVAILABLE:0;
#endif
}
static BOOL sameOwnerImage(HANDLE owner){
 WCHAR parent[MAX_PATH],mine[MAX_PATH];DWORD n=COUNT(parent);
 if(!QueryFullProcessImageNameW(owner,0,parent,&n))return FALSE;
 DWORD length=GetModuleFileNameW(NULL,mine,COUNT(mine));
 return length&&length<COUNT(mine)&&!lstrcmpiW(parent,mine);
}
static int fanWatchMain(PCWSTR argument){
 WCHAR *end=NULL;
 ULONG_PTR key=wcstoull(argument,&end,10);
 if(!key||!end||*end)return ERROR_INVALID_PARAMETER;
 HANDLE section=(HANDLE)key;
 DWORD flags=0;
 if(!GetHandleInformation(section,&flags)||!(flags&HANDLE_FLAG_INHERIT))return ERROR_INVALID_HANDLE;
 FanLease *p=MapViewOfFile(section,FILE_MAP_READ|FILE_MAP_WRITE,0,0,sizeof *p);
 CloseHandle(section);
 if(!p)return ERROR_INVALID_HANDLE;
 int result=ERROR_ACCESS_DENIED;
 HANDLE owner=NULL;
 if(p->magic==WATCH_MAGIC&&p->owner&&p->owner!=GetCurrentProcessId()&&!p->mask&&!p->quit)
  owner=OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,p->owner);
 if(owner&&sameOwnerImage(owner)&&
    InterlockedCompareExchange(&p->state,WATCH_READY,WATCH_NEW)==WATCH_NEW){
  while(!p->quit&&WaitForSingleObject(owner,500)==WAIT_TIMEOUT){
   DWORD last=(DWORD)InterlockedCompareExchange(&p->beat,0,0);
   if(leaseExpired(last,GetTickCount()))break;
  }
  InterlockedExchange(&p->state,WATCH_RECOVER);
  result=recoverOutputs(p);
 }
 if(owner)CloseHandle(owner);
 UnmapViewOfFile(p);return result;
}
static void finishWatch(void){
 if(watch.lease){
  InterlockedExchange(&watch.lease->quit,1);
  UnmapViewOfFile(watch.lease);
 }
 if(watch.process)CloseHandle(watch.process);
 watch=(FanWatch){0};
}
static BOOL watchReady(void){
 return watch.lease&&watch.lease->state==WATCH_READY&&!watch.lease->quit&&
        WaitForSingleObject(watch.process,0)==WAIT_TIMEOUT;
}
static BOOL startWatch(void){
 if(watch.lease)return watchReady();
 WCHAR exe[MAX_PATH],cmd[MAX_PATH+64];
 DWORD length=GetModuleFileNameW(NULL,exe,COUNT(exe));
 if(!length||length>=COUNT(exe))return FALSE;
 SECURITY_ATTRIBUTES sa={sizeof sa,NULL,TRUE};
 HANDLE map=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,sizeof(FanLease),NULL);
 if(!map)return FALSE;
 FanLease *p=MapViewOfFile(map,FILE_MAP_READ|FILE_MAP_WRITE,0,0,sizeof *p);
 if(!p){CloseHandle(map);return FALSE;}
 p->magic=WATCH_MAGIC;p->owner=GetCurrentProcessId();p->beat=GetTickCount();
 wsprintfW(cmd,L"\"%s\" /fan-watch %u",exe,(unsigned)(ULONG_PTR)map);
 // Inherit exactly one anonymous mapping and no unrelated handles.
 STARTUPINFOEXW si={0};si.StartupInfo.cb=sizeof si;PROCESS_INFORMATION pi={0};
 SIZE_T bytes=0;
 InitializeProcThreadAttributeList(NULL,1,0,&bytes);
 si.lpAttributeList=HeapAlloc(GetProcessHeap(),0,bytes);
 if(si.lpAttributeList&&InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&bytes)){
  if(UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,&map,sizeof map,NULL,NULL)&&
     CreateProcessW(exe,cmd,NULL,NULL,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW,NULL,NULL,&si.StartupInfo,&pi)){
   watch.process=pi.hProcess;CloseHandle(pi.hThread);
  }
  DeleteProcThreadAttributeList(si.lpAttributeList);
 }
 if(si.lpAttributeList)HeapFree(GetProcessHeap(),0,si.lpAttributeList);
 CloseHandle(map);watch.lease=p;
 U64 until=GetTickCount64()+2200;
 while(watch.process&&p->state==WATCH_NEW&&GetTickCount64()<until&&
       WaitForSingleObject(watch.process,10)==WAIT_TIMEOUT){}
 if(watchReady())return TRUE;
 finishWatch();return FALSE;
}
