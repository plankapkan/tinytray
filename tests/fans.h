#include "fan-curves.h"
#include "fan-control.h"
static void testFans(void){
 Config prior=cfg;Metrics saved=data;int savedAlerts=alerts;
 BOOL cpuValid=cpuSampleValid;void *device=dev;U64 stamp=sensor.updated;
 testFanProfiles();testFanMath();testBoardControl();testGpuControl();testFanWatch();
 CHECK(!board.io.device&&!nvFans.device);
 cfg=preset(0);ui.before=cfg;ui.fanArm=0;
 CHECK(!((S_BOARD_RPM|S_GPU_RPM)&wantedSensors(&cfg)));
 cfg.fans.strip=FAN_BIT(FAN_CPU);CHECK((wantedSensors(&cfg)&S_BOARD_RPM)&&!(wantedSensors(&cfg)&S_GPU_RPM));
 cfg.fans.strip|=FAN_BIT(FAN_GPU);CHECK(wantedSensors(&cfg)&S_GPU_RPM);
 cfg.fans.strip=0;data=example(FALSE);data.cpuTemp=48;data.gpuTemp=52;
 data.cpu=12;data.gpu=15;cpuSampleValid=TRUE;dev=(void*)1;
 nvFans.compatible=TRUE;nvFans.low=30;nvFans.high=100;nvFans.count=2;memcpy(nvFans.uuid,"mock",5);
 board.state=BOARD_READY;board.base=0xa20;board.id=0xd592;board.slot=1;
 lastFanSample=sensor.updated=GetTickCount64();
 showPage(PG_FANS);fanChoose(FAN_CPU);ui.width=UI_MIN_W;ui.scale=100;drawSettings();
 CHECK(ui.count<COUNT(ui.hits)&&which(A_FAN_ARM).id);
 uxSelect(A_FAN_STRIP+FAN_CPU);uxSelect(A_FAN_STRIP+FAN_GPU);
 uxSelect(A_FAN_SELECT+FAN_PUMP);
 CHECK(!which(A_FAN_ARM).id&&!which(A_FAN_USE).id&&!which(A_FAN_TEST).id);
 uxSelect(A_FAN_SELECT+FAN_SYS);uxSelect(A_FAN_TEST);
 CHECK(ui.testingFan&&!fanStub.writes);bmp(&ui.buffer,L"previews\\cooling.bmp");
 uxSelect(A_FAN_TEST);uxSelect(A_FAN_USE+FS_CPU_LOAD);uxSelect(A_FAN_MIX+FC_MEAN);
 CHECK(ui.fanSource==FS_CPU_LOAD&&cfg.fans.rule[FAN_SYS].inputs==7);
 moveFanPoint(2,0,-100);CHECK(valid(&cfg)&&cfg.fans.rule[FAN_SYS].knots[2][2].x==28);
 moveFanPoint(2,100,150);CHECK(valid(&cfg)&&cfg.fans.rule[FAN_SYS].knots[2][2].x==62);
 uxSelect(A_FAN_COPY);uxSelect(A_FAN_SELECT+FAN_GPU);uxSelect(A_FAN_PASTE);
 CHECK(cfg.fans.rule[FAN_GPU].floor==30&&valid(&cfg));
 uxSelect(A_FAN_DEFAULT);uxSelect(A_FAN_SELECT+FAN_CPU);
 uxSelect(A_FAN_USE);CHECK(cfg.fans.rule[FAN_CPU].inputs==1);
 uxSelect(A_FAN_ARM);CHECK(ui.fanArm==FAN_BIT(FAN_CPU)&&!fanRunning&&!confirmFans(0)&&!fanStub.writes);
 Config clean=cleanProfile(&cfg);changeProfile(clean);CHECK(!ui.fanArm&&!fanRunning&&!fanStub.writes);
 for(int i=0;i<8;i++){
  ui.scale=(int[]){60,75,90,100,110,125,150,200}[i];ui.width=i%2?UI_MIN_W:1480;
  fanChoose(i);drawSettings();
  if(!i)bmp(&ui.buffer,L"previews\\cooling-small.bmp");
  for(int j=0;j<ui.count;j++)uxControl(ui.hits[j].id);
 }
 Surface a={0},b={0};
 cfg=preset(0);CHECK(render(&data,&a,7000,48));cfg.fans.strip=FAN_BOARD_BITS|FAN_GPU_BITS;
 CHECK(render(&data,&b,7000,48)&&b.w>a.w&&b.h==a.h);
 dropSurface(&a);dropSurface(&b);
 puts("Cooling UI: controls, read-only pump, draft, copy, bounds, decline, inert profile, RPM rendering and 8 DPI scales OK");
 cfg=preset(0);lastFanSample=sensor.updated=GetTickCount64();
 testManualControl();
 ZeroMemory(&nvFans,sizeof nvFans);ZeroMemory(&board,sizeof board);
 lastFanSample=0;cpuSampleValid=cpuValid;dev=device;sensor.updated=stamp;
 alerts=savedAlerts;cfg=prior;data=saved;ui.before=cfg;
 ui.hasFanCopy=FALSE;ui.testingFan=FALSE;ui.width=0;ui.scale=110;ui.notice[0]=0;
}
