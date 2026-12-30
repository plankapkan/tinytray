// An antialiased digit atlas is built lazily. Small icons change often, so
// keep coverage bytes, never per-reading fonts, HICONs or device contexts.
#define NUMBER_MAX 64
#include "icon-units.h"
typedef struct {int width;BYTE pixels[64*64];} NumberGlyph;
static NumberGlyph numberGlyphs[13];
static NumberFont atlasFont;
static int glyphHeight;
static BOOL buildAtlas(PCWSTR face,int weight){
 static const WCHAR chars[]=L"0123456789.-k";
 enum { CELL=104, HEIGHT=120 };
 Surface mask={0};
 if(!surface(&mask,CELL*COUNT(numberGlyphs),HEIGHT))return FALSE;
 HFONT font=makeFont(face,68,weight);
 if(!font){dropSurface(&mask);return FALSE;}
 HGDIOBJ old=SelectObject(mask.dc,font);
 if(!lstrcmpiW(face,NUMBER_SYSTEM_FACE)){
  WCHAR actual[LF_FACESIZE]={0};
  if(!GetTextFaceW(mask.dc,COUNT(actual),actual)||lstrcmpiW(face,actual)){
   SelectObject(mask.dc,old);DeleteObject(font);dropSurface(&mask);return FALSE;
  }
 }
 SetTextColor(mask.dc,RGB(255,255,255));
 PatBlt(mask.dc,0,0,mask.w,HEIGHT,BLACKNESS);
 int top=HEIGHT,bottom=0,left[COUNT(numberGlyphs)],wide=0;
 for(int k=0;k<COUNT(numberGlyphs);k++){
  RECT bounds={k*CELL,0,(k+1)*CELL,HEIGHT};
  ExtTextOutW(mask.dc,bounds.left+12,4,ETO_CLIPPED,&bounds,chars+k,1,NULL);
 }
 GdiFlush();
 BOOL ok=TRUE;
 for(int k=0;k<COUNT(numberGlyphs);k++){
  int x0=(k+1)*CELL,x1=k*CELL;
  for(int y=0;y<HEIGHT;y++)for(int x=k*CELL;x<(k+1)*CELL;x++)
   if(mask.bits[y*mask.w+x]&255){
    x0=min(x0,x);x1=max(x1,x+1);
    top=min(y,top);bottom=max(y+1,bottom);
   }
  if(x0>=x1){ok=FALSE;break;}
  left[k]=x0;numberGlyphs[k].width=x1-x0;
  wide=max(wide,x1-x0);
 }
 // Unusual fonts may extend past the em square. Keep all glyphs on one
 // baseline, including the decimal point, and bound every atlas write.
 if(ok){
  int height=bottom-top,scale=max(64,max(height,wide));
  glyphHeight=max(1,MulDiv(height,64,scale));
  for(int k=0;k<COUNT(numberGlyphs);k++){
   NumberGlyph *g=&numberGlyphs[k];
   int width=g->width;g->width=max(1,MulDiv(width,64,scale));
   for(int y=0;y<glyphHeight;y++)for(int x=0;x<g->width;x++)
    g->pixels[y*64+x]=(BYTE)mask.bits[(top+y*height/glyphHeight)*mask.w+left[k]+x*width/g->width];
  }
 }
 SelectObject(mask.dc,old);DeleteObject(font);dropSurface(&mask);
 return ok;
}
static BOOL makeDigits(void){
 const NumberFont *font=&cfg.tray.font;
 if(glyphHeight&&atlasFont.weight==font->weight&&!lstrcmpW(atlasFont.face,font->face))return TRUE;
 glyphHeight=0;
 if(!buildAtlas(font->face,font->weight)&&!buildAtlas(L"Segoe UI",font->weight))return FALSE;
 resetUnitMasks();atlasFont=*font;
 return TRUE;
}
static BOOL sameNumberFont(const NumberFont *a,const NumberFont *b){
 return a->weight==b->weight&&a->percent==b->percent&&a->outline==b->outline&&
        !lstrcmpW(a->face,b->face);
}
// The Windows 11 tray uses a 16 DIP cell. SM_CXSMICON can still be 16
// pixels at 110% scaling, causing the shell to stretch both text and marks.
static int traySideForDpi(int dpi){
 return bound(MulDiv(16,dpi,96),12,NUMBER_MAX);
}
static int trayIconSide(void){
 UINT dpi=bar?GetDpiForWindow(bar):0;
 return traySideForDpi(dpi?dpi:GetDpiForSystem());
}
typedef struct {int kind,weight;COLORREF color;} NumberMark;
static NumberMark numberMark(int index){
 const IconStyle *s=&cfg.tray.style[index];
 return (NumberMark){s->mark,cfg.tray.markWeight[index],s->marker};
}
static BOOL sameMark(NumberMark a,NumberMark b){
 return a.kind==b.kind&&(!a.kind||(a.color==b.color&&a.weight==b.weight));
}
static BOOL dotMark(int kind){return kind==MARK_LEFT||kind==MARK_RIGHT;}
static int markerSide(int size,NumberMark mark){
 if(!mark.kind)return 0;
 int pixels=1+mark.weight+dotMark(mark.kind);
 return max(pixels,MulDiv(size,pixels,16));
}
static void drawMark(Surface *out,NumberMark mark,int band){
 int size=out->w,pad=max(1,(size+4)/9);
 int top=mark.kind==MARK_TOP?0:size-band;
 int left=mark.kind==MARK_RIGHT?size-pad-band:pad;
 int right=mark.kind==MARK_LEFT?pad+band:size-pad;
 DWORD r=GetRValue(mark.color),g=GetGValue(mark.color),b=GetBValue(mark.color);
 DWORD ink=0xff000000u|(r<<16)|(g<<8)|b;
 // Solid centre, with coverage only at the two ends of the bar / dot.
 // The centre always retains the exact user-selected RGB, including at 1 px.
 for(int y=0;y<band;y++)for(int x=left;x<right;x++){
  int edge=min(x-left,right-x-1);
  DWORD pixel=ink;
  if(band>1&&edge<band/2){
   unsigned samples=0;
   for(int v=1;v<8;v+=2)for(int u=1;u<8;u+=2){
    int dx=max(0,4*band-edge*8-u),dy=y*8+v-4*band;
    if(dx*dx+dy*dy<=16*band*band)samples++;
   }
   unsigned a=(samples*255+8)/16;
   pixel=(a<<24)|(((r*a+127)/255)<<16)|(((g*a+127)/255)<<8)|((b*a+127)/255);
  }
  out->bits[(top+y)*size+x]=pixel;
 }
}
static int numberGlyph(WCHAR c){
 return c>='0'&&c<='9'?c-'0':c=='.'?10:c=='-'?11:12;
}
// Average subpixel coverage in the destination pixel. A thin contrasting
// outline keeps the same foreground color readable on light and dark trays.
static BOOL numberPixels(Surface *out,int size,PCWSTR label,COLORREF color,NumberMark marker,IconUnit unit){
 int n=lstrlenW(label);
 if(size<12||size>NUMBER_MAX||n<1||n>4||(unsigned)unit>=IU_COUNT||
    (unsigned)marker.kind>=MARK_COUNT||(unsigned)marker.weight>=MARK_WEIGHTS||
    !makeDigits()||!surface(out,size,size))return FALSE;
 BYTE coverage[NUMBER_MAX*NUMBER_MAX]={0};
 int width=0,space=5;
 for(int j=0;j<n;j++)width+=numberGlyphs[numberGlyph(label[j])].width+(j?space:0);
 int mark=marker.kind,band=markerSide(size,marker);
 int pad=max(1,size/24),percent=cfg.tray.font.percent;
 int maxW=MulDiv(size-2*pad,percent,100);
 int w=min(maxW,max(1,MulDiv(width,maxW,glyphHeight)));
 int margin=n==3&&label[1]!='.'?max(2,size/8):max(1,size/10);
 // Use the outer margin first. At 16 px a two-pixel bar and its clear
 // separator leave the same 13 px for digits as the old single line.
 int gap=max(1,size/24);
 int top=mark==MARK_TOP?band+gap:0;
 int bottom=size-(mark&&mark!=MARK_TOP?band+gap:0);
 int available=min(bottom-top,size-2*margin-(mark?max(1,size/16):0));
 int h=max(1,MulDiv(available,percent,100));
 int xStart=(size-w)/2,yStart=top+(bottom-top-h)/2;
 if(unit!=IU_NONE&&label[0]!=L'-'){
  SIZE tag=unitSize(unit,size,percent);
  // One horizontal run, with a raised suffix after the final digit. Keep
  // a clear column between their ink bounds, even at the smallest tray DPI.
  int inset=size/32;
  top+=inset;bottom-=inset;
  int rise=max(1,tag.cy/2);
  w=min(w,size-2*inset-gap-tag.cx);
  int cap=n<=1?h:MulDiv(w,15,n*5);
  h=min(h,min(bottom-top-rise,max(tag.cy+1,cap)));
  xStart=(size-w-gap-tag.cx)/2;
  yStart=top+rise+(bottom-top-h-rise)/2;
  drawUnit(coverage,size,xStart+w+gap,yStart-rise,unit,tag);
 }
 int advance=0;
 for(int j=0;j<n;j++){
  const NumberGlyph *g=&numberGlyphs[numberGlyph(label[j])];
  int left=MulDiv(advance,w*16,width),right=MulDiv(advance+g->width,w*16,width);
  for(int y=0;y<h;y++)for(int x=left/16;x<(right+15)/16;x++){
   unsigned sum=0;
   for(int v=0;v<4;v++){
    int sy=(y*8+v*2+1)*glyphHeight/(h*8);
    for(int u=0;u<4;u++){
     int at=x*16+u*4+2-left;
     if(at>=0&&at<right-left)sum+=g->pixels[sy*64+at*g->width/(right-left)];
    }
   }
   int i=(yStart+y)*size+xStart+x;
   coverage[i]=(BYTE)min(255,coverage[i]+(sum+8)/16);
  }
  advance+=g->width+space;
 }
 // In a narrow cell the stem can cover only a fraction of a device
 // pixel. Raise partial coverage without expanding the glyph bounds.
 if(unit&&n>=2&&w<6*n){
  int boost=min(256,(6*n-w)*36);
  for(int y=yStart;y<yStart+h;y++)for(int x=xStart;x<xStart+w;x++){
   BYTE *a=&coverage[y*size+x];
   *a+=(BYTE)((*a*(255-*a)*boost+32768)>>16);
  }
 }
 int r=GetRValue(color),g=GetGValue(color),b=GetBValue(color);
 BOOL light=(r*3+g*6+b)<1100;
 GdiFlush();
 for(int y=0;y<size;y++)for(int x=0;x<size;x++){
  int i=y*size+x,a=coverage[i],nearby=0;
  if(cfg.tray.font.outline)for(int ty=max(0,y-1);ty<=min(size-1,y+1);ty++)
   for(int tx=max(0,x-1);tx<=min(size-1,x+1);tx++)nearby=max(nearby,coverage[ty*size+tx]);
  int edge=nearby*(255-a)*135/(255*255);
  int base=light?edge:0;
  out->bits[i]=((DWORD)(a+edge)<<24)|((base+(r*a+127)/255)<<16)|
               ((base+(g*a+127)/255)<<8)|(base+(b*a+127)/255);
 }
 if(band)drawMark(out,marker,band);
 return TRUE;
}
static HICON numberIcon(int size,PCWSTR text,COLORREF color,NumberMark marker,IconUnit unit){
 Surface pixels={0};
 if(!numberPixels(&pixels,size,text,color,marker,unit))return NULL;
 BYTE transparent[NUMBER_MAX*NUMBER_MAX/8]={0};
 int stride=((size+15)/16)*2;
 // The settings preview uses premultiplied BGRA for AlphaBlend.
 // Convert to straight alpha only at the HICON boundary, otherwise
 // DrawIconEx attenuates the antialiased edges a second time.
 for(int y=0;y<size;y++)for(int x=0;x<size;x++){
  DWORD *pixel=&pixels.bits[y*size+x],v=*pixel,a=v>>24;
  if(!a)transparent[y*stride+x/8]|=(BYTE)(0x80>>(x%8));
  else if(a<255){
   DWORD r=(((v>>16)&255)*255+a/2)/a;
   DWORD g=(((v>>8)&255)*255+a/2)/a;
   DWORD b=((v&255)*255+a/2)/a;
   *pixel=(a<<24)|(r<<16)|(g<<8)|b;
  }
 }
 HBITMAP mask=CreateBitmap(size,size,1,1,transparent);
 SelectObject(pixels.dc,pixels.original);
 ICONINFO info={.fIcon=TRUE,.hbmMask=mask,.hbmColor=pixels.bitmap};
 HICON icon=mask?CreateIconIndirect(&info):NULL;
 if(mask)DeleteObject(mask);dropSurface(&pixels);
 return icon;
}
