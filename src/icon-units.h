// Values and units are separate so a suffix never replaces a digit.
// A unit controls neither the sensor selection nor the taskbar/game labels.
typedef enum { IU_NONE,IU_C,IU_F,IU_PERCENT,IU_GHZ_RU,IU_GHZ,IU_FPS,IU_DEGREE,IU_COUNT } IconUnit;
static IconUnit metricUnit(int index){
 if(index==TI_CPU_TEMP||index==TI_GPU_TEMP)return cfg.show[O_FAHRENHEIT]?IU_F:IU_C;
 if(percentMetric(index))return IU_PERCENT;
 if(index==TI_CLOCK)return cfg.show[O_LATIN]?IU_GHZ:IU_GHZ_RU;
 return IU_FPS;
}
static IconUnit preferredUnit(int index){
 return (cfg.tray.compactTemps&TI_BIT(index))?IU_DEGREE:metricUnit(index);
}
static IconUnit activeUnit(int index){
 return (cfg.tray.units&TI_BIT(index))?preferredUnit(index):IU_NONE;
}
// At five device pixels most font rasterizers merge the degree sign with C.
// Use pixel-aligned shapes at this size, and the shared number font above it.
static const struct {PCWSTR text;const char *rows[5];} unitNames[IU_COUNT]={
 {L""},
 {L"°C", {" #   ##","# # #  "," #  #  ","    #  ","     ##"}},
 {L"°F", {" #  ###","# # #  "," #  ## ","    #  ","    #  "}},
 {L"%",  {"##  #","## # ","  #  "," # ##","#  ##"}},
 {L"ГГц",{"### ###     ","#   #   # # ","#   #   # # ","#   #   ####","#   #      #"}},
 {L"GHz",{"### # #    ","#   # #    ","# # ### ###","# # # #  # ","### # # ###"}},
 {L"FPS",{"### ##   ##","#   # # #  ","##  ##   # ","#   #     #","#   #   ## "}},
 {L"°"}
};
typedef struct {int w,h;BYTE bits[64*32];} UnitMask;
static UnitMask unitMasks[IU_COUNT];
static void resetUnitMasks(void){
 for(int i=1;i<IU_COUNT;i++)unitMasks[i].w=0;
}
static const UnitMask *unitMask(IconUnit id){
 UnitMask *mask=&unitMasks[id];
 if(mask->w)return mask->w>0?mask:NULL;
 Surface s={0};
 if(!surface(&s,128,64))return NULL;
 HFONT f=makeFont(cfg.tray.font.face,28,max(600,cfg.tray.font.weight));
 if(!f){dropSurface(&s);return NULL;}
 HGDIOBJ old=SelectObject(s.dc,f);
 SetTextColor(s.dc,RGB(255,255,255));
 PatBlt(s.dc,0,0,s.w,s.h,BLACKNESS);
 TextOutW(s.dc,6,2,unitNames[id].text,lstrlenW(unitNames[id].text));
 GdiFlush();
 int x0=s.w,y0=s.h,x1=0,y1=0;
 for(int y=0;y<s.h;y++)for(int x=0;x<s.w;x++)if(s.bits[y*s.w+x]&255){
  x0=min(x0,x);y0=min(y0,y);x1=max(x1,x+1);y1=max(y1,y+1);
 }
 mask->w=-1;
 if(x1>x0&&y1>y0&&x1<s.w&&y1<s.h){
  mask->w=min(64,x1-x0);mask->h=min(32,y1-y0);
  for(int y=0;y<mask->h;y++)for(int x=0;x<mask->w;x++)
   mask->bits[64*y+x]=(BYTE)s.bits[(y0+y*(y1-y0)/mask->h)*s.w+x0+x*(x1-x0)/mask->w];
 }
 SelectObject(s.dc,old);DeleteObject(f);dropSurface(&s);
 return mask->w>0?mask:NULL;
}
static SIZE unitSize(IconUnit id,int size,int percent){
 if(id==IU_DEGREE){
  int d=max(3,MulDiv(size,percent,490));
  return (SIZE){d,d};
 }
 BOOL longUnit=id==IU_GHZ||id==IU_GHZ_RU||id==IU_FPS;
 int h=max(4,MulDiv(size,percent,longUnit?500:400));
 const UnitMask *mask=h>=7?unitMask(id):NULL;
 if(!mask)h=longUnit||size>=18||(id==IU_PERCENT&&size>=16)?5:4;
 int w=mask?MulDiv(mask->w,h,mask->h):(int)strlen(unitNames[id].rows[0]);
 int maxWidth=longUnit?max(6,MulDiv(size,42,100)):
              id==IU_PERCENT?max(size>=16?5:4,size/4):max(5,MulDiv(size,37,100));
 return (SIZE){bound(w,3,maxWidth),h};
}
static void drawUnit(BYTE *ink,int size,int x0,int y0,IconUnit id,SIZE target){
 if(id==IU_DEGREE){
  // Supersampled ring with an open centre even at a 3 px diameter.
  int d=target.cx,outer=d*4,inner=max(4,outer-max(8,d*2));
  for(int y=0;y<d;y++)for(int x=0;x<d;x++){
   unsigned count=0;
   for(int v=0;v<4;v++)for(int u=0;u<4;u++){
    int dx=x*8+u*2+1-outer,dy=y*8+v*2+1-outer;
    int r=dx*dx+dy*dy;
    if(r<=outer*outer&&r>=inner*inner)count++;
   }
   ink[(y0+y)*size+x0+x]=(BYTE)((count*255+8)/16);
  }
  return;
 }
 const UnitMask *mask=target.cy>5?unitMask(id):NULL;
 int width=mask?mask->w:(int)strlen(unitNames[id].rows[0]);
 int height=mask?mask->h:5;
 for(int y=0;y<target.cy;y++)for(int x=0;x<target.cx;x++){
  int i=(y0+y)*size+x0+x;
  unsigned sum=0;
  for(int v=0;v<4;v++)for(int u=0;u<4;u++){
   int sx=(8*x+2*u+1)*width/(8*target.cx);
   int sy=(8*y+2*v+1)*height/(8*target.cy);
   sum+=mask?mask->bits[64*sy+sx]:unitNames[id].rows[sy][sx]=='#'?255:0;
  }
  ink[i]=(BYTE)((sum+8)/16);
 }
}
