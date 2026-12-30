// One point per elapsed second at most. Keep wall-time spacing even at a
// slower polling rate. A missing reading is a gap, never a zero percent load.
#define LOAD_MISSING 255
typedef struct {
 DWORD seconds[LOAD_CAPACITY];
 BYTE levels[LOAD_CAPACITY];
 int next,count;
} LoadHistory;
static int loadIndex(const LoadHistory *s,int age){
 return (s->next+LOAD_CAPACITY-1-age)%LOAD_CAPACITY;
}
static void pushLoad(LoadHistory *s,DWORD second,int percent){
 int i=s->next;
 BYTE value=(unsigned)percent<=100?(BYTE)percent:LOAD_MISSING;
 if(s->count){
  int prev=loadIndex(s,0);
  DWORD elapsed=second-s->seconds[prev];
  if(!elapsed){s->levels[prev]=value;return;}
  if(elapsed>=LOAD_CAPACITY)s->count=0;
 }
 s->seconds[i]=second;s->levels[i]=value;
 s->next=(i+1)%LOAD_CAPACITY;
 if(s->count<LOAD_CAPACITY)s->count++;
}
// Synthetic history for labelled samples and the plot picker only.
static void exampleLoads(LoadHistory *loads){
 static const BYTE gpu[]={53,49,61,72,76,69,82,89,85,91,93,76,82,67,48,55,37,69,
                         87,90,84,89,78,88,91,89,67,86,79,80};
 static const BYTE ram[]={34,34,40,41,41,47,48,47,49,62,63,61,61,65,66,64,64,49,
                         49,49,50,54,54,54,66,65,64,59,58,58};
 for(int n=0;n<LOAD_CAPACITY;n++){
  int slot=n%COUNT(gpu);
  pushLoad(&loads[PLOT_GPU],n,gpu[slot]);
  pushLoad(&loads[PLOT_RAM],n,ram[slot]);
 }
}
