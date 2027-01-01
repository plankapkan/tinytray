// Real task parsing, no registration. All settings actions use startup-stub.h.
static void testStartupAcl(PCWSTR text,BOOL allowed){
 PSECURITY_DESCRIPTOR sd=NULL;
 CHECK(text&&ConvertStringSecurityDescriptorToSecurityDescriptorW(text,SDDL_REVISION_1,&sd,NULL));
 CHECK(restrictedStartupAcl(sd)==allowed);
 LocalFree(sd);
}
static void testStartupDefinition(void){
 StartupPaths p={0};CHECK(startupPaths(&p));
 CHECK(!wcsncmp(p.sid,L"S-1-",4)&&wcsstr(p.name,p.sid)&&wcsstr(p.dir,p.sid));
 CHECK(samePath(p.exe,p.exe)&&!samePath(NULL,p.exe));
 BSTR security=startupSecurity(&p);
 testStartupAcl(security,TRUE);SysFreeString(security);
 testStartupAcl(startupDirectoryAcl,TRUE);
 testStartupAcl(L"O:BAG:BAD:P(A;;FA;;;SY)(A;;FA;;;WD)",FALSE);
 testStartupAcl(L"O:BAG:BAD:P(A;;FA;;;BA)(A;;FW;;;BU)",FALSE);
 testStartupAcl(L"O:BUG:BAD:P(A;;FA;;;BA)",FALSE);
 testStartupAcl(L"O:BAG:BA",FALSE);
 CHECK(startupWorker(L"/startup-on S-1-0-0")==E_ACCESSDENIED);
 Scheduler s={0};CHECK(SUCCEEDED(openScheduler(&s,&p)));
 ITaskDefinition *def=NULL;
 CHECK(SUCCEEDED(ITaskService_NewTask(s.service,0,&def)));
 BSTR xml=startupXml(&p);
 CHECK(xml&&wcsstr(xml,L"<LogonTrigger>")&&wcsstr(xml,L"<UserId>")&&wcsstr(xml,p.sid)&&
       wcsstr(xml,L"<LogonType>InteractiveToken</LogonType>")&&!wcsstr(xml,L"Password"));
 CHECK(SUCCEEDED(ITaskDefinition_put_XmlText(def,xml))&&ownStartupDefinition(def,&p));
 ITaskSettings *options=NULL;
 BSTR limit=NULL;VARIANT_BOOL b;TASK_INSTANCES_POLICY policy;
 CHECK(SUCCEEDED(ITaskDefinition_get_Settings(def,&options)));
 CHECK(SUCCEEDED(ITaskSettings_get_AllowDemandStart(options,&b))&&b);
 CHECK(SUCCEEDED(ITaskSettings_get_DisallowStartIfOnBatteries(options,&b))&&!b);
 CHECK(SUCCEEDED(ITaskSettings_get_StopIfGoingOnBatteries(options,&b))&&!b);
 CHECK(SUCCEEDED(ITaskSettings_get_MultipleInstances(options,&policy))&&policy==TASK_INSTANCES_IGNORE_NEW);
 CHECK(SUCCEEDED(ITaskSettings_get_ExecutionTimeLimit(options,&limit))&&limit&&!lstrcmpW(limit,L"PT0S"));
 SysFreeString(limit);ITaskSettings_Release(options);
 StartupPaths other=p;lstrcpyW(other.sid,L"S-1-0-0");
 CHECK(!ownStartupDefinition(def,&other));
 other=p;lstrcpyW(other.exe,L"C:\\Windows\\notepad.exe");
 CHECK(!ownStartupDefinition(def,&other));
 WCHAR *args=wcsstr(xml,STARTUP_ARGS);CHECK(args);args[1]=L'x';
 CHECK(SUCCEEDED(ITaskDefinition_put_XmlText(def,xml))&&!ownStartupDefinition(def,&p));
 SysFreeString(xml);
 lstrcpyW(p.dir,L"C:\\Test & QA\\TinyTray");lstrcpyW(p.exe,L"C:\\Test & QA\\TinyTray\\TinyTray.exe");
 xml=startupXml(&p);
 CHECK(xml&&wcsstr(xml,L"&amp;")&&SUCCEEDED(ITaskDefinition_put_XmlText(def,xml))&&ownStartupDefinition(def,&p));
 SysFreeString(xml);ITaskDefinition_Release(def);closeScheduler(&s);
 puts("Native scheduler definition: SID, interactive logon, no password, highest, one action, power, ACL, path and argument validation OK");
}
static void testStartupUi(void){
 Config initial=cfg,prior=committed,editor=ui.before;
 TestValue saved=testProfile;Metrics metrics=data;
 int scale=ui.scale,width=ui.width,state=sensor.state;
 cfg=preset(0);cfg.quality=QUALITY_OFF;cfg.tray.panel=0;cfg.tray.enabled=1;
 cfg.game.key=VK_F3;cfg.game.modifiers=0;
 committed=ui.before=cfg;ui.width=UI_MIN_W;ui.scale=100;
 data=example(FALSE);data.cpuTemp=-1;sensor.state=RYZEN_NEEDS_ADMIN;
 fakeStartupState=E_ACCESSDENIED;
 showPage(PG_INPUT);drawSettings();
 CHECK(which(A_STARTUP_RETRY).id&&!which(A_STARTUP).id);
 fakeStartupState=S_FALSE;uxSelect(A_STARTUP_RETRY);
 CHECK(which(A_STARTUP).id&&!startupEdit()&&which(A_SENSOR).id);
 bmp(&ui.buffer,L"previews\\startup-off.bmp");
 uxSelect(A_STARTUP);
 CHECK(startupEdit()==1&&changedSettings()&&!setupWrites&&!memcmp(&cfg,&committed,sizeof cfg));
 uxSelect(A_TAB+PG_PROFILES);uxSelect(A_PRESET+1);uxSelect(A_UNDO);
 uxSelect(A_TAB+PG_INPUT);CHECK(startupEdit()==1&&!setupWrites);
 uxSelect(A_SENSOR);CHECK(ui.notice[0]&&startupEdit()==1&&!setupWrites);
 CHECK(!settings);
 settings=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,NULL,instance,NULL);
 CHECK(settings&&storeProfile(&committed));
 cfg.period=(cfg.period+1)%COUNT(periods);
 denyProfile=TRUE;CHECK(!applyConfig(FALSE)&&!setupWrites);denyProfile=FALSE;
 fakeSetupResult=HRESULT_FROM_WIN32(ERROR_CANCELLED);
 CHECK(!applyConfig(FALSE)&&startupEdit()==1&&setupWrites==1&&!setupRuns);
 CHECK(!memcmp(testProfile.bytes,&ui.before,sizeof cfg)&&!memcmp(&committed,&ui.before,sizeof cfg));
 CHECK(cfg.period!=ui.before.period&&wcsstr(ui.notice,L"отменён"));
 DestroyWindow(settings);settings=NULL;ui.notice[0]=0;
 fakeSetupResult=S_OK;CHECK(commitStartup(1)&&!startupEdit()&&fakeStartupState==S_OK);
 data.cpuTemp=54;sensor.state=RYZEN_READY;
 cfg=ui.before;drawSettings();bmp(&ui.buffer,L"previews\\startup-on.bmp");
 uxSelect(A_STARTUP);CHECK(startupEdit()==-1&&setupWrites==2);
 CHECK(commitStartup(-1)&&!startupEdit()&&setupWrites==3&&fakeStartupState==S_FALSE);
 CHECK(!setupRuns);
 cfg=initial;committed=prior;ui.before=editor;data=metrics;sensor.state=state;
 testProfile=saved;ui.scale=scale;ui.width=width;showPage(PG_PLACE);drawSettings();
 puts("Autostart UI: switch, retries, draft across tabs, denied profile, cancelled elevation, undo and disable OK");
}
// Last test, after real sensors have been released. Only our private
// message window receives timers and status properties, never Explorer.
static void testLoginReadiness(void){
 CHECK(!sensorMask&&!dev&&!sensor.io.lib&&!settings&&!host);
 cfg=preset(0);cfg.tray.panel=cfg.tray.enabled=cfg.game.enabled=0;
 CHECK(!wantedSensors(&cfg));
 host=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,NULL,instance,NULL);
 CHECK(host&&ni.hWnd!=host);
 forgetTrayIcons();
 bar=NULL;mainIconActive=TRUE;
 CHECK(waitingForLogin());
 bar=host;
 CHECK(!waitingForLogin());
 sensorMask=S_TEMP;sensor.state=RYZEN_BUSY;
 CHECK(waitingForRyzen()&&waitingForLogin());
 sensor.state=RYZEN_UNAVAILABLE;
 CHECK(waitingForLogin());
 sensor.state=RYZEN_READY;
 CHECK(!waitingForLogin());
 sensor.state=RYZEN_NO_DRIVER;
 CHECK(!waitingForLogin());
 sensorMask=S_GPU_TEMP;
 CHECK(waitingForLogin());
 sensorMask=0;sensor.state=RYZEN_NONE;
 mainIconActive=FALSE;
 CHECK(waitingForLogin());
 loginRetries=30;
 retryLogin();CHECK(loginRetries==29);
 sentIcons[TI_CPU_TEMP].active=TRUE;
 CHECK(!waitingForLogin());
 retryLogin();CHECK(!loginRetries);
 forgetTrayIcons();
 loginRetries=30;
 for(int n=29;n>=0;n--){retryLogin();CHECK(loginRetries==n);}
 retryLogin();CHECK(!loginRetries&&!sensorMask&&!setupRuns);
 DestroyWindow(host);bar=host=NULL;
 puts("Logon readiness: missing Explorer, late Ryzen/GPU, numeric icon only, early stop and retry limit OK");
}
