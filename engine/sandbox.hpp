#pragma once
#include "core.hpp"
// Test translation unit only. Keep all input synthetic and all windows hidden.
// Intercept the Windows cursor setter and settings fallback at compile time.
namespace trail::probe {
inline std::atomic<int> nset{0},restore{0},frame{0},reloads{0};
inline std::atomic<bool> armed{false};
inline std::atomic<uint32_t> activeRGB{0};
inline std::atomic<LONG> mouseX{480},mouseY{350};
inline std::atomic<int> hit{0},beamHeight{0},beamChanges{0},beamRestores{0};
inline std::atomic<bool> textArea{false},overLink{false},rejectShape{false};
inline std::atomic<int> showCalls{0};
inline std::atomic<int> markExtent{0},inkChanges{0};
inline std::atomic<uint32_t> inkCenter{0};
inline std::atomic<bool> watchInk{false},suppressed{false};
inline std::atomic<int> loading{0},waitWrites{0},waitRestores{0},failWait{-1};
inline std::atomic<int> sized{-1},misses{0},rejectEdge{-1};
inline std::atomic<uint32_t> edgeColor[5]{};
inline std::atomic<int> resizes[5]{},edgeRestores[5]{},edgeExtent[5]{};
constexpr DWORD roles[]={OCR_SIZEWE,OCR_SIZENS,OCR_SIZENWSE,OCR_SIZENESW,OCR_SIZEALL};
inline LPCWSTR edgeIds[]={IDC_SIZEWE,IDC_SIZENS,IDC_SIZENWSE,IDC_SIZENESW,IDC_SIZEALL};
inline void require(bool ok,const char* what){if(!ok)throw std::runtime_error(what);}
inline C getCenter(HCURSOR c,bool verify=false,int* span=nullptr,int* extent=nullptr,C expectedRing=0){
 ICONINFO info{};require(c&&GetIconInfo(c,&info),"native cursor");
 BITMAP bm{};GetObjectW(info.hbmColor,sizeof(bm),&bm);
 C center=0;
 if(bm.bmWidth>0&&bm.bmHeight>0&&info.xHotspot<(DWORD)bm.bmWidth&&info.yHotspot<(DWORD)bm.bmHeight){
  BITMAPINFO b={};b.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);b.bmiHeader.biWidth=bm.bmWidth;b.bmiHeader.biHeight=-bm.bmHeight;
  b.bmiHeader.biPlanes=1;b.bmiHeader.biBitCount=32;b.bmiHeader.biCompression=BI_RGB;
  vector<C> buffer(bm.bmWidth*bm.bmHeight);auto dc=CreateCompatibleDC(nullptr);
  GetDIBits(dc,info.hbmColor,0,bm.bmHeight,buffer.data(),&b,DIB_RGB_COLORS);DeleteDC(dc);
  center=buffer[info.yHotspot*bm.bmWidth+info.xHotspot];
  if(expectedRing){
   int count=0;float unit=bm.bmWidth/32.f;
   require(!center,"loading hardware painted the centre");
   for(int y=0;y<bm.bmHeight;y++)for(int x=0;x<bm.bmWidth;x++){
    C p=buffer[x+y*bm.bmWidth];int alpha=p>>24;
    if(!alpha)continue;
    float radius=V{float(x)-info.xHotspot,float(y)-info.yHotspot}.len()/unit;
    require(radius>4.4f&&radius<9.f,"loading fallback had off-track pixels");
    if(alpha<65)continue;
    for(int shift:{0,8,16}){
     int v=(p>>shift)&255,c=(expectedRing>>shift)&255;
     require(abs(v*255-alpha*c)<512,"loading fallback changed hue");
    }
    count++;
   }
   require(count>18,"loading fallback invisible");
  }
  if(extent){
   int distance=0;
   for(int y=0;y<bm.bmHeight;y++)for(int x=0;x<bm.bmWidth;x++)
    if((buffer[x+y*bm.bmWidth]>>24)>128)
     distance=max(distance,max(abs(x-int(info.xHotspot)),abs(y-int(info.yHotspot))));
   *extent=2*distance+1;
  }
  if(span){
   *span=0;for(int row=0;row<bm.bmHeight;row++)if((buffer[info.xHotspot+row*bm.bmWidth]>>24)>128)++*span;
  }
 }
 if(verify){
  int n=clamp(GetSystemMetrics(SM_CXCURSOR),32,128);
  require(!info.fIcon&&info.xHotspot==n/2&&info.yHotspot==n/2&&bm.bmWidth==n&&bm.bmHeight==n&&bm.bmBitsPixel==32,"cursor hotspot or dimensions");
 }
 if(info.hbmMask)DeleteObject(info.hbmMask);
 if(info.hbmColor)DeleteObject(info.hbmColor);
 return center&0xffffff;
}
// Seed the ten original roles with independent private cursors. A
// running earlier release may already own the real Windows arrow and
// I-beam. Never infer restoration from what the user has installed.
constexpr C savedArrow=0x12364a,savedHand=0x714922,savedBeam=0x635490;
struct PrivateRole{
 HCURSOR h=nullptr;
 explicit PrivateRole(C color){
  constexpr int side=32;
  BITMAPINFO info{};auto& b=info.bmiHeader;
  b.biSize=sizeof(b);b.biWidth=side;b.biHeight=-side;b.biPlanes=1;b.biBitCount=32;
  uint32_t* bytes=nullptr;
  HBITMAP rgb=CreateDIBSection(nullptr,&info,DIB_RGB_COLORS,reinterpret_cast<void**>(&bytes),nullptr,0);
  BYTE bits[side*side/8]{};
  HBITMAP mask=CreateBitmap(side,side,1,1,bits);
  if(rgb&&bytes&&mask){
   for(int j=0;j<side*side;j++)bytes[j]=0xff000000|color;
   ICONINFO icon{FALSE,side/2,side/2,mask,rgb};
   h=CreateIconIndirect(&icon);
  }
  if(rgb)DeleteObject(rgb);if(mask)DeleteObject(mask);
 }
 ~PrivateRole(){if(h)DestroyCursor(h);}
};
inline HCURSOR baseline(HINSTANCE module,LPCWSTR shape){
 static PrivateRole arrow(savedArrow),hand(savedHand),beam(savedBeam);
 static PrivateRole wait(0x3867ab),work(0x823abc);
 static PrivateRole original[5]={PrivateRole(0x174861),PrivateRole(0x174862),PrivateRole(0x174863),PrivateRole(0x174864),PrivateRole(0x174865)};
 if(!module){
  for(int i=0;i<5;i++)if(shape==edgeIds[i])return original[i].h;
  if(shape==IDC_ARROW)return arrow.h;
  if(shape==IDC_HAND)return hand.h;
  if(shape==IDC_IBEAM)return beam.h;
  if(shape==IDC_WAIT)return wait.h;
  if(shape==IDC_APPSTARTING)return work.h;
 }
 return LoadCursorW(module,shape);
}
// A real Win32 handle can contain zero visible pixels. Keep the full
// round trip private, including a partial or rejected scheme reload.
constexpr DWORD roleIds[]={OCR_NORMAL,OCR_HAND,OCR_IBEAM,OCR_SIZEWE,OCR_SIZENS,OCR_SIZENWSE,OCR_SIZENESW,OCR_SIZEALL,OCR_WAIT,OCR_APPSTARTING};
constexpr int savedRoles=int(std::size(roleIds));
struct TrialScheme {
 HCURSOR slots[savedRoles]{};
 int blankOnReload=0,writes=0,refused=0,delayRole=-1,failuresLeft=0;
 bool rejectReload=false,shrinkOnce=false;
 void (*beforeWrite)(int)=nullptr;
 static HCURSOR blank(){
  BYTE mask[128],ink[128]{};memset(mask,0xff,sizeof(mask));
  return CreateCursor(GetModuleHandleW(nullptr),0,0,32,32,mask,ink);
 }
 void replace(int i,HCURSOR h){
  if(slots[i])DestroyCursor(slots[i]);
  slots[i]=h;
 }
 void reset(int blankMask){
  for(int i=0;i<savedRoles;i++){
   auto h=baseline(nullptr,MAKEINTRESOURCEW(roleIds[i]));
   replace(i,(blankMask&(1<<i))?blank():static_cast<HCURSOR>(CopyImage(h,IMAGE_CURSOR,0,0,0)));
  }
 }
 ~TrialScheme(){for(auto h:slots)if(h)DestroyCursor(h);}
};
inline thread_local TrialScheme* trial=nullptr;
// Observe the displayed cursor without writing to the desktop or
// compositing the test copy a second time into the app's own DIB.
inline thread_local TrialScheme submitted;
inline thread_local int sampledRole=0;
inline void (*checkPin)(HCURSOR)=nullptr;
// A desktop fixture may opt in to real, private HCURSORs on the render
// thread. Never publish fixture frames to the user's cursor scheme.
inline TrialScheme* desktopTrial=nullptr;
inline void (*beforeSample)()=nullptr;
inline bool denyPosition=false,transparentFrame=false;
inline bool missInfo=false;
inline bool exclusive=false;
inline int modeChecks=0;
inline HRESULT mode(QUERY_USER_NOTIFICATION_STATE* state){
 ++modeChecks;*state=exclusive?QUNS_RUNNING_D3D_FULL_SCREEN:QUNS_BUSY;return S_OK;
}
inline HCURSOR applicationShape=nullptr;
inline C centerInk=0;
inline thread_local int failedReads=0;
inline BOOL drawSample(HDC dc,int x,int y,HICON icon,int w,int h,UINT frame,HBRUSH brush,UINT flags){
 if(failedReads>0){failedReads--;SetLastError(ERROR_SUCCESS);return FALSE;}
 return DrawIconEx(dc,x,y,icon,w,h,frame,brush,flags);
}
inline HCURSOR privateCursor(HINSTANCE module,LPCWSTR shape){
 if(!module&&trial)for(int i=0;i<savedRoles;i++)if(shape==MAKEINTRESOURCEW(roleIds[i]))return trial->slots[i];
 return baseline(module,shape);
}
inline std::atomic<int> linkRestores{0},wrongRestores{0};
inline array<C,Count> hoverColors{};
inline BOOL apply(HCURSOR h,DWORD id){
 if(!h)return FALSE;
 if(trial)for(int i=0;i<savedRoles;i++)if(id==roleIds[i]){
  trial->writes++;
  if(trial->delayRole==i&&trial->failuresLeft>0){
   trial->failuresLeft--;DestroyCursor(h);return FALSE;
  }
  if(trial->refused&(1<<i)){DestroyCursor(h);return FALSE;}
  if(trial->shrinkOnce){
   trial->shrinkOnce=false;
   auto scaled=static_cast<HCURSOR>(CopyImage(h,IMAGE_CURSOR,32,32,0));
   DestroyCursor(h);h=scaled;require(h!=nullptr,"simulate scaled driver");
  }
  if(trial->beforeWrite)trial->beforeWrite(i);
  trial->replace(i,h);return TRUE;
 }
 for(int i=0;i<5;i++)if(id==roles[i]){
  if(rejectEdge==i){rejectEdge=-1;DestroyCursor(h);return FALSE;}
  int extent=0;
  C c=getCenter(h,false,nullptr,&extent);
  edgeColor[i]=c;edgeExtent[i]=extent;
  if(c==C(0x174861+i))edgeRestores[i]++;
  else if(c==savedArrow||c==savedHand||c==savedBeam||(c>=0x174861&&c<=0x174865))wrongRestores++;
  else resizes[i]++;
 }
 if(id==OCR_WAIT||id==OCR_APPSTARTING){
  if(failWait==int(id)){failWait=-1;DestroyCursor(h);return FALSE;}
  if(getCenter(h)==(id==OCR_WAIT?0x3867ab:0x823abc))waitRestores++;
  else{
   if(!checkPin)getCenter(h,true,nullptr,nullptr,activeRGB);
   waitWrites++;
  }
 }
 if(id==OCR_IBEAM){
  if(rejectShape.exchange(false)){DestroyCursor(h);return FALSE;}
  int span=0;auto c=getCenter(h,false,&span);
  bool matched=c!=savedArrow&&c!=savedHand&&c!=savedBeam&&(c<0x174861||c>0x174865);
  if(matched){beamHeight=span;beamChanges++;}
  else{beamHeight=0;beamRestores++;if(c!=savedBeam)wrongRestores++;}
 }
 if(id==OCR_HAND){
  C c=getCenter(h);
  if(c==savedHand)linkRestores++;
  else{
   int diameter=0;getCenter(h,false,nullptr,&diameter);
   if(c==savedArrow||c==savedBeam||c==activeRGB||diameter<11)wrongRestores++;
  }
 }
 if(id==OCR_NORMAL){
  C c=getCenter(h);activeRGB=c;
  bool matched=c!=savedArrow&&c!=savedHand&&c!=savedBeam&&(c<0x174861||c>0x174865);
  if(matched)nset++;else{restore++;if(c!=savedArrow)wrongRestores++;}
 }
 if(checkPin||watchInk)for(int i=0;i<savedRoles;i++)if(roleIds[i]==id){
  auto c=static_cast<HCURSOR>(CopyImage(h,IMAGE_CURSOR,0,0,0));
  require(c!=nullptr,"cannot read back submitted cursor");submitted.replace(i,c);break;
 }
 DestroyCursor(h);return TRUE;
}
inline BOOL system(UINT action,UINT value,void* data,UINT flags){
 require(action==SPI_SETCURSORS&&!value&&!data&&!flags,"unexpected scheme write");
 reloads++;
 if(trial){
  if(trial->rejectReload)return FALSE;
  trial->reset(trial->blankOnReload);return TRUE;
 }
 for(DWORD role:roleIds){
  auto h=baseline(nullptr,MAKEINTRESOURCEW(role));
  if(!apply(static_cast<HCURSOR>(CopyImage(h,IMAGE_CURSOR,0,0,0)),role))return FALSE;
 }
 return TRUE;
}
inline POINT (*syntheticMouse)()=nullptr;
inline void (*overlayFrame)(POINT,HDC,int,int)=nullptr;
inline std::atomic<HWND> lastSurface{nullptr};
inline std::atomic<int> positionMiss{0};
inline BOOL location(POINT* p){
 if(denyPosition){SetLastError(ERROR_ACCESS_DENIED);return FALSE;}
 if(positionMiss>0){positionMiss--;return FALSE;}
 *p=syntheticMouse?syntheticMouse():POINT{mouseX,mouseY};return TRUE;
}
// The test result must not depend on which window is open on the user's desktop.
inline HWND foreground=nullptr;
// Synthetic test coordinates must never resolve to an actual user window.
inline HWND shellTarget=nullptr,taskTarget=nullptr;
inline HWND (*taskHit)(POINT)=nullptr;
inline HWND windowAt(POINT p){return taskHit?taskHit(p):taskTarget;}
inline HWND shellWindow(){return shellTarget;}
inline bool confined=false,caret=false;
inline HWND foregroundWindow(){return foreground;}
inline BOOL cursorClip(RECT* r){*r=confined?RECT{530,410,531,411}:RECT{-8192,-8192,8192,8192};return TRUE;}
inline BOOL guiInfo(DWORD,GUITHREADINFO* info){info->hwndCaret=caret?foreground:nullptr;return TRUE;}
inline BOOL info(CURSORINFO* ci){
 if(beforeSample)beforeSample();
 if(missInfo){SetLastError(ERROR_SUCCESS);return FALSE;}
 int edge=sized;
 if(suppressed){ci->flags=CURSOR_SUPPRESSED;ci->hCursor=nullptr;return TRUE;}
 if(misses>0){misses--;ci->flags=0;ci->hCursor=nullptr;ci->ptScreenPos={mouseX,mouseY};return TRUE;}
 // Deliberately stale role coordinates. Only GetCursorPos is current.
 int busy=loading.load();
 sampledRole=busy==2?9:busy==1?8:edge>=0?3+edge:textArea?2:overLink?1:0;
 ci->flags=CURSOR_SHOWING;ci->hCursor=applicationShape?applicationShape:privateCursor(nullptr,MAKEINTRESOURCEW(roleIds[sampledRole]));ci->ptScreenPos={mouseX-53,mouseY+76};return TRUE;
}
inline SHORT key(int k){return hit==k?SHORT(0x8000):0;}
inline BOOL raw(PCRAWINPUTDEVICE,UINT,UINT){
 if(desktopTrial)trial=desktopTrial;
 return TRUE;
}
inline BOOL show(HWND,HWND,int,int,int,int,UINT flags){
 require((flags&SWP_NOACTIVATE)!=0,"surface stole activation");
 if(flags&SWP_SHOWWINDOW)showCalls++;
 return TRUE;
}
inline BOOL present(HWND h,HDC,POINT* where,SIZE* s,HDC source,POINT*,COLORREF,BLENDFUNCTION* blend,DWORD){
 if(desktopTrial){
  transparentFrame=blend&&blend->SourceConstantAlpha==0;
  BITMAP b{};
  int x=mouseX-where->x,y=mouseY-where->y;
  centerInk=0;
  if(GetObjectW(GetCurrentObject(source,OBJ_BITMAP),sizeof(b),&b)&&b.bmBits&&x>=0&&y>=0&&x<s->cx&&y<s->cy)
   centerInk=static_cast<const C*>(b.bmBits)[y*b.bmWidth+x];
 }
 if(IsWindowVisible(h)||s->cx<4||s->cy<4||s->cx>4096||s->cy>4096)return FALSE;
 if(checkPin||watchInk){
  auto pin=submitted.slots[sampledRole];
  if(pin&&checkPin)checkPin(pin);
  if(pin&&watchInk){
   int extent=0;
   inkCenter=getCenter(pin,false,nullptr,&extent);
   if(markExtent.exchange(extent)!=extent)inkChanges++;
  }
 }
 lastSurface=h;
 if(overlayFrame)overlayFrame(*where,source,s->cx,s->cy);
 frame++;return TRUE;
}
}
#define LoadCursorW trail::probe::privateCursor
#define DrawIconEx trail::probe::drawSample
#define SetSystemCursor trail::probe::apply
#define SystemParametersInfoW trail::probe::system
#define RegisterRawInputDevices trail::probe::raw
#define GetCursorInfo trail::probe::info
#define GetCursorPos trail::probe::location
#define GetForegroundWindow trail::probe::foregroundWindow
#define WindowFromPoint trail::probe::windowAt
#define GetShellWindow trail::probe::shellWindow
#define SHQueryUserNotificationState trail::probe::mode
#define GetClipCursor trail::probe::cursorClip
#define GetGUIThreadInfo trail::probe::guiInfo
#define GetAsyncKeyState trail::probe::key
#define SetWindowPos trail::probe::show
#define UpdateLayeredWindow trail::probe::present
#include "desktop.hpp"
#undef UpdateLayeredWindow
#undef SetWindowPos
#undef GetAsyncKeyState
#undef GetCursorInfo
#undef GetCursorPos
#undef GetForegroundWindow
#undef GetShellWindow
#undef WindowFromPoint
#undef SHQueryUserNotificationState
#undef GetClipCursor
#undef GetGUIThreadInfo
#undef RegisterRawInputDevices
#undef SystemParametersInfoW
#undef SetSystemCursor
#undef LoadCursorW
#undef DrawIconEx
