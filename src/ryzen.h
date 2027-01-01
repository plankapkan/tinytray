// Optional Ryzen package thermometer. Calls only the existing, installed PawnIO
// runtime and its signed AMDFamily17 module. No service is created or installed.
#include <cpuid.h>
enum { RYZEN_NONE, RYZEN_NO_DRIVER, RYZEN_NEEDS_ADMIN, RYZEN_BUSY, RYZEN_READY, RYZEN_UNAVAILABLE };
static struct {
 PawnModule io;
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
 pawnStop(&sensor.io);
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
 sensor.status=pawnStart(&sensor.io,201,L"Global\\Access_PCI");
 if(SUCCEEDED(sensor.status))sensor.state=RYZEN_BUSY;
 else if(sensor.status==HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND))sensor.state=RYZEN_NO_DRIVER;
 else sensor.state=(sensor.status==E_ACCESSDENIED&&!elevated())?RYZEN_NEEDS_ADMIN:RYZEN_UNAVAILABLE;
}
static int decodeRyzen(DWORD value){
 // THM_TCON_CUR_TMP in eighths of a degree. Newer CPUs can also use TJ_SEL.
 int temp8=(int)(value>>21);
 if((value&0x80000) || (value&0x30000)==0x30000)temp8-=49*8;
 return temp8>=8 && temp8<=125*8 ? (temp8+4)/8 : -1;
}
static int ryzenTemperature(void){
 if(pawnLock(&sensor.io,8)){
  const ULONG64 packageSensor=0x59800;
  ULONG64 result=0;SIZE_T count=0;
  sensor.status=sensor.io.execute(sensor.io.device,"ioctl_read_smn",&packageSensor,1,&result,1,&count);
  ReleaseMutex(sensor.io.mutex);
  int t=SUCCEEDED(sensor.status)&&count==1?decodeRyzen((DWORD)result):-1;
  if(t>0){sensor.state=RYZEN_READY;sensor.updated=GetTickCount64();sensor.last=t;return t;}
 }
 if(sensor.updated && GetTickCount64()-sensor.updated<4000)return sensor.last;
 sensor.state=RYZEN_UNAVAILABLE;return -1;
}
