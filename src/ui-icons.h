// An independent editor for numeric notification icons. All settings are
// part of the same draft as the taskbar and game, including color ranges.
static const COLORREF quickInks[]={
 RGB(245,247,252),RGB(142,237,182),RGB(123,209,255),RGB(209,171,255),
 RGB(254,152,196),RGB(255,111,108),RGB(255,197,86),RGB(227,235,121)};
#define ICON_STEP 40
#define ICON_AREA_END 656
static BOOL colorDialog(COLORREF *target){
 static COLORREF custom[16];
 CHOOSECOLORW choice={.lStructSize=sizeof choice,.hwndOwner=settings,.rgbResult=*target,
    .lpCustColors=custom,.Flags=CC_RGBINIT|CC_FULLOPEN};
 if(!ChooseColorW(&choice))return FALSE;
 *target=choice.rgbResult;return TRUE;
}
static void openIconSettings(int index){
 if(settings&&ui.modal){SetForegroundWindow(GetLastActivePopup(settings));return;}
 openSettings();if(!settings)return;
 if(index>=0&&index<TI_COUNT){ui.iconIndex=index;ui.iconFonts=FALSE;}
 showPage(PG_ICONS);invalidateUI();
}
static BOOL handleIconAction(int id){
 TrayOptions *t=&cfg.tray;
 IconStyle *style=&t->style[ui.iconIndex];
 if(id==A_PANEL_ENABLE){
  endTraySample();t->panel^=1;
 }else if(id==A_TRAY_ENABLE){
  t->enabled^=1;
  if(!t->selected&&t->enabled)t->selected=TI_TEMPS;
 }else if(id==A_MAIN_ICON)t->appIcon^=1;
 else if(id==A_ONLY_ICONS_GAME){
  endTraySample();t->panel=0;t->enabled=1;cfg.game.enabled=1;
  if(!t->selected)t->selected=TI_TEMPS;
  WCHAR key[72];shortcutName(key,cfg.game.modifiers,cfg.game.key);
  wsprintfW(ui.notice,L"Строка скрыта. В игре нажмите %s, чтобы показать оверлей.",key);
 }else if(id==A_ICON_VIEW||id==A_ICON_VIEW+1){
  ui.iconFonts=id==A_ICON_VIEW+1;
  if(ui.iconFonts){initFamilies();selectCurrentFace();}
 }else if(id==A_NUM_WINDOWS||id==A_NUM_RESET){
  NumberFont old=t->font;
  t->font=defaultNumberFont();
  if(id==A_NUM_WINDOWS){t->font.percent=old.percent;t->font.outline=old.outline;}
  selectCurrentFace();
 }else if(id==A_NUM_OUTLINE)t->font.outline^=1;
 else if(id>=A_NUM_WEIGHT&&id<A_NUM_WEIGHT+COUNT(weights))t->font.weight=weights[id-A_NUM_WEIGHT];
 else if(id>=A_MARK&&id<A_MARK+MARK_COUNT)style->mark=id-A_MARK;
 else if(id>=A_MARK_WEIGHT&&id<A_MARK_WEIGHT+MARK_WEIGHTS)t->markWeight[ui.iconIndex]=id-A_MARK_WEIGHT;
 else if(id==A_MARK_COLOR)colorDialog(&style->marker);
 else if(id==A_ICON_UNIT)t->units^=TI_BIT(ui.iconIndex);
 else if((id==A_TEMP_UNIT||id==A_TEMP_UNIT+1)&&(TI_TEMPS&TI_BIT(ui.iconIndex))){
  if(id==A_TEMP_UNIT)t->compactTemps&=~TI_BIT(ui.iconIndex);
  else t->compactTemps|=TI_BIT(ui.iconIndex);
 }
 else if(id>=A_ICON_PICK&&id<A_ICON_PICK+TI_COUNT)ui.iconIndex=id-A_ICON_PICK;
 else if(id>=A_ICON_TOGGLE&&id<A_ICON_TOGGLE+TI_COUNT){
  ui.iconIndex=id-A_ICON_TOGGLE;
  t->selected^=TI_BIT(ui.iconIndex);
  if(!t->selected)t->enabled=0;
  else if(t->selected&TI_BIT(ui.iconIndex))t->enabled=1;
 }else if(id>=A_TINT&&id<A_TINT+4){
  int mode=id-A_TINT;
  if(mode!=TINT_USAGE||percentMetric(ui.iconIndex)){
   style->mode=mode;
   style->hot=min(style->hot,maxThreshold(ui.iconIndex,mode));
   style->warm=min(style->warm,style->hot-1);
  }
 }else if(id==A_FIXED)colorDialog(&style->fixed);
 else if(id>=A_LEVEL&&id<A_LEVEL+3)colorDialog(&style->level[id-A_LEVEL]);
 else if(id>=A_SWATCH&&id<A_SWATCH+COUNT(quickInks))style->fixed=quickInks[id-A_SWATCH];
 else return FALSE;
 return TRUE;
}
static void makeIconSamples(void){
 int side=bound(sc(22),12,NUMBER_MAX);
 BOOL newFont=!sameNumberFont(&ui.iconFontCache,&cfg.tray.font);
 for(int i=0;i<TI_COUNT;i++){
  IconReading next=iconReading(i,&data);
  IconReading *old=&ui.readings[i];
  Surface *s=&ui.numbers[i];
  if(s->w!=side||lstrcmpW(old->digits,next.digits)||old->color!=next.color||old->unit!=next.unit||
     newFont||!sameMark(old->mark,next.mark))
   if(!numberPixels(s,side,next.digits,next.color,next.mark,next.unit))dropSurface(s);
  *old=next;
 }
 ui.iconFontCache=cfg.tray.font;
}
static void drawNumber(int i,int x,int y){
 Surface *s=&ui.numbers[i];
 if(s->dc)blendSample(s,sc(x),sc(y),s->w,s->h);
}
static void drawIconValues(void){
 makeIconSamples();
 const TrayOptions *t=&cfg.tray;
 int x=UI_X,w=UI_COL;
 // This single preview mirrors the taskbar density and uses the real readings.
 box(x,129,UI_R-x,62,9,UI_PANEL);
 txt(U_MED,x+20,129,218,62,UI_FG,L"Предпросмотр",DT_LEFT);
 txt(U_SMALL,x+168,129,264,62,t->enabled?UI_LIME:UI_SUB,
    t->enabled?L"Значки включены":L"Так будет после включения",DT_LEFT);
 int pos=UI_R-27;
 SYSTEMTIME clock;GetLocalTime(&clock);
 WCHAR time[16];wsprintfW(time,L"%02d:%02d",clock.wHour,clock.wMinute);
 txt(U_SM_BOLD,pos-57,129,57,62,UI_FG,time,DT_RIGHT);
 txt(U_ICON,pos-89,129,24,62,UI_FG,L"\uE767",DT_CENTER);
 txt(U_ICON,pos-119,129,24,62,UI_FG,L"\uE701",DT_CENTER);
 txt(U_SMALL,pos-175,129,48,62,UI_FG,L"РУС",DT_CENTER);
 pos-=209;
 BOOL any=FALSE;
 for(int i=TI_COUNT-1;i>=0;i--)if(t->selected&TI_BIT(i)){
  if(i==TI_GENERATED&&ui.readings[i].value<0)continue;
  drawNumber(i,pos,149);pos-=38;any=TRUE;
 }
 if((t->appIcon||!any)&&ni.hIcon){
  int saved=SaveDC(ui.dc);SetMapMode(ui.dc,MM_TEXT);
  DrawIconEx(ui.dc,sc(pos),sc(149),ni.hIcon,sc(22),sc(22),0,NULL,DI_NORMAL);
  RestoreDC(ui.dc,saved);pos-=38;
 }
 txt(U_ICON,pos-5,129,30,62,UI_SUB,L"\uE70E",DT_CENTER);
 if(ui.iconFonts)return;
 for(int i=0;i<TI_COUNT;i++){
  int top=ICON_LIST_Y+ICON_STEP*i;
  COLORREF base=i==ui.iconIndex?UI_ACCENT:isHot(A_ICON_PICK+i)||isHot(A_ICON_TOGGLE+i)?UI_CARD:UI_BG;
  box(x+9,top+3,31,32,0,base);
  drawNumber(i,x+13,top+8);
  int right=x+w-70,left=x+266;
  box(left,top+3,right-left,32,0,base);
  txt(U_SMALL,left,top,right-left,38,ui.readings[i].value<0?UI_LOW:UI_SUB,ui.readings[i].detail,DT_RIGHT);
 }
}
static void levelSwatch(int i,int x,int y,int w,COLORREF color,PCWSTR text){
 int id=A_LEVEL+i;
 outline(x,y,w,44,7,isHot(id)?UI_LIME:UI_EDGE,UI_CARD);
 box(x+13,y+11,22,22,5,color);
 txt(U_SM_BOLD,x+47,y,w-52,44,UI_FG,text,DT_LEFT);
 hit(id,x,y,w,44);
}
static void fontExamples(int x,int y,int w){
 // Draw at the actual Shell size on both themes. The values stay still so
 // a user comparing typefaces isn't distracted by changing measurements.
 int side=trayIconSide();
 int half=(w-12)/2;
 const WCHAR *examples[]={L"63",L"49",L"8",L"100",L"144"};
 const int metrics[]={TI_CPU_TEMP,TI_GPU_TEMP,TI_GPU,TI_RAM,TI_FPS};
 Metrics m={.cpuTemp=63,.gpuTemp=49};
 Surface out={0};
 int count=bound(sc(half-20)/(side+4),1,COUNT(examples));
 box(x,y,half,60,8,RGB(34,37,42));
 box(x+half+12,y,half,60,8,RGB(235,238,244));
 for(int j=0;j<count;j++){
  int i=metrics[j];
  const IconStyle *style=&cfg.tray.style[i];
  COLORREF ink=readingColor(style,&m,_wtoi(examples[j]));
  if(!numberPixels(&out,side,examples[j],ink,numberMark(i),activeUnit(i)))continue;
  for(int k=0;k<2;k++){
   int left=x+k*(half+12)+10+(2*j+1)*(half-20)/(2*count);
   blendSample(&out,sc(left)-side/2,sc(y+30)-side/2,side,side);
  }
 }
 dropSurface(&out);
}
static void pageNumberFont(void){
 familyList(ICON_LIST_Y);
 int x=UI_SECOND,w=UI_COL;
 NumberFont *font=&cfg.tray.font;
 const WCHAR *names[]={L"Обычный",L"Средний",L"Жирный",L"Максимум"};
 section(x,ICON_LIST_Y,w,L"Общий шрифт значков");
 txt(U_TEXT,x+220,ICON_LIST_Y,w-220,24,UI_LIME,font->face,DT_RIGHT);
 segments(A_NUM_WEIGHT,x,289,w,40,names,COUNT(names),weightId(font->weight));
 slider(A_NUM_SIZE,x,348,w,L"Размер цифр",&font->percent,70,100,L"%");
 if(isHot(A_NUM_OUTLINE))box(x-7,410,w+14,38,6,UI_CARD);
 txt(U_TEXT,x,410,w-64,38,UI_FG,L"Контрастный контур",DT_LEFT);
 sw(A_NUM_OUTLINE,x+w-36,419,font->outline);hit(A_NUM_OUTLINE,x-7,410,w+14,38);
 rule(x,464,w);
 section(x,483,w,L"Образцы в масштабе 1:1");
 fontExamples(x,522,w);
 button(A_NUM_WINDOWS,x,604,180,38,L"Шрифт Windows",FALSE);
 if(font->percent!=100||!font->outline)
  button(A_NUM_RESET,x+w-208,604,208,38,L"Сбросить вид цифр",FALSE);
 else txt(U_SMALL,x+194,604,w-194,38,UI_SUB,NUMBER_SYSTEM_FACE,DT_LEFT);
 hint(UI_X,654,UI_COL,46,L"Крутите колесо мыши, нажимайте ↑ и ↓ или введите название.");
 hint(x,654,w,46,L"Шрифт строки можно изменить в разделе «Оформление».");
}
// Identical readings make the thickness choices comparable even if a real
// sensor is unavailable, the game is idle, or the live value changes.
static IconReading iconExample(int i){
 Metrics m=example(TRUE);
 IconReading sample=iconReading(i,&m);
 if(i==TI_FPS||i==TI_GENERATED){
  sample.value=i==TI_FPS?m.fps:m.generated;
  wsprintfW(sample.digits,L"%d",sample.value);
  sample.color=readingColor(&cfg.tray.style[i],&m,sample.value);
 }
 sample.unit=activeUnit(i);
 return sample;
}
// Keep the background identical across sizes. Otherwise the selection
// highlight changes the apparent contrast of the selected marker.
static void drawIconExample(Surface *stamp,const IconReading *sample,int side,int x,int y){
 if(!numberPixels(stamp,side,sample->digits,sample->color,sample->mark,sample->unit))return;
 int draw=min(side,sc(28));
 box(x-15,y-15,30,30,5,RGB(34,37,42));
 blendSample(stamp,sc(x)-draw/2,sc(y)-draw/2,draw,draw);
}
static void markWeights(int i,int x,int y,int w){
 static const WCHAR *bars[]={L"Тонкая",L"Средняя",L"Толстая"};
 static const WCHAR *dots[]={L"Малая",L"Средняя",L"Большая"};
 IconReading sample=iconExample(i);
 int side=trayIconSide(),selected=sample.mark.weight;
 Surface stamp={0};
 box(x,y,w,42,7,UI_DARK);
 for(int j=0;j<MARK_WEIGHTS;j++){
  int left=x+w*j/MARK_WEIGHTS,right=x+w*(j+1)/MARK_WEIGHTS;
  int id=A_MARK_WEIGHT+j,cx=(left+right)/2;
  if(j==selected||isHot(id))box(left+3,y+3,right-left-6,36,5,j==selected?UI_ACCENT:UI_CARD);
  sample.mark.weight=j;
  drawIconExample(&stamp,&sample,side,cx-40,y+21);
  txt(U_SM_BOLD,cx-17,y,92,42,j==selected?UI_LIME:UI_SUB,
      dotMark(sample.mark.kind)?dots[j]:bars[j],DT_LEFT);
  hit(id,left,y,right-left,42);
 }
 dropSurface(&stamp);
}
static void unitSwitch(int i,int x,int y,int w){
 IconUnit unit=activeUnit(i);
 if(isHot(A_ICON_UNIT))box(x-7,y,w+14,58,8,UI_CARD);
 BOOL temperature=(TI_TEMPS&TI_BIT(i))&&unit;
 hit(A_ICON_UNIT,x-7,y,w+14,58);
 WCHAR label[64];wsprintfW(label,L"Единица измерения  ·  %s",unitNames[preferredUnit(i)].text);
 int width=temperature?w-320:w-212;
 txt(U_TEXT,x,y+1,width,27,UI_FG,temperature?L"Единица измерения":label,DT_LEFT);
 txt(U_SMALL,x,y+27,width,26,UI_SUB,L"Справа от числа, вверху",DT_LEFT);
 if(temperature){
  const WCHAR *modes[]={unitNames[metricUnit(i)].text,L"°"};
  segments(A_TEMP_UNIT,x+w-152,y+10,94,38,modes,2,unit==IU_DEGREE);
 }
 if(!cfg.tray.style[i].mark){
  IconReading sample=iconExample(i);
  int sampleX=x+w-(temperature?189:81),size=trayIconSide();
  txt(U_SMALL,sampleX-129,y,100,58,UI_SUB,size<=sc(28)?L"Образец 1:1":L"Образец",DT_RIGHT);
  Surface stamp={0};
  drawIconExample(&stamp,&sample,size,sampleX,y+29);
  dropSurface(&stamp);
 }
 sw(A_ICON_UNIT,x+w-36,y+19,unit!=IU_NONE);
}
static void pageIcons(void){
 TrayOptions *t=&cfg.tray;
 modeSwitch(A_TRAY_ENABLE,74,L"Значки в трее",t->enabled);
 button(A_ONLY_ICONS_GAME,UI_R-220,74,220,38,L"Только значки и игра",FALSE);
 int right=UI_R-252;
 if(isHot(A_MAIN_ICON))box(right-231,74,238,38,6,UI_CARD);
 txt(U_TEXT,right-231,74,180,38,UI_FG,L"Значок TinyTray",DT_RIGHT);
 sw(A_MAIN_ICON,right-36,83,t->appIcon);hit(A_MAIN_ICON,right-231,74,238,38);
 int x=UI_X,w=UI_COL;
 const WCHAR *tabs[]={L"Показатели",L"Шрифт и размер"};
 segments(A_ICON_VIEW,x,204,332,38,tabs,2,ui.iconFonts);
 if(ui.iconFonts){pageNumberFont();drawIconValues();return;}
 for(int i=0;i<TI_COUNT;i++){
  int top=ICON_LIST_Y+ICON_STEP*i,id=A_ICON_PICK+i;
  BOOL selected=ui.iconIndex==i,on=(t->selected&TI_BIT(i))!=0;
  if(selected||isHot(id)||isHot(A_ICON_TOGGLE+i))
   box(x,top,w,38,7,selected?UI_ACCENT:UI_CARD);
  txt(U_TEXT,x+49,top,216,38,selected?UI_LIME:UI_FG,metricNames[i],DT_LEFT);
  sw(A_ICON_TOGGLE+i,x+w-47,top+9,on);
  hit(id,x,top,w-61,38);hit(A_ICON_TOGGLE+i,x+w-61,top,61,38);
 }
 x=UI_SECOND;
 int i=ui.iconIndex;
 IconStyle *s=&t->style[i];
 section(x,211,w,metricNames[i]);
 const WCHAR *modes[]={L"Вручную",L"По °C CPU",L"По °C GPU",L"По нагрузке"};
 BOOL source=(i==TI_FPS||i==TI_GENERATED||i==TI_CPU_TEMP||i==TI_GPU_TEMP);
 if(source&&metricValue(i,&data)<0)button(A_GO_INPUT,x+w-182,205,182,35,L"Проверить источник",FALSE);
 else txt(U_SMALL,x+w-159,211,159,24,UI_SUB,L"Цвет цифр",DT_RIGHT);
 segments(A_TINT,x,253,w,39,modes,percentMetric(i)?4:3,s->mode);
 if(s->mode==TINT_FIXED){
  lineText(U_TEXT,x,316,w,UI_FG,L"Постоянный цвет");
  for(int j=0;j<COUNT(quickInks);j++){
   int a=x+j*43,key=A_SWATCH+j;
   if(s->fixed==quickInks[j]||isHot(key))
    outline(a,351,36,36,9,s->fixed==quickInks[j]?UI_FG:UI_LOW,UI_BG);
   box(a+5,356,26,26,6,quickInks[j]);hit(key,a,350,37,38);
  }
  outline(x+w-157,350,157,38,7,isHot(A_FIXED)?UI_LIME:UI_EDGE,UI_CARD);
  box(x+w-145,359,20,20,5,s->fixed);
  txt(U_SM_BOLD,x+w-113,350,106,38,UI_FG,L"Свой цвет…",DT_LEFT);
  hit(A_FIXED,x+w-157,350,157,38);
  hint(x,414,w,56,L"Для автоматической окраски выберите датчик температуры. Пороги и цвета можно задать отдельно для каждого значка.");
 }else{
  BOOL load=s->mode==TINT_USAGE;PCWSTR unit=load?L"%":L" °C";
  int maximum=maxThreshold(i,s->mode);
  slider(A_WARM,x,298,w,L"Первый порог",&s->warm,1,maximum,unit);
  slider(A_HOT,x,352,w,L"Второй порог",&s->hot,1,maximum,unit);
  int sw=(w-20)/3;
  WCHAR labels[3][32];
  wsprintfW(labels[0],L"до %d%s",s->warm,unit);
  if(s->warm+1==s->hot)wsprintfW(labels[1],L"%d%s",s->warm,unit);
  else wsprintfW(labels[1],L"%d–%d%s",s->warm,s->hot-1,unit);
  wsprintfW(labels[2],L"от %d%s",s->hot,unit);
  for(int j=0;j<3;j++)levelSwatch(j,x+j*(sw+10),409,sw,s->level[j],labels[j]);
  BOOL missing=(s->mode==TINT_CPU&&data.cpuTemp<0)||(s->mode==TINT_GPU&&data.gpuTemp<0);
  lineText(U_SMALL,x,459,w,missing?UI_WARN:UI_SUB,
    missing?L"Нет данных температуры. Используется постоянный цвет.":L"Нажмите на диапазон, чтобы выбрать цвет.");
 }
 rule(x,491,w);
 section(x,506,w,L"Метка датчика");
 if(s->mark){
  txt(U_SMALL,x+168,506,w-344,24,UI_SUB,trayIconSide()<=sc(28)?L"Образцы 1:1":L"Образцы",DT_LEFT);
  outline(x+w-157,499,157,36,7,isHot(A_MARK_COLOR)?UI_LIME:UI_EDGE,UI_CARD);
  box(x+w-145,507,20,20,5,s->marker);
  txt(U_SM_BOLD,x+w-113,499,106,36,UI_FG,L"Цвет метки…",DT_LEFT);
  hit(A_MARK_COLOR,x+w-157,499,157,36);
 }
 const WCHAR *positions[]={L"Нет",L"Сверху",L"Снизу",L"•  Слева",L"Справа  •"};
 segments(A_MARK,x,541,w,38,positions,COUNT(positions),s->mark);
 if(s->mark)markWeights(i,x,584,w);
 else hint(x,590,w,43,L"Полоска или точка поможет отличить показатели, даже если цвет цифр совпадает.");
 rule(x,634,w);
 unitSwitch(i,x,638,w);
 drawIconValues();
 hint(UI_X,667,UI_COL+32,30,t->appIcon?
  L"Чтобы видеть значок у часов, перетащите его из меню под стрелкой.":
  L"Когда чисел нет, обычный значок TinyTray возвращается.");
}
