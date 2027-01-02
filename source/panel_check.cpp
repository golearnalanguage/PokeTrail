// Exercise the real PokéTrail panel, its native system commands and its menu.
// No switches of the input desktop. The shell and cursor worker are test
// doubles so the test can't replace the user's cursor or tray icons.
#include "../engine/desktop.hpp"
#include "../engine/studio.hpp"
#include "../engine/upgrade.hpp"
#include "../engine/login.hpp"
#include "../engine/install.hpp"
#include "../engine/preferences.hpp"
#include "../engine/collection.hpp"
#include <cstdio>
namespace qa {
bool available=true,hasIcon=false,legacy=false,initialized=false,alive=true;
int step=0,command=0,menus=0,deletes=0,shutdowns=0,failure=0;
constexpr UINT_PTR tick=0x731a;
void CALLBACK verify(HWND,UINT,UINT_PTR,DWORD);
BOOL WINAPI notify(DWORD op,NOTIFYICONDATAW* icon){
 if(icon->uID!=1||!icon->hWnd) return FALSE;
 if(op==NIM_DELETE){deletes++;hasIcon=false;return TRUE;}
 if(!initialized&&op==NIM_ADD){
  initialized=true;
  if(!SetTimer(icon->hWnd,tick,55,verify))ExitProcess(88);
 }
 if(!available){hasIcon=false;return FALSE;}
 if(op==NIM_SETVERSION)return !legacy;
 if(op==NIM_ADD){bool fresh=!hasIcon;hasIcon=true;return fresh;}
 return hasIcon;
}
BOOL WINAPI menu(HMENU m,UINT flags,int,int,int,HWND,const RECT*){
 wchar_t text[80]={};
 if(!(flags&TPM_RETURNCMD)||!GetMenuStringW(m,4,text,80,MF_BYCOMMAND)||
     wcscmp(text,L"退出并还原指针")||GetMenuDefaultItem(m,FALSE,0)!=1)failure=91;
 ++menus;
 int result=command;command=0;return result;
}
}
namespace trail {
struct IsolatedPrefs{
 Settings load()const{return {};}
 bool write(const Settings&)const{return true;}
};
struct IsolatedWorker{
 void configure(const Settings&){}
 void start(HWND h){PostMessageW(h,StateChanged,1,0);}
 bool requested()const{return qa::alive;}
 void enable(bool active){qa::alive=active;}
 void shutdown(){qa::shutdowns++;qa::alive=false;}
 int recordingMode()const{return -1;}
 void toggleRecording(){}
};
}
#define Shell_NotifyIconW qa::notify
#define TrackPopupMenu qa::menu
#define PreferencesFile IsolatedPrefs
#define Desktop IsolatedWorker
#include "../engine/main.cpp"
#undef Desktop
#undef PreferencesFile
#undef TrackPopupMenu
#undef Shell_NotifyIconW
namespace qa {
void CALLBACK verify(HWND h,UINT,UINT_PTR,DWORD){
 constexpr UINT restore=trail::restoreMessage,mouse=trail::trayMessage;
 bool shown=IsWindowVisible(h),mini=IsIconic(h);
 bool panel=shown&&!mini,task=shown&&mini,hidden=!shown;
 auto expect=[&](bool ok,const char* name){
  ok=ok&&alive&&!shutdowns&&!deletes&&!failure;
  printf("%s %2d %-45s visible=%d iconic=%d tray=%d\n",ok?"PASS":"FAIL",step,name,shown,mini,hasIcon);
  fflush(stdout);
  if(!ok){if(!failure)failure=step+10;KillTimer(h,tick);DestroyWindow(h);}
  return ok;
 };
 auto send=[&](UINT msg,WPARAM w=0,LPARAM l=0){return SendMessageW(h,msg,w,l);};
 auto click=[&](int x){
  RECT r{};GetClientRect(h,&r);
  LPARAM point=MAKELPARAM(MulDiv(x,r.right,720),MulDiv(28,r.bottom,634));
  send(WM_LBUTTONDOWN,MK_LBUTTON,point);send(WM_LBUTTONUP,0,point);
 };
 auto tray=[&](UINT msg){send(mouse,0,MAKELPARAM(msg,1));};
 auto explorer=[&](){send(RegisterWindowMessageW(L"TaskbarCreated"));};
 auto state=step++;
 switch(state){
 case 0:
  if(expect(panel&&hasIcon&&(GetWindowLongPtrW(h,GWL_EXSTYLE)&WS_EX_APPWINDOW),"panel ready"))click(635);
  break;
 case 1:if(expect(task,"minus -> taskbar"))send(WM_SYSCOMMAND,SC_RESTORE);break;
 case 2:if(expect(panel,"normal restore"))send(WM_SYSCOMMAND,SC_MINIMIZE);break;
 case 3:if(expect(task,"taskbar click -> minimize"))send(WM_SYSCOMMAND,SC_RESTORE);break;
 case 4:if(expect(panel,"taskbar click -> restore"))click(679);break;
 case 5:if(expect(hidden&&hasIcon,"X -> tray, worker still running"))tray(NIN_SELECT);break;
 case 6:if(expect(panel,"left click tray -> panel"))send(WM_SYSCOMMAND,SC_CLOSE);break;
 case 7:if(expect(hidden,"system close -> tray"))send(restore);break;
 case 8:if(expect(panel,"relaunch -> panel"))send(WM_CLOSE);break;
 case 9:if(expect(hidden,"window close -> tray")){command=1;tray(WM_CONTEXTMENU);}break;
 case 10:if(expect(panel&&menus==1,"tray menu -> open"))send(WM_SYSCOMMAND,SC_MINIMIZE);break;
 case 11:if(expect(task,"minimized, close from taskbar"))send(WM_SYSCOMMAND,SC_CLOSE);break;
 case 12:if(expect(hidden&&hasIcon,"minimized close -> tray"))tray(NIN_KEYSELECT);break;
 case 13:if(expect(panel,"keyboard restore, accessible panel")){available=false;click(679);}break;
 case 14:if(expect(task&&!hasIcon,"no tray -> safe taskbar fallback")){available=true;send(WM_TIMER,trail::trayTimer);}break;
 case 15:if(expect(task&&hasIcon,"tray retry leaves taskbar alone"))send(WM_CLOSE);break;
 case 16:if(expect(hidden&&hasIcon,"tray available again")){available=false;explorer();}break;
 case 17:if(expect(task&&!hasIcon,"Explorer restart with hidden panel")){available=true;legacy=true;explorer();}break;
 case 18:if(expect(task&&hasIcon,"Explorer restored -> tray ready"))tray(WM_LBUTTONUP);break;
 case 19:if(expect(panel,"legacy callback opens minimized window"))click(679);break;
 case 20:if(expect(hidden,"legacy system tray")){command=1;tray(WM_RBUTTONUP);}break;
 case 21:if(expect(panel&&menus==2,"legacy tray menu -> open")){legacy=false;hasIcon=false;explorer();click(679);}break;
 case 22:if(expect(hidden&&hasIcon,"dismiss right-click menu")){command=0;tray(WM_CONTEXTMENU);}break;
 case 23:
  if(expect(hidden&&menus==3,"still alive, only menu item 4 can quit")){
   KillTimer(h,tick);command=4;tray(WM_CONTEXTMENU);
  }break;
 }
}
}
int wmain(){
 using namespace qa;
 auto name=std::wstring(L"PokeTrailMenus-")+std::to_wstring(GetCurrentProcessId());
 HDESK d=CreateDesktopW(name.c_str(),nullptr,nullptr,0,GENERIC_ALL,nullptr);
 HDESK orig=GetThreadDesktop(GetCurrentThreadId());
 if(!d||!SetThreadDesktop(d)){printf("QA desktop error %lu\n",GetLastError());return 2;}
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 int result=0;
 try{trail::App app;result=app.run(GetModuleHandleW(nullptr),false,nullptr,false);}
 catch(const std::exception& e){printf("QA error %s\n",e.what());result=90;}
 CoUninitialize();SetThreadDesktop(orig);CloseDesktop(d);
 printf("Exit %d steps %d menus %d shutdowns %d deletes %d\n",result,step,menus,shutdowns,deletes);
 if(failure)return failure;
 if(result||step!=24||menus!=4||alive||hasIcon||shutdowns!=1||deletes!=1)return 93;
 puts("PASS panel lifetime, taskbar, tray, recovery and one cleanup on explicit exit");return 0;
}
