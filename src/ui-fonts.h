// Enumerate installed families only while settings are open. The list and the
// sample update together, without creating a font chooser dialog.
#define VISIBLE_FACES 8
#define ICON_LIST_Y 253
static BOOL iconFontPage(void){return ui.page==PG_ICONS&&ui.iconFonts;}
static BOOL pickingFont(void){return ui.page==PG_FONTS||iconFontPage();}
#define FIRST_FACE_Y ((iconFontPage()?ICON_LIST_Y:UI_Y)+43)
#define FACE_HEIGHT 41
static BOOL overFamilies(int x,int y){
 return x>=UI_X&&x<UI_X+UI_COL&&y>=FIRST_FACE_Y-7&&y<FIRST_FACE_Y+FACE_HEIGHT*VISIBLE_FACES+7;
}
static WCHAR (*families)[LF_FACESIZE];
static int familyCount,capacity;
static int fontCompare(const void *a,const void *b){return lstrcmpiW(a,b);}
static int CALLBACK enumFace(const LOGFONTW *f,const TEXTMETRICW *tm,DWORD type,LPARAM unused){
 PCWSTR name=f->lfFaceName;
 if(!*name || *name==L'@'||!(type&TRUETYPE_FONTTYPE)||f->lfCharSet==SYMBOL_CHARSET ||
    wcsstr(name,L"Emoji")||wcsstr(name,L"Icons")||wcsstr(name,L"Symbol")||wcsstr(name,L"MDL2")||
    wcsstr(name,L"Wingdings")||wcsstr(name,L"Webdings")||wcsstr(name,L"Marlett"))return 1;
 if(familyCount==capacity){
  int next=capacity?capacity*2:128;
  void *mem=realloc(families,(size_t)next*sizeof(*families));
  if(!mem)return 0;
  families=mem;capacity=next;
 }
 lstrcpynW(families[familyCount++],name,LF_FACESIZE);return 1;
}
static void freeFamilies(void){
 free(families);families=NULL;familyCount=capacity=0;
}
static void selectCurrentFace(void){
 PCWSTR current=iconFontPage()?cfg.tray.font.face:ui.fontScope==1?cfg.titleFace:cfg.face;
 ui.fontIndex=0;
 for(int i=0;i<familyCount;i++)if(!lstrcmpiW(current,families[i])){ui.fontIndex=i;break;}
 ui.fontTop=bound(ui.fontIndex-3,0,max(0,familyCount-VISIBLE_FACES));
 ui.wheel=ui.seekLength=0;
}
static void initFamilies(void){
 if(families)return;
 LOGFONTW lf={.lfCharSet=DEFAULT_CHARSET};
 HDC dc=GetDC(NULL);EnumFontFamiliesExW(dc,&lf,enumFace,0,0);ReleaseDC(NULL,dc);
 if(!familyCount)return;
 qsort(families,familyCount,sizeof(*families),fontCompare);
 int n=1;
 for(int i=1;i<familyCount;i++)if(lstrcmpiW(families[n-1],families[i])){
  if(i!=n)lstrcpyW(families[n],families[i]);n++;
 }
 familyCount=n;
 ui.fontScope=lstrcmpiW(cfg.titleFace,cfg.face)?2:0;
 selectCurrentFace();
}
static void copyFamily(WCHAR *out,PCWSTR name){
 lstrcpynW(out,name,LF_FACESIZE);
 eraseTail(out,LF_FACESIZE);
}
static void selectFace(int index,BOOL recenter){
 if(!familyCount)return;
 index=bound(index,0,familyCount-1);
 ui.fontIndex=index;
 if(recenter)ui.fontTop=bound(index-3,0,max(0,familyCount-VISIBLE_FACES));
 else if(index<ui.fontTop)ui.fontTop=index;
 else if(index>=ui.fontTop+VISIBLE_FACES)ui.fontTop=index-VISIBLE_FACES+1;
 if(iconFontPage())copyFamily(cfg.tray.font.face,families[index]);
 else{
  if(ui.fontScope!=1)copyFamily(cfg.face,families[index]);
  if(ui.fontScope!=2)copyFamily(cfg.titleFace,families[index]);
 }
 ui.focus=A_FAMILY+index-ui.fontTop;ui.notice[0]=0;
 invalidateUI();postRefresh();
}
static void typeFace(WCHAR c){
 if(c<32 || !familyCount)return;
 ULONGLONG t=GetTickCount64();
 if(t-ui.seekTime>1000||ui.seekLength>=LF_FACESIZE-1)ui.seekLength=0;
 ui.seekTime=t;ui.seek[ui.seekLength++]=c;ui.seek[ui.seekLength]=0;
 for(int j=0;j<familyCount;j++){
  if(!_wcsnicmp(families[j],ui.seek,ui.seekLength)){selectFace(j,TRUE);return;}
 }
 ui.seekLength=0;
}
static void fontScrollAt(int y){
 int idx=MulDiv(bound(y-FIRST_FACE_Y,0,FACE_HEIGHT*VISIBLE_FACES),max(0,familyCount-1),FACE_HEIGHT*VISIBLE_FACES);
 selectFace(idx,TRUE);
}
static const int weights[]={400,600,700,900};
static int weightId(int weight){return weight<500?0:weight<650?1:weight<800?2:3;}
static void familyList(int y){
 initFamilies();
 int x=UI_X,w=UI_COL;
 section(x,y,w,L"Шрифты Windows");
 WCHAR count[58];wsprintfW(count,L"%d из %d",familyCount?ui.fontIndex+1:0,familyCount);
 txt(U_SMALL,x+w-130,y,130,24,UI_SUB,count,DT_RIGHT);
 outline(x,y+36,w,FACE_HEIGHT*VISIBLE_FACES+14,9,UI_EDGE,UI_PANEL);
 for(int j=0;j<VISIBLE_FACES && j+ui.fontTop<familyCount;j++){
  int index=j+ui.fontTop,top=FIRST_FACE_Y+j*FACE_HEIGHT;
  BOOL selected=ui.fontIndex==index;
  if(selected||isHot(A_FAMILY+j))box(x+7,top,w-29,FACE_HEIGHT-2,6,selected?UI_ACCENT:UI_LIFT);
  txt(U_TEXT,x+19,top,w-163,FACE_HEIGHT-2,selected?UI_LIME:UI_FG,families[index],DT_LEFT);
  HFONT f=makeFont(families[index],16,400),old=ui.fonts[U_BIG];ui.fonts[U_BIG]=f;
  txt(U_BIG,x+w-141,top,105,FACE_HEIGHT-2,selected?UI_LIME:UI_SUB,iconFontPage()?L"63  49  100":L"FPS 144",DT_RIGHT);
  ui.fonts[U_BIG]=old;DeleteObject(f);hit(A_FAMILY+j,x+6,top,w-24,FACE_HEIGHT);
 }
 int track=FACE_HEIGHT*VISIBLE_FACES;
 int thumb=bound(track*VISIBLE_FACES/max(1,familyCount),25,track);
 int pos=MulDiv(ui.fontTop,track-thumb,max(1,familyCount-VISIBLE_FACES));
 box(x+w-13,FIRST_FACE_Y,5,track,3,UI_LIFT);
 box(x+w-13,FIRST_FACE_Y+pos,5,thumb,3,isHot(A_FONTTRACK)?UI_FG:UI_LOW);
 hit(A_FONTTRACK,x+w-20,FIRST_FACE_Y,20,track);
}
static void pageFonts(void){
 familyList(UI_Y);
 int x=UI_SECOND,w=UI_R-x,y=UI_Y;
 const WCHAR *modes[]={L"Вся строка",L"Подписи",L"Значения"};
 const WCHAR *names[]={L"Обычный",L"Средний",L"Жирный",L"Максимум"};
 section(x,y,w,L"Менять шрифт");segments(A_SCOPE,x,y+36,w,40,modes,3,ui.fontScope);
 lineText(U_MED,x,y+97,190,UI_FG,L"Подписи групп");
 txt(U_TEXT,x+177,y+97,w-177,24,UI_LIME,cfg.titleFace,DT_RIGHT);
 segments(A_TITLEWT,x,y+129,w,41,names,4,weightId(cfg.titleWeight));
 lineText(U_MED,x,y+190,167,UI_FG,L"Значения");
 txt(U_TEXT,x+161,y+190,w-161,24,UI_LIME,cfg.face,DT_RIGHT);
 segments(A_VALUEWT,x,y+222,w,41,names,4,weightId(cfg.valueWeight));
 hint(x,y+293,w,86,L"Прокрутите список, нажмите ↑ и ↓ или начните вводить название шрифта. Размер текста задаётся отдельно на вкладках «Панель задач» и «В игре».");
}
