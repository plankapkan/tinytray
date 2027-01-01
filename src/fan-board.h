// MS-7E53, Nuvoton NCT6687D-R. No BIOS changes, monitoring enable or
// I/O lock changes. The signed PawnIO module limits access to detected BARs.
enum { BOARD_CLOSED, BOARD_OTHER, BOARD_DRIVER, BOARD_ADMIN, BOARD_BUSY, BOARD_CHIP, BOARD_READY };
static struct {
 PawnModule io;
 int state,base,id,slot;
 HRESULT result;
} board;
static BOOL coolingBoard(void){
 const WCHAR path[]=L"HARDWARE\\DESCRIPTION\\System\\BIOS";
 WCHAR maker[96],model[96];DWORD n=sizeof maker,m=sizeof model;
 return !RegGetValueW(HKEY_LOCAL_MACHINE,path,L"BaseBoardManufacturer",RRF_RT_REG_SZ,NULL,maker,&n)&&
        !RegGetValueW(HKEY_LOCAL_MACHINE,path,L"BaseBoardProduct",RRF_RT_REG_SZ,NULL,model,&m)&&
        !lstrcmpiW(maker,L"Micro-Star International Co., Ltd.")&&
        !lstrcmpiW(model,L"MAG B850 TOMAHAWK WIFI (MS-7E53)");
}
static void closeBoard(void){
 pawnStop(&board.io);ZeroMemory(&board,sizeof board);
}
static BOOL boardCall(PCSTR name,int n,int a,int b,int *result){
 ULONG64 input[2]={(ULONG64)a,(ULONG64)b},output=0;SIZE_T count=0;
 if(!board.io.device)return FALSE;
 board.result=board.io.execute(board.io.device,name,n?input:NULL,n,result?&output:NULL,result?1:0,&count);
 if(FAILED(board.result)||(result&&count!=1))return FALSE;
 if(result)*result=(int)output;
 return TRUE;
}
static BOOL portSelect(int port,int value){
 return boardCall("ioctl_pio_outb",2,port,value,NULL);
}
static int portSample(int port){
 int n;
 return boardCall("ioctl_pio_inb",1,port,0,&n)&&(unsigned)n<=255?n:-1;
}
static int chipRead(int index,BOOL word){
 int n;
 return boardCall(word?"ioctl_superio_inw":"ioctl_superio_inb",1,index,0,&n)?n:-1;
}
static BOOL chipDevice(int device){
 return boardCall("ioctl_superio_outb",2,7,device,NULL);
}
// Caller holds the common ISA mutex. Restore the original device selection
// on every exit. Only enumerate bases after verifying the exact controller.
static BOOL detectBoard(int slot){
 int config=slot?0x4e:0x2e;
 if(!boardCall("ioctl_select_slot",1,slot,0,NULL))return FALSE;
 if(!portSelect(config,0x87))return FALSE;
 int base=0;
 if(portSelect(config,0x87)){
  int id=chipRead(0x20,TRUE);
  if(id==0xd592&&chipRead(0x20,TRUE)==id){
   board.id=id;board.slot=slot;
   int old=chipRead(7,FALSE);
   if(old>=0){
    if(boardCall("ioctl_find_bars",0,0,0,NULL)&&chipDevice(0x0b)&&chipRead(7,FALSE)==0x0b){
     int addr=chipRead(0x60,TRUE);
     if(addr>=0x100&&addr<0x1000&&!(addr&7)&&addr==chipRead(0x60,TRUE))base=addr;
    }
    if(!chipDevice(old))base=0;
   }
  }
 }
 if(!portSelect(config,0xaa))base=0;
 board.base=base;
 return base!=0;
}
static void openBoard(void){
 closeBoard();
#ifdef TINYTRAY_FAN_TEST
 board.state=BOARD_OTHER;return;
#endif
 if(!coolingBoard()){board.state=BOARD_OTHER;return;}
 board.result=pawnStart(&board.io,202,L"Global\\Access_ISABUS.HTP.Method");
 if(FAILED(board.result)){
  board.state=board.result==E_ACCESSDENIED?BOARD_ADMIN:BOARD_DRIVER;
  return;
 }
 if(!pawnLock(&board.io,40)){board.state=BOARD_BUSY;return;}
 BOOL found=detectBoard(1)&&board.base==0x0a20;
 ReleaseMutex(board.io.mutex);
 board.state=found?BOARD_READY:BOARD_CHIP;
}
// Acquire one released page at a time. Never force-release another
// program's page. A busy bus means a missing sample, never zero RPM.
static BOOL boardSelect(int reg){
 if(board.state!=BOARD_READY||!board.base||portSample(board.base+4)!=255)return FALSE;
 if(!portSelect(board.base+4,reg>>8))return FALSE;
 if(portSelect(board.base+5,reg&255))return TRUE;
 portSelect(board.base+4,255);return FALSE;
}
static int boardRead(int reg){
 if(!boardSelect(reg))return -1;
 int value=portSample(board.base+6);
 return portSelect(board.base+4,255)?value:-1;
}
// Header order is CPU, pump, SYS1..6. The SYS counters run backwards.
static int boardRpm(int ch){
 int addr=ch<2?0x140+ch*2:0x15e - (ch-2)*2;
 for(int k=0;k<2;k++){
  int hi=boardRead(addr),lo=boardRead(addr+1);
  if(hi<0||lo<0)return -1;
  if(hi!=boardRead(addr))continue;
  int rpm=(hi<<8)|lo;
  return rpm<=20000?rpm:-1;
 }
 return -1;
}
static int boardOutput(int ch){
 int value=boardRead(ch<2?0x160+ch:0xe05-(ch-2));
 return value<0?-1:(value*100+127)/255;
}
