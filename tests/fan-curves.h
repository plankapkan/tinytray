static void testFanProfiles(void){
 Config current=preset(0),temp=current,got;
 temp.version=0x5454000du;temp.side=1;temp.period=4;temp.alerts.hideDelay=60;
 memset(&temp.fans,0xa5,sizeof temp.fans);
 CHECK(readProfileBytes(&got,(BYTE*)&temp,V13_SIZE,TRUE));
 CHECK(got.version==CONFIG_VERSION&&!memcmp(&current.fans,&got.fans,sizeof got.fans));
 CHECK(!memcmp((BYTE*)&temp+4,(BYTE*)&got+4,V13_SIZE-4)&&!got.fans.strip);
 CHECK(!readProfileBytes(&got,(BYTE*)&temp,sizeof temp,FALSE));
 TestValue prev=testHistory;
 testHistory=(TestValue){.n=sizeof(int)+HISTORY_COUNT*(sizeof(FILETIME)+V13_SIZE)};
 int count=HISTORY_COUNT;memcpy(testHistory.bytes,&count,sizeof count);
 for(int i=0;i<count;i++){
  temp.period=i;BYTE *row=testHistory.bytes+sizeof(int)+i*(sizeof(FILETIME)+V13_SIZE);
  memcpy(row+sizeof(FILETIME),&temp,V13_SIZE);
 }
 ui.historyLoaded=FALSE;
 CHECK(readHistory()&&ui.history.count==count);
 for(int i=0;i<count;i++){
  Config *p=&ui.history.items[i].config;
  CHECK(p->period==i&&valid(p)&&!memcmp(&current.fans,&p->fans,sizeof p->fans));
 }
 testHistory=prev;ui.historyLoaded=FALSE;
 current.fans.strip=FAN_BIT(FAN_PUMP)|FAN_BIT(FAN_GPU);
 current.fans.rule[FAN_SYS].inputs=FAN_INPUTS;
 current.fans.rule[FAN_SYS].combine=FC_MEAN;
 CHECK(readProfileBytes(&got,(BYTE*)&current,sizeof current,FALSE)&&!memcmp(&got,&current,sizeof current));
 for(int i=0;i<11;i++){
  temp=current;FanRule *r=&temp.fans.rule[0];
  switch(i){
   case 0:r->floor=10;break;case 1:r->inputs=0;break;case 2:r->inputs|=16;break;
   case 3:r->knots[0][2].x=68;break;case 4:r->knots[2][6].x=99;break;
   case 5:r->knots[0][1].y=5;break;case 6:r->knots[3][6].y=101;break;
   case 7:r->combine=-1;break;case 8:r->smooth=16;break;case 9:r->fall=61;break;
   case 10:temp.fans.strip=FAN_BIT(FAN_COUNT);break;
  }
  CHECK(!readProfileBytes(&got,(BYTE*)&temp,sizeof temp,FALSE));
 }
 puts("Cooling profile: v13 migration, all five history slots, v14 round-trip and 11 malformed inputs rejected OK");
}
static void testFanMath(void){
 FanInputs in={{50,40,0,45}};
 for(int ch=0;ch<FAN_COUNT;ch++){
  FanRule r=fanDefaults(ch);CHECK(validFanRule(&r,ch));
  int floor=fanFloor(ch);
  if(ch==FAN_PUMP){CHECK(!fanAim(&r,ch,&in,TRUE,floor).valid);continue;}
  for(int s=0;s<FS_COUNT;s++)for(int x=0,last=0;x<=125;x++){
   int pct=fanCurve(r.knots[s],x);CHECK(pct>=last&&pct>=floor&&pct<=100);last=pct;
  }
  for(int v=1;v<=125;v++){
   in.v[0]=in.v[1]=v;FanAim a=fanAim(&r,ch,&in,TRUE,floor);
   CHECK(a.valid&&a.target>=floor&&a.target<=100&&!!a.urgent==(v>=78));
   if(v<=67)CHECK(a.target==floor);
   if(v==70)CHECK(a.target==35);
   if(v==75)CHECK(a.target==70);
   if(v==78)CHECK(a.target==90);
   if(v>=81)CHECK(a.target==100);
  }
  for(int bits=1;bits<=FAN_INPUTS;bits++)for(int how=0;how<=FC_MEAN;how++){
   r.inputs=bits;r.combine=how;
   in=(FanInputs){{53,62,70,89}};
   FanAim a=fanAim(&r,ch,&in,TRUE,floor);
   CHECK(a.valid&&a.target>=floor);
   int top=0,low=100,count=0,sum=0;
   for(int s=0;s<FS_COUNT;s++){
    if(bits&FAN_BIT(s)){sum+=a.demand[s];count++;top=max(top,a.demand[s]);low=min(low,a.demand[s]);}
    FanInputs missing=in;missing.v[s]=-1;
    CHECK(!!fanAim(&r,ch,&missing,TRUE,floor).valid==!(fanRequired(ch,&r,TRUE)&FAN_BIT(s)));
   }
   CHECK(a.raw==(how==FC_MIN?low:how==FC_MAX?top:(sum+count/2)/count));
   in.v[ch>=FAN_GPU?1:0]=89;
   CHECK(fanAim(&r,ch,&in,TRUE,floor).target==100);
  }
 }
 FanRule r=fanDefaults(FAN_CPU);in=(FanInputs){{75,40,35,0}};
 r.inputs=FAN_BIT(FS_GPU_LOAD);
 FanAim a=fanAim(&r,FAN_CPU,&in,TRUE,25);CHECK(a.valid&&a.target>=60&&!a.urgent);
 in.v[0]=78;a=fanAim(&r,FAN_CPU,&in,TRUE,25);CHECK(a.valid&&a.target>=85&&a.urgent);
 in.v[0]=126;CHECK(!fanAim(&r,FAN_CPU,&in,TRUE,25).valid);
 in=(FanInputs){{45,-1,35,0}};r.inputs=1;
 CHECK(fanAim(&r,FAN_SYS,&in,FALSE,25).valid&&!fanAim(&r,FAN_SYS,&in,TRUE,25).valid);
 FanTransition t={.applied=50};
 r.rise=2;r.fall=6;r.smooth=3;
 a=(FanAim){.valid=TRUE,.target=80,.guard=25};
 CHECK(fanStep(&t,&r,a,0)==50&&fanStep(&t,&r,a,1999)==50&&fanStep(&t,&r,a,3000)==60);
 a.target=30;CHECK(fanStep(&t,&r,a,3200)==60&&fanStep(&t,&r,a,9000)==60);
 a.target=90;a.urgent=TRUE;CHECK(fanStep(&t,&r,a,9100)==90);
 a.urgent=FALSE;a.target=30;
 CHECK(fanStep(&t,&r,a,10000)==90&&fanStep(&t,&r,a,17000)==70&&fanStep(&t,&r,a,19000)==30);
 a.guard=85;a.target=85;CHECK(fanStep(&t,&r,a,19010)==85);
 CHECK(fanStep(&t,&r,(FanAim){0},19011)==-1);
 CHECK(!leaseExpired(0xfffffffeu,1000)&&leaseExpired(0xfffffffeu,5000));
 puts("Quiet curves: 9 channels x 125 temperatures, 405 sensor mixes, loss, 70/75/78/81 C, ramp, reversal, guard and wraparound OK");
}
