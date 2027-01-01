// The only real actuator writes in TinyTray. No registry field, command line
// or profile can supply a port, a controller register or a raw PWM value.
enum { EC_CPU_MODE=0xa00, EC_REQUEST=0xa01, EC_SYS_MODE=0x80f, EC_STATUS=0xcf8,
       EC_BUSY=8, EC_BAD=16, EC_CHECKED=32, EC_LOCKED=64 };
typedef struct {int mode,bit,target;} FanPort;
static BOOL fanPort(int ch,FanPort *p){
 if(ch==FAN_CPU){*p=(FanPort){EC_CPU_MODE,1,0xa28};return TRUE;}
 if(ch<FAN_SYS||ch>=FAN_GPU)return FALSE; // Never map the pump.
 *p=(FanPort){EC_SYS_MODE,1<<(9-ch),0x267-ch};return TRUE;
}
#ifndef TINYTRAY_FAN_TEST
static BOOL putFanRegister(int reg,int value){
 if((reg!=EC_CPU_MODE&&reg!=EC_SYS_MODE&&reg!=EC_REQUEST&&reg!=0xa28&&
    (reg<0x260||reg>0x265))||(unsigned)value>255||!boardSelect(reg))return FALSE;
 BOOL ok=portSelect(board.base+6,value);
 return portSelect(board.base+4,255)&&ok;
}
#define fanRegister boardRead
#define fanWait(ms) Sleep(ms)
#else
static BOOL putFanRegister(int reg,int value);
static int fanRegister(int reg);
#define fanWait(ms) ((void)0)
#endif
// An EC transaction is acquired only from the idle, locked state. Never
// complete a transaction held by another controller. Waits are bounded.
static BOOL fanBegin(BOOL returning){
 int state=fanRegister(EC_STATUS),req=fanRegister(EC_REQUEST);
 if(state<0||(state&(EC_BUSY|EC_LOCKED))!=EC_LOCKED||(!returning&&(state&EC_BAD))||req<0||(req&0x80))return FALSE;
 if(!putFanRegister(EC_REQUEST,(req&0x3f)|0x80))return FALSE;
 U64 until=GetTickCount64()+220;
 for(int k=0;k<50&&GetTickCount64()<until;k++){
  fanWait(k?4:8);
  state=fanRegister(EC_STATUS);
  if(state>=0&&(state&(EC_BUSY|EC_LOCKED))==EC_BUSY)return TRUE;
 }
 return FALSE;
}
static BOOL fanFinish(void){
 int state=fanRegister(EC_STATUS),req=fanRegister(EC_REQUEST);
 if(state<0||(state&(EC_BUSY|EC_LOCKED))!=EC_BUSY||req<0)return FALSE;
 if(!putFanRegister(EC_REQUEST,(req&0x3f)|0x40))return FALSE;
 U64 until=GetTickCount64()+220;
 for(int k=0;k<50&&GetTickCount64()<until;k++){
  fanWait(k?4:8);
  state=fanRegister(EC_STATUS);
  if(state>=0&&(state&(EC_LOCKED|EC_BUSY|EC_CHECKED))==(EC_LOCKED|EC_CHECKED))return !(state&EC_BAD);
 }
 return FALSE;
}
// The automatic state is obtained by clearing one bit. Other channels and
// the firmware curve table stay intact. A failed transfer is never success.
static BOOL setBoardFan(int ch,int percent,BOOL alreadyOwned){
 FanPort p;
 if(!fanPort(ch,&p)||percent < -1||percent>100||(percent>=0&&percent<fanFloor(ch)))return FALSE;
 int before=fanRegister(p.mode);
 if(before<0)return FALSE;
 if(percent<0&&!(before&p.bit))return TRUE;
 if(percent>=0&&!!(before&p.bit)!=!!alreadyOwned)return FALSE;
 if(!fanBegin(percent<0))return FALSE;
 int mode=fanRegister(p.mode);
 BOOL ok=mode==before;
 // Stage the nonzero duty first. If this fails never set the manual bit.
 int target=percent<0?0:MulDiv(percent,255,100);
 if(ok&&percent>=0)ok=putFanRegister(p.target,target)&&fanRegister(p.target)==target;
 int expected=percent<0?(before&~p.bit):(before|p.bit);
 if(ok&&mode!=expected)ok=putFanRegister(p.mode,expected);
 BOOL committed=fanFinish();
 return ok&&committed&&fanRegister(p.mode)==expected&&(percent<0||fanRegister(p.target)==target);
}
static BOOL boardVerified(void){
 return board.state==BOARD_READY&&board.id==0xd592&&board.slot==1&&board.base==0xa20;
}
// Read back the requested percentage, not the instantaneous tachometer.
// A fan can take seconds to reach its new physical speed.
static BOOL setGpuFan(int i,int percent,BOOL owned,volatile LONG *lease){
 if((unsigned)i>=nvFans.count||i>=FAN_COUNT-FAN_GPU||percent < -1||percent>100)return FALSE;
 int mode=gpuFanPolicy(i);
 if(percent<0){
  if(mode==0)return TRUE;
  return nvFans.automatic&&!nvFans.automatic(nvFans.device,i)&&gpuFanPolicy(i)==0;
 }
 if(!lease||!nvFans.compatible||mode!=!!owned||percent<fanFloor(i+FAN_GPU)||(unsigned)percent<nvFans.low)return FALSE;
 int old=gpuFanTarget(i);
 if(old<0||(!owned&&old>percent))return FALSE;
 InterlockedOr(lease,FAN_BIT(i+FAN_GPU));
 if(nvFans.set(nvFans.device,i,percent))return FALSE;
 for(int k=0;k<4;k++){
  if(k)fanWait(10);
  if(gpuFanPolicy(i)==1&&gpuFanTarget(i)==percent)return TRUE;
 }
 return FALSE;
}
#ifdef TINYTRAY_FAN_TEST
// Test executables cannot open an actuator. The low-level board protocol
// above is exercised separately against a simulated bank of registers.
static int fanPolicy(int ch);
static BOOL fanStillOwned(int ch,int percent);
static BOOL setFanHardware(int ch,int percent,BOOL owned,volatile LONG *lease);
#else
static int fanPolicy(int ch){
 if(ch>=FAN_GPU&&ch<FAN_COUNT)return gpuFanPolicy(ch-FAN_GPU);
 FanPort p;
 if(!boardVerified()||!fanPort(ch,&p)||!pawnLock(&board.io,12))return -1;
 int mode=boardRead(p.mode);ReleaseMutex(board.io.mutex);
 return mode<0?-1:!!(mode&p.bit);
}
// Do not keep trusting an old command if the controller or another
// program has replaced the requested target behind our back.
static BOOL fanStillOwned(int ch,int percent){
 if(ch>=FAN_GPU)return fanPolicy(ch)==1&&gpuFanTarget(ch-FAN_GPU)==percent;
 FanPort p;
 if(!boardVerified()||!fanPort(ch,&p)||!pawnLock(&board.io,12))return FALSE;
 int mode=boardRead(p.mode),target=boardRead(p.target);
 ReleaseMutex(board.io.mutex);
 return mode>=0&&(mode&p.bit)&&target==MulDiv(percent,255,100);
}
static BOOL setFanHardware(int ch,int percent,BOOL owned,volatile LONG *lease){
 if((unsigned)ch>=FAN_COUNT||ch==FAN_PUMP||percent < -1||percent>100||
    (percent>=0&&percent<fanFloor(ch)))return FALSE;
 if(ch<FAN_GPU){
  if(!boardVerified()||!pawnLock(&board.io,percent<0?120:25))return FALSE;
  FanPort p;
  BOOL ok=fanPort(ch,&p);
  if(ok&&percent>=0){
   int mode=fanRegister(p.mode);
   ok=lease&&mode>=0&&!!(mode&p.bit)==!!owned;
   if(ok)InterlockedOr(lease,FAN_BIT(ch));
  }
  if(ok)ok=setBoardFan(ch,percent,owned);
  ReleaseMutex(board.io.mutex);return ok;
 }
 return setGpuFan(ch-FAN_GPU,percent,owned,lease);
}
#endif
