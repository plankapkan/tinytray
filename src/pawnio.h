// Load only the machine installation and a specific embedded, signed module.
// Each hardware client has its own driver session and the shared bus mutex.
typedef struct {
 HMODULE lib;
 HANDLE device,mutex;
 HRESULT (WINAPI *execute)(HANDLE,PCSTR,const ULONG64*,SIZE_T,PULONG64,SIZE_T,PSIZE_T);
 HRESULT (WINAPI *close)(HANDLE);
} PawnModule;
static void pawnStop(PawnModule *p){
 if(p->device&&p->close)p->close(p->device);
 if(p->mutex)CloseHandle(p->mutex);
 if(p->lib)FreeLibrary(p->lib);
 *p=(PawnModule){0};
}
static HRESULT pawnStart(PawnModule *p,int resource,PCWSTR bus){
 pawnStop(p);
 WCHAR path[MAX_PATH]={0};
 if(FAILED(SHGetFolderPathW(NULL,CSIDL_PROGRAM_FILES,NULL,SHGFP_TYPE_CURRENT,path))||
    lstrlenW(path)>MAX_PATH-30)return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
 lstrcatW(path,L"\\PawnIO\\PawnIOLib.dll");
 p->lib=LoadLibraryExW(path,NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
 if(!p->lib)return HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
 HRESULT (WINAPI *start)(PHANDLE)=(void*)GetProcAddress(p->lib,"pawnio_open");
 HRESULT (WINAPI *load)(HANDLE,const UCHAR*,SIZE_T)=(void*)GetProcAddress(p->lib,"pawnio_load");
 p->execute=(void*)GetProcAddress(p->lib,"pawnio_execute");
 p->close=(void*)GetProcAddress(p->lib,"pawnio_close");
 HRSRC res=FindResourceW(NULL,MAKEINTRESOURCEW(resource),RT_RCDATA);
 DWORD size=res?SizeofResource(NULL,res):0;
 const BYTE *blob=size?LockResource(LoadResource(NULL,res)):NULL;
 HRESULT hr=E_FAIL;
 if(p->execute&&p->close&&start&&load&&blob){
  hr=start(&p->device);
  if(SUCCEEDED(hr))hr=load(p->device,blob,size);
  if(SUCCEEDED(hr)){
   p->mutex=CreateMutexExW(NULL,bus,0,SYNCHRONIZE|MUTEX_MODIFY_STATE);
   if(!p->mutex)hr=HRESULT_FROM_WIN32(GetLastError());
  }
 }
 if(FAILED(hr))pawnStop(p);
 return hr;
}
static BOOL pawnLock(PawnModule *p,DWORD ms){
 if(!p->device||!p->mutex)return FALSE;
 DWORD result=WaitForSingleObject(p->mutex,ms);
 return result==WAIT_OBJECT_0||result==WAIT_ABANDONED;
}
