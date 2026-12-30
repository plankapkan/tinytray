// Optional Ryzen package thermometer. Calls only the existing, installed PawnIO
// runtime and its signed AMDFamily17 module. No service is created or installed.
#include <cpuid.h>
enum { RYZEN_NONE, RYZEN_NO_DRIVER, RYZEN_NEEDS_ADMIN, RYZEN_BUSY, RYZEN_READY, RYZEN_UNAVAILABLE };
static struct {
 HMODULE lib;
 HANDLE device,mutex;
 HRESULT (WINAPI *execute)(HANDLE,PCSTR,const ULONG64*,SIZE_T,PULONG64,SIZE_T,PSIZE_T);
 HRESULT (WINAPI *close)(HANDLE);
 HRESULT status;
 int state,last;
 ULONGLONG updated;
} sensor;
static BOOL elevated(void){
 HANDLE token=NULL;TOKEN_ELEVATION elevation={0};DWORD n=0;
 if(OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token)){
  GetTokenInformation(token,TokenElevation,&elevation,sizeof elevation,&n);CloseHandle(token);
 }
 return elevation.TokenIsElevated!=0;
}
static void releaseRyzen(void){
 if(sensor.device && sensor.close)sensor.close(sensor.device);
 if(sensor.mutex)CloseHandle(sensor.mutex);
 if(sensor.lib)FreeLibrary(sensor.lib);
 ZeroMemory(&sensor,sizeof sensor);
}
static void initRyzen(void){
 releaseRyzen();
 unsigned a,b,c,d;
 if(!__get_cpuid(0,&a,&b,&c,&d)||b!=0x68747541||d!=0x69746E65||c!=0x444D4163)return;
 if(!__get_cpuid(1,&a,&b,&c,&d))return;
 unsigned family=(a>>8)&15;
 if(family==15)family+=(a>>20)&255;
 if(family<0x17||family>0x1a)return;
 sensor.state=RYZEN_NO_DRIVER;
 // Only use the machine-wide installation directory, never executable search paths.
 WCHAR path[MAX_PATH]={0};
 if(FAILED(SHGetFolderPathW(NULL,CSIDL_PROGRAM_FILES,NULL,SHGFP_TYPE_CURRENT,path))||
    lstrlenW(path)>MAX_PATH-30)return;
 lstrcatW(path,L"\\PawnIO\\PawnIOLib.dll");
 if(GetFileAttributesW(path)==INVALID_FILE_ATTRIBUTES)return;
 sensor.lib=LoadLibraryExW(path,NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!sensor.lib)return;
 HRESULT (WINAPI *openSensor)(PHANDLE)=(void*)GetProcAddress(sensor.lib,"pawnio_open");
 HRESULT (WINAPI *loadModule)(HANDLE,const UCHAR*,SIZE_T)=(void*)GetProcAddress(sensor.lib,"pawnio_load");
 sensor.execute=(void*)GetProcAddress(sensor.lib,"pawnio_execute");
 sensor.close=(void*)GetProcAddress(sensor.lib,"pawnio_close");
 if(!sensor.execute||!sensor.close||!openSensor||!loadModule)return;
 sensor.state=RYZEN_UNAVAILABLE;
 HRSRC res=FindResourceW(NULL,MAKEINTRESOURCEW(201),RT_RCDATA);
 if(!res)return;
 const BYTE *blob=LockResource(LoadResource(NULL,res));DWORD size=SizeofResource(NULL,res);
 if(!blob || !size)return;
 sensor.status=openSensor(&sensor.device);
 if(SUCCEEDED(sensor.status))sensor.status=loadModule(sensor.device,blob,size);
 if(FAILED(sensor.status)){
  HRESULT err=sensor.status;releaseRyzen();sensor.status=err;
  sensor.state=(err==E_ACCESSDENIED&&!elevated())?RYZEN_NEEDS_ADMIN:RYZEN_UNAVAILABLE;
  return;
 }
 sensor.mutex=CreateMutexExW(NULL,L"Global\\Access_PCI",0,SYNCHRONIZE|MUTEX_MODIFY_STATE);
 if(!sensor.mutex){sensor.status=HRESULT_FROM_WIN32(GetLastError());return;}
 sensor.state=RYZEN_BUSY;
}
static int decodeRyzen(DWORD value){
 // THM_TCON_CUR_TMP in eighths of a degree. Newer CPUs can also use TJ_SEL.
 int temp8=(int)(value>>21);
 if((value&0x80000) || (value&0x30000)==0x30000)temp8-=49*8;
 return temp8>=8 && temp8<=125*8 ? (temp8+4)/8 : -1;
}
static int ryzenTemperature(void){
 if(!sensor.device||!sensor.mutex)return -1;
 DWORD status=WaitForSingleObject(sensor.mutex,8);
 if(status==WAIT_OBJECT_0||status==WAIT_ABANDONED){
  const ULONG64 packageSensor=0x59800;
  ULONG64 result=0;SIZE_T count=0;
  sensor.status=sensor.execute(sensor.device,"ioctl_read_smn",&packageSensor,1,&result,1,&count);
  ReleaseMutex(sensor.mutex);
  int t=SUCCEEDED(sensor.status)&&count==1?decodeRyzen((DWORD)result):-1;
  if(t>0){sensor.state=RYZEN_READY;sensor.updated=GetTickCount64();sensor.last=t;return t;}
 }
 if(sensor.updated && GetTickCount64()-sensor.updated<4000)return sensor.last;
 sensor.state=RYZEN_UNAVAILABLE;return -1;
}
