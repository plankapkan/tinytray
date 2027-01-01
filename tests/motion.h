// Compare the visible crop, not the scratch surface's (larger) row stride.
static void checkMotionPixels(Surface *from,Surface *to,BOOL shared){
 BlockSpan target[BLOCKS];Surface frame={0};
 CHECK(matchingBlocks(from,to,target)==shared);
 U64 before=fingerprint(from),after=fingerprint(to);
 const int stops[]={0,1,16,63,91,127,128,165,218,254,255,256};
 for(int side=0;side<2;side++){
  for(int j=0;j<COUNT(stops);j++){
   int t=stops[j];SIZE size;
   CHECK(stripFrame(&frame,from,to,t,side,&size));
   int w=size.cx,h=size.cy;
   CHECK(w>0&&w<=frame.w&&h>0&&h<=frame.h);
   if(t==0||t==256){
    Surface *exact=t?to:from;CHECK(w==exact->w&&h==exact->h);
    for(int y=0;y<h;y++)
     CHECK(!memcmp(frame.bits+y*frame.w,exact->bits+y*w,w*sizeof(DWORD)));
   }
   for(int y=0;y<h;y++){
    DWORD *row=frame.bits+y*frame.w;
    for(int x=0;x<w;x++){
     DWORD p=row[x],a=p>>24;
     CHECK((p&255)<=a&&((p>>8)&255)<=a&&((p>>16)&255)<=a);
    }
    if(shared)for(int k=0;k<from->blocks;k++){
     BlockSpan a=from->span[k],b=target[k];
     int x=stripLerp(a.left,b.left,t);
     CHECK(x>=0&&x+a.width<=w);
     CHECK(!memcmp(row+x,from->bits+y*from->w+a.left,a.width*sizeof(DWORD)));
    }
   }
  }
 }
 CHECK(before==fingerprint(from)&&after==fingerprint(to));dropSurface(&frame);
}
static void motionExample(void){
 Metrics m=example(FALSE);m.fps=0;m.gpu=96;
 Surface small={0},large={0},frame={0},sheet={0};
 cfg=preset(0);cfg.opacity=0;cfg.alerts.onlyBlocks=TRUE;cfg.lines=1;
 cfg.plots[PLOT_GPU].enabled=cfg.plots[PLOT_RAM].enabled=1;
 RECT screen={0,0,3440,1440};Slot slot={10,1340,51,0};
 CHECK(prepare(&m,&large,slot)&&prepareAlert(&m,TI_BIT(TI_GPU),&small,screen,slot));
 CHECK(large.blocks==3&&small.blocks==1);
 int times[]={0,45,90,135,180},step=large.h+22;
 CHECK(surface(&sheet,large.w+28,step*COUNT(times)));
 BLENDFUNCTION bf={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
 for(int side=0;side<2;side++){
  fill(sheet.dc,0,0,sheet.w,sheet.h,UI_BG);
  for(int k=0;k<COUNT(times);k++){
   int t=stripEase(times[k]);SIZE size;
   CHECK(stripFrame(&frame,&small,&large,t,side,&size));
   int x=side?sheet.w-14-size.cx:14;
   CHECK(AlphaBlend(sheet.dc,x,k*step+11,size.cx,size.cy,frame.dc,0,0,size.cx,size.cy,bf));
   if(k)fill(sheet.dc,0,k*step,sheet.w,1,UI_EDGE);
  }
  GdiFlush();bmp(&sheet,side?L"previews\\transition-right.bmp":L"previews\\transition-left.bmp");
 }
 // Measure only compositing. One reusable DIB serves the entire transition.
 LARGE_INTEGER frequency,start,finish;SIZE pixels;
 HBITMAP buffer=frame.bitmap;
 CHECK(QueryPerformanceFrequency(&frequency)&&QueryPerformanceCounter(&start));
 for(int i=0;i<240;i++)
  CHECK(stripFrame(&frame,&small,&large,stripEase(i%13*15),i%2,&pixels)&&frame.bitmap==buffer);
 CHECK(QueryPerformanceCounter(&finish));
 printf("Stationary alert: %d to %d px, %.3f ms/frame for compositing only (240 frames, one DIB)\n",
   small.w,large.w,(finish.QuadPart-start.QuadPart)*1000.0/(frequency.QuadPart*240.0));
 dropSurface(&sheet);dropSurface(&frame);dropSurface(&large);dropSurface(&small);
}
static void testMotion(void){
 Config saved=cfg;Metrics m=example(TRUE);
 CHECK(stripEase(-1)==0&&stripEase(STRIP_DURATION+1)==256);
 for(int ms=1;ms<=STRIP_DURATION;ms++)CHECK(stripEase(ms)>=stripEase(ms-1));
 CHECK(stripEase(STRIP_DURATION/2)==128);
 // Windows' reduced-motion path must never allocate a frame or run a timer.
 motion.height=53;setMotionTarget(2,1,FALSE);CHECK(!motion.running&&!motion.expanded&&!motion.phase);
 setMotionTarget(24,2,FALSE);CHECK(!motion.running&&motion.expanded&&motion.phase==STRIP_DURATION);
 setMotionTarget(2,3,FALSE);CHECK(!motion.running&&!motion.expanded&&!motion.frame.dc);resetMotion();
 DWORD objects=GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS);
 Surface small={0},large={0};
 const unsigned sensors[]={TI_BIT(TI_FPS),TI_BIT(TI_CPU),TI_BIT(TI_GPU),TI_BIT(TI_RAM)};
 const int opacity[]={0,76,100};
 RECT screen={0,0,3440,1440};Slot slot={10,2210,51,0};
 for(int pass=0;pass<COUNT(opacity);pass++){
  cfg=preset(0);cfg.opacity=opacity[pass];cfg.alerts.onlyBlocks=TRUE;cfg.lines=1;
  cfg.plots[PLOT_GPU].enabled=cfg.plots[PLOT_RAM].enabled=1;
  if(pass==1)for(int k=0;k<BLOCKS;k++)cfg.order[k]=BLOCKS-1-k;
  if(pass==2){cfg.show[O_SEP]=0;cfg.textOpacity=62;}
  Config before=cfg;
  CHECK(prepare(&m,&large,slot)&&large.blocks==BLOCKS);
  for(int mask=1;mask<(1<<BLOCKS);mask++){
   unsigned causes=0;
   for(int j=0;j<BLOCKS;j++)if(mask&(1<<j))causes|=sensors[j];
   CHECK(prepareAlert(&m,causes,&small,screen,slot));
   checkMotionPixels(&small,&large,TRUE);
   CHECK(!memcmp(&before,&cfg,sizeof cfg));
  }
  slot.right=525;cfg.lines=2;
  CHECK(prepare(&m,&large,slot)&&large.rows==2);
  CHECK(prepareAlert(&m,TI_BIT(TI_GPU),&small,screen,slot)&&small.rows==1);
  checkMotionPixels(&small,&large,FALSE);checkMotionPixels(&large,&small,FALSE);
  slot.right=2210;
 }
 dropSurface(&small);dropSurface(&large);motionExample();cfg=saved;
 CHECK(GetGuiResources(GetCurrentProcess(),GR_GDIOBJECTS)<=objects);
 puts("Taskbar transition: both anchors, 15 subsets, reordered, transparent, two rows, exact common glyphs and reduced motion OK");
}
