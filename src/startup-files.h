// Autostart is a machine-local opt-in. The logged-on user gets read and
// execute rights only. A shared, writable download folder is never the target.
#include <sddl.h>
#include <psapi.h>
typedef struct {
 WCHAR sid[192],name[214],base[MAX_PATH],dir[MAX_PATH],exe[MAX_PATH];
} StartupPaths;
static HRESULT startupError(void){
 DWORD e=GetLastError();return HRESULT_FROM_WIN32(e?e:ERROR_GEN_FAILURE);
}
static BOOL samePath(PCWSTR a,PCWSTR b){
 return a&&b&&CompareStringOrdinal(a,-1,b,-1,TRUE)==CSTR_EQUAL;
}
static BOOL startupPaths(StartupPaths *p){
 HANDLE token=NULL;
 union { TOKEN_USER user;BYTE raw[sizeof(TOKEN_USER)+SECURITY_MAX_SID_SIZE]; } info;
 DWORD n=0;LPWSTR sid=NULL;
 if(!OpenProcessToken(GetCurrentProcess(),TOKEN_QUERY,&token))return FALSE;
 BOOL ok=GetTokenInformation(token,TokenUser,&info,sizeof info,&n)&&
         ConvertSidToStringSidW(info.user.User.Sid,&sid);
 CloseHandle(token);
 if(!ok)return FALSE;
 lstrcpynW(p->sid,sid,COUNT(p->sid));LocalFree(sid);
 wsprintfW(p->name,L"TinyTray - %s",p->sid);
 if(FAILED(SHGetFolderPathW(NULL,CSIDL_PROGRAM_FILES,NULL,SHGFP_TYPE_DEFAULT,p->base))||
    lstrlenW(p->base)+lstrlenW(p->sid)+48>=MAX_PATH||p->base[1]!=L':'||
    wcspbrk(p->base,L"<>%"))return FALSE;
 WCHAR volume[]={p->base[0],L':',L'\\',0};
 DWORD flags=0;
 if(GetDriveTypeW(volume)!=DRIVE_FIXED||!GetVolumeInformationW(volume,NULL,0,NULL,NULL,&flags,NULL,0)||
    !(flags&FILE_PERSISTENT_ACLS))return FALSE;
 lstrcatW(p->base,L"\\TinyTray");
 wsprintfW(p->dir,L"%s\\%s",p->base,p->sid);
 wsprintfW(p->exe,L"%s\\TinyTray.exe",p->dir);
 return TRUE;
}
static BOOL startupAdminSid(PSID sid){
 return sid&&(IsWellKnownSid(sid,WinBuiltinAdministratorsSid)||IsWellKnownSid(sid,WinLocalSystemSid));
}
static BOOL restrictedStartupAcl(PSECURITY_DESCRIPTOR sd){
 PSID owner=NULL;PACL acl=NULL;BOOL present,def;
 if(!GetSecurityDescriptorOwner(sd,&owner,&def)||!startupAdminSid(owner)||
    !GetSecurityDescriptorDacl(sd,&present,&acl,&def)||!present||!acl)return FALSE;
 for(DWORD j=0;j<acl->AceCount;j++){
  ACCESS_ALLOWED_ACE *ace=NULL;
  if(!GetAce(acl,j,(void**)&ace))return FALSE;
  if(ace->Header.AceType==ACCESS_DENIED_ACE_TYPE)continue;
  if(ace->Header.AceType!=ACCESS_ALLOWED_ACE_TYPE)return FALSE;
  if(!startupAdminSid(&ace->SidStart)&&
     (ace->Mask&~(FILE_GENERIC_READ|FILE_GENERIC_EXECUTE|GENERIC_READ|GENERIC_EXECUTE)))return FALSE;
 }
 return TRUE;
}
static BOOL safeStartupNode(PCWSTR path,BOOL directory){
 DWORD attr=GetFileAttributesW(path);
 if(attr==INVALID_FILE_ATTRIBUTES||(attr&FILE_ATTRIBUTE_REPARSE_POINT)||
    !!(attr&FILE_ATTRIBUTE_DIRECTORY)!=directory)return FALSE;
 union {SECURITY_DESCRIPTOR sd;BYTE buffer[4096];} security;
 DWORD n;
 return GetFileSecurityW(path,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,&security,sizeof security,&n)&&
        restrictedStartupAcl(&security);
}
static BOOL safeStartupCopy(const StartupPaths *p){
 return safeStartupNode(p->base,TRUE)&&safeStartupNode(p->dir,TRUE)&&safeStartupNode(p->exe,FALSE);
}
static BOOL ownExecutable(WCHAR *exe,int capacity){
 DWORD n=GetModuleFileNameW(NULL,exe,capacity);return n&&n<(DWORD)capacity;
}
// Compare the portable build to the protected copy only on manual launches.
static BOOL sameBuild(const StartupPaths *p){
 WCHAR exe[1024];
 if(!ownExecutable(exe,COUNT(exe)))return FALSE;
 if(samePath(exe,p->exe))return TRUE;
 HANDLE a=CreateFileW(exe,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
 HANDLE b=CreateFileW(p->exe,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
 BOOL same=FALSE;
 if(a!=INVALID_HANDLE_VALUE&&b!=INVALID_HANDLE_VALUE){
  BYTE first[8192],second[8192];DWORD n,m;
  while(ReadFile(a,first,sizeof first,&n,NULL)&&ReadFile(b,second,sizeof second,&m,NULL)&&
        n==m&&!memcmp(first,second,n))if(!n){same=TRUE;break;}
 }
 if(a!=INVALID_HANDLE_VALUE)CloseHandle(a);
 if(b!=INVALID_HANDLE_VALUE)CloseHandle(b);
 return same;
}
static HRESULT startupDirectory(PCWSTR path,SECURITY_ATTRIBUTES *sa){
 if(!CreateDirectoryW(path,sa)&&GetLastError()!=ERROR_ALREADY_EXISTS)return startupError();
 return safeStartupNode(path,TRUE)?S_OK:E_ACCESSDENIED;
}
static HRESULT stageOwnImage(PCWSTR stage,SECURITY_ATTRIBUTES *sa){
 WCHAR exe[1024],mapped[1200],opened[1200];
 if(!ownExecutable(exe,COUNT(exe)))return E_FAIL;
 HANDLE source=CreateFileW(exe,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
 if(source==INVALID_HANDLE_VALUE)return startupError();
 // Refuse to copy a substituted path or a link. The installer accepts no
 // source or destination parameters. Keep the source locked while reading.
 HRESULT hr=E_ACCESSDENIED;
 DWORD n=GetMappedFileNameW(GetCurrentProcess(),GetModuleHandleW(NULL),mapped,COUNT(mapped));
 DWORD m=GetFinalPathNameByHandleW(source,opened,COUNT(opened),VOLUME_NAME_NT);
 BY_HANDLE_FILE_INFORMATION info;
 if(n&&n<COUNT(mapped)&&m&&m<COUNT(opened)&&samePath(mapped,opened)&&
    GetFileInformationByHandle(source,&info)&&!(info.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)){
  HANDLE dest=CreateFileW(stage,GENERIC_WRITE,0,sa,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
  if(dest==INVALID_HANDLE_VALUE)hr=startupError();
  else{
   BYTE buf[16384];DWORD got,written;
   for(;;){
    if(!ReadFile(source,buf,sizeof buf,&got,NULL)){hr=startupError();break;}
    if(!got){hr=FlushFileBuffers(dest)?S_OK:startupError();break;}
    if(!WriteFile(dest,buf,got,&written,NULL)||got!=written){hr=startupError();break;}
   }
   CloseHandle(dest);
   if(SUCCEEDED(hr)&&!safeStartupNode(stage,FALSE))hr=E_ACCESSDENIED;
   if(FAILED(hr))DeleteFileW(stage);
  }
 }
 CloseHandle(source);return hr;
}
static const WCHAR startupDirectoryAcl[]=L"O:BAG:BAD:P(A;OICI;FA;;;BA)(A;OICI;FA;;;SY)(A;OICI;FRFX;;;BU)";
typedef struct {BOOL installed,replaced;WCHAR prior[MAX_PATH];} StartupChange;
static HRESULT installStartupCopy(const StartupPaths *p,StartupChange *change){
 if(!elevated())return E_ACCESSDENIED;
 PSECURITY_DESCRIPTOR sd=NULL;
 if(!ConvertStringSecurityDescriptorToSecurityDescriptorW(startupDirectoryAcl,SDDL_REVISION_1,&sd,NULL))return startupError();
 SECURITY_ATTRIBUTES sa={sizeof sa,sd,FALSE};
 HRESULT hr=startupDirectory(p->base,&sa);
 if(SUCCEEDED(hr))hr=startupDirectory(p->dir,&sa);
 if(SUCCEEDED(hr)){
  BOOL exists=GetFileAttributesW(p->exe)!=INVALID_FILE_ATTRIBUTES;
  if(exists&&!safeStartupNode(p->exe,FALSE))hr=E_ACCESSDENIED;
  else if(!exists||!sameBuild(p)){
   WCHAR stage[MAX_PATH];wsprintfW(stage,L"%s\\new-%lu.tmp",p->dir,GetCurrentProcessId());
   hr=stageOwnImage(stage,&sa);
   if(SUCCEEDED(hr)){
    wsprintfW(change->prior,L"%s\\TinyTray.previous.exe",p->dir);
    if(exists){
     if(!MoveFileExW(p->exe,change->prior,MOVEFILE_WRITE_THROUGH))hr=startupError();
     else change->replaced=TRUE;
    }
    if(SUCCEEDED(hr)){
     if(MoveFileExW(stage,p->exe,MOVEFILE_WRITE_THROUGH))change->installed=TRUE;
     else hr=startupError();
    }
    if(!change->installed)DeleteFileW(stage);
   }
  }
 }
 LocalFree(sd);
 return hr;
}
static void finishStartupCopy(const StartupPaths *p,const StartupChange *change,BOOL success){
 if(!success&&change->installed)DeleteFileW(p->exe);
 if(change->replaced){
  if(success)DeleteFileW(change->prior);
  else MoveFileExW(change->prior,p->exe,MOVEFILE_WRITE_THROUGH);
 }
}
