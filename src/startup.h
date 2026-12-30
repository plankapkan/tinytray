// Current-user interactive logon, through the Windows Task Scheduler API.
// The hardware sampling loop never calls COM or polls the task for changes.
#ifndef COBJMACROS
#define COBJMACROS
#endif
#include <initguid.h>
#include <taskschd.h>
#include "startup-files.h"

#define STARTUP_SOURCE L"TinyTray.WindowsLogon.1"
#define STARTUP_ARGS L"/startup"
typedef struct {
 BOOL com;
 ITaskService *service;
 ITaskFolder *root;
 BSTR name;
} Scheduler;
static void closeScheduler(Scheduler *s){
 if(s->root)ITaskFolder_Release(s->root);
 if(s->service)ITaskService_Release(s->service);
 SysFreeString(s->name);
 if(s->com)CoUninitialize();
}
static HRESULT openScheduler(Scheduler *s,const StartupPaths *p){
 HRESULT hr=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
 s->com=SUCCEEDED(hr);
 if(FAILED(hr)&&hr!=RPC_E_CHANGED_MODE)return hr;
 BSTR root=SysAllocString(L"\\");s->name=SysAllocString(p->name);
 VARIANT empty={0};
 hr=!root||!s->name?E_OUTOFMEMORY:CoCreateInstance(&CLSID_TaskScheduler,NULL,CLSCTX_INPROC_SERVER,
                                                  &IID_ITaskService,(void**)&s->service);
 if(SUCCEEDED(hr))hr=ITaskService_Connect(s->service,empty,empty,empty,empty);
 if(SUCCEEDED(hr))hr=ITaskService_GetFolder(s->service,root,&s->root);
 SysFreeString(root);return hr;
}
static BSTR startupXml(const StartupPaths *p){
 // The only dynamic fields are the current token's SID and paths we
 // derive from the system Program Files directory. Escape ampersands.
 WCHAR dir[MAX_PATH*5],xml[5200];int j=0;
 for(int i=0;p->dir[i];i++){
  if(p->dir[i]==L'&'){memcpy(dir+j,L"&amp;",5*sizeof(WCHAR));j+=5;}
  else dir[j++]=p->dir[i];
 }
 dir[j]=0;
 int n=_snwprintf(xml,COUNT(xml),
  L"<Task version=\"1.3\" xmlns=\"http://schemas.microsoft.com/windows/2004/02/mit/task\">"
  L"<RegistrationInfo><Author>TinyTray</Author><Description>Запуск TinyTray при входе в Windows для доступа к датчикам CPU и ETW.</Description>"
  L"<Source>" STARTUP_SOURCE L"</Source></RegistrationInfo>"
  L"<Triggers><LogonTrigger><Enabled>true</Enabled><UserId>%ls</UserId></LogonTrigger></Triggers>"
  L"<Principals><Principal id=\"User\"><UserId>%ls</UserId><LogonType>InteractiveToken</LogonType>"
  L"<RunLevel>HighestAvailable</RunLevel></Principal></Principals>"
  L"<Settings><MultipleInstancesPolicy>IgnoreNew</MultipleInstancesPolicy>"
  L"<DisallowStartIfOnBatteries>false</DisallowStartIfOnBatteries><StopIfGoingOnBatteries>false</StopIfGoingOnBatteries>"
  L"<AllowStartOnDemand>true</AllowStartOnDemand><Enabled>true</Enabled><ExecutionTimeLimit>PT0S</ExecutionTimeLimit></Settings>"
  L"<Actions Context=\"User\"><Exec><Command>%ls\\TinyTray.exe</Command><Arguments>" STARTUP_ARGS L"</Arguments>"
  L"<WorkingDirectory>%ls</WorkingDirectory></Exec></Actions></Task>",p->sid,p->sid,dir,dir);
 return n>0&&n<COUNT(xml)?SysAllocStringLen(xml,n):NULL;
}
static BSTR startupSecurity(const StartupPaths *p){
 // Do not grant the filtered token permission to change what runs elevated.
 WCHAR sddl[300];
 wsprintfW(sddl,L"O:BAG:BAD:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;FRFX;;;%s)",p->sid);
 return SysAllocString(sddl);
}
static BOOL startupPrincipal(BSTR account,const StartupPaths *p){
 if(!account)return FALSE;
 if(samePath(account,p->sid))return TRUE;
 // Windows may return DOMAIN\name instead of the SID used for registration.
 BYTE bytes[SECURITY_MAX_SID_SIZE];WCHAR name[256];SID_NAME_USE type;
 DWORD length=sizeof bytes,capacity=COUNT(name);LPWSTR sid=NULL;
 if(!LookupAccountNameW(NULL,account,bytes,&length,name,&capacity,&type)||
    !ConvertSidToStringSidW(bytes,&sid))return FALSE;
 BOOL ok=samePath(sid,p->sid);LocalFree(sid);return ok;
}
static BOOL ownStartupDefinition(ITaskDefinition *def,const StartupPaths *p){
 IRegistrationInfo *info=NULL;IPrincipal *principal=NULL;
 IActionCollection *actions=NULL;IAction *action=NULL;IExecAction *exec=NULL;
 ITriggerCollection *triggers=NULL;ITrigger *trigger=NULL;
 BSTR source=NULL,path=NULL,dir=NULL,arguments=NULL,user=NULL;
 LONG count=0;TASK_LOGON_TYPE logon;TASK_RUNLEVEL_TYPE level;TASK_TRIGGER_TYPE2 type;
 BOOL ok=SUCCEEDED(ITaskDefinition_get_RegistrationInfo(def,&info))&&
   SUCCEEDED(IRegistrationInfo_get_Source(info,&source))&&source&&!lstrcmpW(source,STARTUP_SOURCE)&&
   SUCCEEDED(ITaskDefinition_get_Principal(def,&principal))&&
   SUCCEEDED(IPrincipal_get_UserId(principal,&user))&&startupPrincipal(user,p)&&
   SUCCEEDED(IPrincipal_get_LogonType(principal,&logon))&&logon==TASK_LOGON_INTERACTIVE_TOKEN&&
   SUCCEEDED(IPrincipal_get_RunLevel(principal,&level))&&level==TASK_RUNLEVEL_HIGHEST&&
   SUCCEEDED(ITaskDefinition_get_Triggers(def,&triggers))&&
   SUCCEEDED(ITriggerCollection_get_Count(triggers,&count))&&count==1&&
   SUCCEEDED(ITriggerCollection_get_Item(triggers,1,&trigger))&&
   SUCCEEDED(ITrigger_get_Type(trigger,&type))&&type==TASK_TRIGGER_LOGON&&
   SUCCEEDED(ITaskDefinition_get_Actions(def,&actions))&&
   SUCCEEDED(IActionCollection_get_Count(actions,&count))&&count==1&&
   SUCCEEDED(IActionCollection_get_Item(actions,1,&action))&&
   SUCCEEDED(IAction_QueryInterface(action,&IID_IExecAction,(void**)&exec))&&
   SUCCEEDED(IExecAction_get_Path(exec,&path))&&samePath(path,p->exe)&&
   SUCCEEDED(IExecAction_get_WorkingDirectory(exec,&dir))&&samePath(dir,p->dir)&&
   SUCCEEDED(IExecAction_get_Arguments(exec,&arguments))&&arguments&&!lstrcmpW(arguments,STARTUP_ARGS);
 SysFreeString(source);SysFreeString(user);SysFreeString(dir);SysFreeString(arguments);SysFreeString(path);
 if(exec)IExecAction_Release(exec);
 if(action)IAction_Release(action);
 if(actions)IActionCollection_Release(actions);
 if(trigger)ITrigger_Release(trigger);
 if(triggers)ITriggerCollection_Release(triggers);
 if(principal)IPrincipal_Release(principal);
 if(info)IRegistrationInfo_Release(info);
 return ok;
}
static HRESULT readStartupTask(Scheduler *s,const StartupPaths *p,IRegisteredTask **task){
 HRESULT hr=ITaskFolder_GetTask(s->root,s->name,task);
 if(hr==HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND)||hr==HRESULT_FROM_WIN32(ERROR_PATH_NOT_FOUND))return S_FALSE;
 if(FAILED(hr))return hr;
 ITaskDefinition *def=NULL;
 hr=IRegisteredTask_get_Definition(*task,&def);
 if(SUCCEEDED(hr)&&!ownStartupDefinition(def,p))hr=HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS);
 if(def)ITaskDefinition_Release(def);
 if(FAILED(hr))return hr;
 BSTR sddl=NULL;PSECURITY_DESCRIPTOR sd=NULL;
 hr=IRegisteredTask_GetSecurityDescriptor(*task,OWNER_SECURITY_INFORMATION|DACL_SECURITY_INFORMATION,&sddl);
 if(SUCCEEDED(hr)&&(!sddl||!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl,SDDL_REVISION_1,&sd,NULL)||
                    !restrictedStartupAcl(sd)))hr=E_ACCESSDENIED;
 if(sd)LocalFree(sd);
 SysFreeString(sddl);
 if(FAILED(hr))return hr;
 VARIANT_BOOL enabled=VARIANT_FALSE;
 hr=IRegisteredTask_get_Enabled(*task,&enabled);
 return FAILED(hr)?hr:enabled?S_OK:S_FALSE;
}
static HRESULT registerStartup(Scheduler *s,const StartupPaths *p,BOOL update){
 VARIANT user={0},password={0},security={0};
 user.vt=security.vt=VT_BSTR;
 user.bstrVal=SysAllocString(p->sid);security.bstrVal=startupSecurity(p);
 BSTR xml=startupXml(p);IRegisteredTask *registered=NULL;
 HRESULT hr=E_OUTOFMEMORY;
 if(user.bstrVal&&xml&&security.bstrVal){
  LONG flags=(update?TASK_UPDATE:TASK_CREATE)|TASK_DONT_ADD_PRINCIPAL_ACE|TASK_IGNORE_REGISTRATION_TRIGGERS;
  hr=ITaskFolder_RegisterTask(s->root,s->name,xml,flags,user,password,TASK_LOGON_INTERACTIVE_TOKEN,security,&registered);
  if(SUCCEEDED(hr)){
   if(hr!=S_OK)hr=E_FAIL;
   else{
    IRegisteredTask *check=NULL;hr=readStartupTask(s,p,&check);
    if(check)IRegisteredTask_Release(check);
    if(hr==S_FALSE)hr=E_FAIL;
   }
   if(FAILED(hr)&&!update)ITaskFolder_DeleteTask(s->root,s->name,0);
  }
 }
 if(registered)IRegisteredTask_Release(registered);
 SysFreeString(xml);SysFreeString(user.bstrVal);SysFreeString(security.bstrVal);
 return hr;
}
typedef enum { STARTUP_QUERY,STARTUP_ENABLE,STARTUP_DISABLE,STARTUP_RUN } StartupOperation;
static HRESULT startupTask(StartupOperation op){
 if((op==STARTUP_ENABLE||op==STARTUP_DISABLE)&&!elevated())return E_ACCESSDENIED;
 StartupPaths p;
 if(!startupPaths(&p))return HRESULT_FROM_WIN32(ERROR_BAD_PATHNAME);
 if(op==STARTUP_RUN&&(!safeStartupCopy(&p)||!sameBuild(&p)))return S_FALSE;
 Scheduler s={0};IRegisteredTask *task=NULL;
 HRESULT hr=openScheduler(&s,&p);
 if(SUCCEEDED(hr))hr=readStartupTask(&s,&p,&task);
 if(SUCCEEDED(hr)){
  if(op==STARTUP_DISABLE)hr=task?ITaskFolder_DeleteTask(s.root,s.name,0):S_OK;
  else if(op==STARTUP_ENABLE){
   StartupChange change={0};
   hr=installStartupCopy(&p,&change);
   if(SUCCEEDED(hr))hr=registerStartup(&s,&p,task!=NULL);
   finishStartupCopy(&p,&change,hr==S_OK);
  }else if(op==STARTUP_RUN&&hr==S_OK){
   VARIANT empty={0};IRunningTask *running=NULL;
   hr=IRegisteredTask_Run(task,empty,&running);
   if(running)IRunningTask_Release(running);
  }else if(op==STARTUP_QUERY&&hr==S_OK&&!safeStartupCopy(&p))hr=S_FALSE;
 }
 if(task)IRegisteredTask_Release(task);
 closeScheduler(&s);return hr;
}
// The SID is only a guard against a credential prompt switching accounts.
// Neither the account, task name, executable path nor action can be supplied.
static HRESULT startupWorker(PCWSTR parameters){
 StartupPaths p;
 if(!elevated()||!startupPaths(&p))return E_ACCESSDENIED;
 WCHAR command[240];
 wsprintfW(command,L"/startup-on %s",p.sid);
 if(!lstrcmpW(parameters,command))return startupTask(STARTUP_ENABLE);
 wsprintfW(command,L"/startup-off %s",p.sid);
 if(!lstrcmpW(parameters,command))return startupTask(STARTUP_DISABLE);
 return E_ACCESSDENIED;
}
static HRESULT changeStartup(HWND owner,BOOL enabled){
 if(elevated())return startupTask(enabled?STARTUP_ENABLE:STARTUP_DISABLE);
 StartupPaths p;WCHAR exe[1024],args[240];
 if(!ownExecutable(exe,COUNT(exe))||!startupPaths(&p))return E_FAIL;
 wsprintfW(args,enabled?L"/startup-on %s":L"/startup-off %s",p.sid);
 SHELLEXECUTEINFOW req={.cbSize=sizeof req,.hwnd=owner,.lpVerb=L"runas",.lpFile=exe,.lpParameters=args,
                         .fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC|SEE_MASK_FLAG_NO_UI,.nShow=SW_HIDE};
 if(!ShellExecuteExW(&req))return startupError();
 if(!req.hProcess)return E_FAIL;
 DWORD result;
 if(WaitForSingleObject(req.hProcess,INFINITE)!=WAIT_OBJECT_0||!GetExitCodeProcess(req.hProcess,&result))result=E_FAIL;
 CloseHandle(req.hProcess);
 return (HRESULT)result;
}
