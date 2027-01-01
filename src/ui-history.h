// An explicit Save is the only point where a trial replaces the user's profile.
// Backup first, so that a registry failure can never strand a user on a preset.
static const WCHAR historyName[]=L"StyleHistory";
static BOOL readHistory(void){
 if(ui.historyLoaded)return !ui.historyError;
 ui.historyLoaded=TRUE;ui.historyError=FALSE;
 DWORD n=sizeof ui.history;
 StyleHistory h={0};
 LSTATUS rc=RegGetValueW(HKEY_CURRENT_USER,regPath,historyName,RRF_RT_REG_BINARY,NULL,&h,&n);
 if(rc==ERROR_FILE_NOT_FOUND||rc==ERROR_PATH_NOT_FOUND){ui.history=(StyleHistory){0};return TRUE;}
 // Each release saves a fixed array of timestamp/profile pairs. Decode
 // the old stride before expanding the entries into the current structure.
 DWORD size=n==sizeof(int)+HISTORY_COUNT*(sizeof(FILETIME)+V7_SIZE)?V7_SIZE:
            n==sizeof(int)+HISTORY_COUNT*(sizeof(FILETIME)+V8_SIZE)?V8_SIZE:
            n==sizeof(int)+HISTORY_COUNT*(sizeof(FILETIME)+V9_SIZE)?V9_SIZE:
            n==sizeof(int)+HISTORY_COUNT*(sizeof(FILETIME)+V10_SIZE)?V10_SIZE:
            n==sizeof(int)+HISTORY_COUNT*(sizeof(FILETIME)+V11_SIZE)?V11_SIZE:0;
 if(rc==ERROR_SUCCESS&&size&&
    h.count>=0&&h.count<=HISTORY_COUNT){
  StyleHistory expanded={.count=h.count};
  for(int i=0;i<h.count;i++){
   const BYTE *entry=(const BYTE*)&h+sizeof(int)+i*(sizeof(FILETIME)+size);
   memcpy(&expanded.items[i].time,entry,sizeof(FILETIME));
   memcpy(&expanded.items[i].config,entry+sizeof(FILETIME),size);
   if(!decodeConfig(&expanded.items[i].config,size,FALSE))rc=ERROR_INVALID_DATA;
  }
  h=expanded;n=sizeof h;
 }
 BOOL ok=rc==ERROR_SUCCESS&&n==sizeof h&&h.count>=0&&h.count<=HISTORY_COUNT;
 for(int i=0;ok&&i<h.count;i++)ok=valid(&h.items[i].config);
 if(!ok){ui.historyError=TRUE;ui.history=(StyleHistory){0};return FALSE;}
 ui.history=h;return TRUE;
}
static void remember(StyleHistory *h,const Config *value){
 Config c=cleanProfile(value);
 int i=0;
 while(i<h->count&&memcmp(&c,&h->items[i].config,sizeof c))i++;
 if(i==h->count&&h->count<HISTORY_COUNT)h->count++;
 i=min(i,HISTORY_COUNT-1);
 if(i)memmove(h->items+1,h->items,i*sizeof(h->items[0]));
 h->items[0].config=c;GetSystemTimeAsFileTime(&h->items[0].time);
}
static BOOL saveRollbackPoint(void){
 ui.historyWritten=FALSE;
 if(!ui.trying)return TRUE;
 if(!readHistory()||!valid(&ui.before)||!valid(&ui.personal))return FALSE;
 Config c=cleanProfile(&cfg),saved=cleanProfile(&ui.before),custom=cleanProfile(&ui.personal);
 StyleHistory h=ui.history;
 if(memcmp(&c,&saved,sizeof c))remember(&h,&saved);
 if(memcmp(&c,&custom,sizeof c)&&memcmp(&custom,&saved,sizeof custom))remember(&h,&custom);
 if(!memcmp(&h,&ui.history,sizeof h))return TRUE;
 if(RegSetKeyValueW(HKEY_CURRENT_USER,regPath,historyName,REG_BINARY,&h,sizeof h)!=ERROR_SUCCESS)return FALSE;
 ui.previousHistory=ui.history;ui.historyWritten=TRUE;ui.history=h;return TRUE;
}
static BOOL revertHistory(void){
 if(!ui.historyWritten)return TRUE;
 if(RegSetKeyValueW(HKEY_CURRENT_USER,regPath,historyName,REG_BINARY,&ui.previousHistory,sizeof ui.previousHistory)!=ERROR_SUCCESS){
  ui.historyLoaded=FALSE;return FALSE;
 }
 ui.historyWritten=FALSE;ui.history=ui.previousHistory;return TRUE;
}
static Config styleConfig(int index){
 Config c=preset(index);
 const Config *base=&cfg;
 // Styles do not change the shortcut, monitor placement or data source.
 c.game=base->game;c.tray=base->tray;c.alerts=base->alerts;
 c.side=base->side;c.dx=base->dx;c.dy=base->dy;c.lines=base->lines;c.limit=base->limit;
 c.period=base->period;c.quality=base->quality;c.selection=base->selection;
 lstrcpynW(c.application,base->application,COUNT(c.application));
 return c;
}
static void changeProfile(Config c){
 cfg=c;if(c.limit)ui.manualWidth=c.limit;ui.selected=cfg.order[0];
 ui.fontScope=lstrcmpiW(cfg.face,cfg.titleFace)?2:0;selectCurrentFace();
}
static void tryProfile(Config c,int id){
 if(!ui.trying){ui.personal=cfg;ui.personalWidth=ui.manualWidth;}
 ui.trying=TRUE;ui.trial=id;changeProfile(c);
}
static void undoTrial(void){
 if(!ui.trying)return;
 ui.trying=FALSE;ui.trial=0;changeProfile(ui.personal);ui.manualWidth=ui.personalWidth;
 lstrcpyW(ui.notice,L"Вернули ваши настройки, включая правки до примерки.");
}
