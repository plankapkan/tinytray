// An auto-hidden taskbar moves its children through the edge of the screen.
// During that motion, use one stationary, click-through window. At the end
// give the full strip back to the clickable Explorer child.
#include "strip-motion.h"
#define TIMER_STRIP 6
typedef struct {
 BOOL paired,expanded,running,right;
 int phase,depth,bottom,height;
 U64 last;
 POINT dock,large,small;
 Surface frame;
} TrayMotion;
static TrayMotion motion;
static BOOL motionTicking(void){return motion.running;}
static void stopMotion(void){
 if(motion.running&&host)KillTimer(host,TIMER_STRIP);
 motion.running=FALSE;
 dropSurface(&motion.frame);
}
static void resetMotion(void){
 stopMotion();motion=(TrayMotion){0};
}
static void hidePanel(void){
 if(panel&&IsWindowVisible(panel))ShowWindow(panel,SW_HIDE);
}
static BOOL showPanel(POINT pt){
 if(!panel||!picture.dc)return FALSE;
 SIZE size={picture.w,picture.h};
 POINT src={0};
 BLENDFUNCTION blendFn={AC_SRC_OVER,0,255,AC_SRC_ALPHA};
 if(!SetWindowPos(panel,HWND_TOP,pt.x,pt.y,size.cx,size.cy,SWP_NOACTIVATE))return FALSE;
 BOOL ok=UpdateLayeredWindow(panel,NULL,NULL,&size,picture.dc,&src,0,&blendFn,ULW_ALPHA);
 SetPropW(host,L"TinyTray.Paint",(HANDLE)(INT_PTR)(ok?1:-((int)GetLastError())));
 if(ok&&!IsWindowVisible(panel))ok=SetWindowPos(panel,HWND_TOP,0,0,0,0,
    SWP_NOACTIVATE|SWP_SHOWWINDOW|SWP_NOMOVE|SWP_NOSIZE);
 return ok;
}
static int exposedHeight(RECT barRect,int bottom){
 return IsWindowVisible(bar)?bound(bottom-barRect.top,0,barRect.bottom-barRect.top):0;
}
static BOOL animateStrips(void){
 BOOL enabled=TRUE;
 SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&enabled,0);
 return enabled;
}
static void setMotionTarget(int depth,U64 now,BOOL animate){
 int end=motion.height;
 BOOL expand=depth>4&&(depth==end||!motion.paired||
                       depth>motion.depth||(depth==motion.depth&&motion.expanded));
 if(motion.running){
  int delta=(int)min(now-motion.last,(U64)STRIP_DURATION);
  motion.phase=bound(motion.phase+(motion.expanded?delta:-delta),0,STRIP_DURATION);
 }
 motion.last=now;motion.depth=depth;motion.expanded=expand;
 int goal=expand?STRIP_DURATION:0;
 if(!motion.paired||!animate)motion.phase=goal;
 motion.paired=TRUE;
 if(motion.phase==goal)stopMotion();
 else if(!motion.running){
  motion.running=!!SetTimer(host,TIMER_STRIP,15,NULL);
  if(!motion.running)motion.phase=goal;
 }
}
static BOOL drawPairedStrip(void){
 // Submit the replacement before hiding the outgoing window. In particular
 // there must never be a blank frame while Explorer is still sliding.
 if(motion.phase==STRIP_DURATION&&motion.depth==motion.height&&showPanel(motion.dock)){
  hideAlertView();return TRUE;
 }
 BOOL ok;
 if(motion.phase==0)ok=showAlertAt(motion.small);
 else if(motion.phase==STRIP_DURATION)
  ok=showAlertPixels(motion.large,&picture,(SIZE){picture.w,picture.h});
 else{
  int t=stripEase(motion.phase);
  SIZE size;
  if(!stripFrame(&motion.frame,&alertView.pixels,&picture,t,motion.right,&size))return FALSE;
  POINT p={stripLerp(motion.small.x,motion.large.x,t),stripLerp(motion.small.y,motion.large.y,t)};
  ok=showAlertPixels(p,&motion.frame,size);
 }
 if(ok)hidePanel();
 return ok;
}
static void motionTick(void){
 if(!motion.running)return;
 RECT r;
 if(!panel||!wantPanel()||!activeAlertBits()||alertDemo||traySample||
    !GetWindowRect(bar,&r)||r.bottom-r.top!=motion.height||
    motion.large.x!=r.left+motion.dock.x){
  resetMotion();postRefresh();return;
 }
 setMotionTarget(exposedHeight(r,motion.bottom),GetTickCount64(),TRUE);
 if(!drawPairedStrip()){resetMotion();postRefresh();return;}
 if(!motion.running&&gameWindow)updateGame(GetForegroundWindow(),FALSE);
}
static BOOL preparePanel(Slot area,POINT *pos){
 Metrics sample;if(traySample)sample=example(FALSE);
 if(!prepare(traySample?&sample:&data,&picture,area))return FALSE;
 *pos=trayPoint(area,picture.w,picture.h);return TRUE;
}
static void syncStrips(void){
 RECT r={0};
 int bottom=GetSystemMetrics(SM_CYSCREEN);
 BOOL attached=panel&&wantPanel()&&GetWindowRect(bar,&r)&&r.bottom>4;
 int depth=attached?exposedHeight(r,bottom):0;
 BOOL visible=depth>4;
 BOOL alert=activeAlertBits()||alertDemo;
 BOOL bottomAlert=alert&&!alertDemo&&!traySample&&cfg.alerts.place!=ALERT_TOP;
 Slot area={0};
 if(attached&&(visible||bottomAlert))area=slot();
 BOOL pair=attached&&bottomAlert&&(!!area.alignRight==(cfg.alerts.place==ALERT_RIGHT));
 if(pair){
  int height=r.bottom-r.top;
  if(motion.paired&&(motion.right!=area.alignRight||motion.height!=height||motion.bottom!=bottom))resetMotion();
  motion.height=height;motion.bottom=bottom;motion.right=area.alignRight;
  BOOL animate=motion.running;
  if(motion.paired&&!animate&&((visible&&!motion.expanded)||(depth<height&&motion.expanded)))
   animate=animateStrips();
  setMotionTarget(depth,GetTickCount64(),animate);
  BOOL ready=TRUE;
  if(motion.expanded||motion.running){
   ready=preparePanel(area,&motion.dock);
   motion.large=(POINT){r.left+motion.dock.x,bottom-height+motion.dock.y};
  }
  if(!motion.expanded||motion.running)ready=ready&&prepareAlertView(&motion.small);
  if(ready&&drawPairedStrip())return;
 }
 if(motion.paired)resetMotion();
 // A normal strip always wins a collision with an automatic alert.
 // Manual samples and non-overlapping positions remain independent.
 POINT pos,pt;
 BOOL normal=visible&&preparePanel(area,&pt);
 BOOL prepared=alert&&prepareAlertView(&pos);
 BOOL hit=FALSE;
 if(normal&&prepared){
  RECT row={r.left+pt.x,r.top+pt.y,r.left+pt.x+picture.w,r.top+pt.y+picture.h};
  RECT popup={pos.x,pos.y,pos.x+alertView.pixels.w,pos.y+alertView.pixels.h},overlap;
  hit=IntersectRect(&overlap,&row,&popup);
 }
 BOOL shown=normal&&(!hit||!alertDemo)&&showPanel(pt);
 if(prepared&&(!hit||!shown)){
  if(!showAlertAt(pos))closeAlertView();
 }else if(alertView.hwnd||alertView.pixels.dc)closeAlertView();
 if(!shown)hidePanel();
}
