#pragma once
#include "thumbnail.hpp"
#include "pacing.hpp"
namespace trail {
constexpr UINT StateChanged=WM_APP+12,CaptureFailed=WM_APP+13;
constexpr const wchar_t* dragClass=L"PokeTrail.V1.Overlay";
// Apply capture policy only to our transparent top-level companion.
// Earlier Windows builds interpret exclusion as an opaque rectangle.
inline bool captureExclusionAvailable(){
 OSVERSIONINFOEXW v{};v.dwOSVersionInfoSize=sizeof(v);v.dwBuildNumber=19041;
 return !!VerifyVersionInfoW(&v,VER_BUILDNUMBER,VerSetConditionMask(0,VER_BUILDNUMBER,VER_GREATER_EQUAL));
}
inline bool excludeCompanion(HWND overlay,bool exclude){
 if(exclude&&!captureExclusionAvailable())return false;
 DWORD wanted=exclude?WDA_EXCLUDEFROMCAPTURE:WDA_NONE;
 if(!SetWindowDisplayAffinity(overlay,wanted))return false;
 DWORD value=0;
 if(GetWindowDisplayAffinity(overlay,&value)&&value!=wanted){
  SetWindowDisplayAffinity(overlay,WDA_NONE);
  return false;
 }
 return true;
}
inline double monitorHz(HMONITOR monitor){
 MONITORINFOEXW mi{};mi.cbSize=sizeof mi;
 DEVMODEW dm{};dm.dmSize=sizeof dm;
 if(GetMonitorInfoW(monitor,&mi)&&EnumDisplaySettingsW(mi.szDevice,ENUM_CURRENT_SETTINGS,&dm)&&dm.dmDisplayFrequency>1)
  return clamp(double(dm.dmDisplayFrequency),60.,240.);
 return 120.;
}
// A free-running 144 Hz timer can put two submissions either side of
// the same compositor boundary. Keep the next wake on a stable phase.
// The timer never blocks input or queues an extra rendered frame.
struct DesktopClock {
 double vblank=0,period=0,draw=0;
 void measure(double stamp,double span,double requested,double now){
  if(!(span>=1./241&&span<=1./58&&abs(1./span-requested)<1.35&&
       stamp>0&&abs(now-stamp)<4*span)){
   vblank=period=0;return;
  }
  vblank=stamp;period=span;
 }
 void refresh(bool primary,double requested){
  // Composition timing is global. Don't apply the primary screen's
  // phase to a second monitor, RDP, or a stale mode during a change.
  DWM_TIMING_INFO t{};t.cbSize=sizeof t;
  LARGE_INTEGER f;
  if(!primary||FAILED(DwmGetCompositionTimingInfo(nullptr,&t))||
     !QueryPerformanceFrequency(&f)||!f.QuadPart){vblank=period=0;return;}
  measure(double(t.qpcVBlank)/f.QuadPart,double(t.qpcRefreshPeriod)/f.QuadPart,requested,seconds());
 }
 // Keep a late sub-millisecond wake-up from producing a long stride
 // immediately followed by a short one. Only regular display steps are
 // snapped. Buttons, an actual stall, or a monitor switch use wall time.
 static double poseTime(double due,double now,double last,double rate){
  if(due<=last||now<=due||rate<1)return now;
  double delay=now-due;
  double a=clamp((delay*rate-.16)/.24,0.,1.);
  return due+delay*a*a*(3-2*a);
 }
 double next(double due,double now,double done,double fps,bool full){
  const bool synced=full&&period>0&&abs(1./period-fps)<1.35;
  double span=synced?period:1./fps;
  double start=abs(due-now)<span*.46?due:now;
  double next=start+span;
  if(synced){
   // Reserve room for a heavier view of the same model. A slow shell
   // query, single click or allocation cannot move the clock by a frame.
   double work=clamp(done-now,.06*span,.81*span);
   draw=draw==0?work:draw+(work-draw)*min(.06,span*3.);
   double phase=vblank+.52*span-clamp(draw+.00032,.09*span,.52*span);
   double shift=std::remainder(phase-next,span);
   next+=clamp(shift,-.072*span,.072*span);
  }
  return next;
 }
};
// Classify the window, never its title or process. A borderless game
// can show a normal Windows pointer in menus but lock it for camera
// movement. A secure desktop isn't an attachment target.
inline bool lockedPoint(){
 RECT r{};
 return GetClipCursor(&r)&&(r.right-r.left<=2||r.bottom-r.top<=2);
}
inline RECT physicalBounds(V p,R box,float scale){
 return {LONG(floor((p.x+box.left)*scale)),LONG(floor((p.y+box.top)*scale)),
         LONG(ceil((p.x+box.right)*scale)),LONG(ceil((p.y+box.bottom)*scale))};
}
struct ForegroundSurface {
 enum Kind { Ordinary,Shell,Game,Dialog };
 Kind kind=Ordinary;
 HWND window=nullptr;
 RECT bounds{};
 bool fullscreen=false,exclusive=false;
 double next=0,modeAt=-1,exclusiveUntil=-1;
 static Kind classify(const wchar_t* name){
  if(TaskPreview::match(name,true)||!wcscmp(name,L"TaskListThumbnailWnd")||
     !wcscmp(name,L"WorkerW")||!wcscmp(name,L"Progman")||!wcscmp(name,L"Shell_TrayWnd")||
     !wcscmp(name,L"Shell_SecondaryTrayWnd")||!wcscmp(name,L"CabinetWClass"))return Shell;
  if(!wcscmp(name,L"GLFW30")||!wcscmp(name,L"LWJGL")||!wcscmp(name,L"Minecraft")||
     !wcscmp(name,L"UnrealWindow")||!wcscmp(name,L"UnityWndClass"))return Game;
  if(!wcscmp(name,L"#32770")||!wcscmp(name,L"OperationStatusWindow")||
     !wcscmp(name,L"TaskDialog"))return Dialog;
  return Ordinary;
 }
 void update(HWND top,double now){
  if(window==top&&now<next)return;
  if(window!=top)modeAt=exclusiveUntil=-1;
  window=top;next=now+.05;
  kind=Ordinary;bounds={};fullscreen=exclusive=false;
  if(!top||!GetWindowRect(top,&bounds))return;
  wchar_t name[80]{};
  if(!GetClassNameW(top,name,80))return;
  kind=top==GetShellWindow()?Shell:classify(name);
  if(kind==Game||(kind==Ordinary&&!(GetWindowLongPtrW(top,GWL_STYLE)&WS_CAPTION))){
   MONITORINFO mi{sizeof(mi)};
   if(GetMonitorInfoW(MonitorFromWindow(top,MONITOR_DEFAULTTONEAREST),&mi)){
    RECT r=mi.rcMonitor;
    fullscreen=bounds.left<=r.left&&bounds.top<=r.top&&bounds.right>=r.right&&bounds.bottom>=r.bottom;
   }
  }
  // A monitor-sized window alone does not imply exclusive D3D.
  // Query the shell only while a full display is covered.
  // Cache it across frames and tolerate a single missing observation.
  if(fullscreen&&now>=modeAt){
   QUERY_USER_NOTIFICATION_STATE state{};
   modeAt=now+.35;
   if(SHQueryUserNotificationState(&state)==S_OK&&state==QUNS_RUNNING_D3D_FULL_SCREEN)
    exclusiveUntil=now+.78;
  }
  exclusive=fullscreen&&now<exclusiveUntil;
 }
 bool menu()const{return kind==Game||fullscreen;}
 bool recentre(POINT from,POINT to)const{
  if(!menu())return false;
  // Some game UI transitions report a single position at the view
  // centre or window origin. A real move there is accepted if sustained.
  LONG x=bounds.left+(bounds.right-bounds.left)/2,y=bounds.top+(bounds.bottom-bounds.top)/2;
  if((abs(to.x-x)>2||abs(to.y-y)>2)&&
     (abs(to.x-bounds.left)>1||abs(to.y-bounds.top)>1))return false;
  return max(abs(from.x-to.x),abs(from.y-to.y))>90;
 }
 bool priority(POINT pointer,const Pet& m,float scale)const{
  // Fullscreen describes geometry, not occlusion. Preserve the independent
  // pet HWND across arrow/hand/private-cursor changes in a single menu.
  // An exclusive surface, modal dialog, shell preview or proven blocker
  // can instead require a cursor that carries the pet itself.
  if(!window||(!exclusive&&kind!=Dialog)||IsRectEmpty(&bounds))return false;
  // Start on the outer rim. With a wide offset the companion itself
  // can reach a dialog well before the pointer does.
  RECT rim=bounds,part{};
  int pad=int(ceil(12*scale));InflateRect(&rim,pad,pad);
  if(PtInRect(&rim,pointer))return true;
  RECT body=physicalBounds(m.placed,m.body.outlineBox,scale);
  return m.opacity>0&&IntersectRect(&part,&rim,&body);
 }
};
// A foreground app may explicitly capture/hide the pointer in a game
// or presentation. Ordinary typing and shell hand-offs only temporarily
// hide the system shape. Neither changes the pointer's screen position.
inline bool immersiveCursor(POINT pt,HWND previous=nullptr,bool wasText=false){
 RECT bounds{};MONITORINFO mon{sizeof(mon)};
 auto window=GetForegroundWindow();
 if(lockedPoint())return true;
 if(!window||!GetWindowRect(window,&bounds)||!GetMonitorInfoW(MonitorFromPoint(pt,MONITOR_DEFAULTTONEAREST),&mon))return false;
 const RECT& r=mon.rcMonitor;
 if(bounds.left>r.left||bounds.top>r.top||bounds.right<r.right||bounds.bottom<r.bottom||
    (GetWindowLongPtrW(window,GWL_STYLE)&WS_CAPTION))return false;
 // Windows can switch focus to a monitor-sized shell window while an
 // Explorer menu opens. This is not immersive mouse capture.
 wchar_t klass[64]{};
 if(window==GetShellWindow()||(GetClassNameW(window,klass,64)&&
    ForegroundSurface::classify(klass)==ForegroundSurface::Shell))return false;
 // Full-screen editors can hide the OS cursor for the entire time the
 // user types. Keep the I-beam in its own window, never across an app
 // switch or a pointer lock. A native edit may also have the mouse
 // parked outside its text area. No keyboard monitoring is needed.
 if(window==previous){
  if(wasText)return false;
  GUITHREADINFO info{sizeof(info)};
  if(GetGUIThreadInfo(0,&info)&&info.hwndCaret)return false;
 }
 return true;
}
struct CursorSample {
 ForegroundSurface scene;
 HCURSOR last=nullptr;
 HWND lastWindow=nullptr;
 double seen=0,textUntil=0,pointAt=-1,clipAt=-1,warpAt=-1;
 POINT trusted{},candidate{};
 bool defer=false,blocked=false,bridge=false,unreadable=false;
 // Time-based, so high polling rates do not consume the handoff in
 // one millisecond, and two missed 60 Hz frames do not cause a reset.
 static constexpr double grace=.075;
 bool sample(double now,POINT& pos,HCURSOR& shape,bool& hidden){
  defer=blocked=bridge=unreadable=false;
  CURSORINFO info{sizeof(info)};
  SetLastError(ERROR_SUCCESS);
  bool ok=!!GetCursorInfo(&info);
  if(!ok&&GetLastError()==ERROR_ACCESS_DENIED){*this={};blocked=true;return false;}
  if(ok&&(info.flags&CURSOR_SUPPRESSED)){*this={};return false;}
  hidden=!(ok&&info.hCursor&&(info.flags&CURSOR_SHOWING));
  // A shell hand-off can supply a role from an older mouse event. Don't
  // jump to its ptScreenPos or reset the pet. Briefly keep the last front
  // buffer, but never do this for touch or an inaccessible input desktop.
  SetLastError(ERROR_SUCCESS);
  if(!GetCursorPos(&pos)){
   bool denied=GetLastError()==ERROR_ACCESS_DENIED;
   if(!denied&&last&&now-pointAt<=.05&&(!ok||!hidden||scene.menu())){defer=true;return false;}
   *this={};blocked=denied;return false;
  }
  pointAt=now;
  HWND active=GetForegroundWindow();
  if(!active&&scene.menu()&&last&&now-seen<=grace&&!lockedPoint()){
   defer=true;return false;
  }
  scene.update(active,now);
  bool recent=last&&lastWindow==active&&now-seen<=grace;
  // A failed query is not the same as Windows reporting a hidden
  // cursor. It is safe to reuse a known role only within this window.
  unreadable=!ok&&recent;
  if((scene.menu()||hidden)&&lockedPoint()){
   // Confirmed hide + clip hands off to the camera immediately. If
   // the pointer remains visible, time the clip from its first sample:
   // the preceding frame may have stalled or been paced at 30 Hz.
   warpAt=-1;
   if(recent&&(!hidden||(!ok&&scene.menu()))){
    if(clipAt<0)clipAt=now;
    if(now-clipAt<.014){defer=true;return false;}
   }
   last=nullptr;textUntil=0;return false;
  }
  clipAt=-1;
  if(!hidden){
   // A centre warp followed by a warp to (0,0) isn't confirmation.
   // Require the same target twice. Bound the entire burst from the
   // first suspect sample so a noisy source can't freeze pursuit.
   bool pending=last&&lastWindow==active&&warpAt>=0&&now-warpAt<=grace;
   if((recent||pending)&&scene.recentre(trusted,pos)&&
      (!pending||abs(pos.x-candidate.x)>4||abs(pos.y-candidate.y)>4)){
    if(!pending)warpAt=now;
    candidate=pos;defer=true;return false;
   }
   warpAt=-1;
   if(active!=lastWindow)textUntil=0;
   trusted=pos;seen=now;lastWindow=active;last=shape=info.hCursor;
   if(last==LoadCursorW(nullptr,IDC_IBEAM))textUntil=now+.112;
   else if(last!=LoadCursorW(nullptr,IDC_ARROW)&&last!=LoadCursorW(nullptr,IDC_HAND))textUntil=0;
   return true;
  }
  warpAt=-1;
  if(!last)return false;
  // A menu can briefly clear its cursor while changing widgets. Keep
  // the body clock running, without drawing over a game-owned pointer.
  // Never feed a capture warp into pursuit, the grip or the dizzy counter.
  bool menu=scene.kind==ForegroundSurface::Game;
  if(scene.fullscreen&&(active!=lastWindow||(last!=LoadCursorW(nullptr,IDC_IBEAM)&&textUntil<=seen))){
   GUITHREADINFO edit{sizeof(edit)};
   menu=active!=lastWindow||!GetGUIThreadInfo(0,&edit)||!edit.hwndCaret;
  }
  if(menu){
   if(!recent){last=nullptr;textUntil=0;return false;}
   // A hidden hardware pointer cannot paint into an exclusive surface.
   // Leave the paired poses ready for the first visible sample.
   if(scene.exclusive){defer=true;return false;}
   if(scene.recentre(trusted,pos)||max(abs(pos.x-trusted.x),abs(pos.y-trusted.y))>120)pos=trusted;
   else trusted=pos;
   bridge=true;shape=last;return true;
  }
  // A text editor can report one arrow frame immediately before hiding
  // its pointer on a key repeat. Carry the I-beam through that gap.
  if(textUntil>seen&&lastWindow==active)last=LoadCursorW(nullptr,IDC_IBEAM);
  if(now-seen>.24&&immersiveCursor(pos,lastWindow,last==LoadCursorW(nullptr,IDC_IBEAM)))return false;
  shape=last;return true;
 }
};
// Keep the physical window and its contents in the same coordinate
// system across role changes. Recentring a fixed window only when the
// pet crosses its rim used to move the HWND by tens of pixels in one
// frame and move the ink by the opposite amount. Instead, both endpoints
// contribute continuously. Leave enough room for both close-up poses
// and the full running stride so ordinary motion never reallocates a DIB.
struct Region {
 int x=0,y=0,w=0,h=0;
 double smallerAt=0;
 // A pet recovering on the far side of a 4K display should cost two
 // small tiles, never a screen-sized transparent upload on every frame.
 static bool apart(const Pet& m,bool wasApart){
  return m.dizzy.separated&&(m.anchor-m.tip).len()>max(wasApart?132.f:226.f,m.drawSize()*(wasApart?2.7f:4.1f));
 }
 static Region contact(V tip,float scale){
  int r=int(ceil(19.f*scale))+2;
  return {int(round(tip.x*scale))-r,int(round(tip.y*scale))-r,r*2,r*2};
 }
 void update(const Pet& m,float scale,double now,bool bodyOnly=false){
  auto r=bodyOnly?around(m.anchor,m.drawSize()*1.32f+18):m.bounds(false);
  int left=int(floor(r.left*scale))-3,top=int(floor(r.top*scale))-3;
  int right=int(ceil(r.right*scale))+3,bottom=int(ceil(r.bottom*scale))+3;
  // The marker only needs 14 logical pixels, the body needs its full
  // pose envelope. Keep a fixed travel budget across slider changes.
  // The lag spring softens with spacing but saturates with speed.
  // Budget for the wider of a long stride and a small, distant pet.
  // A detached pet has a separate pin tile, so needs no chase margin.
  float size=m.drawSize(),body=1.32f*size+18.f,pin=14.f;
  float travel=max(4.f*size+.7f*MaxDistance,1.4f*size+4.55f*MaxDistance);
  float radius=bodyOnly?body:.5f*(body+pin+travel);
  float half=radius*scale+3;
  int reserve=int(ceil(half*2));
  int ww=(max(reserve,right-left)+31)&~31,hh=(max(reserve,bottom-top)+31)&~31;
  if(ww>w||hh>h){w=max(w,ww);h=max(h,hh);smallerAt=now;}
  if(ww<w||hh<h){
   if(now-smallerAt>.85){w=ww;h=hh;smallerAt=now;}
  }else smallerAt=now;
  // A midpoint runs into the wider body margin first. Weight each
  // endpoint so the two margins reach the rim at the same separation.
  // Both axes then use the same fraction, even on diagonal reversals.
  float weight=(radius-body)/travel;
  V center=(bodyOnly?m.anchor:mix(m.anchor,m.tip,weight))*scale;
  // An extra strip used by a fast flick must not shift the origin by
  // half a tile as the backing store grows/shrinks.
  x=clamp(int(round(center.x-half)),min(left,right-reserve),left);
  y=clamp(int(round(center.y-half)),min(top,bottom-reserve),top);
 }
 // A click can be hundreds of pixels behind the mouse during a drag.
 // Never position the HWND from a departing mark. Fade each one at
 // its original click point before reaching the edge, even on reversals.
 void fadeMarks(Pet& m,float scale)const{
  for(auto& mark:m.sparks){
   V t=mark.p*scale-V{float(x),float(y)};
   float room=min(min(t.x,w-t.x),min(t.y,h-t.y))/scale;
   mark.visibility=min(mark.visibility,smooth(33.f,75.f,room));
  }
 }
};
struct MouseEvent {Event id;float data;POINT p;bool located;};
// Only reorder our own surface for an actual overlap. Looking up the
// window under the pointer misses tooltips over the pet and frequently
// returns the taskbar even when our entire overlay is already in front.
struct WindowsAbove {
 HWND current;
 int budget=48;HWND ignore=nullptr;
 bool next(HWND& h,RECT& bounds){
  while(budget-- > 0){
   HWND other=GetWindow(current,GW_HWNDPREV);
   if(!other||other==current)break;
   current=other;if(other==ignore)continue;
   if(!IsWindowVisible(other)||IsIconic(other))continue;
   if(!(GetWindowLongPtrW(other,GWL_EXSTYLE)&WS_EX_TOPMOST))continue;
   // A transparent island can cover an entire display on paper. It
   // participates through its content hit mask, never this rectangle.
   if(GetWindowRect(other,&bounds)&&!TaskPreview::island(other)){h=other;return true;}
  }
  return false;
 }
 bool cloaked(HWND h)const{
  DWORD hidden=0;
  return SUCCEEDED(DwmGetWindowAttribute(h,DWMWA_CLOAKED,&hidden,sizeof hidden))&&hidden!=0;
 }
};
struct LayerOrder {
 // Some system surfaces always stay above application windows. Request
 // placement once per encounter, never fight these windows on a timer.
 array<HWND,12> tried{},confirmed{};
 bool persistent=false;
 double coveredAt=-1;
 V contactPoint{};
 // A topmost window can remain above us after the one normal raise.
 // Confirm it is also the hit surface. Transparent monitor-sized hosts
 // and off-screen helpers must not force an expensive cursor handoff.
 HWND blocker(POINT point)const{
  if(!persistent)return nullptr;
  HWND hit=WindowFromPoint(point);
  HWND root=hit?GetAncestor(hit,GA_ROOT):nullptr;
  return root&&std::find(confirmed.begin(),confirmed.end(),root)!=confirmed.end()?root:nullptr;
 }
 bool blocks(POINT point)const{return blocker(point)!=nullptr;}
 template<class List> bool check(List list,const RECT& pet,const RECT& pin){
  array<HWND,12> next{};size_t n=0;
  bool refresh=false;HWND h;persistent=false;confirmed={};
  RECT r{},part{};
  while(n<next.size()&&list.next(h,r)){
   if(r.right-r.left<=1||r.bottom-r.top<=1)continue;
   // Reused shell tooltip HWNDs can move away and re-enter. Remember
   // only windows still near the front of the pet, with hysteresis.
   bool known=std::find(tried.begin(),tried.end(),h)!=tried.end();
   if(known)InflateRect(&r,12,12);
   if(!IntersectRect(&part,&r,&pet)&&!IntersectRect(&part,&r,&pin))continue;
   if(known){
    persistent=true;confirmed[n]=h;next[n++]=h;continue;
   }
   if(list.cloaked(h))continue;
   next[n++]=h;refresh=true;
  }
  tried=next;return refresh;
 }
 bool coversBody(const Pet& m,float scale,double now,TaskPreview* strip=nullptr){
  R box=m.body.outlineBox;
  if(m.opacity<=.002f||width(box)<=0||height(box)<=0){coveredAt=-1;return false;}
  V body=m.placed+middle(box);
  if(persistent){
   auto test=[&](V p){
    HWND hit=blocker({LONG(round(p.x*scale)),LONG(round(p.y*scale))});
    if(!hit)return false;
    if(strip&&TaskPreview::classic(hit)){strip->observe(hit,now);strip->witness=p;}
    coveredAt=now;contactPoint=p;return true;
   };
   if(test(body))return true;
   float w=width(box)*.5f,h=height(box)*.5f;
   for(float d:{-1.f,1.f})
    if(test(body+V{d*w,0})||test(body+V{0,d*h})||
       test(body+V{d*w*.78f,h*.78f})||test(body+V{d*w*.78f,-h*.78f}))return true;
  }
  // A Win32 tooltip or thumbnail can disappear from the hit test for
  // one DWM commit. Keep only a recently proven overlap, at that point.
  // Crossing a new surface or leaving the region must not inherit it.
  if(now-coveredAt<=.085&&contains(around(body,width(box)*.5f+10,height(box)*.5f+10),contactPoint))
   return true;
  coveredAt=-1;return false;
 }
 bool covered(HWND layer,const Pet& m,float scale,HWND other=nullptr,bool pinOnly=false,bool software=false){
  // A hardware marker cannot be occluded by an ordinary window. It
  // must not trigger reordering or an enlarged system cursor on its own.
  RECT pin=(pinOnly||software)&&!m.cfg.keep?physicalBounds(m.tip,around(V{},13.f),scale):RECT{};
  RECT pet=physicalBounds(m.placed,m.body.outlineBox,scale);
  // Repair before the first covered frame, not after the body vanishes.
  int margin=int(ceil(8*scale));InflateRect(&pet,margin,margin);
  return check(WindowsAbove{layer,48,other},pinOnly?RECT{}:pet,other&&!pinOnly?RECT{}:pin);
 }
};
// Draw a whole frame off to the side before publishing it. Neither a
// contour change nor a resize can clear the last published surface.
struct DesktopFrames {
 struct Frame {
  Paint paint;
  Surface surface;
  void ensure(int w,int h){
   if(w!=surface.w||h!=surface.h)surface.create(paint,w,h);
  }
 };
 Frame pair[2],dot;
 Surface& contact(const Pet& m,const Region& r,float scale){
  dot.ensure(r.w,r.h);
  auto& g=dot.paint;
  g.begin(scale,.5f-float(r.x),.5f-float(r.y));g.clear();
  m.paintContact(g);check(g.end());return dot.surface;
 }
 int next=0;
 // The silhouette is known after the body pass. Choose who owns the
 // contact then, before the same DIB is closed, without a second render.
 template<class F> Surface& compose(Pet& m,const Region& region,float scale,F needsContact){
  auto& frame=pair[next];
  frame.ensure(region.w,region.h);
  auto& g=frame.paint;
  g.begin(scale,.5f-float(region.x),.5f-float(region.y));g.clear();
  region.fadeMarks(m,scale);
  m.paint(g,true);
  if(needsContact())m.paintContact(g);
  check(g.end());
  next^=1;
  return frame.surface;
 }
 Surface& draw(Pet& m,const Region& region,float scale,bool privateCursor){
  return compose(m,region,scale,[&](){return !privateCursor;});
 }
};
class Desktop {
 HWND owner=nullptr,layer=nullptr,pinLayer=nullptr;
 bool pinShown=false;
 static constexpr const wchar_t* pinClass=L"PokeTrail.V1.Contact";
 std::thread thread;
 std::mutex mutex;
 Handle changed{CreateEventW(nullptr,FALSE,FALSE,nullptr)};
 std::atomic<bool> want=false,ending=false;
 // Session only. Never persist or transfer the recording override.
 std::atomic<int> recording{-1}; // unsupported, excluded (0), allowed (1)
 std::atomic<bool> changeRecording{false};
 Settings desired;
 std::shared_ptr<const Rig> desiredRig;
 bool shown=false,registered=false,moved=false;
 std::deque<MouseEvent> input;
 static LRESULT CALLBACK proc(HWND hwnd,UINT msg,WPARAM w,LPARAM l){
  auto* that=reinterpret_cast<Desktop*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
  if(msg==WM_NCCREATE){
   that=(Desktop*)((CREATESTRUCT*)l)->lpCreateParams;
   SetWindowLongPtrW(hwnd,GWLP_USERDATA,(LONG_PTR)that);
  }
  if(msg==WM_NCHITTEST)return HTTRANSPARENT;
  if(msg==WM_MOUSEACTIVATE)return MA_NOACTIVATE;
  if(msg==WM_ERASEBKGND)return 1;
  if(msg==WM_INPUT&&that)that->readInput((HRAWINPUT)l);
  if(msg==WM_CLOSE&&that){that->want=false;SetEvent(that->changed);return 0;}
  return DefWindowProcW(hwnd,msg,w,l);
 }
 bool raw(bool enable){
  RAWINPUTDEVICE r={0x01,0x02,DWORD(enable?RIDEV_INPUTSINK:RIDEV_REMOVE),enable?layer:nullptr};
  auto ok=RegisterRawInputDevices(&r,1,sizeof(r));registered=enable&&ok;
  return !!ok;
 }
 void readInput(HRAWINPUT h){
  RAWINPUT packet={};UINT n=sizeof packet;
  if(GetRawInputData(h,RID_INPUT,&packet,&n,sizeof(RAWINPUTHEADER))==UINT(-1)||packet.header.dwType!=RIM_TYPEMOUSE)return;
  auto& mouse=packet.data.mouse;
  if(mouse.lLastX||mouse.lLastY)moved=true;
  USHORT f=mouse.usButtonFlags;if(!f)return;
  POINT p{};bool located=!!GetCursorPos(&p);
  auto push=[&](Event id,float value=0){if(input.size()<96)input.push_back({id,value,p,located});};
  bool swapped=GetSystemMetrics(SM_SWAPBUTTON)!=0;
  if(f&RI_MOUSE_LEFT_BUTTON_DOWN)push(swapped?Event::Right:Event::Down);
  if(f&RI_MOUSE_RIGHT_BUTTON_DOWN)push(swapped?Event::Down:Event::Right);
  if(f&RI_MOUSE_MIDDLE_BUTTON_DOWN)push(Event::Middle);
  if(f&RI_MOUSE_MIDDLE_BUTTON_UP)push(Event::MiddleUp);
  if(f&RI_MOUSE_LEFT_BUTTON_UP)push(swapped?Event::RightUp:Event::Up);
  if(f&RI_MOUSE_RIGHT_BUTTON_UP)push(swapped?Event::Up:Event::RightUp);
  if(f&(RI_MOUSE_WHEEL|RI_MOUSE_HWHEEL))push(Event::Wheel,short(mouse.usButtonData)/120.f);
 }
 void hidePin(){
  if(pinShown){ShowWindow(pinLayer,SW_HIDE);pinShown=false;}
 }
 void hide(){
  hidePin();
  if(shown){ShowWindow(layer,SW_HIDE);shown=false;}
 }
 void notify(bool enabled,bool kept=false,int error=0)const{
  if(owner)PostMessageW(owner,StateChanged,WPARAM(enabled),LPARAM(error*2+int(kept)));
 }
 void open(){
  WNDCLASSEXW wc={sizeof(wc)};
  wc.hInstance=GetModuleHandleW(nullptr);wc.lpfnWndProc=proc;wc.lpszClassName=dragClass;
  RegisterClassExW(&wc);wc.lpszClassName=pinClass;RegisterClassExW(&wc);
  DWORD ex=WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT;
  layer=CreateWindowExW(ex,dragClass,L"PokéTrail",WS_POPUP,0,0,1,1,nullptr,nullptr,wc.hInstance,this);
  if(!layer)throw std::runtime_error("Overlay creation failed");
  // Let Explorer preview other windows, but never fade the companion
  // to glass along with ordinary desktop windows during that preview.
  keepDuringPeek(layer);
  if(excludeCompanion(layer,true))recording=0;
 }
 bool ensurePin(){
  if(pinLayer)return true;
  DWORD ex=WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_NOACTIVATE|WS_EX_TOOLWINDOW|WS_EX_TRANSPARENT;
  pinLayer=CreateWindowExW(ex,pinClass,L"",WS_POPUP,0,0,1,1,nullptr,nullptr,GetModuleHandleW(nullptr),this);
  if(!pinLayer)return false;
  keepDuringPeek(pinLayer);
  if(recording==0&&!excludeCompanion(pinLayer,true)){
   DestroyWindow(pinLayer);pinLayer=nullptr;return false;
  }
  return true;
 }
 static void present(HWND layer,bool& shown,Surface& s,const Region& r,bool refresh,bool native=false){
  POINT src{0,0},where{r.x,r.y};SIZE size{s.w,s.h};
  BLENDFUNCTION blend{AC_SRC_OVER,0,BYTE(native?0:255),AC_SRC_ALPHA};
  constexpr UINT flags=SWP_NOACTIVATE|SWP_NOOWNERZORDER|SWP_NOMOVE|SWP_NOSIZE|SWP_NOSENDCHANGING;
  if(shown&&refresh)SetWindowPos(layer,HWND_TOPMOST,0,0,0,0,flags);
  if(!UpdateLayeredWindow(layer,nullptr,&where,&size,s.dc,&src,0,&blend,ULW_ALPHA))throw std::runtime_error("Cannot present");
  if(!shown&&SetWindowPos(layer,HWND_TOPMOST,0,0,0,0,flags|SWP_SHOWWINDOW))shown=true;
 }
 void dispatch(){
  MSG msg{};int n=0;
  while(n++<512&&PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)){
   if(msg.message==WM_QUIT){ending=true;break;}
   TranslateMessage(&msg);DispatchMessageW(&msg);
  }
 }
 void run(){
  CoInitializeEx(nullptr,COINIT_MULTITHREADED);
  try{
   open();
   loop();
  }catch(...){want=false;notify(false,false,3);}
  if(registered)raw(false);
  if(pinLayer)DestroyWindow(pinLayer);
  UnregisterClassW(pinClass,GetModuleHandleW(nullptr));
  if(layer)DestroyWindow(layer);
  UnregisterClassW(dragClass,GetModuleHandleW(nullptr));
  CoUninitialize();
 }
 void loop(){
  PointerLease lease;
  Handle timer=preciseTimer();
  std::unique_ptr<DesktopFrames> frames;
  Pet m;m.dizzy.turns.dice=uint32_t(uint64_t(seconds()*1.e7));
  m.dblTime=clamp(GetDoubleClickTime()*.001f,.2f,.81f);
  Region region;
  bool enabled=false,kept=false,prevKeep=false;
  int pinTheme=-1;
  double metricsAt=0;
  bool lkey=false,rkey=false,mkey=false,suspend=true;
  HMONITOR monitor=nullptr;
  float scale=1,rate=120;
  CompanionPacing pacing;DesktopClock clock;double armedAt=0;
  double last=seconds(),due=0,beat=0;
  CursorSample cursor;
  LayerOrder order,pinOrder;
  TaskPreview preview;
  PreviewCursor front(PreviewCursor::AfterPresent),contact;
  bool transferred=false;
  bool sleepMode=false;
  auto report=[&](bool active,bool keep=false,int error=0){
   notify(active,keep,lease.restoreError()?5:error);
  };
  auto stop=[&](){
   input.clear();hide();if(registered)raw(false);lease.release();enabled=false;
   suspend=true;cursor={};order={};preview={};front.reset();contact.reset();transferred=false;report(false);
  };
  auto keys=[&](int i){return (GetAsyncKeyState(i)&0x8000)!=0;};
  auto setKeeps=[&](){
   front.reset();contact.reset();
   prevKeep=m.cfg.keep;pinTheme=m.cfg.theme;
   if(prevKeep){lease.release();kept=true;}else kept=!lease.acquire(m.cfg.colors(),scale);
   m.cfg.keep=kept;
  };
  auto leavePreview=[&](){
   if(!lease.finishPreview()){
    lease.release();kept=true;m.cfg.keep=true;report(true,true,4);
   }
  };
  while(!ending){
   dispatch();if(ending)break;
   bool dirty=WaitForSingleObject(changed,0)==WAIT_OBJECT_0;
   if(changeRecording.exchange(false)&&recording>=0){
    // A second tile, if needed on the next frame, inherits the same
    // capture policy as the primary one before its first presentation.
    if(pinLayer){hidePin();DestroyWindow(pinLayer);pinLayer=nullptr;}
    bool exclude=recording==1;
    if(excludeCompanion(layer,exclude))recording=exclude?0:1;
    else if(owner)PostMessageW(owner,CaptureFailed,0,0);
   }
   if(!want){
    if(enabled)stop();
    library.active.reset();
    if(ending)break;
    HANDLE wake[]={changed};
    MsgWaitForMultipleObjectsEx(1,wake,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
    continue;
   }
   if(!enabled||dirty){
    std::lock_guard<std::mutex> lock(mutex);
    if(library.active!=desiredRig||m.cfg.theme!=desired.theme)suspend=true;
    m.cfg=desired;library.active=desiredRig;
   }
   if(!enabled){
    try{
     if(!frames)frames=std::make_unique<DesktopFrames>();
     for(auto& f:frames->pair)f.ensure(192,192);
     region=Region{};raw(true);setKeeps();enabled=true;report(true,kept,!registered?2:0);suspend=true;due=0;clock={};armedAt=0;
    }catch(...){stop();frames.reset();want=false;report(false,false,1);continue;}
   }else if(dirty&&(m.cfg.keep!=prevKeep||(!kept&&m.cfg.theme!=pinTheme))){
    setKeeps();report(true,kept);
   }else m.cfg.keep=kept;
   double now=seconds();
   // Use the same high-resolution deadline for a hover and a chase.
   // A coarse timeout can stretch a 16.7 ms hover to 31 ms and make
   // the first moving pose start from a stale sample. Raw movement
   // still wakes a resting companion immediately.
   if(now<due&&!dirty&&(input.empty()||cursor.defer)&&!(sleepMode&&moved)){
    double dt=due-now;
    if(timer.h){
     // Several mouse reports can arrive per refresh. Keep the existing
     // alarm through those reports rather than restarting it each time.
     if(armedAt!=due){armTimer(timer,dt);armedAt=due;}
     HANDLE wait[]={timer,changed};
     auto code=MsgWaitForMultipleObjectsEx(2,wait,INFINITE,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
     if(code==WAIT_OBJECT_0)armedAt=0;
     if(code==WAIT_OBJECT_0+1)SetEvent(changed);
    }else{
     HANDLE wait[]={changed};
     if(MsgWaitForMultipleObjectsEx(1,wait,DWORD(ceil(dt*1000)),QS_ALLINPUT,MWMO_INPUTAVAILABLE)==WAIT_OBJECT_0)
      SetEvent(changed);
    }
    continue;
   }
   if(!want||ending)continue;
   moved=false;
   POINT pos{};HCURSOR shape=nullptr;bool hidden=false;
   bool good=cursor.sample(now,pos,shape,hidden);
   if(!good&&cursor.defer){
    due=now+1./rate;sleepMode=false;continue;
   }
   // An inaccessible input desktop is owned by Windows. Avoid cursor
   // writes and health probes here. Discard the cached presentation,
   // then reconcile the lease on the first accessible frame.
   if(cursor.blocked){
    front.reset();contact.reset();transferred=false;hide();order={};preview={};input.clear();
    suspend=true;sleepMode=true;due=now+.055;continue;
   }
   // Crossing our own panel, a popup or a child control is not a
   // suspension. The same Pet owns the on-screen pose across all of them.
   bool swapped=GetSystemMetrics(SM_SWAPBUTTON)!=0;
   bool lb=keys(swapped?VK_RBUTTON:VK_LBUTTON),rb=keys(swapped?VK_LBUTTON:VK_RBUTTON),mb=keys(VK_MBUTTON);
   if(!good){
    front.reset();contact.reset();leavePreview();
    transferred=false;
    hide();order={};preview={};input.clear();suspend=true;lkey=lb;rkey=rb;mkey=mb;
    due=now+.055;sleepMode=true;continue;
   }
   if(now-beat>.85){
    beat=now;
    if(!lease.safe()){lease.release();kept=true;m.cfg.keep=true;report(true,true,4);}
   }
   auto mon=MonitorFromPoint(pos,MONITOR_DEFAULTTONEAREST);
   if(mon!=monitor||now>=metricsAt){
    if(mon!=monitor){preview={};clock={};}
    metricsAt=now+2.25;
    monitor=mon;MONITORINFOEXW mi{};mi.cbSize=sizeof(mi);GetMonitorInfoW(mon,&mi);
    UINT dx=96,dy=96;GetDpiForMonitor(mon,MDT_EFFECTIVE_DPI,&dx,&dy);
    float k=clamp(dx/96.f,.83f,4.f);
    if(abs(k-scale)>.05f){suspend=true;scale=k;preview={};}
    auto& r=mi.rcMonitor;m.screen={r.left/scale,r.top/scale,r.right/scale,r.bottom/scale};
    preview.monitor(r,mi.rcWork);
    if(lease.inUse()&&!lease.sizedFor(scale)){
     setKeeps();report(true,kept,kept?4:0);
    }
    rate=float(monitorHz(mon));
    clock.refresh((mi.dwFlags&MONITORINFOF_PRIMARY)!=0,rate);
   }
   // Never demote a visible paired cursor on a single failed read.
   // Refresh its public handle, since role contents may have changed.
   if(cursor.unreadable&&transferred&&front.paired&&lease.inUse()&&!cursor.bridge){
    shape=systemShape(front.active);
    hidden=!shape;
   }
   bool link=shape==LoadCursorW(nullptr,IDC_HAND);
   bool classic=shape==LoadCursorW(nullptr,IDC_ARROW);
   bool busy=shape==LoadCursorW(nullptr,IDC_WAIT)||shape==LoadCursorW(nullptr,IDC_APPSTARTING);
   bool text=shape==LoadCursorW(nullptr,IDC_IBEAM);
   Pin edge=systemEdge(shape);
   bool precise=text||resizePin(edge);
   if(!classic&&!link&&!busy&&!precise){
    for(auto id:{IDC_CROSS,IDC_NO,IDC_UPARROW})
     if(shape==LoadCursorW(nullptr,id)){precise=true;break;}
   }
   // An application-specific cursor controls only who draws the tip.
   // It must never change the grip offset or the saved pointer mode.
   bool privateCursor=!classic&&!link&&!busy&&!text&&!resizePin(edge);
   V p={pos.x/scale,pos.y/scale};
   if(suspend){
    m.rebase(p,lb);suspend=false;last=now-1.0/rate;input.clear();lkey=lb;rkey=rb;mkey=mb;
   }
   // Resume the same pose after a slow app switch. Only an explicit
   // suspension, device change or teleport should recenter the pet.
   double tick=now;
   if(!dirty&&!sleepMode&&input.empty()&&!lb&&!rb&&!mb&&!transferred)
    tick=DesktopClock::poseTime(due,now,last,rate);
   float elapsed=min(.05f,float(tick-last));last=tick;
   // Between reports Windows moved the last combined image by the full
   // pointer delta. Only compensate while that image actually owns the
   // pet. Keep the normal spring for an ordinary HWND, grips and falls.
   m.path.carried=transferred&&front.active>=0&&lease.onPreview()&&
               !m.dizzy.active()&&!m.dizzy.separated;
   m.advance(p,elapsed,link,precise,busy,text,edge);
   bool seenL=false,seenR=false,seenM=false;
   while(!input.empty()){
    auto event=input.front();input.pop_front();
    if(event.id==Event::Down||event.id==Event::Up)seenL=true;
    if(event.id==Event::Right||event.id==Event::RightUp)seenR=true;
    if(event.id==Event::Middle||event.id==Event::MiddleUp)seenM=true;
    V q={event.p.x/scale,event.p.y/scale};
    m.eventAt(event.id,event.data,event.located&&(q-p).len2()<sq(330)?q:p);
   }
   if(!seenL&&lb!=lkey&&lb!=m.down)m.event(lb?Event::Down:Event::Up);
   if(!seenR&&rb!=rkey&&rb!=m.rightDown)m.event(rb?Event::Right:Event::RightUp);
   if(!seenM&&mb!=mkey)m.event(mb?Event::Middle:Event::MiddleUp);
   if(!mb&&m.middleDown&&m.midAge>.105f)m.event(Event::MiddleUp);
   if(!lb&&m.down&&m.held>.105f)m.event(Event::Up);
   if(!rb&&m.rightDown&&m.rightAge>.105f)m.event(Event::RightUp);
   lkey=lb;rkey=rb;mkey=mb;
   try{
    bool split=Region::apart(m,pinShown);
    bool drawPin=!privateCursor&&!m.cfg.keep;
    bool software=drawPin&&hidden&&!cursor.bridge;
    if(split&&software&&!ensurePin())split=false;
    region.update(m,scale,now,split);
    int role=-1;
    // Retain a settled native glyph through "hide while typing".
    // A key repeat should not reinstall both the arrow and I-beam.
    if(drawPin&&lease.inUse()){
     if(classic)role=0;
     else if(link)role=1;
     else if(text)role=2;
     else if(resizePin(edge))role=3+edgeIndex(edge);
     else if(busy)role=shape==systemShape(waitRole)?waitRole:waitRole+1;
    }
    bool raise=false,priority=false,pair=false,covered=false,holdPair=false;
    m.body.reducedSamples=pacing.prepare(m.id,int(rate),scale*m.drawSize());
    double rasterStart=optional(m.id)?seconds():0;
    Surface& frame=frames->compose(m,region,scale,[&]{
     bool publish=role>=0&&!hidden&&!split;
     // Visibility controls who may publish. Geometry controls when a
     // failed encounter ends. Do not retry a refused size on every hide,
     // private application cursor, or transient loss of the public handle.
     // A card can temporarily clear its pointer or select its own one.
     // Leave the last valid pair untouched for a brief handover, without
     // writing over that private shape. A real hide, secure desktop,
     // locked pointer, closed preview or lost lease cannot latch it.
     bool bridge=!publish&&!split&&transferred&&front.paired&&preview.card&&
                 lease.onPreview()&&now-front.last<=CursorSample::grace;
     bool shell=(publish||front.failed||bridge)&&preview.sample(m,scale,now);
     holdPair=bridge&&shell;
     covered=shell||((publish||front.failed)&&cursor.scene.priority(pos,m,scale));
     if(!holdPair&&shown&&(!covered||!publish||front.failed)){
      raise=order.covered(layer,m,scale,split?pinLayer:nullptr,false,software);
      if(!covered&&(publish||front.failed)){
       covered=order.coversBody(m,scale,now,&preview);
       shell=covered&&preview.card;
      }
     }
     priority=publish&&covered;
     // A link can become an arrow before the next present. Leave the
     // same complete image ready on both roles throughout the handoff.
     pair=priority&&(role<2||shell);
     return (software&&!split)||(priority&&!front.failed);
    });
    if(!priority&&!holdPair&&(!front.failed||!covered))front.reset();
    bool attempt=priority&&!front.failed;
    if(optional(m.id))pacing.sample(seconds()-rasterStart,!sleepMode);
    // The on-screen size comes from one projection in physical pixels.
    // The native plane is only a carrier, not a second sizing policy.
    auto reach=PreviewCursor::reach(m,scale);
    bool transfer=holdPair||(attempt&&front.compose(lease,frame,pos.x-region.x,pos.y-region.y,role,now,0,pair,reach));
    // Prepare the layer for every exit path before changing the last
    // native pet to a dot, I-beam or busy icon. Ordering the normal
    // path alone still leaves a visible hole on a driver rejection.
    Region dot=Region::contact(m.tip,scale);
    // If an oversized frame is refused, the centered native pin stays
    // visible. Remove the attempted contact even on this first frame.
    Surface& output=attempt&&!transfer?frames->draw(m,region,scale,true):frame;
    auto presentFrame=[&]{
     if(software&&split)
      present(pinLayer,pinShown,frames->contact(m,dot,scale),dot,
              pinShown&&pinOrder.covered(pinLayer,m,scale,layer,true));
     else hidePin();
     if(!transfer||!transferred||!shown)
      present(layer,shown,output,region,!transfer&&raise,transfer);
    };
    // Only a carrier exit needs this order. With a standalone contact,
    // prepare its new glyph before presenting the matching body frame.
    bool retiring=!transfer&&(transferred||attempt);
    if(retiring)presentFrame();
    if(attempt&&!transfer){leavePreview();contact.reset();}
    // Windows owns the entire visible contact. Never put a moving
    // software I-beam or ring behind a static native dot. Only morph
    // when the filtered intent actually changes. An ordinary mouse move
    // or a single noisy text sample costs no system writes.
    bool morph=!transfer&&role>=0&&lease.inUse()&&(m.letter.u>0||m.waiting.visible());
    bool glyph=false;
    if(morph){
     bool stable=m.letter.u==1&&!m.waiting.visible()&&!m.letter.changing();
     if(stable&&contact.active==role&&now<contact.verifyAt&&contact.settled)glyph=true;
     else if(!contact.failed){
      auto& tile=frames->contact(m,dot,scale);
      glyph=contact.compose(lease,tile,pos.x-dot.x,pos.y-dot.y,role,now,lease.pinSize());
      contact.settled=stable&&glyph&&contact.last==now;
     }
    }else contact.reset();
    if(!kept&&!lease.inUse()){kept=true;m.cfg.keep=true;report(true,true,4);}
    if(!retiring)presentFrame();
    if(!transfer&&!glyph)leavePreview();
    lease.maintainPin(!hidden&&!transfer&&!glyph&&!cursor.unreadable?role:-1,shape,now);
    transferred=transfer;
   }catch(...){
    stop();frames.reset();want=false;report(false,false,3);continue;
   }
   sleepMode=m.idle>1.10f&&!m.down&&!m.rightDown&&!m.middleDown&&input.empty()
             &&!m.activeDetail()&&!m.letter.changing()&&!m.wheel.active()&&!m.path.movingHome
             &&m.anim.type==Act::None&&m.pace<.012f&&abs(m.path.yaw.v)<.12f;
   float fps=!sleepMode?float(pacing.target()):min(rate,m.nap>1.6f?30.f:60.f);
   due=clock.next(due,now,seconds(),fps,!sleepMode&&fps==rate);
  }
  hide();if(registered)raw(false);lease.release();
 }
public:
 Desktop()=default;
 int recordingMode()const{return recording.load();}
 void toggleRecording(){changeRecording=true;SetEvent(changed);}
 void start(HWND parent){owner=parent;thread=std::thread([this]{run();});}
 void configure(const Settings& s){
  {std::lock_guard<std::mutex> lock(mutex);desired=s;desiredRig=library.active;}
  SetEvent(changed);
 }
 void enable(bool active){want=active;SetEvent(changed);}
 bool requested()const{return want;}
 void shutdown(){ending=true;SetEvent(changed);if(thread.joinable())thread.join();}
 ~Desktop(){shutdown();}
};
}
