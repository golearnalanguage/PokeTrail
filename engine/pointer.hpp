#pragma once
#include "draw.hpp"
namespace trail {
inline HCURSOR duplicateCursor(HCURSOR c){
 return c?static_cast<HCURSOR>(CopyImage(c,IMAGE_CURSOR,0,0,0)):nullptr;
}
struct Stencil {
 Paint g;Surface canvas;
 int n;
 static constexpr int samples=4;
 static int side(float dpi=1){
  return clamp(max(GetSystemMetrics(SM_CXCURSOR),int(round(32*dpi))),32,128);
 }
 explicit Stencil(float dpi=1):n(side(dpi)){canvas.create(g,n*samples,n*samples);}
 template<class F> HCURSOR raster(F paint){
  int h=n/2;float unit=n/32.f;
  g.begin(unit*samples);g.clear();
  V center{(h+.5f)/unit,(h+.5f)/unit};
  paint(g,center);
  check(g.end());
  BITMAPINFO bi={};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=n;bi.bmiHeader.biHeight=-n;
  bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
  uint32_t* bits=nullptr;
  HBITMAP b=CreateDIBSection(nullptr,&bi,DIB_RGB_COLORS,(void**)&bits,nullptr,0);
  if(!b||!bits)return nullptr;
  vector<BYTE> mono(((n+15)/16)*2*n,0);
  HBITMAP mask=CreateBitmap(n,n,1,1,mono.data());
  if(!mask){DeleteObject(b);return nullptr;}
  for(int j=0;j<n;j++)for(int i=0;i<n;i++){
   int b=0,g=0,r=0,a=0;
   for(int y=j*samples;y<(j+1)*samples;y++)for(int x=i*samples;x<(i+1)*samples;x++){
    auto src=canvas.bits+4*(y*canvas.w+x);
    b+=src[0];g+=src[1];r+=src[2];a+=src[3];
   }
   constexpr int d=samples*samples;
   bits[i+j*n]=(uint32_t((a+d/2)/d)<<24)|(((r+d/2)/d)<<16)|(((g+d/2)/d)<<8)|((b+d/2)/d);
  }
  ICONINFO info={FALSE,(DWORD)h,(DWORD)h,mask,b};
  auto cursor=CreateIconIndirect(&info);
  DeleteObject(b);DeleteObject(mask);return cursor;
 }
 HCURSOR make(bool link,const Theme& theme,int code=0){
  return raster([&](Paint& g,V center){
   if(link)contact(g,center,4.55f,theme.accent,1,true);
   else pointerShape(g,center,theme.accent,Letter::type(code),Letter::amount(code));
  });
 }
 // Inactive text and resize roles start on the very same dot. A
 // one-frame role change over a label must not flash an I-beam. Once
 // intent settles the native contact itself stretches into the glyph.
 HCURSOR base(int role,const Theme& theme){
  if(role<3+edgeKinds)return make(role==1,theme);
  return raster([&](Paint& g,V p){g.circle(p,6.75f,theme.accent,.9f,1.42f);});
 }
};
// Panel-only cursors. These private frames never change a system role.
struct InkFrames {
 HCURSOR dot[Letter::cacheCount]{},link=nullptr;
 bool complete=false;
 InkFrames()=default;
 InkFrames(const InkFrames&)=delete;
 bool prepare(const Theme& theme){
  if(complete)return true;
  Stencil stencil;
  if(!link)link=stencil.make(true,theme);
  if(!link)return false;
  for(int j=0;j<Letter::cacheCount;j++){
   if(!dot[j])dot[j]=stencil.make(false,theme,j);
   if(!dot[j])return false;
  }
  return complete=true;
 }
 HCURSOR at(bool hover,int frame=0)const{
  return hover?link:dot[clamp(frame,0,Letter::cacheCount-1)];
 }
 ~InkFrames(){
  auto dispose=[](HCURSOR h){
   if(!h)return;
   if(GetCursor()==h)SetCursor(LoadCursorW(nullptr,IDC_ARROW));
   DestroyCursor(h);
  };
  dispose(link);for(auto h:dot)dispose(h);
 }
};
struct WindowDots {
 InkFrames shapes[Count];
 int extraId=-1;
 std::unique_ptr<InkFrames> extra;
 void select(int id)noexcept{
  if(!optional(id)){extra.reset();extraId=-1;return;}
  if(id==extraId)return;
  try{
   auto ink=std::make_unique<InkFrames>();
   if(ink->prepare(themes[id])){extra=move(ink);extraId=id;}
  }catch(...){}
 }
 void prepare()noexcept{
  try{for(int i=0;i<Count;i++)shapes[i].prepare(themes[i]);}catch(...){}
 }
 HCURSOR get(int theme,bool link,int frame=0)const{
  if(optional(theme))return theme==extraId&&extra?extra->at(link,frame):nullptr;
  return shapes[clamp(theme,0,Count-1)].at(link,frame);
 }
};
inline LPCWSTR resizeResource(int i){
 static const LPCWSTR ids[edgeKinds]={IDC_SIZEWE,IDC_SIZENS,IDC_SIZENWSE,IDC_SIZENESW,IDC_SIZEALL};
 return ids[i];
}
inline DWORD resizeRole(int i){
 static constexpr DWORD ids[edgeKinds]={OCR_SIZEWE,OCR_SIZENS,OCR_SIZENWSE,OCR_SIZENESW,OCR_SIZEALL};
 return ids[i];
}
inline Pin systemEdge(HCURSOR h){
 if(h)for(int i=0;i<edgeKinds;i++)if(h==LoadCursorW(nullptr,resizeResource(i)))return edgePin(i);
 return Pin::Dot;
}
// CURSOR_SHOWING, a valid handle and a successful SetSystemCursor can all
// describe a fully transparent image. Test the composed RGB on both a black
// and a white background, including classic monochrome AND/XOR cursors.
class CursorPixels {
 static constexpr int side=32;
 HDC dc=CreateCompatibleDC(nullptr);
 HBITMAP bitmap=nullptr;
 HGDIOBJ prior=nullptr;
 DWORD* pixels=nullptr;
public:
 CursorPixels(){
  if(!dc)return;
  BITMAPINFO bi{};auto& b=bi.bmiHeader;
  b.biSize=sizeof(b);b.biWidth=side;b.biHeight=-side;b.biPlanes=1;b.biBitCount=32;
  bitmap=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&pixels,nullptr,0);
  if(bitmap)prior=SelectObject(dc,bitmap);
 }
 CursorPixels(const CursorPixels&)=delete;
 ~CursorPixels(){
  if(prior)SelectObject(dc,prior);
  if(bitmap)DeleteObject(bitmap);
  if(dc)DeleteDC(dc);
 }
 // Compare only two known public roles with their own backups. This
 // works for monochrome Windows cursors too. No screen DC is sampled.
 bool same(HCURSOR a,HCURSOR b)const{
  if(!a||!b||!pixels||!prior)return false;
  auto draw=[&](HCURSOR h){
   std::fill_n(pixels,side*side,0x5295baul);
   if(!DrawIconEx(dc,0,0,h,side,side,0,nullptr,DI_NORMAL))return false;
   GdiFlush();return true;
  };
  if(!draw(a))return false;
  DWORD first[side*side];
  memcpy(first,pixels,sizeof first);
  return draw(b)&&!memcmp(first,pixels,sizeof first);
 }
 bool visible(HCURSOR h)const{
  if(!h||!prior||!pixels)return false;
  for(DWORD bg:{0ul,0xfffffful}){
   // DrawIconEx can transiently return FALSE with no last error when
   // another process exits. Retry that read, never a transparent image.
   bool drawn=false;
   for(int attempt=0;attempt<3&&!drawn;attempt++){
    if(attempt==1)SwitchToThread();
    if(attempt==2)Sleep(1);
    std::fill_n(pixels,side*side,bg);
    drawn=!!DrawIconEx(dc,0,0,h,side,side,0,nullptr,DI_NORMAL);
    GdiFlush();
   }
   if(!drawn)return false;
   for(int i=0;i<side*side;i++)if((pixels[i]&0xffffff)!=bg)return true;
  }
  return false;
 }
};
constexpr int waitRole=3+edgeKinds,cursorRoles=waitRole+2;
inline DWORD cursorRole(int i){
 if(i>=waitRole)return i==waitRole?OCR_WAIT:OCR_APPSTARTING;
 return i==0?OCR_NORMAL:i==1?OCR_HAND:i==2?OCR_IBEAM:resizeRole(i-3);
}
inline HCURSOR systemShape(int i){
 return LoadCursorW(nullptr,MAKEINTRESOURCEW(cursorRole(i)));
}
inline bool visibleRoles(){
 CursorPixels test;
 for(int i=0;i<cursorRoles;i++)if(!test.visible(systemShape(i)))return false;
 return true;
}
// A previous runtime override can itself be blank. Build an independent
// backup without changing the user's selected scheme, even for the panel.
inline HCURSOR rescueCursor(int i,const CursorPixels& test){
 static constexpr const wchar_t* files[cursorRoles]={
  L"aero_arrow.cur",L"aero_link.cur",L"beam_r.cur",L"aero_ew.cur",
  L"aero_ns.cur",L"aero_nwse.cur",L"aero_nesw.cur",L"aero_move.cur",
  L"aero_busy.ani",L"aero_working.ani"};
 wchar_t path[MAX_PATH]{};
 UINT n=GetWindowsDirectoryW(path,MAX_PATH);
 if(n&&n<MAX_PATH-40){
  wcscat_s(path,L"\\Cursors\\");wcscat_s(path,files[i]);
  auto h=static_cast<HCURSOR>(LoadImageW(nullptr,path,IMAGE_CURSOR,0,0,LR_LOADFROMFILE|LR_DEFAULTSIZE));
  if(test.visible(h))return h;
  if(h)DestroyCursor(h);
 }
 // A high-contrast arrow also works on installations without Aero files.
 BYTE mask[128],ink[128]{};memset(mask,0xff,sizeof(mask));
 for(int y=0;y<21;y++)for(int x=0;x<=y/2;x++){
  BYTE bit=BYTE(0x80>>(x%8));int k=y*4+x/8;
  mask[k]&=~bit;
  if(x>0&&x<y/2&&y<19)ink[k]|=bit;
 }
 return CreateCursor(GetModuleHandleW(nullptr),0,0,32,32,mask,ink);
}
struct CursorPair{
 HCURSOR arrow=nullptr,link=nullptr,beam=nullptr,edges[edgeKinds]{},loading[2]{};
 CursorPair(){load();}
 CursorPair(const CursorPair&)=delete;
 HCURSOR& slot(int i){return i==0?arrow:i==1?link:i==2?beam:i>=waitRole?loading[i-waitRole]:edges[i-3];}
 void load(){
  release();
  CursorPixels test;
  for(int i=0;i<cursorRoles;i++){
   auto& h=slot(i);h=duplicateCursor(systemShape(i));
   if(!test.visible(h)){
    if(h)DestroyCursor(h);
    h=rescueCursor(i,test);
   }
  }
 }
 void release(){
  for(int i=0;i<cursorRoles;i++){
   auto& h=slot(i);
   if(h&&GetCursor()==h)SetCursor(systemShape(i));
   if(h)DestroyCursor(h);
   h=nullptr;
  }
 }
 bool ok()const{
  for(auto h:edges)if(!h)return false;
  for(auto h:loading)if(!h)return false;
  return arrow&&link&&beam;
 }
 bool restore(){
  // Windows reloads the current scheme (including .ani frames and hotspots).
  // CopyImage backups lose animation and may predate a theme change.
  bool reloaded=!!SystemParametersInfoW(SPI_SETCURSORS,0,nullptr,0);
  // A failed reload leaves our (visible) dots installed. Keep track of
  // those roles separately from missing pixels. Only retry a failed role,
  // never reload the scheme repeatedly or rewrite intact custom cursors.
  unsigned pending=reloaded?0u:(1u<<cursorRoles)-1;
  for(int pass=0;pass<3;pass++){
   if(pass)Sleep(pass==1?8:24);
   CursorPixels test;
   for(int i=0;i<cursorRoles;i++){
    unsigned bit=1u<<i;
    if(!(pending&bit)&&test.visible(systemShape(i)))continue;
    auto install=[&](HCURSOR h){
     if(!test.visible(h)){if(h)DestroyCursor(h);return false;}
     return SetSystemCursor(h,cursorRole(i))&&test.visible(systemShape(i));
    };
    if(install(duplicateCursor(slot(i)))||install(rescueCursor(i,test)))pending&=~bit;
    else pending|=bit;
   }
   // Verify the entire set again, including animated roles, after the
   // last replacement. A later change can invalidate an earlier sample.
   if(!pending&&visibleRoles())return true;
  }
  return false;
 }
 ~CursorPair(){release();}
};
struct Handle {
 HANDLE h=nullptr;
 Handle()=default;
 Handle(HANDLE hi):h(hi){}
 Handle(const Handle&)=delete;
 Handle& operator=(const Handle&)=delete;
 ~Handle(){reset();}
 void reset(HANDLE hi=nullptr){if(h&&h!=INVALID_HANDLE_VALUE)CloseHandle(h);h=hi;}
 operator HANDLE()const{return h;}
};
inline wstring module(){
 wstring path(32768,0);DWORD n=GetModuleFileNameW(nullptr,path.data(),(DWORD)path.size());path.resize(n);return path;
}
inline wstring guardName(DWORD id,DWORD salt){
 return L"Local\\PokeTrail.Cursor."+std::to_wstring(id)+L"."+std::to_wstring(salt);
}
// This small, windowless instance holds a copy of all ten prior shapes while
// the normal pointer is leased. It exits on release or restores after a crash.
inline int watchCursor(DWORD id,DWORD token){
 Handle parent(OpenProcess(SYNCHRONIZE|PROCESS_QUERY_LIMITED_INFORMATION,FALSE,id));if(!parent.h)return 5;
 wstring original(32768,0);DWORD len=DWORD(original.size());
 if(!QueryFullProcessImageNameW(parent,0,original.data(),&len))return 6;
 original.resize(len);if(_wcsicmp(original.c_str(),module().c_str()))return 7;
 auto base=guardName(id,token);
 Handle done(OpenEventW(SYNCHRONIZE,FALSE,(base+L".Done").c_str()));
 Handle ready(OpenEventW(EVENT_MODIFY_STATE,FALSE,(base+L".Ready").c_str()));
 if(!done.h||!ready.h)return 4;
 CursorPair backup;if(!backup.ok())return 3;
 if(!SetEvent(ready))return 2;
 HANDLE h[]={done,parent};
 DWORD code=WaitForMultipleObjects(2,h,FALSE,INFINITE);
 if(code==WAIT_OBJECT_0+1&&!backup.restore())return 8;
 return 0;
}
class PointerLease {
 CursorPair saved;
 // The same normal-sized pin is installed at startup, after a shell
 // handoff and when an oversized native frame is rejected by a driver.
 HCURSOR pins[cursorRoles]{};
 int side=0;
 unsigned published=0;
 struct CheckPin {
  bool installed=false,pending=false;
  double next=0,limit=-1;
 };
 CheckPin watch[2];
 int suspect=-1;
 void clearPins(){
  for(auto& p:pins){if(p)DestroyCursor(p);p=nullptr;}
  side=0;published=0;
  watch[0]=watch[1]={};suspect=-1;
 }
 Handle done,helper;
 bool owns=false,restoreFailed=false;
 bool startBackup(){
  DWORD id=GetCurrentProcessId(),salt=GetTickCount()^GetCurrentThreadId();
  auto base=guardName(id,salt);
  done.reset(CreateEventW(nullptr,TRUE,FALSE,(base+L".Done").c_str()));
  if(!done.h||GetLastError()==ERROR_ALREADY_EXISTS)return false;
  Handle ready(CreateEventW(nullptr,TRUE,FALSE,(base+L".Ready").c_str()));
  if(!ready.h||GetLastError()==ERROR_ALREADY_EXISTS)return false;
  auto exe=module();
  auto args=L"\""+exe+L"\" --restore-on-exit "+std::to_wstring(id)+L" "+std::to_wstring(salt);
  STARTUPINFOW startup={sizeof(startup)};PROCESS_INFORMATION proc={};
  if(!CreateProcessW(exe.c_str(),args.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&startup,&proc))return false;
  helper.reset(proc.hProcess);CloseHandle(proc.hThread);
  HANDLE h[]={ready,helper};return WaitForMultipleObjects(2,h,FALSE,3500)==WAIT_OBJECT_0;
 }
public:
 bool onPreview()const{return owns&&published;}
 // Windows can reload the scheme while the lease is active. Visibility
 // alone is insufficient: the original arrow is visible, too. Repair
 // only an exact return of a previously owned *public* shape, confirmed
 // twice. Never write for an application's own pointer or fight a new theme.
 void maintainPin(int role,HCURSOR shown,double now){
  bool eligible=owns&&!published&&role>=0&&role<2&&shown&&
                watch[role].installed&&shown==systemShape(role);
  if(suspect>=0&&(!eligible||role!=suspect)){
   watch[suspect].pending=false;suspect=-1;
  }
  if(!eligible)return;
  auto& p=watch[role];
  if(now<p.next||now<p.limit)return;
  p.next=now+.125;
  CursorPixels pixels;
  if(pixels.same(shown,pins[role])||!pixels.same(shown,saved.slot(role))){
   p.pending=false;suspect=-1;return;
  }
  if(!p.pending){suspect=role;p.pending=true;p.next=now+.016;return;}
  p.pending=false;suspect=-1;
  // At most one attempt for this reset. Stop repairing a role if the
  // system refuses it or an external tool immediately replaces it.
  if(p.limit>=0&&now-p.limit<4.){p.installed=false;return;}
  p.limit=now+1.;
  if(shown!=systemShape(role))return;
  HCURSOR replacement=duplicateCursor(pins[role]);
  p.installed=replacement&&SetSystemCursor(replacement,cursorRole(role))&&
              pixels.same(systemShape(role),pins[role]);
 }
 bool finishPreview(unsigned keep=0){
  if(!onPreview())return true;
  for(int i=0;i<cursorRoles;i++)if(((published&~keep)&(1u<<i))!=0){
   auto h=duplicateCursor(pins[i]);
   if(!h||!SetSystemCursor(h,cursorRole(i)))return false;
   published&=~(1u<<i);
  }
  return true;
 }
 // During a shell handover the current role can be a third shape
 // (e.g. an app-start cursor). Keep both base shapes ready in that case.
 // Each copy is independent: SetSystemCursor takes ownership on submission.
 bool publishPreview(HCURSOR current,int role,bool pair=false,HCURSOR mate=nullptr,HCURSOR extra=nullptr){
  bool triple=pair&&role>=2;
  auto drop=[](HCURSOR h){if(h)DestroyCursor(h);};
  if(!owns||!current||role<0||role>=cursorRoles||pair!=(mate!=nullptr)||triple!=(extra!=nullptr)){
   drop(current);drop(mate);drop(extra);return false;
  }
  auto publish=[&](HCURSOR h,int slot){
   if(!SetSystemCursor(h,cursorRole(slot)))return false;
   published|=1u<<slot;return true;
  };
  if(!publish(current,role)){drop(mate);drop(extra);return false;}
  if(mate&&!publish(mate,triple?0:(role^1))){drop(extra);return false;}
  if(extra&&!publish(extra,1))return false;
  return finishPreview((1u<<role)|(pair?3u:0u));
 }
 int pinSize()const{return side;}
 bool sizedFor(float dpi)const{return side==Stencil::side(dpi);}
 bool acquire(const Theme& theme,float dpi=1){
  if(!owns){
   if(restoreFailed){release();if(restoreFailed)return false;}
   saved.load();
   if(!saved.ok()||!startBackup()){release();return false;}
  }
  // Keep independent unmodified copies. Windows consumes each
  // submitted handle, including the ones used to retire an override.
  try{
   Stencil stencil(dpi);
   clearPins();
   side=stencil.n;
   for(int i=0;i<cursorRoles;i++){
    pins[i]=i==0||i==1||i==waitRole?stencil.base(i,theme):
            duplicateCursor(pins[i>=waitRole?waitRole:0]);
    if(!pins[i]){release();return false;}
   }
   owns=true;
   for(int i=0;i<cursorRoles;i++){
    HCURSOR h=duplicateCursor(pins[i]);
    if(!h||!SetSystemCursor(h,cursorRole(i))){release();return false;}
   }
   CursorPixels pixels;
   for(int i=0;i<2;i++)
    watch[i].installed=pixels.same(systemShape(i),pins[i])&&!pixels.same(pins[i],saved.slot(i));
  }catch(...){release();return false;}
  return true;
 }
 bool safe()const{return !owns||(helper.h&&WaitForSingleObject(helper,0)==WAIT_TIMEOUT&&visibleRoles());}
 bool restoreError()const{return restoreFailed;}
 void release(){
  if(owns||restoreFailed){restoreFailed=!saved.restore();owns=false;}
  clearPins();
  if(done.h)SetEvent(done);done.reset();
  if(helper.h)WaitForSingleObject(helper,350);helper.reset();
 }
 bool inUse()const{return owns;}
 ~PointerLease(){release();}
};
inline Handle preciseTimer(){
 HANDLE h=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,TIMER_ALL_ACCESS);
 if(!h)h=CreateWaitableTimerExW(nullptr,nullptr,0,TIMER_ALL_ACCESS);
 return Handle(h);
}
inline void armTimer(HANDLE h,double dt){
 LARGE_INTEGER due;due.QuadPart=-max((long long)1,(long long)(dt*1.e7));SetWaitableTimer(h,&due,0,nullptr,nullptr,FALSE);
}
}
