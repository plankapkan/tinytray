// A two-pixel anti-aliased stroke on the same DIB as the native controls.
// Sweep along the longer axis so the steep part of a curve stays smooth.
#include <math.h>
static void fanStroke(int x0,int y0,int x1,int y1,COLORREF color){
 Surface *s=&ui.buffer;
 int a=sc(x0),b=sc(y0),c=sc(x1),d=sc(y1);
 BOOL steep=abs(d-b)>abs(c-a);
 int u=steep?b:a,v=steep?a:b,z=steep?d:c,w=steep?c:d;
 if(u==z)return;
 int dir=z>u?1:-1;
 double slope=(double)(w-v)/(z-u),scale=sqrt(1+slope*slope);
 double radius=max(0.65,ui.scale/100.0)*scale;
 DWORD pixel=rgbPixel(color);
 GdiFlush();
 for(int i=u;;i+=dir){
  double center=v+(i-u)*slope;
  for(int j=(int)(center-radius-1);j<=center+radius+1;j++){
   int x=steep?j:i,y=steep?i:j;
   if((unsigned)x>=(unsigned)s->w||(unsigned)y>=(unsigned)s->h)continue;
   int coverage=(int)((radius+0.5-fabs(j-center))*64+0.5);
   if(coverage<=0)continue;
   DWORD *dst=s->bits+y*s->w+x;
   *dst=coverage>=64?pixel:over64(*dst,pixel,coverage);
  }
  if(i==z)break;
 }
}
static PCWSTR fanUnit(int s){return s<2?L"°C":L"%";}
static void fanPlotArea(const FanPoint *points){
 Surface *s=&ui.buffer;
 int bottom=min(s->h,sc(outputY(0)));
 DWORD tint=rgbPixel(UI_ACCENT);GdiFlush();
 for(int j=1;j<FAN_POINTS;j++){
  int x1=sc(inputX(points[j-1].x)),x2=sc(inputX(points[j].x));
  int y1=sc(outputY(points[j-1].y)),y2=sc(outputY(points[j].y));
  for(int x=max(x1,0);x<min(x2,s->w);x++){
   int top=y1+MulDiv(x-x1,y2-y1,x2-x1);
   for(int y=max(top,0);y<bottom;y++){
    DWORD *p=s->bits+y*s->w+x;
    *p=over64(*p,tint,3+6*(bottom-y)/max(1,sc(130)));
   }
  }
 }
}
static void drawFanCurve(const FanRule *r,FanInputs in){
 int x=fanLeft(),w=UI_R-x,s=ui.fanSource,ch=ui.fanChannel;
 int j=ui.fanPoint,v=ui.testingFan?ui.fanTestValue:in.v[s];
 const FanPoint *p=r->knots[s];
 WCHAR a[96];
 RECT plot=fanPlot();
 box(x,257,w,216,8,UI_CARD);
 wsprintfW(a,L"Точка %d   ·   %d%s  →  %d%%",j+1,p[j].x,fanUnit(s),p[j].y);
 txt(U_MED,x+17,262,265,32,UI_FG,a,DT_LEFT);
 in.v[s]=v;
 FanAim aim=fanAim(r,ch,&in,dev!=NULL,hardwareFloor(ch));
 BOOL used=(r->inputs&FAN_BIT(s))!=0;
 if(!used)lstrcpyW(a,L"Датчик не участвует в расчёте");
 else if(!aim.valid&&v>=0)wsprintfW(a,L"Кривая %d %%   ·   Итог недоступен",fanCurve(p,v));
 else if(!aim.valid)lstrcpyW(a,L"Нет данных для расчёта");
 else wsprintfW(a,L"%s %d %%   ·   %s %d %%",ui.testingFan?L"Проба":L"Кривая",aim.demand[s],
                aim.guard>aim.raw?L"С защитой":L"Итог",aim.target);
 txt(U_SM_BOLD,x+282,262,w-300,32,aim.valid&&used?UI_ACCENT:UI_LOW,a,DT_RIGHT);
 if(used)fanPlotArea(p);
 for(int i=0;i<=100;i+=25){
  int y=outputY(i);wsprintfW(a,L"%d%%",i);
  txt(U_SMALL,x+1,y-11,plot.left-x-12,22,UI_LOW,a,DT_RIGHT);
  box(plot.left,y,plot.right-plot.left,1,0,UI_HOVER);
 }
 for(int i=fanLow(s);i<=100;i+=10){
  int col=inputX(i);
  box(col,plot.top,1,plot.bottom-plot.top,0,UI_EDGE);
  wsprintfW(a,L"%d%s",i,fanUnit(s));
  txt(U_SMALL,col-27,442,54,24,UI_SUB,a,DT_CENTER);
 }
 int floor=max(r->floor,hardwareFloor(ch));
 for(int i=plot.left;i<plot.right-5;i+=10)box(i,outputY(floor),5,1,0,UI_LOW);
 if(v>=0){
  int px=inputX(v);
  box(px,plot.top,1,plot.bottom-plot.top,0,ui.testingFan?UI_WARN:UI_SUB);
 }
 COLORREF stroke=used?UI_ACCENT:UI_LOW;
 for(int k=1;k<FAN_POINTS;k++)
  fanStroke(inputX(p[k-1].x),outputY(p[k-1].y),inputX(p[k].x),outputY(p[k].y),stroke);
 for(int k=0;k<FAN_POINTS;k++){
  int px=inputX(p[k].x),py=outputY(p[k].y),id=A_FAN_POINT+k;
  BOOL selected=k==j||isHot(id);
  int radius=selected?8:6;
  box(px-radius,py-radius,radius*2,radius*2,radius,selected?UI_FG:stroke);
  box(px-4,py-4,8,8,4,UI_DARK);
  if(selected)box(px-2,py-2,4,4,2,stroke);
  hit(id,px-9,py-11,18,22);
 }
 if(v>=0){
  int px=inputX(v),py=outputY(fanCurve(p,v));
  outline(px-5,py-5,10,10,5,UI_DARK,ui.testingFan?UI_WARN:UI_FG);
 }
}
