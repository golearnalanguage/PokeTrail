#include "desktop.hpp"
#include "studio.hpp"
#include "upgrade.hpp"
#include "login.hpp"
#include "install.hpp"
#include "preferences.hpp"
#include "collection.hpp"

namespace trail {
constexpr const wchar_t* appClass=L"PokeTrail.Desktop.3.0.0";
constexpr UINT trayMessage=WM_APP+28,restoreMessage=WM_APP+30;
constexpr UINT_PTR updateTimer=51,pollTimer=52,packTimer=53,trayTimer=54;
constexpr int hotID=517;
inline float windowScale(HMONITOR monitor){
 UINT dpi=96,dpiY=96;
 GetDpiForMonitor(monitor,MDT_EFFECTIVE_DPI,&dpi,&dpiY);
 MONITORINFO info{sizeof(info)};GetMonitorInfoW(monitor,&info);auto& r=info.rcWork;
 return min(dpi/96.f,min((r.right-r.left-24)/W,(r.bottom-r.top-24)/H));
}
class App {
 HWND wnd=nullptr;
 CursorPair original;
 WindowDots localDots;
 Desktop desktop;
 Studio u;
 catalog::Collection collection;
 Paint g;
 ComPtr<ID2D1HwndRenderTarget> target;
 PreferencesFile config;
 LoginLink login;
 void setLogin(){
  bool on=!u.login;
  bool ok=login.set(on);
  u.login=login.enabled();
  if(!ok||u.login!=on){
   show();u.tell(L"登录项未能更改。请检查启动文件夹和程序路径",5);return;
  }
  if(on){dirty=true;write();}
  u.tell(on?L"下次登录时，自动在后台启用当前伙伴":L"已关闭登录时自动启用",3.2f);
 }
 NOTIFYICONDATAW ni{};
 float scale=1;
 bool tray=false,trayV4=false,closing=false,tracked=false,dirty=false;
 int announced=0;
 bool manualCheck=false,resumingUpdate=false;
 std::shared_ptr<releases::Job> pending;
 bool hasFocus=false,presenting=false;
 UINT taskCreated=0;
 double tickAt=0,next=0,saveAt=0,rendered=0,lastInput=0,displayHz=120;
 int errors=0;
 Handle timer=preciseTimer();
 Handle locks[std::size(editions)];
 static LRESULT CALLBACK windowProc(HWND h,UINT msg,WPARAM w,LPARAM l){
  auto* self=(App*)GetWindowLongPtrW(h,GWLP_USERDATA);
  if(msg==WM_NCCREATE){
   self=(App*)((CREATESTRUCT*)l)->lpCreateParams;self->wnd=h;
   SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)self);
  }
  if(self)return self->handle(msg,w,l);return DefWindowProcW(h,msg,w,l);
 }
 void write(){if(dirty){dirty=false;if(!config.write(u.cfg))u.tell(L"无法写入本机设置，本次仍可使用");}}
 void save(){
  localDots.select(u.cfg.theme);
  desktop.configure(u.cfg);dirty=true;saveAt=seconds()+.4;
 }
 void setupTray(){
  ni.cbSize=sizeof(ni);ni.hWnd=wnd;ni.uID=1;
  ni.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP|NIF_SHOWTIP;ni.uCallbackMessage=trayMessage;
  ni.hIcon=(HICON)LoadImageW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(101),IMAGE_ICON,
   GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),LR_SHARED);
  wcscpy_s(ni.szTip,u.active?L"PokéTrail 3.0.0 · 桌面指针已启用":L"PokéTrail 3.0.0 · 点击打开伙伴面板");
  tray=Shell_NotifyIconW(NIM_ADD,&ni)||Shell_NotifyIconW(NIM_MODIFY,&ni);
  ni.uVersion=NOTIFYICON_VERSION_4;
  trayV4=tray&&Shell_NotifyIconW(NIM_SETVERSION,&ni);
  if(tray)KillTimer(wnd,trayTimer);
  else SetTimer(wnd,trayTimer,5000,nullptr);
 }
 void updateTray(){
  if(!tray)return;
  wstring text=u.active?L"PokéTrail 3.0.0 · 桌面指针已启用":L"PokéTrail 3.0.0 · 桌面指针已暂停";
  if(!u.newer.empty())text+=L" · 新版 "+u.newer+L" 可更新";
  else if(u.hotkeyWorks)text+=L"  "+u.hotkey;
  wcscpy_s(ni.szTip,text.c_str());Shell_NotifyIconW(NIM_MODIFY,&ni);
 }
 void failUpdate(const wstring& message){
  manualCheck=false;u.checking=false;u.download=-1;next=0;
  if(!IsWindowVisible(wnd)||IsIconic(wnd))show();
  u.tell(message,6);
 }
 void beginJob(const releases::Release* release=nullptr){
  try{
   pending=std::make_shared<releases::Job>();
   if(release){pending->install=true;pending->release=*release;}
   u.latestUntil=0;u.checking=true;u.download=release?0:-1;next=0;
   if(!SetTimer(wnd,pollTimer,80,nullptr))throw std::runtime_error("timer");
   std::thread([job=pending](){job->run();}).detach();
  }catch(...){
   KillTimer(wnd,pollTimer);pending.reset();SetTimer(wnd,updateTimer,10800000,nullptr);
   if(manualCheck)failUpdate(L"暂时无法启动更新，请稍后重试");else u.checking=false;
  }
 }
 void checkUpdate(bool manual){
  if(closing)return;
  collection.refresh(u,manual);
#ifdef TRAIL_LOCAL
  // The offline preview must not replace itself with a public build.
  SetTimer(wnd,updateTimer,86400000,nullptr);
  return;
#endif
  if(manual){
   if(!IsWindowVisible(wnd)||IsIconic(wnd))show();
   manualCheck=true;
  }
  if(!pending)beginJob();
 }
 void pollUpdate(){
  using releases::Result;
  if(!pending||closing)return;
  if(!pending->done){
   if(pending->install)u.download=pending->progress.percent.load();
   return;
  }
  KillTimer(wnd,pollTimer);
  auto job=std::move(pending);
  u.checking=false;u.download=-1;next=0;
  int version=job->release.version;
  SetTimer(wnd,updateTimer,job->result==Result::Checked?86400000:10800000,nullptr);
  if(job->result==Result::Prepared){
   if(!manualCheck||!job->install||version<=releases::current)return;
   if(!config.write(u.cfg)){failUpdate(L"无法保存设置，更新已取消。请检查磁盘空间");return;}
   dirty=false;
   if(job->transfer.accept(desktop.requested(),IsWindowVisible(wnd),IsWindowVisible(wnd)&&IsIconic(wnd))){
    // Normal shutdown also restores the native cursor and stops its guard.
    quitApp();return;
   }
   failUpdate(L"新版未能启动，当前版本仍可使用");return;
  }
  if(job->result!=Result::Checked){
   if(!manualCheck)return;
   switch(job->result){
    case Result::Untrusted:failUpdate(L"更新校验失败，已保留当前版本，请稍后重试");break;
    case Result::ReadOnly:failUpdate(L"请将 PokeTrail.exe 放在可写的本地文件夹后重试");break;
    case Result::StartFailed:failUpdate(L"无法启动更新，请检查系统提示或从官网下载");break;
    default:failUpdate(job->install?L"下载中断，当前版本未改动，点击可重试":L"暂时无法检查更新，请检查网络后重试");
   }
   return;
  }
  if(version>releases::current){
   u.newer=releases::label(version);
   updateTray();
   if(manualCheck){
    u.tell(L"正在下载新版，完成后会自动重启 PokéTrail",4);
    beginJob(&job->release);return;
   }
   if(announced!=version)u.tell(L"有新版 "+u.newer+L"，点击顶部按钮即可更新",6);
   if(tray&&announced!=version){
    auto hint=ni;hint.uFlags=NIF_INFO;hint.dwInfoFlags=NIIF_INFO|NIIF_NOSOUND;
    wcscpy_s(hint.szInfoTitle,L"PokéTrail 有新版本");
    auto text=L"点击下载 "+u.newer+L" 并自动重启 PokéTrail，保留当前设置。";
    wcscpy_s(hint.szInfo,text.c_str());
    Shell_NotifyIconW(NIM_MODIFY,&hint);
   }
   announced=version;
  }else{
   u.newer.clear();updateTray();
   if(manualCheck)u.confirmLatest(seconds());
  }
  manualCheck=false;
 }
 void popup(){
  HMENU menu=CreatePopupMenu();
  AppendMenuW(menu,MF_STRING,1,L"打开伙伴面板");
  auto txt=wstring(u.active?L"暂停桌面指针":L"启用桌面指针")+(u.hotkeyWorks?L"\t"+u.hotkey:L"");
  AppendMenuW(menu,MF_STRING,2,txt.c_str());
  HMENU pets=CreatePopupMenu();
  for(int i=0;i<Total;++i)if(u.packs.present(i))AppendMenuW(pets,MF_STRING|(i==u.cfg.theme?MF_CHECKED:0),20+i,themes[i].cn);
  AppendMenuW(menu,MF_POPUP,UINT_PTR(pets),L"切换伙伴");
  AppendMenuW(menu,MF_STRING|(u.cfg.keep?MF_CHECKED:0),3,L"保留系统指针");
  int recording=desktop.recordingMode();
  AppendMenuW(menu,MF_STRING|(recording<0?MF_GRAYED:recording?MF_CHECKED:0),7,
              recording<0?L"当前系统不支持截图隐藏":L"允许录屏显示伙伴（串流显示）");
  u.login=login.enabled();
  AppendMenuW(menu,MF_STRING|(u.login?MF_CHECKED:0),5,L"登录时自动启用");
  wstring updateText=u.updateLabel();
  AppendMenuW(menu,MF_STRING|(pending&&manualCheck?MF_GRAYED:0),6,updateText.c_str());
  AppendMenuW(menu,MF_SEPARATOR,0,nullptr);AppendMenuW(menu,MF_STRING,4,L"退出并还原指针");
  SetMenuDefaultItem(menu,1,FALSE);
  POINT p{};GetCursorPos(&p);SetForegroundWindow(wnd);
  int code=TrackPopupMenu(menu,TPM_RIGHTBUTTON|TPM_RETURNCMD|TPM_NONOTIFY|TPM_BOTTOMALIGN,p.x,p.y,0,wnd,nullptr);
  DestroyMenu(menu);PostMessageW(wnd,WM_NULL,0,0);
  if(code==7)desktop.toggleRecording();
  if(code==6)checkUpdate(true);
  if(code==5)setLogin();if(code==1)show();if(code==2)toggle();if(code==3)u.act(ToggleKeep);if(code>=20&&code<20+Total)u.select(code-20);
  if(code==4)quitApp();
 }
 void show(){
  if(IsIconic(wnd))ShowWindow(wnd,SW_RESTORE);
  else ShowWindow(wnd,SW_SHOWNORMAL);
  SetForegroundWindow(wnd);next=0;tickAt=seconds();
 }
 void hidePanel(){
  write();
  // Never hide the only way back to the panel while Explorer is restarting.
  if(!tray||!Shell_NotifyIconW(NIM_MODIFY,&ni))setupTray();
  if(tray)ShowWindow(wnd,SW_HIDE);
  else if(!IsIconic(wnd))ShowWindow(wnd,SW_MINIMIZE);
 }
 void quitApp(){
  closing=true;
  DestroyWindow(wnd); // WM_DESTROY stops the worker and restores the cursor.
 }
 void bindKeys(){
  if(u.hotkeyWorks)UnregisterHotKey(wnd,hotID);
  u.hotkey=L"Ctrl + Alt + F10";
  u.hotkeyWorks=!!RegisterHotKey(wnd,hotID,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F10);
  if(!u.hotkeyWorks){
   u.hotkeyWorks=!!RegisterHotKey(wnd,hotID,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,VK_F11);
   u.hotkey=L"Ctrl + Alt + F11";
  }
 }
 // An earlier instance can keep serving the desktop during preview. Only the
 // explicitly labelled switch button may request its normal, saving exit.
 // Never signal another copy, a guard process or another installation.
 bool reserveCursor(bool switchButton){
  if(locks[0].h)return true;
  if(HWND previous=earlierWindow()){
   if(!switchButton||!u.replacing){
    u.replacing=true;show();u.tell(L"请在面板右下角切换到 3.0.0",3);return false;
   }
   switch(leaveEarlierVersion(previous)){
    case OldExit::Other:u.tell(L"请先退出其他位置的 PokéTrail，再启用新版",5);return false;
    case OldExit::Waiting:u.tell(L"旧版还在退出，请稍后再试",5);return false;
    case OldExit::Done:break;
   }
   dirty=true;write();
  }
  for(size_t j=0;j<std::size(editions);j++)if(!reserveEarlier(locks[j],editions[j].mutex)){
   for(auto& lock:locks)lock.reset();
   u.tell(L"旧版仍在运行，请先从托盘退出",4);return false;
  }
  if(u.replacing){
   u.replacing=false;original.load();bindKeys();updateTray();
  }
  return true;
 }
 void toggle(bool switchButton=false){
  bool b=!desktop.requested();
  if(b){
   if(HWND w=FindWindowW(L"Lumos.Q.Overlay",nullptr);w&&IsWindowVisible(w)){
    show();u.tell(L"请先暂停 Lumos 魔杖，避免两个指针同时跟随。",5);return;
   }
   if(!reserveCursor(switchButton))return;
   if(!u.hotkeyWorks)bindKeys();
  }
  u.tell(b?L"正在启用桌面指针…":L"正在还原指针…",2);
  desktop.configure(u.cfg);desktop.enable(b);
 }
 void cursor(){
  u.nativePin=false;
  if(!u.inside()&&GetCapture()!=wnd)return;
  int role=u.panelRole();
  if(u.active){
   HCURSOR shape=systemShape(role);
   if(!shape)shape=systemShape(0);
   if(shape&&GetCursor()!=shape)SetCursor(shape);
   return;
  }
  if(u.live()&&u.pointerArea()&&!u.cfg.keep){
   auto pin=localDots.get(u.cfg.theme,u.link(),u.pet.letter.frame());
   u.nativePin=pin!=nullptr;
   SetCursor(pin?pin:original.arrow);return;
  }
  HCURSOR c=original.slot(role);
  SetCursor(c?c:LoadCursorW(nullptr,IDC_ARROW));
 }
 void useKeys(WPARAM key){
  bool shift=GetKeyState(VK_SHIFT)<0;
  if(key==VK_ESCAPE){
   if(desktop.requested())toggle();else u.keyboard=false;
  }else if(key==VK_TAB)u.keyboardStep(shift);
  else if(key>='1'&&key<='6'){
   u.select(u.pages.first()+int(key-'1'));if(u.keyboard)u.focus=First+u.selected();
  }else if(key==VK_PRIOR||key==VK_NEXT){
   u.turnPage(key==VK_PRIOR?-1:1);
  }else if(key==VK_SPACE||key==VK_RETURN){
   if(u.keyboard&&u.focus)u.act(u.focus);else if(u.live()){u.pet.event(Event::Down);u.pet.event(Event::Up);}
   else u.select(u.cfg.theme);
  }else if(key==VK_LEFT||key==VK_RIGHT||key==VK_UP||key==VK_DOWN){
   int d=(key==VK_LEFT||key==VK_DOWN)?-1:1;
   if(u.keyboard&&(u.focus==SizeBar||u.focus==StrengthBar||u.focus==DistanceBar)){
    if(u.focus==SizeBar)u.cfg.size=clamp(u.cfg.size+d*(shift?8:2),Smallest,Biggest);
    else if(u.focus==DistanceBar)u.cfg.distance=clamp(u.cfg.distance+d*(shift?4:1),0,MaxDistance);
    else u.cfg.power=clamp(u.cfg.power+d*(shift?10:2),0,100);
    u.change();
   }else{
    if(key==VK_UP||key==VK_DOWN)u.turnPage(key==VK_UP?-1:1);
    else if(u.keyboard&&(u.focus==PrevPage||u.focus==NextPage))u.turnPage(d);
    else u.stepSelection(d);
   }
  }
  if(u.pointerArea())cursor();
 }
 void render(){
  if(presenting||!IsWindowVisible(wnd)||IsIconic(wnd))return;
  presenting=true;
  try{
   RECT r{};GetClientRect(wnd,&r);if(r.right<2||r.bottom<2){presenting=false;return;}
   if(!target){
    auto props=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_DEFAULT,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_IGNORE),96,96);
    auto win=D2D1::HwndRenderTargetProperties(wnd,SizeU(r.right,r.bottom),D2D1_PRESENT_OPTIONS_IMMEDIATELY);
    check(g.factory->CreateHwndRenderTarget(props,win,&target));g.set(target.Get());
   }
   double now=seconds();float dt=(float)clamp(now-tickAt,.00025,.08);
   const int prior=u.pet.letter.frame();bool wasLive=u.live();
   tickAt=now;u.tick(dt);
   if(((!u.active&&prior!=u.pet.letter.frame())||wasLive!=u.live())&&u.pointerArea()&&u.live()&&u.inside()){
    // Finish the local morph at rest, including during text selection.
    // Never overwrite the cursor of a window which covers the preview.
    POINT where{};
    if(GetCapture()==wnd||(GetCursorPos(&where)&&WindowFromPoint(where)==wnd))cursor();
   }
   g.begin(scale);u.render(g);check(g.end());errors=0;rendered=now;
  }catch(...){
   g.set(nullptr);target.Reset();errors++;
   if(errors>2&&!closing){
    closing=true;desktop.shutdown();
    MessageBoxW(wnd,L"无法建立 3D 绘制环境。请检查图形驱动，重新打开 PokéTrail。",L"PokéTrail",MB_OK|MB_ICONERROR);
    quitApp();
   }
  }
  presenting=false;
 }
 LRESULT handle(UINT msg,WPARAM w,LPARAM l){
  if(taskCreated&&taskCreated==msg){
   setupTray();
   if(!tray&&!IsWindowVisible(wnd))ShowWindow(wnd,SW_SHOWMINNOACTIVE);
   return 0;
  }
  auto coord=[&](){return V{GET_X_LPARAM(l)/scale,GET_Y_LPARAM(l)/scale};};
  switch(msg){
  case WM_CREATE:{
   u.replacing=earlierWindow()!=nullptr;
   u.hotkeyWorks=false;if(!u.replacing)bindKeys();
   setupTray();SetTimer(wnd,updateTimer,4800,nullptr);taskCreated=RegisterWindowMessageW(L"TaskbarCreated");
   DWORD corner=2;DwmSetWindowAttribute(wnd,33,&corner,sizeof(corner));
   MARGINS margins{1,1,1,1};DwmExtendFrameIntoClientArea(wnd,&margins);
   return 0;
  }
  case WM_NCCALCSIZE:if(w)return 0;break;
  case WM_NCHITTEST:{
   POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(wnd,&p);
   if(u.which({p.x/scale,p.y/scale})==TitleBar)return HTCAPTION;
   return HTCLIENT;
  }
  case WM_NCLBUTTONDBLCLK:return 0;
  case WM_DISPLAYCHANGE:case WM_EXITSIZEMOVE:
   displayHz=monitorHz(MonitorFromWindow(wnd,MONITOR_DEFAULTTONEAREST));next=0;break;
  case WM_DPICHANGED:{
   RECT* n=(RECT*)l;auto monitor=MonitorFromRect(n,MONITOR_DEFAULTTONEAREST);scale=windowScale(monitor);displayHz=monitorHz(monitor);
   SetWindowPos(wnd,nullptr,n->left,n->top,int(round(W*scale)),int(round(H*scale)),SWP_NOACTIVATE|SWP_NOZORDER);
   next=0;return 0;
  }
  case WM_ACTIVATE:
   hasFocus=LOWORD(w)!=WA_INACTIVE;
   if(hasFocus)u.login=login.enabled();else u.cancel();next=0;break;
  case WM_SIZE:
   if(w==SIZE_MINIMIZED)write();
   else if(target){
    if(FAILED(target->Resize(SizeU(LOWORD(l),HIWORD(l))))){g.set(nullptr);target.Reset();}
   }
   next=0;return 0;
  case WM_ERASEBKGND:return 1;
  case WM_PAINT:{
   PAINTSTRUCT ps;BeginPaint(wnd,&ps);EndPaint(wnd,&ps);next=0;return 0;
  }
  case WM_SETCURSOR:
   if(LOWORD(l)==HTCLIENT||LOWORD(l)==HTCAPTION){
    POINT p{};GetCursorPos(&p);ScreenToClient(wnd,&p);
    V here{p.x/scale,p.y/scale};u.point(here);
    cursor();return TRUE;
   }
   break;
  case WM_MOUSEMOVE:{
   if(!tracked){TRACKMOUSEEVENT tr{sizeof(tr),TME_LEAVE,wnd,0};TrackMouseEvent(&tr);tracked=true;}
   u.point(coord());cursor();
    if(seconds()-lastInput>.58)next=0;
    lastInput=seconds();return 0;
  }
  case WM_MOUSELEAVE:
   tracked=false;if(GetCapture()!=wnd)u.point({-999,-999});return 0;
  case WM_LBUTTONDOWN:case WM_RBUTTONDOWN:case WM_MBUTTONDOWN:
  case WM_LBUTTONDBLCLK:case WM_RBUTTONDBLCLK:case WM_MBUTTONDBLCLK:{
   int b=msg==WM_LBUTTONDOWN||msg==WM_LBUTTONDBLCLK?1:msg==WM_RBUTTONDOWN||msg==WM_RBUTTONDBLCLK?2:3;
   tickAt=max(tickAt,seconds()-.009);u.press(coord(),b,msg==WM_LBUTTONDBLCLK);
   if(u.pressed!=None||u.live())SetCapture(wnd);
   cursor();next=0;lastInput=seconds();return 0;
  }
  case WM_LBUTTONUP:case WM_RBUTTONUP:case WM_MBUTTONUP:{
   int b=msg==WM_LBUTTONUP?1:msg==WM_RBUTTONUP?2:3;u.release(coord(),b);
   if(GetCapture()==wnd&&!u.leftHeld&&!u.rightHeld&&!u.midHeld)ReleaseCapture();
   if(IsWindowVisible(wnd))cursor();next=0;lastInput=seconds();return 0;
  }
  case WM_CAPTURECHANGED:if(u.pressed||u.leftHeld||u.midHeld||u.rightHeld)u.cancel();break;
  case WM_MOUSEWHEEL:case WM_MOUSEHWHEEL:{
   POINT p{GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(wnd,&p);
   u.point({p.x/scale,p.y/scale});u.wheel(float(GET_WHEEL_DELTA_WPARAM(w))/WHEEL_DELTA);
   next=0;lastInput=seconds();return 0;
  }
  case WM_KEYDOWN:useKeys(w);next=0;lastInput=seconds();return 0;
  case WM_HOTKEY:if(w==hotID)toggle();return 0;
  // Let DefWindowProc handle taskbar minimize/restore normally. Only a
  // close request, including Alt+F4 and the preview X, goes to the tray.
  case WM_TIMER:
   if(w==trayTimer){if(!tray)setupTray();return 0;}
   if(w==packTimer){if(!collection.poll(u))KillTimer(wnd,packTimer);next=0;return 0;}
   if(w==pollTimer){pollUpdate();return 0;}
   if(w==updateTimer){KillTimer(wnd,updateTimer);checkUpdate(false);return 0;}
   break;
  case trayMessage:
   if(LOWORD(l)==NIN_BALLOONUSERCLICK&&!u.newer.empty())checkUpdate(true);
   if(LOWORD(l)==WM_LBUTTONUP||LOWORD(l)==NIN_SELECT||LOWORD(l)==NIN_KEYSELECT)show();
   if(LOWORD(l)==WM_CONTEXTMENU||(!trayV4&&LOWORD(l)==WM_RBUTTONUP))popup();
   return 0;
  case restoreMessage:show();return 0;
  case CaptureFailed:show();u.tell(L"无法切换截图隐藏，请检查当前系统支持情况",5);return 0;
  case StateChanged:{
   bool before=u.active;u.active=w!=0;
   int err=int(l)>>1;bool keep=!!(l&1);
   if(!u.active&&!desktop.requested())original.load();
   // Activation often happens while the mouse is still over the
   // button. Apply the new role without waiting for another WM_MOUSEMOVE.
   POINT pt{};
   if(GetCursorPos(&pt)&&(GetCapture()==wnd||WindowFromPoint(pt)==wnd)){
    ScreenToClient(wnd,&pt);u.point({pt.x/scale,pt.y/scale});cursor();
   }
   if(err==5){
    u.tell(L"指针还原未完成，请在鼠标属性中重新应用指针方案",8);
    if(!IsWindowVisible(wnd))show();
   }else if(!u.active&&err){
    u.tell(L"桌面渲染暂时不可用，请重新启用",5);
    if(!IsWindowVisible(wnd))show();
   }else if(u.active&&keep&&!u.cfg.keep)u.tell(L"已启用跟随模式，保留原指针",5);
   else if(u.active&&err==2)u.tell(L"已启用，部分滚动输入可能不可用",5);
   else if(u.active&&!before&&!resumingUpdate)u.tell(L"桌面已启用，点 × 可收至托盘",2.3f);
   else if(!u.active&&before)u.tell(L"已暂停，系统指针已还原");
   resumingUpdate=false;updateTray();next=0;return 0;
  }
  case WM_QUERYENDSESSION:if(pending){pending->progress.cancel=true;manualCheck=false;}write();desktop.enable(false);return TRUE;
  case WM_ENDSESSION:if(w&&!closing)quitApp();return 0;
  case WM_CLOSE:if(!closing)hidePanel();return 0;
  case WM_DESTROY:
   if(pending)pending->progress.cancel=true;
   collection.cancel();KillTimer(wnd,packTimer);
   KillTimer(wnd,updateTimer);KillTimer(wnd,pollTimer);KillTimer(wnd,trayTimer);
   desktop.shutdown();write();if(tray)Shell_NotifyIconW(NIM_DELETE,&ni);
   if(u.hotkeyWorks)UnregisterHotKey(wnd,hotID);
   PostQuitMessage(0);return 0;
  }
  return DefWindowProcW(wnd,msg,w,l);
 }
public:
 int run(HINSTANCE instance,bool atLogin,releases::Handoff* resume,bool rollback){
  u.login=login.enabled();
  if(atLogin&&(!u.login||earlierWindow()))return 0;
  u.onLogin=[this](){setLogin();};
  u.onUpdate=[this](){checkUpdate(true);};
  library.load();localDots.prepare();u.cfg=config.load();
  int savedSelection=u.cfg.theme;
  collection.open(u);localDots.select(u.cfg.theme);
  if(savedSelection!=u.cfg.theme){dirty=true;saveAt=seconds()+.45;}
  collection.wake=[this](){if(wnd)SetTimer(wnd,packTimer,collection.reader.job?12:36,nullptr);};
  u.pet.dizzy.turns.dice=uint32_t(uint64_t(seconds()*1.e7));
  u.pet.dblTime=clamp(GetDoubleClickTime()*.001f,.2f,.81f);
  u.onSwitch=[this](){toggle(true);};u.onChange=[this](){save();};
  u.ui=[this](int id){
   if(id==Minimize||id==Close)PostMessageW(wnd,WM_SYSCOMMAND,id==Minimize?SC_MINIMIZE:SC_CLOSE,0);
  };
  WNDCLASSEXW wc{sizeof(wc)};
  wc.lpfnWndProc=windowProc;wc.style=CS_DBLCLKS|CS_DROPSHADOW;
  wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(101));wc.hInstance=instance;wc.lpszClassName=appClass;
  wc.hIconSm=(HICON)LoadImageW(instance,MAKEINTRESOURCEW(101),IMAGE_ICON,16,16,LR_SHARED);
  if(!RegisterClassExW(&wc))return 1;
  POINT p={};GetCursorPos(&p);auto monitor=MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST);
  MONITORINFO info{sizeof(info)};GetMonitorInfoW(monitor,&info);auto r=info.rcWork;
  displayHz=monitorHz(monitor);scale=windowScale(monitor);int w=int(round(W*scale)),h=int(round(H*scale));
  HWND hwnd=CreateWindowExW(WS_EX_APPWINDOW,appClass,L"PokéTrail 3.0.0 · 宝可梦 3D 指针",WS_POPUP|WS_MINIMIZEBOX|WS_SYSMENU,
     (r.left+r.right-w)/2,(r.top+r.bottom-h)/2,w,h,nullptr,nullptr,instance,this);
  if(!hwnd)return 2;
  desktop.configure(u.cfg);desktop.start(hwnd);
  collection.refresh(u);
  if(resume){
   if(WaitForSingleObject(resume->active,0)==WAIT_OBJECT_0){toggle();resumingUpdate=desktop.requested();}
   if(!rollback&&resume->wasMinimized()){
    ShowWindow(wnd,SW_SHOWMINNOACTIVE);
   }else if(rollback||!tray||WaitForSingleObject(resume->visible,0)==WAIT_OBJECT_0){
    show();render();
    if(errors&&!rollback){DestroyWindow(wnd);return 2;}
   }
   u.tell(rollback?L"新版启动失败，已恢复原版本":L"已更新至 "+releases::label(releases::current)+L"，设置已保留",5);
   SetEvent(resume->started);
  }else if(atLogin){
   toggle();
   if(!desktop.requested())show();
   else if(!tray)ShowWindow(wnd,SW_SHOWMINNOACTIVE);
  }else show();
  tickAt=seconds();lastInput=tickAt;
  MSG m;
  while(true){
   int n=0;
   while(n++<320&&PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){
    if(m.message==WM_QUIT)return int(m.wParam);
    TranslateMessage(&m);DispatchMessageW(&m);
   }
   double now=seconds();
   if(dirty&&now>saveAt)write();
   bool visible=IsWindowVisible(wnd)&&!IsIconic(wnd);
   if(visible&&now>=next){
    render();
    double fps=u.pages.moving()||u.playing||(u.previous&&u.pet.dizzy.active())||u.pressed||now-lastInput<.58||(u.live()&&(u.pet.idle<1.10f||u.pet.anim.type!=Act::None||u.pet.wheel.active()||u.pet.path.movingHome||u.pet.letter.changing()||u.pet.activeDetail()))?
                displayHz:(hasFocus||u.live()?60.:24.);
    double span=1/fps;
    next=(abs(next-now)<span*.46?next:now)+span;
   }
   double delay=visible?next-seconds():(dirty?.45:86400.);
   if(delay>.00008){
    if(timer.h){
     armTimer(timer,delay);HANDLE one[]={timer};
     MsgWaitForMultipleObjectsEx(1,one,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    }else MsgWaitForMultipleObjectsEx(0,nullptr,DWORD(ceil(delay*1000)),QS_ALLINPUT,MWMO_INPUTAVAILABLE);
   }
  }
 }
};
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,LPWSTR,int){
 using namespace trail;
 int count=0;LPWSTR* a=CommandLineToArgvW(GetCommandLineW(),&count);
 if(a&&count==4&&!wcscmp(a[1],L"--restore-on-exit")){
  DWORD pid=wcstoul(a[2],nullptr,10),token=wcstoul(a[3],nullptr,10);LocalFree(a);
  return watchCursor(pid,token);
 }
 releases::Handoff session;
 bool resumed=false,rollback=false;
 if(a&&count==4){
  DWORD pid=wcstoul(a[2],nullptr,10);
  if(!wcscmp(a[1],L"--apply-update")){
   wstring token=a[3];LocalFree(a);
   try{return session.apply(pid,token);}catch(...){return 16;}
  }
  rollback=!wcscmp(a[1],L"--update-restored");
  if(rollback||!wcscmp(a[1],L"--update-complete")){
   if(!session.resume(pid,a[3])){LocalFree(a);return 17;}
   resumed=true;
  }
 }
 bool atLogin=a&&count==2&&!wcscmp(a[1],LoginLink::flag);
 if(a)LocalFree(a);
 Handle one(CreateMutexW(nullptr,TRUE,L"Local\\PokeTrail.Desktop.3.0.0"));
 if(one.h&&GetLastError()==ERROR_ALREADY_EXISTS){
  if(atLogin||resumed)return 0;
  HWND old=FindWindowW(appClass,nullptr);
  if(old){DWORD pid=0;GetWindowThreadProcessId(old,&pid);AllowSetForegroundWindow(pid);PostMessageW(old,restoreMessage,0,0);}
  return 0;
 }
 CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
 int result=0;
 try{App app;result=app.run(h,atLogin,resumed?&session:nullptr,rollback);}
 catch(const std::exception&){if(!resumed||rollback)MessageBoxW(nullptr,L"无法初始化 3D 绘制环境，请检查系统图形组件。",L"PokéTrail",MB_OK|MB_ICONWARNING);result=2;}
 CoUninitialize();return result;
}
