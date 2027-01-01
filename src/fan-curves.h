// Portable settings are inert. Ownership, previous controller state and
// deadlines live only in RAM and are never imported, exported or restored.
enum { FAN_CPU, FAN_PUMP, FAN_SYS, FAN_GPU=8, FAN_COUNT=10 };
enum { FS_CPU_TEMP, FS_GPU_TEMP, FS_CPU_LOAD, FS_GPU_LOAD, FS_COUNT };
enum { FC_MAX, FC_MIN, FC_MEAN };
#define FAN_POINTS 7
#define FAN_BIT(i) (1u<<(i))
#define FAN_GPU_BITS (FAN_BIT(FAN_COUNT)-FAN_BIT(FAN_GPU))
#define FAN_BOARD_BITS (FAN_BIT(FAN_GPU)-1)
#define FAN_OUTPUT_BITS ((FAN_GPU_BITS|FAN_BOARD_BITS)&~FAN_BIT(FAN_PUMP))
#define FAN_INPUTS (FAN_BIT(FS_COUNT)-1)
typedef struct {BYTE x,y;} FanPoint;
typedef struct {
 int inputs,combine,floor,rise,fall,smooth;
 FanPoint knots[FS_COUNT][FAN_POINTS];
} FanRule;
typedef struct {
 unsigned strip;
 FanRule rule[FAN_COUNT];
} FanOptions;
typedef struct {int v[FS_COUNT];} FanInputs;
typedef struct {
 int demand[FS_COUNT],raw,target,guard;
 BOOL urgent,valid;
} FanAim;
typedef struct {
 int applied,from,direction;
 ULONGLONG since;
} FanTransition;
static int fanLow(int row){return row<2?20:0;}
static int fanFloor(int ch){return ch>=FAN_GPU?30:20;}
static int fanClamp(int value,int lo,int hi){return min(hi,max(lo,value));}
static FanRule fanDefaults(int ch){
 int quiet=fanFloor(ch);
 FanRule r={
  .inputs=ch==FAN_CPU?1:ch>=FAN_GPU?2:3,.floor=quiet,.fall=6,.smooth=3,
  .knots={
   {{20,quiet},{67,quiet},{70,35},{75,70},{78,90},{81,100},{100,100}},
   {{20,quiet},{67,quiet},{70,35},{75,70},{78,90},{81,100},{100,100}},
   {{0,quiet},{25,quiet},{45,35},{65,45},{80,60},{90,75},{100,90}},
   {{0,quiet},{25,quiet},{45,35},{65,45},{80,60},{90,75},{100,90}}
  }
 };
 return r;
}
static void defaultFans(FanOptions *f){
 f->strip=0;
 for(int ch=0;ch<FAN_COUNT;ch++)f->rule[ch]=fanDefaults(ch);
}
static BOOL validFanRule(const FanRule *r,int ch){
 if(!(r->inputs&FAN_INPUTS)||(r->inputs&~FAN_INPUTS)||(unsigned)r->combine>FC_MEAN||
    r->floor<fanFloor(ch)||r->floor>100||(unsigned)r->rise>10||
    (unsigned)r->fall>60||(unsigned)r->smooth>15)return FALSE;
 for(int s=0;s<FS_COUNT;s++){
  const FanPoint *p=r->knots[s];
  if(p->x!=fanLow(s)||p[FAN_POINTS-1].x!=100)return FALSE;
  for(int j=0;j<FAN_POINTS;j++)
   if(p[j].y>100||(j&&(p[j].x<p[j-1].x+3||p[j].y<p[j-1].y)))return FALSE;
 }
 return TRUE;
}
static BOOL validFans(const FanOptions *f){
 if(f->strip&~(FAN_BOARD_BITS|FAN_GPU_BITS))return FALSE;
 for(int i=0;i<FAN_COUNT;i++)if(!validFanRule(&f->rule[i],i))return FALSE;
 return TRUE;
}
static int fanCurve(const FanPoint *p,int value){
 if(value<=p->x)return p->y;
 for(int j=1;j<FAN_POINTS;j++)if(value<=p[j].x){
  int w=p[j].x-p[j-1].x;
  return p[j-1].y+MulDiv(value-p[j-1].x,p[j].y-p[j-1].y,w);
 }
 return p[FAN_POINTS-1].y;
}
// Protection is evaluated independently of the selected mix, including
// load-only curves. A CPU header always requires a fresh CPU thermometer,
// a GPU fan the card thermometer. Case fans use both when NVIDIA is present.
static unsigned fanRequired(int ch,const FanRule *r,BOOL gpuPresent){
 unsigned protect=ch>=FAN_GPU?2u:ch==FAN_CPU||!gpuPresent?1u:3u;
 return (unsigned)r->inputs|protect;
}
static FanAim fanAim(const FanRule *r,int ch,const FanInputs *in,BOOL gpuPresent,int minimum){
 FanAim a={0};
 if((unsigned)ch>=FAN_COUNT||ch==FAN_PUMP||!validFanRule(r,ch))return a;
 unsigned required=fanRequired(ch,r,gpuPresent);
 int count=0,total=0;
 a.guard=max(minimum,r->floor);
 if(a.guard>100)return a;
 for(int i=0;i<FS_COUNT;i++){
  int x=in->v[i];
  a.demand[i]=-1;
  if((i<2?(x<1||x>125):(x<0||x>(i==FS_CPU_LOAD?1000:100)))){
   if(required&FAN_BIT(i))return a;
   continue;
  }
  if(i<2&&(required&FAN_BIT(i))){
   // The editable default is quiet below 70 C. A second, independent
   // thermal minimum stays in force after editing or choosing MIN/load.
   if(x>=81){a.guard=100;a.urgent=TRUE;}
   else if(x>=78){a.guard=max(a.guard,85);a.urgent=TRUE;}
   else if(x>=70)a.guard=max(a.guard,35+(x-70)*5);
  }
  int n=a.demand[i]=fanCurve(r->knots[i],x);
  if(!(r->inputs&FAN_BIT(i)))continue;
  if(!count||(r->combine==FC_MIN?n<a.raw:n>a.raw))a.raw=n;
  count++;total+=n;
 }
 if(!count)return a;
 if(r->combine==FC_MEAN)a.raw=(total+count/2)/count;
 a.valid=TRUE;a.target=max(a.guard,a.raw);return a;
}
// A change of direction cancels the pending delay. Interpolate from the
// last output, not from 0. A thermal floor and full-speed request never wait.
static int fanStep(FanTransition *t,const FanRule *r,FanAim a,ULONGLONG now){
 if(!a.valid)return -1;
 if((a.urgent&&t->applied<a.target)||t->applied<a.guard||t->applied<0){
  t->applied=a.urgent||t->applied<0?a.target:a.guard;
  t->direction=0;
 }
 int d=(a.target>t->applied)-(a.target<t->applied);
 if(d!=t->direction){
  t->direction=d;t->since=now;t->from=t->applied;
 }
 if(!d)return t->applied;
 ULONGLONG wait=(d>0?r->rise:r->fall)*1000u;
 ULONGLONG elapsed=now>=t->since?now-t->since:0;
 if(elapsed<wait)return t->applied;
 unsigned duration=r->smooth*1000u;
 if(!duration||elapsed-wait>=duration)t->applied=a.target;
 else{
  int step=t->from+MulDiv(a.target-t->from,(int)(elapsed-wait),duration);
  t->applied=d>0?max(t->applied,step):min(t->applied,step);
 }
 if(t->applied==a.target)t->direction=0;
 return t->applied;
}
