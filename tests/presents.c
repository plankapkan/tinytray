// Standalone diagnostic. Presents into a small non-activating local swap chain. No game required.
#define COBJMACROS
#include "../src/common.h"
#include <d3d11.h>
static BOOL stripNeeded(const Config *c){return c->tray.panel;}
static BOOL iconPickerVisible(void){return FALSE;}
static BOOL fanPageVisible(void){return FALSE;}
// This process supplies a swap chain only. The monitor runs in overlay.c.
static unsigned activeAlertBits(void){return 0;}
static void clearFrameLimit(void){}
int wmain(int argc,WCHAR **argv){
 BOOL fixture=argc>1&&!lstrcmpW(argv[1],L"--overlay");
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 if(!openDisplay()&&!fixture)return 2;
 HINSTANCE inst=GetModuleHandleW(NULL);
 HWND w=fixture?CreateWindowExW(0,L"STATIC",L"TinyTray Direct3D fixture",WS_OVERLAPPEDWINDOW,80,74,1480,750,NULL,NULL,inst,NULL):
  CreateWindowExW(WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW,L"STATIC",L"TinyTray test",WS_POPUP,0,0,24,24,NULL,NULL,inst,NULL);
 if(!w)return 3;
 DXGI_SWAP_CHAIN_DESC sc={0};
 sc.BufferDesc.Width=fixture?640:24;sc.BufferDesc.Height=fixture?360:24;sc.BufferDesc.Format=DXGI_FORMAT_R8G8B8A8_UNORM;
 sc.SampleDesc.Count=1;sc.BufferUsage=DXGI_USAGE_RENDER_TARGET_OUTPUT;
 sc.BufferCount=2;sc.Windowed=TRUE;sc.OutputWindow=w;sc.SwapEffect=fixture?DXGI_SWAP_EFFECT_DISCARD:argc>1?_wtoi(argv[1]):DXGI_SWAP_EFFECT_FLIP_DISCARD;
 IDXGISwapChain *chain=NULL;ID3D11Device *d=NULL;ID3D11DeviceContext *ctx=NULL;
 HRESULT hr=D3D11CreateDeviceAndSwapChain(NULL,D3D_DRIVER_TYPE_HARDWARE,NULL,0,NULL,0,D3D11_SDK_VERSION,&sc,&chain,&d,NULL,&ctx);
 if(FAILED(hr)){printf("DXGI failure %08x\n",(unsigned)hr);return 4;}
 ShowWindow(w,SW_SHOWNOACTIVATE);
 ID3D11Texture2D *buffer=NULL;ID3D11RenderTargetView *view=NULL;
 GUID textureId={0x6f15aaf2,0xd208,0x4e89,{0x9a,0xb4,0x48,0x95,0x35,0xd3,0x4f,0x9c}};
 IDXGISwapChain_GetBuffer(chain,0,&textureId,(void**)&buffer);
 if(!buffer)return 9;
 ID3D11Device_CreateRenderTargetView(d,(ID3D11Resource*)buffer,NULL,&view);
 if(!view)return 10;
 setTarget(GetCurrentProcessId());
 IDXGISwapChain_Present(chain,0,0);
 DWORD first=0,last=0;
 KmtQuery q={.type=8,.luid=displayLuid,.process=targetProcess,.sourceId=displaySource};
 printf("pid %ld process %p source %lu luid %lu status %08x\n",target,targetProcess,displaySource,displayLuid.LowPart,(unsigned)queryKmt(&q));
 presentCount(targetProcess,&first);osFPS();
 LARGE_INTEGER start,end,freq;QueryPerformanceCounter(&start);QueryPerformanceFrequency(&freq);
 KmtQuery n0={.type=6,.luid=displayLuid,.process=targetProcess},n1=n0;queryKmt(&n0);int n=0;
 if(fixture)SetPropW(w,L"FixtureReady",(HANDLE)1);
 for(;n<(fixture?12000:70);n++){
  if(fixture){
   MSG msg;
   while(PeekMessageW(&msg,NULL,0,0,PM_REMOVE)){TranslateMessage(&msg);DispatchMessageW(&msg);}
   if(!IsWindow(w))break;
  }
  Sleep(16);float rgba[]={0.08f,0.12f,0.1f+n/5000.0f,1.0f};ID3D11DeviceContext_ClearRenderTargetView(ctx,view,rgba);
  hr=IDXGISwapChain_Present(chain,0,0);
  if(FAILED(hr))break;
 }
 queryKmt(&n1);
 for(int j=0;j<16;j++){DWORD d=((DWORD*)&n1.result)[19+j]-((DWORD*)&n0.result)[19+j]; if(d)printf("queue %d: %lu ",j,d);}
 int measured=osFPS();printf("status %08x\n",(unsigned)queryKmt(&q));
 printf("first %lu current %lu queued %lu cancel %lu\n",first,q.result.source.frame,q.result.source.queued,q.result.source.cancelled);
 QueryPerformanceCounter(&end);presentCount(targetProcess,&last);
 int expected=(int)((n*freq.QuadPart+(end.QuadPart-start.QuadPart)/2)/(end.QuadPart-start.QuadPart));
 printf("DXGI Present %d calls status %08x, WDDM %lu frames, expected %d FPS, measured %d FPS\n",n,(unsigned)hr,last-first,expected,measured);
 ID3D11RenderTargetView_Release(view);ID3D11Texture2D_Release(buffer);IDXGISwapChain_Release(chain);ID3D11DeviceContext_Release(ctx);ID3D11Device_Release(d);
 DestroyWindow(w);setTarget(0);
 return fixture?0:measured && abs(expected-measured)<=2 ? 0 : 5;
}
