// Launch the actual release on an isolated non-input desktop. No mouse
// events, desktop switching, UI recording, or pointer changes.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdio>
#include <string>
#pragma comment(lib,"user32")
struct Own{DWORD pid=0;HWND h=nullptr;};
static BOOL CALLBACK owned(HWND h,LPARAM data){
 auto& app=*reinterpret_cast<Own*>(data);
 DWORD pid=0;GetWindowThreadProcessId(h,&pid);if(pid!=app.pid)return TRUE;
 wchar_t name[128]{};GetClassNameW(h,name,128);
 if(!wcscmp(name,L"PokeTrail.Desktop.3.0.0")){app.h=h;return FALSE;}
 return TRUE;
}
int wmain(int argc,wchar_t** argv){
 if(argc!=2)return 2;
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 auto deskname=std::wstring(L"PokeTrailQA-")+std::to_wstring(GetCurrentProcessId());
 auto desktop=CreateDesktopW(deskname.c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);
 if(!desktop){printf("No private QA desktop (%lu)\n",GetLastError());return 3;}
 STARTUPINFOW si{sizeof(si)};si.lpDesktop=deskname.data();
 PROCESS_INFORMATION pi{};auto path=std::wstring(L"\"")+argv[1]+L"\"";
 if(!CreateProcessW(argv[1],path.data(),nullptr,nullptr,FALSE,0,nullptr,nullptr,&si,&pi)){
  printf("Process error %lu\n",GetLastError());CloseDesktop(desktop);return 4;
 }
 Own app{pi.dwProcessId};
 int code=1;DWORD status=0;
 WaitForInputIdle(pi.hProcess,4500);
 for(int i=0;i<60&&!app.h;i++){
  EnumDesktopWindows(desktop,owned,(LPARAM)&app);
  if(!app.h&&WaitForSingleObject(pi.hProcess,75)==WAIT_OBJECT_0)break;
 }
 if(app.h){
  RECT r{};GetClientRect(app.h,&r);
  DWORD_PTR answer=0;bool responsive=SendMessageTimeoutW(app.h,WM_NULL,0,0,SMTO_ABORTIFHUNG,3000,&answer)!=0;
  printf("Window %.0fx%.0f responsive=%d\n",double(r.right),double(r.bottom),int(responsive));
  auto hit=[&](int x,int y)->int{
   POINT pt{MulDiv(x,r.right,720),MulDiv(y,r.bottom,634)};ClientToScreen(app.h,&pt);
   DWORD_PTR reply=0;
   if(!SendMessageTimeoutW(app.h,WM_NCHITTEST,0,MAKELPARAM(pt.x,pt.y),SMTO_ABORTIFHUNG,2500,&reply))return -1;
   return int(reply);
  };
  bool accessible=hit(496,28)==HTCLIENT&&hit(380,28)==HTCLIENT&&hit(300,28)==HTCAPTION&&hit(252,27)==HTCAPTION&&hit(360,180)==HTCLIENT&&
                  hit(635,28)==HTCLIENT&&hit(679,28)==HTCLIENT;
  printf("Title bar drag area, update and replay buttons hit test %s\n",accessible?"PASS":"FAIL");
  // Post only to the process we just launched on this non-input desktop.
  auto send=[&](UINT m,WPARAM w=0,LPARAM l=0){
   DWORD_PTR result=0;
   return SendMessageTimeoutW(app.h,m,w,l,SMTO_ABORTIFHUNG,3000,&result)!=0;
  };
  auto click=[&](int x){
   LPARAM pt=MAKELPARAM(MulDiv(x,r.right,720),MulDiv(28,r.bottom,634));
   return send(WM_LBUTTONDOWN,MK_LBUTTON,pt)&&send(WM_LBUTTONUP,0,pt);
  };
  auto waitFor=[&](int state){
   for(int n=0;n<120;n++){
    if(!IsWindow(app.h)||WaitForSingleObject(pi.hProcess,0)!=WAIT_TIMEOUT)return false;
    bool visible=!!IsWindowVisible(app.h),iconic=!!IsIconic(app.h);
    // On a private desktop with no Explorer, closing may fall back to
    // taskbar minimization. A shell fixture tests the two cases separately.
    if(state==0?(visible&&!iconic):state==1?(visible&&iconic):(!visible||iconic))return true;
    Sleep(20);
   }
   return false;
  };
  bool ok=responsive&&accessible&&r.right>200&&r.bottom>200&&waitFor(0);
  if(ok)ok=click(635)&&waitFor(1)&&send(WM_SYSCOMMAND,SC_RESTORE)&&waitFor(0);
  for(int j=0;ok&&j<3;j++)
   ok=send(WM_SYSCOMMAND,SC_MINIMIZE)&&waitFor(1)&&send(WM_SYSCOMMAND,SC_RESTORE)&&waitFor(0);
  printf("Minus and repeated taskbar minimize/restore %s\n",ok?"PASS":"FAIL");
  if(ok)ok=click(679)&&waitFor(2)&&send(WM_APP+30)&&waitFor(0);
  if(ok)ok=send(WM_SYSCOMMAND,SC_CLOSE)&&waitFor(2)&&send(WM_APP+28,0,MAKELPARAM(WM_LBUTTONUP,1))&&waitFor(0);
  if(ok)ok=send(WM_CLOSE)&&waitFor(2)&&send(WM_APP+30)&&waitFor(0);
  printf("X, system close, close message and reopen without terminating %s\n",ok?"PASS":"FAIL");
  if(ok)code=0;
  // WM_CLOSE now intentionally keeps PokéTrail alive. Exercise shutdown
  // only on this isolated child, never by broadcasting a session message.
  if(IsWindow(app.h)){send(WM_QUERYENDSESSION,0,ENDSESSION_LOGOFF);send(WM_ENDSESSION,TRUE,ENDSESSION_LOGOFF);}
 }else printf("No matching application window\n");
 if(WaitForSingleObject(pi.hProcess,6500)==WAIT_TIMEOUT){
  printf("Self-test failed to shut down\n");
  // This handle belongs solely to the QA process launched above.
  TerminateProcess(pi.hProcess,12);code=6;
 }
 GetExitCodeProcess(pi.hProcess,&status);
 CloseHandle(pi.hProcess);CloseHandle(pi.hThread);CloseDesktop(desktop);
 printf("release exit %lu\n",status);return code?code:int(status);
}
