// Both inputs are already rendered at their native sizes. Interpolate the
// empty space between common blocks, never stretch text or graph pixels.
#define STRIP_DURATION 180
static int stripEase(int ms){
 int t=MulDiv(bound(ms,0,STRIP_DURATION),256,STRIP_DURATION);
 return (t*t*(768-2*t)+32768)>>16;
}
static int stripLerp(int a,int b,int t){return a+MulDiv(b-a,t,256);}
static BOOL matchingBlocks(const Surface *small,const Surface *full,BlockSpan *target){
 if(small->rows!=1||full->rows!=1||small->h!=full->h||
    small->fontSize!=full->fontSize||small->w>full->w||!small->blocks)return FALSE;
 int end=0;
 for(int k=0;k<small->blocks;k++){
  BlockSpan a=small->span[k],b;
  int j=0;
  while(j<full->blocks&&full->span[j].id!=a.id)j++;
  if(j==full->blocks)return FALSE;
  b=target[k]=full->span[j];
  if(a.width!=b.width||b.left-a.left<end)return FALSE;
  end=b.left-a.left;
 }
 return end<=full->w-small->w;
}
// Expand a gap from the taskbar edge, softly revealing the entering label
// next to the moving block. On a right-hand strip the reveal is mirrored.
static void revealGap(DWORD *dst,int width,const DWORD *old,int before,
                      const DWORD *next,int after,DWORD bg,int t,BOOL right){
 if(width<=0)return;
 // Leave a clear gutter beside the moving text. Taper the mask to zero
 // as the last few pixels enter, so the complete row is exact at rest.
 int remaining=after-width;
 int gutter=min(10,remaining),feather=min(32,remaining-gutter);
 int opacity=min(256,t+t/3);
 for(int i=0;i<width;i++){
  int x=right?width-1-i:i;
  DWORD back=i<before?old[right?before-1-i:i]:bg;
  DWORD front=next[right?after-1-i:i];
  int edge=width-i-gutter;
  int weight=opacity*bound(edge+32-feather,0,32)>>5;
  if(edge<=0)weight=0;
  dst[x]=mixPixels(back,front,weight);
 }
}
static BOOL stripFrame(Surface *frame,const Surface *small,const Surface *full,
                       int t,BOOL right,SIZE *size){
 if(!small->bits||!full->bits||t<0||t>256||
    !surface(frame,max(small->w,full->w),max(small->h,full->h)))return FALSE;
 int w=size->cx=stripLerp(small->w,full->w,t);
 int h=size->cy=stripLerp(small->h,full->h,t);
 GdiFlush();
 BlockSpan dst[BLOCKS],target[BLOCKS];
 if(matchingBlocks(small,full,target)){
  // Build once per frame. The following scanlines use the same few spans.
  for(int k=0;k<small->blocks;k++){
   dst[k]=small->span[k];
   dst[k].left=stripLerp(dst[k].left,target[k].left,t);
  }
  for(int y=0;y<h;y++){
   DWORD *out=frame->bits+y*frame->w;
   const DWORD *a=small->bits+y*small->w,*b=full->bits+y*full->w;
   int x=0,from=0,to=0;
   for(int k=0;k<small->blocks;k++){
    BlockSpan s=small->span[k],d=target[k];
    revealGap(out+x,dst[k].left-x,a+from,s.left-from,b+to,d.left-to,a[0],t,right);
    const DWORD *src=t<128?a+s.left:b+d.left;
    CopyMemory(out+dst[k].left,src,s.width*sizeof(DWORD));
    from=s.left+s.width;to=d.left+d.width;x=dst[k].left+s.width;
   }
   revealGap(out+x,w-x,a+from,small->w-from,b+to,full->w-to,a[0],t,right);
  }
 }else{
  // Different font sizes, a forced sensor or two lines may have no common
  // geometry. Dissolve premultiplied pixels at the same edge without scaling.
  int ax=right?small->w-w:0,bx=right?full->w-w:0;
  for(int y=0;y<h;y++){
   int ay=y+(small->h-h)/2,by=y+(full->h-h)/2;
   DWORD *out=frame->bits+y*frame->w;
   for(int x=0;x<w;x++){
    DWORD a=(unsigned)ay<small->h&&(unsigned)(x+ax)<small->w?small->bits[ay*small->w+x+ax]:0;
    DWORD b=(unsigned)by<full->h&&(unsigned)(x+bx)<full->w?full->bits[by*full->w+x+bx]:0;
    out[x]=mixPixels(a,b,t);
   }
  }
 }
 return TRUE;
}
