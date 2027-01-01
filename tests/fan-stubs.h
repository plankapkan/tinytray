// Neither test binary links the real write path or opens a board/GPU fan device.
#ifndef TINYTRAY_FAN_TEST
#error Testing requires simulated outputs
#endif
static struct {
 int mode[FAN_COUNT],duty[FAN_COUNT];
 int reg[4096],changed[4096],ignore,failed;
 int starts,restores,writes,pump;
 BOOL busy,bad;
 unsigned blocked,unrestorable;
} fanStub;
static int fanRegister(int reg){
 if((unsigned)reg>=COUNT(fanStub.reg)||reg==fanStub.ignore)return -1;
 return fanStub.reg[reg];
}
static BOOL putFanRegister(int reg,int value){
 if((unsigned)reg>=COUNT(fanStub.reg)||reg==fanStub.failed||(unsigned)value>255)return FALSE;
 fanStub.changed[reg]++;fanStub.reg[reg]=value;
 if(reg==EC_REQUEST&&!fanStub.busy){
  if(value&0x80)fanStub.reg[EC_STATUS]=EC_BUSY;
  if(value&0x40)fanStub.reg[EC_STATUS]=EC_LOCKED|EC_CHECKED|(fanStub.bad?EC_BAD:0);
 }
 return TRUE;
}
static int fanPolicy(int ch){
 return (unsigned)ch<FAN_COUNT?fanStub.mode[ch]:-1;
}
static BOOL fanStillOwned(int ch,int percent){
 return fanPolicy(ch)==1&&fanStub.duty[ch]==percent;
}
static BOOL setFanHardware(int ch,int percent,BOOL owned,volatile LONG *lease){
 if(ch==FAN_PUMP)fanStub.pump++;
 if((unsigned)ch>=FAN_COUNT||ch==FAN_PUMP)return FALSE;
 if(percent<0){
  fanStub.restores++;
  if(fanStub.unrestorable&FAN_BIT(ch))return FALSE;
  fanStub.mode[ch]=0;return TRUE;
 }
 if(fanStub.mode[ch]!=!!owned||(fanStub.blocked&FAN_BIT(ch)))return FALSE;
 if(!lease)return FALSE;
 InterlockedOr(lease,FAN_BIT(ch));
 if(!owned)fanStub.starts++;
 fanStub.writes++;fanStub.mode[ch]=1;fanStub.duty[ch]=percent;return TRUE;
}
