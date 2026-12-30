// Both surfaces use a fixed 0..100 scale. The newest sample is on the right.
// A partially filled history occupies only the elapsed part of the window.
static COLORREF plotColor(int i){
 const LoadPlot *plot=&cfg.plots[i];
 return plot->tint==PLOT_CUSTOM?plot->color:cfg.color[GPU_COLOR+i];
}
static void plotLine(Paint *p,int i,int x,int y,int w,int h){
 const LoadPlot *plot=&cfg.plots[i];
 const LoadHistory *s=&p->m->loads[i];
 DWORD now=s->seconds[loadIndex(s,0)],last=now;
 DWORD gapLimit=(periods[cfg.period]+999)/1000+1;
 HGDIOBJ old=SelectObject(p->dc,GetStockObject(DC_PEN));
 int prevX=-1,prevY=0;
 for(int n=0;n<s->count;n++){
  int k=loadIndex(s,n),level=s->levels[k];
  DWORD age=now-s->seconds[k];
  if(age>=(DWORD)plot->seconds)break;
  if(level==LOAD_MISSING){prevX=-1;continue;}
  int a=x+w-1-MulDiv((int)age,w-1,plot->seconds-1);
  int b=graphY(level,0,100,y,h);
  COLORREF color=ink(p,plot->tint==PLOT_BY_LOAD?usageColor(level):plotColor(i));
  if(prevX>=0&&last-s->seconds[k]<=gapLimit){
   SetDCPenColor(p->dc,color);MoveToEx(p->dc,a,b,NULL);LineTo(p->dc,prevX,prevY);
  }else{
   // Make a single reading visible without extrapolating a flat line.
   fill(p->dc,max(x,a-1),min(b,y+h-2),2,2,color);
  }
  prevX=a;prevY=b;last=s->seconds[k];
 }
 SelectObject(p->dc,old);
}
// Preserve peaks when multiple seconds share a column. Empty bins remain blank.
static void loadColumns(const LoadHistory *s,int seconds,BYTE *values,int columns){
 DWORD now=s->seconds[loadIndex(s,0)];
 memset(values,LOAD_MISSING,columns);
 for(int n=0;n<s->count;n++){
  int k=loadIndex(s,n);
  DWORD age=now-s->seconds[k];
  if(age>=(DWORD)seconds)break;
  int bin=(int)age*columns/seconds;
  BYTE value=s->levels[k];
  if(value!=LOAD_MISSING&&(values[bin]==LOAD_MISSING||values[bin]<value))values[bin]=value;
 }
}
static void plotBars(Paint *p,int i,int x,int y,int w,int h){
 const LoadPlot *plot=&cfg.plots[i];
 int step=(periods[cfg.period]+999)/1000;
 int columns=min((plot->seconds+step-1)/step,max(1,w/max(2,px(p,3))));
 BYTE values[LOAD_CAPACITY];
 loadColumns(&p->m->loads[i],plot->seconds,values,columns);
 for(int n=0;n<columns;n++){
  if(values[n]==LOAD_MISSING)continue;
  int left=x+w-(n+1)*w/columns,right=x+w-n*w/columns;
  int width=max(1,right-left-1),height=max(1,MulDiv(h,values[n],100));
  if(plot->tint==PLOT_BY_LOAD&&p->pass!=2){
   for(int a=0;a<height;a++)fill(p->dc,left,y+h-1-a,width,1,usageColor(100*a/h));
  }else fill(p->dc,left,y+h-height,width,height,ink(p,plotColor(i)));
 }
}
static void drawLoadHistory(Paint *p,int i,int x,int y,int w,int h){
 if(!p->m->loads[i].count)return;
 if(cfg.plots[i].style==PLOT_BARS)plotBars(p,i,x,y,w,h);
 else plotLine(p,i,x,y,w,h);
}
static void loadChart(Paint *p,int i){
 const LoadPlot *plot=&cfg.plots[i];
 int w=max(24,px(p,p->shrink?plot->width*2/3:plot->width));
 int h=min(p->rowH-2,max(6,px(p,plot->height)));
 if(p->pass)drawLoadHistory(p,i,p->x,p->y+(p->rowH-h)/2,w,h);
 p->x+=w;
 if(plot->scale)chartScale(p,0,100,plotColor(i));
}
