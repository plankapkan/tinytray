// UI tests must never schedule a task or ask for UAC, even when run elevated.
static HRESULT fakeStartupState=S_FALSE,fakeSetupResult=S_OK;
static int setupWrites,setupRuns;
static HRESULT simulateStartup(BOOL enable){
 setupWrites++;
 if(fakeSetupResult==S_OK)fakeStartupState=enable?S_OK:S_FALSE;
 return fakeSetupResult;
}
#define STARTUP_STATUS() fakeStartupState
#define STARTUP_CHANGE(owner,enable) simulateStartup(enable)
#define STARTUP_LAUNCH() (setupRuns++,E_FAIL)
