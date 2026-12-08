// Portal Mod: Source server plugin that draws a Dear ImGui panel (Insert).
#include <windows.h>
#include <d3d9.h>
#include <cstdio>
#include <string>
#include <cstring>
#include "MinHook.h"
#include "imgui.h"
#include "imgui_impl_dx9.h"
#include "imgui_impl_win32.h"
#include "items.h"
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);

static HMODULE self; static HWND hwnd; static WNDPROC oldProc;
static bool open_=false, ready=false; static std::string cfgPath;
typedef HRESULT(APIENTRY*EndScene_t)(IDirect3DDevice9*);
typedef HRESULT(APIENTRY*Reset_t)(IDirect3DDevice9*,D3DPRESENT_PARAMETERS*);
typedef BOOL(WINAPI*SetCursorPos_t)(int,int);
static EndScene_t oEndScene; static Reset_t oReset; static SetCursorPos_t oSetCursorPos;

// Writes the command to ext.cfg, then presses F8 (bound to "exec pm/ext").
static void Run(const std::string&c){
  FILE*f=nullptr; if(fopen_s(&f,cfgPath.c_str(),"w")||!f) return;
  fprintf(f,"sv_cheats 1\n%s\n",c.c_str()); fclose(f);
  PostMessageA(hwnd,WM_KEYDOWN,VK_F8,0x00420001);
  PostMessageA(hwnd,WM_KEYUP,VK_F8,0xC0420001);
}
static void Toggle(){ open_=!open_; Run(open_?"cl_mouseenable 0":"cl_mouseenable 1"); }

static LRESULT CALLBACK Proc(HWND h,UINT m,WPARAM w,LPARAM l){
  if(m==WM_KEYDOWN&&w==VK_INSERT&&!(l&0x40000000)){ Toggle(); return 0; }
  if(open_&&w!=VK_F8){
    ImGui_ImplWin32_WndProcHandler(h,m,w,l);
    if((m>=WM_MOUSEFIRST&&m<=WM_MOUSELAST)||m==WM_KEYDOWN||m==WM_CHAR||m==WM_INPUT) return 0;
  }
  return CallWindowProcA(oldProc,h,m,w,l);
}
static BOOL WINAPI HkSetCursorPos(int x,int y){ return open_?TRUE:oSetCursorPos(x,y); }

static void Draw(){
  static std::string page="WEAPONS";
  ImGui::SetNextWindowSize(ImVec2(520,400),ImGuiCond_FirstUseEver);
  bool keep=true;
  ImGui::Begin("Portal Mod - Admin Panel",&keep);
  ImGui::BeginChild("tabs",ImVec2(140,0),true);
  const char*last="";
  for(const Item&i:ITEMS) if(strcmp(i.page,last)){ last=i.page; if(ImGui::Selectable(i.page,page==i.page)) page=i.page; }
  ImGui::EndChild(); ImGui::SameLine();
  ImGui::BeginChild("body");
  int n=0;
  for(const Item&i:ITEMS) if(page==i.page){
    ImGui::PushID(n++);
    if(ImGui::Button(i.label,ImVec2(-1,0))){ Toggle(); Run(std::string("cl_mouseenable 1\n")+i.cmd); }
    ImGui::PopID();
  }
  ImGui::EndChild(); ImGui::End();
  if(!keep) Toggle();
}
static HRESULT APIENTRY HkEndScene(IDirect3DDevice9*d){
  if(!ready){
    D3DDEVICE_CREATION_PARAMETERS p; d->GetCreationParameters(&p); hwnd=p.hFocusWindow;
    ImGui::CreateContext(); ImGui::StyleColorsDark(); ImGui::GetIO().IniFilename=nullptr;
    ImGui_ImplWin32_Init(hwnd); ImGui_ImplDX9_Init(d);
    oldProc=(WNDPROC)SetWindowLongPtrA(hwnd,GWLP_WNDPROC,(LONG_PTR)Proc);
    ready=true;
  }
  if(open_){
    ImGui::GetIO().MouseDrawCursor=true;
    ImGui_ImplDX9_NewFrame(); ImGui_ImplWin32_NewFrame(); ImGui::NewFrame();
    Draw();
    ImGui::Render(); ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
  }
  return oEndScene(d);
}
static HRESULT APIENTRY HkReset(IDirect3DDevice9*d,D3DPRESENT_PARAMETERS*p){
  if(ready) ImGui_ImplDX9_InvalidateDeviceObjects();
  return oReset(d,p);
}
static bool Hook(){
  IDirect3D9*d3d=Direct3DCreate9(D3D_SDK_VERSION); if(!d3d) return false;
  D3DPRESENT_PARAMETERS pp={}; pp.Windowed=TRUE; pp.SwapEffect=D3DSWAPEFFECT_DISCARD;
  HWND tmp=CreateWindowA("STATIC","pm",WS_OVERLAPPED,0,0,8,8,0,0,0,0);
  IDirect3DDevice9*dev=nullptr;
  d3d->CreateDevice(0,D3DDEVTYPE_HAL,tmp,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&dev);
  if(!dev){ d3d->Release(); DestroyWindow(tmp); return false; }
  void**vt=*(void***)dev;
  MH_Initialize();
  MH_CreateHook(vt[42],(void*)HkEndScene,(void**)&oEndScene);
  MH_CreateHook(vt[16],(void*)HkReset,(void**)&oReset);
  MH_CreateHook((void*)&SetCursorPos,(void*)HkSetCursorPos,(void**)&oSetCursorPos);
  MH_EnableHook(MH_ALL_HOOKS);
  dev->Release(); d3d->Release(); DestroyWindow(tmp); return true;
}

// ISERVERPLUGINCALLBACKS003: method order must not change.
struct Plugin{
  virtual bool Load(void*,void*){
    char p[MAX_PATH]; GetModuleFileNameA(self,p,MAX_PATH);
    std::string s=p; s=s.substr(0,s.find_last_of("\\/")); s=s.substr(0,s.find_last_of("\\/"));
    cfgPath=s+"\\cfg\\pm\\ext.cfg"; return Hook();
  }
  virtual void Unload(){
    MH_DisableHook(MH_ALL_HOOKS); MH_Uninitialize();
    if(ready){ SetWindowLongPtrA(hwnd,GWLP_WNDPROC,(LONG_PTR)oldProc);
      ImGui_ImplDX9_Shutdown(); ImGui_ImplWin32_Shutdown(); ImGui::DestroyContext(); ready=false; }
  }
  virtual void Pause(){}
  virtual void UnPause(){}
  virtual const char*GetPluginDescription(){ return "Portal Mod panel"; }
  virtual void LevelInit(const char*){}
  virtual void ServerActivate(void*,int,int){}
  virtual void GameFrame(bool){}
  virtual void LevelShutdown(){}
  virtual void ClientActive(void*){}
  virtual void ClientDisconnect(void*){}
  virtual void ClientPutInServer(void*,const char*){}
  virtual void SetCommandClient(int){}
  virtual void ClientSettingsChanged(void*){}
  virtual int ClientConnect(bool*,void*,const char*,const char*,char*,int){ return 0; }
  virtual int ClientCommand(void*,const void*){ return 0; }
  virtual int NetworkIDValidated(const char*,const char*){ return 0; }
  virtual void OnQueryCvarValueFinished(int,void*,int,const char*,const char*){}
  virtual void OnEdictAllocated(void*){}
  virtual void OnEdictFreed(const void*){}
};
static Plugin plugin;
extern "C" __declspec(dllexport) void*CreateInterface(const char*name,int*rc){
  bool ok=!strcmp(name,"ISERVERPLUGINCALLBACKS003");
  if(rc) *rc=ok?0:1;
  return ok?&plugin:nullptr;
}
BOOL WINAPI DllMain(HINSTANCE h,DWORD r,LPVOID){ if(r==DLL_PROCESS_ATTACH) self=h; return TRUE; }
