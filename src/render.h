// Pixels in this top-down DIB are premultiplied BGRA after compose().
typedef struct {int id,left,width;} BlockSpan;
typedef struct {
 HDC dc;HBITMAP bitmap;HGDIOBJ original;DWORD *bits;int w,h,fontSize,rows;
 int blocks;BlockSpan span[BLOCKS];
} Surface;
static void dropSurface(Surface *s){
 if(s->dc){SelectObject(s->dc,s->original);DeleteObject(s->bitmap);DeleteDC(s->dc);}
 ZeroMemory(s,sizeof(*s));
}
static BOOL surface(Surface *s,int w,int h){
 if(s->dc && s->w==w && s->h==h)return TRUE;
 dropSurface(s);
 if(w<=0||h<=0||w>8192||h>4096)return FALSE;
 BITMAPINFO bi={0};
 bi.bmiHeader=(BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
 s->dc=CreateCompatibleDC(NULL);
 if(!s->dc)return FALSE;
 s->bitmap=CreateDIBSection(s->dc,&bi,DIB_RGB_COLORS,(void**)&s->bits,NULL,0);
 if(!s->bitmap){DeleteDC(s->dc);s->dc=NULL;return FALSE;}
 s->original=SelectObject(s->dc,s->bitmap);
 if(!s->original||s->original==HGDI_ERROR){dropSurface(s);return FALSE;}
 s->w=w;s->h=h;
 SetBkMode(s->dc,TRANSPARENT);return TRUE;
}
// Interpolate all four premultiplied components. StretchBlt/AlphaBlend
// otherwise use nearest-neighbour when reducing the settings preview.
static DWORD mixPixels(DWORD a,DWORD b,unsigned t){
 const DWORD mask=0x00ff00ff,half=0x00800080;
 DWORD rb=(a&mask)*(256-t)+(b&mask)*t+half;
 DWORD ag=((a>>8)&mask)*(256-t)+((b>>8)&mask)*t+half;
 return ((rb>>8)&mask)|(ag&0xff00ff00);
}
static BOOL scaleSurface(Surface *dest,const Surface *source,int w,int h){
 if(!source->bits||source==dest||w<=0||h<=0||w>source->w||h>source->h||!surface(dest,w,h))return FALSE;
 dest->fontSize=MulDiv(source->fontSize,h,source->h);dest->rows=source->rows;dest->blocks=0;
 int sx=(source->w*65536+w/2)/w,sy=(source->h*65536+h/2)/h;
 GdiFlush();
 for(int y=0,fy=(sy-65536)/2;y<h;y++,fy+=sy){
  int row=min(fy>>16,source->h-1);
  DWORD *p=source->bits+row*source->w,*q=row==source->h-1?p:p+source->w;
  DWORD *out=dest->bits+y*w;
  for(int x=0,fx=(sx-65536)/2;x<w;x++,fx+=sx){
   int i=min(fx>>16,source->w-1),j=min(i+1,source->w-1);
   unsigned t=(fx>>8)&255;
   out[x]=mixPixels(mixPixels(p[i],p[j],t),mixPixels(q[i],q[j],t),(fy>>8)&255);
  }
 }
 return TRUE;
}
static void fill(HDC dc,int x,int y,int w,int h,COLORREF c){
 RECT r={x,y,x+w,y+h};SetDCBrushColor(dc,c);FillRect(dc,&r,GetStockObject(DC_BRUSH));
}
static COLORREF blend(COLORREF a,COLORREF b,int pct){
 int m=100-pct;
 return RGB((GetRValue(a)*m+GetRValue(b)*pct+50)/100,(GetGValue(a)*m+GetGValue(b)*pct+50)/100,
    (GetBValue(a)*m+GetBValue(b)*pct+50)/100);
}
static HFONT makeFont(LPCWSTR face,int size,int weight){
 return CreateFontW(-size,0,0,0,weight,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,
    ANTIALIASED_QUALITY,DEFAULT_PITCH,face);
}
enum { F_VALUE, F_LABEL, F_UNIT, F_AXIS, NFONTS };
typedef struct {
 HDC dc;HFONT font[NFONTS];int cap[NFONTS],ascent[NFONTS];
 const Metrics *m;
 int size,rowH,x,y,bottom,pass,shrink;
} Paint;
typedef struct {int n,padRAM,id[4],w[4],start[3],lineWidth[2],rows,lineH,pad,width,height,size;} Layout;
static int px(const Paint *p,int n){return (p->size*n+11)/22;}
static int gap(const Paint *p){return max(1,px(p,p->shrink?(cfg.gap+1)/2:cfg.gap));}
static void fonts(Paint *p,int size){
 p->size=size;
 BOOL segoe=!lstrcmpiW(cfg.titleFace,L"Segoe UI");
 BOOL heavy=segoe&&cfg.titleWeight>=800;
 p->font[F_VALUE]=makeFont(cfg.face,size,cfg.valueWeight);
 p->font[F_LABEL]=makeFont(heavy?L"Segoe UI Black":cfg.titleFace,size,cfg.titleWeight);
 p->font[F_UNIT]=makeFont(cfg.face,cfg.show[O_SMALL]?max(8,(size*6+5)/10):size,700);
 p->font[F_AXIS]=makeFont(cfg.face,max(7,(size+1)/2),700);
 for(int i=0;i<NFONTS;i++){
  HGDIOBJ old=SelectObject(p->dc,p->font[i]);TEXTMETRICW tm;GetTextMetricsW(p->dc,&tm);
  p->ascent[i]=tm.tmAscent;p->cap[i]=tm.tmAscent-tm.tmInternalLeading;
  SelectObject(p->dc,old);
 }
}
static void freeFonts(Paint *p){for(int i=0;i<NFONTS;i++)DeleteObject(p->font[i]);}
static COLORREF ink(const Paint *p,COLORREF color){return p->pass==2?RGB(255,255,255):color;}
static int textWidth(Paint *p,int font,PCWSTR str){
 HGDIOBJ old=SelectObject(p->dc,p->font[font]);SIZE dim={0};
 GetTextExtentPoint32W(p->dc,str,lstrlenW(str),&dim);SelectObject(p->dc,old);return dim.cx;
}
static void writeAt(Paint *p,int x,int baseline,int font,COLORREF color,PCWSTR str){
 if(!p->pass)return;
 HGDIOBJ old=SelectObject(p->dc,p->font[font]);SetTextColor(p->dc,ink(p,color));
 TextOutW(p->dc,x,baseline-p->ascent[font],str,lstrlenW(str));SelectObject(p->dc,old);
}
static void word(Paint *p,int f,int c,PCWSTR str){
 int y=p->bottom;
 if(f==F_UNIT && cfg.show[O_SMALL])y-=px(p,6);
 writeAt(p,p->x,y,f,cfg.color[c],str);p->x+=textWidth(p,f,str);
}
static void label(Paint *p,int color,PCWSTR str){
 if(cfg.show[O_LABEL]){word(p,F_LABEL,color,str);p->x+=max(1,gap(p)-px(p,2));}
}
static void divider(Paint *p){
 int thick=max(1,px(p,2)),h=max(5,px(p,14));
 p->x+=gap(p);
 if(cfg.show[O_SEP]){
  if(p->pass)fill(p->dc,p->x,p->y+(p->rowH-h+1)/2,thick,h,ink(p,cfg.color[SEPARATOR]));
  p->x+=thick;
 }
 p->x+=gap(p);
}
static void temperature(Paint *p,int value){
 WCHAR str[16];wsprintfW(str,L"%d",cfg.show[O_FAHRENHEIT]?(value*9+2)/5+32:value);
 word(p,F_VALUE,SECONDARY,str);
 if(cfg.show[O_UNIT])word(p,F_UNIT,UNIT,cfg.show[O_FAHRENHEIT]?L"°F":L"°C");
}
static void memoryText(Paint *p,int used,int total,BOOL showUsed,BOOL showTotal,int color){
 WCHAR s[32];
 if(showUsed){wsprintfW(s,L"%d.%d",used/10,used%10);
  word(p,F_VALUE,cfg.show[O_WARN] && total && used>total?STUTTER:color,s);}
 if(showTotal){
  wsprintfW(s,showUsed?L"/%d.%d":L"%d.%d",total/10,total%10);
  word(p,F_VALUE,color,s);
 }
 if(cfg.show[O_UNIT]){p->x+=px(p,2);word(p,F_UNIT,UNIT,cfg.show[O_LATIN]?L"GB":L"Гб");}
}
static COLORREF usageColor(int u){
 return u<16?cfg.color[BAR_LOW]:u<60?blend(cfg.color[BAR_LOW],cfg.color[BAR_MID],(u-16)*100/44):
     blend(cfg.color[BAR_MID],cfg.color[BAR_HIGH],(u-60)*100/40);
}
static void coreBars(Paint *p){
 int n=p->m->num;
 if(!n)return;
 int w=max(1,px(p,cfg.barWidth)),h=min(p->rowH-2,max(5,px(p,cfg.graphHeight-1)));
 int top=p->y+(p->rowH-h)/2;
 if(p->pass){
  int cores[64];CopyMemory(cores,p->m->cores,sizeof cores);
  if(cfg.show[O_SORT])for(int i=1;i<n;i++){
   int v=cores[i],j=i;
   while(j>0&&cores[j-1]<v){cores[j]=cores[j-1];j--;}
   cores[j]=v;
  }
  for(int a=0;a<h;a++){
   int u=100*a/h;
   COLORREF color=usageColor(u);
   for(int j=0;j<n;j++){
    int level=bound((cores[j]*h+cfg.barScale/2)/cfg.barScale,1,h);
    if(a<level)fill(p->dc,p->x+j*(w+1),top+h-1-a,w,1,ink(p,color));
   }
  }
 }
 p->x+=n*(w+1)-1;
}
static int graphY(int v,int lo,int hi,int y,int h){
 return y+h-1-MulDiv(bound(v,lo,hi)-lo,h-1,max(1,hi-lo));
}
static BOOL stutter(int low,int avg){return low>0 && low*100<avg*cfg.threshold;}
static void chartScale(Paint *p,int lo,int hi,COLORREF color){
 if(p->pass){
  WCHAR s[16];int x=p->x+px(p,3);
  wsprintfW(s,L"%d",hi);writeAt(p,x,p->y+p->rowH/2-1,F_AXIS,color,s);
  wsprintfW(s,L"%d",lo);writeAt(p,x,p->y+p->rowH/2+max(6,px(p,10)),F_AXIS,color,s);
 }
 p->x+=px(p,6)+textWidth(p,F_AXIS,L"888");
}
static void fpsHistory(Paint *p,int w,int h,BOOL scale){
 const Metrics *m=p->m;
 int first=max(0,m->count-cfg.seconds),lo=INT_MAX,hi=0;
 int y=p->y+(p->rowH-h)/2;
 if(p->pass){
  for(int i=first;i<m->count;i++)if(m->values[i]>0){
   hi=max(hi,m->values[i]);lo=min(lo,m->values[i]);
   if(stutter(m->lows[i],m->values[i]))lo=min(lo,m->lows[i]);
  }
  if(lo>=hi)lo=0;
  hi=max(1,hi);
  HGDIOBJ old=SelectObject(p->dc,GetStockObject(DC_PEN));
  int lastX=-1,lastY=0;
  for(int i=first;i<m->count;i++){
   int value=m->values[i],low=m->lows[i];
   if(!value){lastX=-1;continue;}
   int x=p->x+MulDiv(i-first,w-1,cfg.seconds-1);
   int top=graphY(value,lo,hi,y,h);
   if(stutter(low,value)){
    int bottom=graphY(low,lo,hi,y,h);
    SetDCPenColor(p->dc,ink(p,cfg.color[STUTTER]));
    MoveToEx(p->dc,max(p->x,x-1),top,NULL);LineTo(p->dc,x,bottom);LineTo(p->dc,x+1,top);
   }
   SetDCPenColor(p->dc,ink(p,cfg.color[AVERAGE]));
   if(lastX>=0){MoveToEx(p->dc,lastX,lastY,NULL);LineTo(p->dc,x,top);}
   SetPixelV(p->dc,x,top,ink(p,cfg.color[AVERAGE]));lastX=x;lastY=top;
  }
  SelectObject(p->dc,old);
 }
 p->x+=w;
 if(scale)chartScale(p,lo,hi,cfg.color[AVERAGE]);
}
static void chart(Paint *p){
 int w=max(24,px(p,p->shrink?cfg.graphWidth*2/3:cfg.graphWidth)),h=min(p->rowH-2,max(6,px(p,cfg.graphHeight)));
 fpsHistory(p,w,h,cfg.show[O_SCALE]);
}
#include "load-plot.h"

static void fanText(Paint *p,int start,int stop,int origin){
 static const WCHAR *names[FAN_COUNT]={L"FAN",L"PUMP",L"S1",L"S2",L"S3",L"S4",L"S5",L"S6",L"F1",L"F2"};
 BOOL any=FALSE;
 for(int k=start;k<stop;k++)if(cfg.fans.strip&FAN_BIT(k)){
  WCHAR text[24];
  if(p->x>origin)p->x+=gap(p)+px(p,3);
  word(p,F_UNIT,UNIT,names[k]);p->x+=px(p,3);
  if(p->m->rpm[k]>=0)wsprintfW(text,L"%d",p->m->rpm[k]);else lstrcpyW(text,L"—");
  word(p,F_VALUE,VALUE,text);any=TRUE;
 }
 if(any&&cfg.show[O_UNIT]){
  p->x+=px(p,3);word(p,F_UNIT,UNIT,cfg.show[O_LATIN]?L"RPM":L"об/мин");
 }
}
static void block(Paint *p,int id){
 const Metrics *m=p->m;int *on=cfg.show;
 int spacing=gap(p),base=p->x;
 WCHAR s[80];
 if(id==BLOCK_FPS){
  if(m->fps<=0){
   if(m->fps<0&&on[O_FPS]){
    label(p,FPS_COLOR,L"FPS");word(p,F_VALUE,SECONDARY,m->fps==-1?L"…":L"—");
   }
   return;
  }
  if(on[O_FG]&&m->generated){
   label(p,GENERATION,m->tech);wsprintfW(s,L"%d",m->generated);word(p,F_VALUE,VALUE,s);
  }
  if(on[O_FPS]||(on[O_EXTREMA]&&m->high)){
   if(p->x>base)divider(p);
   label(p,FPS_COLOR,L"FPS");
   if(on[O_FPS]){wsprintfW(s,L"%d",m->fps);word(p,F_VALUE,VALUE,s);}
   if(on[O_EXTREMA]&&m->high){
    if(on[O_FPS])p->x+=px(p,2);
    wsprintfW(s,L"↓%d",m->low);word(p,F_VALUE,stutter(m->low,m->fps)?STUTTER:SECONDARY,s);
    p->x+=px(p,2);wsprintfW(s,L"↑%d",m->high);word(p,F_VALUE,SECONDARY,s);
   }
  }
  if(on[O_HISTORY]){if(p->x>base)divider(p);chart(p);}
 }else if(id==BLOCK_CPU){
  int temp=on[O_CPUTEMP]&&m->cpuTemp>=0;
  BOOL clock=(on[O_FREQ]||on[O_FREQMAX])&&m->clock>0;
  if(!(cfg.fans.strip&FAN_BOARD_BITS)&&!on[O_CPU]&&!on[O_PEAK]&&!temp&&!clock&&!(on[O_CORES]&&m->num))return;
  label(p,CPU_COLOR,L"CPU");int a=p->x;
  if(on[O_CPU]){wsprintfW(s,L"%d%%",m->cpu);word(p,F_VALUE,VALUE,s);}
  if(on[O_PEAK]){wsprintfW(s,on[O_CPU]?L"/↑%d%%":L"↑%d%%",m->peak);word(p,F_VALUE,VALUE,s);}
  if(on[O_CORES]&&m->num){
   if(p->x>a){
    if(!p->shrink&&on[O_ALIGN]&&on[O_CPU]&&on[O_PEAK])p->x=max(p->x,a+textWidth(p,F_VALUE,L"100%/↑100%"));
    p->x+=spacing;
   }
   coreBars(p);
  }
  if(temp){if(p->x>a)p->x+=spacing+px(p,2);temperature(p,m->cpuTemp);}
  if(clock){
   if(p->x>a)p->x+=2*spacing+(p->shrink?0:px(p,3));
   if(on[O_FREQ]){wsprintfW(s,L"%d.%02d",m->clock/100,m->clock%100);word(p,F_VALUE,SECONDARY,s);}
   if(on[O_FREQMAX]){
    wsprintfW(s,on[O_FREQ]?L"/↑%d.%02d":L"↑%d.%02d",m->fastest/100,m->fastest%100);
    word(p,F_VALUE,SECONDARY,s);
   }
   if(on[O_UNIT]){p->x+=px(p,2);word(p,F_UNIT,UNIT,on[O_LATIN]?L"GHz":L"ГГц");}
  }
  if(cfg.fans.strip&FAN_BOARD_BITS)fanText(p,0,FAN_GPU,a);
 }else if(id==BLOCK_GPU){
  BOOL load=on[O_GPU]&&m->gpu>=0,temp=on[O_GPUTEMP]&&m->gpuTemp>=0;
  BOOL mem=m->vram>=0&&(on[O_USEDVRAM]||on[O_TOTALVRAM]);
  BOOL plot=cfg.plots[PLOT_GPU].enabled&&m->gpu>=0;
  if(!load&&!temp&&!mem&&!plot&&!(cfg.fans.strip&FAN_GPU_BITS))return;
  label(p,GPU_COLOR,L"GPU");int a=p->x;
  if(load){wsprintfW(s,L"%d%%",m->gpu);word(p,F_VALUE,VALUE,s);}
  if(plot){if(p->x>a)p->x+=spacing;loadChart(p,PLOT_GPU);}
  if(temp){
   if(p->x>a)p->x+=2*spacing+px(p,3);
   temperature(p,m->gpuTemp);
  }
  if(mem){
   if(p->x>a)p->x+=2*spacing+px(p,3);
   memoryText(p,m->vram,m->vramTotal,on[O_USEDVRAM],on[O_TOTALVRAM],SECONDARY);
  }
  if(cfg.fans.strip&FAN_GPU_BITS)fanText(p,FAN_GPU,FAN_COUNT,a);
 }else if(id==BLOCK_RAM){
  BOOL plot=cfg.plots[PLOT_RAM].enabled;
  if(!m->ramTotal||(!on[O_USEDMEM]&&!on[O_TOTALMEM]&&!on[O_MEMPERCENT]&&!plot))return;
  label(p,RAM_COLOR,L"RAM");int a=p->x;
  if(on[O_USEDMEM]||on[O_TOTALMEM])memoryText(p,m->ram,m->ramTotal,on[O_USEDMEM],on[O_TOTALMEM],VALUE);
  if(on[O_MEMPERCENT]){
   if(p->x>a)p->x+=spacing;
   wsprintfW(s,L"%d%%",m->ramPct);word(p,F_VALUE,VALUE,s);
  }
  if(plot){if(p->x>a)p->x+=spacing;loadChart(p,PLOT_RAM);}
 }
}
static int lineWidth(Layout *l,int begin,int end,int sep){
 int w=0;
 for(int k=begin;k<end;k++)w+=l->w[k]+(k>begin?sep:0)+(k>begin && l->id[k]==BLOCK_RAM?l->padRAM:0);
 return w;
}
static void measure(Paint *p,Layout *l,int limit,int availableH){
 p->shrink=FALSE;
 int size=min(cfg.fontSize,availableH-2);
 int graphHeight=cfg.graphHeight;
 if(loadPlotEnabled(&cfg,PLOT_GPU)&&p->m->gpu>=0)graphHeight=max(graphHeight,cfg.plots[PLOT_GPU].height);
 if(loadPlotEnabled(&cfg,PLOT_RAM)&&p->m->ramTotal)graphHeight=max(graphHeight,cfg.plots[PLOT_RAM].height);
 for(;;){
  ZeroMemory(l,sizeof *l);
  fonts(p,size);l->size=size;l->padRAM=p->shrink?0:px(p,9);
  p->pass=0;
  for(int j=0;j<BLOCKS;j++){
   int id=cfg.order[j];
   if(!cfg.enabled[id]||(id==BLOCK_FPS&&cfg.quality==QUALITY_OFF))continue;
   p->x=0;block(p,id);
   if(p->x){l->id[l->n]=id;l->w[l->n++]=p->x;}
  }
  if(!l->n){freeFonts(p);return;}
  p->x=0;divider(p);int sep=p->x;
  l->pad=max(1,px(p,cfg.padding));
  l->lineH=max(size+max(2,px(p,7)),px(p,graphHeight)+2);
  l->rows=1;l->start[1]=l->start[2]=l->n;
  l->lineWidth[0]=lineWidth(l,0,l->n,sep);
  // Auto uses the actual contiguous space on either side of Start. Try the
  // requested size first. A second row is useful only if it improves the fit.
  if(l->n>1 && (cfg.lines==2||(!cfg.lines&&l->lineWidth[0]+2*l->pad>limit))){
   int best=INT_MAX,split=1;
   for(int k=1;k<l->n;k++){
    int left=lineWidth(l,0,k,sep),right=lineWidth(l,k,l->n,sep);
    if(max(left,right)<best){best=max(left,right);split=k;}
   }
   int single=MulDiv(size,limit,l->lineWidth[0]+2*l->pad);
   int pair=min(MulDiv(size,limit,best+2*l->pad),MulDiv(size,availableH,2*l->lineH));
   if(cfg.lines==2||pair>single||(availableH>=2*l->lineH&&best+2*l->pad<=limit)){
    l->rows=2;l->start[1]=split;
    l->lineWidth[0]=lineWidth(l,0,split,sep);l->lineWidth[1]=lineWidth(l,split,l->n,sep);
   }
  }
  l->height=l->rows*l->lineH;
  l->width=max(l->lineWidth[0],l->lineWidth[1])+2*l->pad;
  if(l->width<=limit&&l->height<=availableH)return;
  // A short profile may already fit a narrow slot with all original spacing.
  if(!p->shrink&&limit<=650&&l->width>limit){
   freeFonts(p);p->shrink=TRUE;continue;
  }
  if(size<=9)return;
  int guess=min(MulDiv(size,limit,l->width),MulDiv(size,availableH,l->height));
  freeFonts(p);size=max(9,min(size-1,guess));
 }
}
static void paintRow(Paint *p,const Layout *l,Surface *s,int pass){
 p->dc=s->dc;p->pass=pass;p->rowH=l->lineH;
 PatBlt(s->dc,0,0,s->w,s->h,BLACKNESS);
 for(int r=0;r<l->rows;r++){
  p->x=(l->width-l->lineWidth[r])/2;
  p->y=r*l->lineH;
  p->bottom=p->y+(l->lineH+px(p,19))/2;
  for(int j=l->start[r];j<l->start[r+1];j++){
   if(j>l->start[r]){divider(p);if(!p->shrink && l->id[j]==BLOCK_RAM)p->x+=px(p,9);}
   int begin=p->x;
   block(p,l->id[j]);
   if(pass==1&&l->rows==1)s->span[s->blocks++]=(BlockSpan){l->id[j],begin,p->x-begin};
  }
 }
}
static void compose(Surface *out,const Surface *mask){
 int fg=(cfg.textOpacity*255+50)/100,bg=(cfg.opacity*255+50)/100;
 COLORREF color=cfg.color[BACKGROUND];
 for(int i=0;i<out->w*out->h;i++){
  int coverage=mask->bits[i]&255,glyph=(coverage*fg+127)/255;
  int under=(bg*(255-glyph)+127)/255;
  DWORD v=out->bits[i];
  int a=glyph+under;
  int r=(((v>>16)&255)*fg+GetRValue(color)*under+127)/255;
  int g=(((v>>8)&255)*fg+GetGValue(color)*under+127)/255;
  int b=((v&255)*fg+GetBValue(color)*under+127)/255;
  out->bits[i]=((DWORD)a<<24)|(min(r,a)<<16)|(min(g,a)<<8)|min(b,a);
 }
}
static BOOL render(const Metrics *m,Surface *out,int maxW,int maxH){
 if(maxH<12 || maxW<64)return FALSE;
 Surface mask={0};
 HDC dc=CreateCompatibleDC(NULL);
 if(!dc)return FALSE;
 Paint paint={.dc=dc,.m=m};
 Layout l;
 measure(&paint,&l,maxW,maxH);
 DeleteDC(dc);
 if(!l.n)return FALSE;
 BOOL ok=surface(out,l.width,l.height)&&surface(&mask,l.width,l.height);
 if(ok){
  out->fontSize=l.size;out->rows=l.rows;out->blocks=0;
  paintRow(&paint,&l,out,1);paintRow(&paint,&l,&mask,2);
  GdiFlush();compose(out,&mask);
 }
 dropSurface(&mask);freeFonts(&paint);
 return ok;
}
