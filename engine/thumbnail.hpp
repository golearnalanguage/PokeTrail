#pragma once
#include "pointer.hpp"
#if defined(_M_X64)
#include <emmintrin.h>
#endif
namespace trail {
inline bool keepDuringPeek(HWND layer){
 BOOL exclude=TRUE;
 return SUCCEEDED(DwmSetWindowAttribute(layer,DWMWA_EXCLUDED_FROM_PEEK,&exclude,sizeof(exclude)));
}

// The marker already lives in a system cursor. Its hit, the bottom of
// the monitor and the shell host's rectangular bounds are not evidence
// that any part of the *pet* is covered. Win32 thumbnails participate in
// ordinary z-order. Only Explorer's composited XAML surfaces can cover
// an otherwise unobstructed desktop layer. Their hit mask, not their
// monitor-sized transparent HWND, tells us where their real content is.
struct TaskPreview {
 HWND card=nullptr;
 double seen=-1,pollAt=0;
 V prior{},witness{},inward{0,-1};
 static constexpr double linger=.120;
 void monitor(const RECT& screen,const RECT& work){
  auto depth=screen.bottom-work.bottom;inward={0,-1};
  if(work.top-screen.top>depth){depth=work.top-screen.top;inward={0,1};}
  if(work.left-screen.left>depth){depth=work.left-screen.left;inward={1,0};}
  if(screen.right-work.right>depth)inward={-1,0};
 }
 static bool match(const wchar_t* name,bool shell){
  return shell&&(!wcscmp(name,L"XamlExplorerHostIslandWindow")||
                 !wcscmp(name,L"Xaml_WindowedPopupClass"));
 }
 static bool shellOwned(HWND root){
  DWORD pid=0,shell=0;
  if(!root||!GetWindowThreadProcessId(root,&pid)||!pid)return false;
  GetWindowThreadProcessId(GetShellWindow(),&shell);
  if(shell==pid)return true;
  HWND tray=FindWindowW(L"Shell_TrayWnd",nullptr);
  return tray&&GetWindowThreadProcessId(tray,&shell)&&pid==shell;
 }
 static bool island(HWND root){
  wchar_t name[96]{};
  return root&&GetClassNameW(root,name,96)&&match(name,true)&&shellOwned(root);
 }
 static bool classic(HWND root){
  wchar_t name[96]{};
  return root&&GetClassNameW(root,name,96)&&!wcscmp(name,L"TaskListThumbnailWnd")&&shellOwned(root);
 }
 HWND hit(V at,float scale)const{
  POINT p{LONG(round(at.x*scale)),LONG(round(at.y*scale))};
  HWND leaf=WindowFromPoint(p);
  HWND root=leaf?GetAncestor(leaf,GA_ROOT):nullptr;
  // A classic thumbnail must first be confirmed by the actual z-order.
  // Once inside, it can also be the continuation of a sibling card.
  return (island(root)||(card&&classic(root)))?root:nullptr;
 }
 void observe(HWND found,double now){
  if(found){card=found;seen=now;}
  else if(now-seen>linger)card=nullptr;
 }
 float depth(V v,R r)const{
  if(inward.x!=0)return inward.x>0?v.x-r.left:r.right-v.x;
  return inward.y>0?v.y-r.top:r.bottom-v.y;
 }
 // Use the current projected world-space silhouette, including a narrow
 // entry margin for the contour and a wider release band at rounded edges.
 // Never steer, move or resize a companion to avoid a particular window.
 bool sample(const Pet& m,float scale,double now){
  const R& box=m.body.outlineBox;
  if(width(box)<=0||height(box)<=0||m.opacity<=.002f){card=nullptr;seen=-1;pollAt=0;return false;}
  V body=m.placed+middle(box);
  if(now<pollAt&&(prior-body).len2()<sq(4))return card!=nullptr;
  prior=body;
  bool nearEdge=depth(body,m.screen)<460+m.drawSize();
  pollAt=now+(card||nearEdge?.003:.018);
  float hw=width(box)*.5f,hh=height(box)*.5f;
  float rim=card?11.f:4.f;
  HWND found=nullptr;
  auto test=[&](V v){
   if(found||!contains(m.screen,v))return;
   if(auto w=hit(v,scale)){found=w;witness=v;}
  };
  // Acquire on real body overlap only. Once acquired, the pointer can
  // cross the upper rim or walk across a transparent divider while the
  // feet project above the previews. Do not switch the display on either.
  if(card){
   test(m.tip);
   if(!found){
    V along=inward.perp()*13.f;
    HWND a=hit(m.tip-along,scale);
    if(a&&hit(m.tip+along,scale)){found=a;witness=m.tip-along;}
   }
  }
  test(body);
  if(!found&&(nearEdge||card)){
   if(card&&contains(around(body,hw+rim,hh+rim),witness))test(witness);
   for(float d:{-1.f,1.f}){
    test(body+V{0,d*(hh+rim)});test(body+V{d*(hw+rim),0});
    test(body+V{d*(hw*.78f+rim),hh*.78f+rim});
    test(body+V{d*(hw*.78f+rim),-hh*.78f-rim});
   }
  }
  observe(found,now);
  return card!=nullptr;
 }
};

// Put the *current* rendered pose and pointer into one real cursor while
// over a shell preview. The shell composites the cursor after the preview,
// so the model follows the hotspot without being scaled with its contents.
// Retain physical pixels, including the real non-central hotspot. Never
// draw into a shared cursor and never use a device-independent 32 px copy.
struct PreviewReach {
 int left=0,right=0,top=0,bottom=0;
 explicit operator bool()const{return left>0;}
};
class PreviewBitmap {
 // A cursor resource contains two 16-bit hotspot coordinates, a
 // bottom-up 32-bit XOR image and a DWORD-aligned AND mask. Keep this
 // private backing store for both roles instead of staging GDI bitmaps.
 vector<C> storage;
 C* bits=nullptr;
 int side=0,rows=0,hx=-1,hy=-1,smallFrames=0;
 RECT ink{};
 bool allocate(int n,int h){
  if(bits&&side==n&&rows==h)return true;
  if(n<1||h<1||n>maxEdge||h>maxEdge||n*h>maxArea)return false;
  static_assert(sizeof(C)==4&&sizeof(BITMAPINFOHEADER)==40);
  const size_t header=1+sizeof(BITMAPINFOHEADER)/sizeof(C);
  storage.assign(header+size_t(h)*(n+(n+31)/32),0);
  BITMAPINFOHEADER b{};
  b.biSize=sizeof b;b.biWidth=n;b.biHeight=2*h;b.biPlanes=1;b.biBitCount=32;
  memcpy(storage.data()+1,&b,sizeof b);
  bits=storage.data()+header;
  side=n;rows=h;hx=hy=-1;smallFrames=0;ink={};return true;
 }
 C* scan(int y){return bits+size_t(rows-1-y)*side;}
#if defined(_M_X64)
 // The desktop tile reserves several full strides. Skip empty edges in
 // 16-pixel blocks on all x64 CPUs, including models without AVX.
 static bool empty16(const C* p){
  auto read=[](const C* src){return _mm_loadu_si128(reinterpret_cast<const __m128i*>(src));};
  auto v=_mm_or_si128(_mm_or_si128(read(p),read(p+4)),_mm_or_si128(read(p+8),read(p+12)));
  auto empty=_mm_cmpeq_epi32(_mm_srli_epi32(v,24),_mm_setzero_si128());
  return _mm_movemask_epi8(empty)==0xffff;
 }
#endif
 static C straight(C c){
  // Direct2D stores premultiplied colour. Windows expects
  // straight RGB and applies alpha itself. Passing premultiplied pixels
  // straight through would darken the white outer contour twice.
  unsigned a=c>>24;
  if(!a||a==255)return c;
  auto channel=[&](unsigned v){return min(255u,((v&255u)*255u+a-1)/a);};
  return (a<<24)|(channel(c>>16)<<16)|(channel(c>>8)<<8)|channel(c);
 }
public:
 PreviewBitmap()=default;
 PreviewBitmap(const PreviewBitmap&)=delete;
 // Keep the buffer bounded even when a stray effect is several screens
 // away. Large DPI settings need room for the tail on either side, but
 // do not need another whole animal below the contact.
 static constexpr int maxEdge=1536,maxArea=1536*1088;
 int size()const{return side;}
 int height()const{return rows;}
 POINT hot()const{return {hx,hy};}
 // Crop transparent margins, not the silhouette. The model and its
 // shadow, FX and pointer are already premultiplied in the same DIB.
 bool capture(const Surface& frame,int tipX,int tipY,bool& changed,int centered=0,PreviewReach reach={},bool retained=false){
  changed=false;
  if(!frame.bits||tipX<0||tipY<0||tipX>=frame.w||tipY>=frame.h)return false;
  const auto data=reinterpret_cast<const C*>(frame.bits);
  int l=tipX,t=tipY,r=l,b=t;
  for(int j=0;j<frame.h;j++){
   const C* p=data+size_t(j)*frame.w;
   int a=0,z=frame.w-1;
#if defined(_M_X64)
   while(a+15<=z&&empty16(p+a))a+=16;
   if(a>z)continue;
   while(z-15>=a&&empty16(p+z-15))z-=16;
#endif
   while(a<=z&&!(p[a]>>24))++a;
   if(a>z)continue;
   while(z>a&&!(p[z]>>24))--z;
   l=min(l,a);r=max(r,z);t=min(t,j);b=max(b,j);
  }
  if(r-l<5||b-t<5)return false;
  int n=(max(r-l+1,b-t+1)+2+31)&~31;
  if(n>maxEdge)return false;
  int x=0,y=0,h=n;
  if(centered){
   // Standalone contacts always keep the system's exact dimensions.
   n=h=centered;
   if(n<1||n>128||tipX-l>n/2||tipY-t>n/2||r-tipX>=n-n/2||b-tipY>=n-n/2)return false;
   x=y=n/2;
  }else if(reach){
   // Choose the two axes once. A wide sweep needs room for a tail to
   // change sides, not a square of transparent pixels below the mouse.
   auto axis=[&](int before,int after,int a,int b,int old,int last,int& span,int& pos){
    int required=before+after+3;
    if(required>maxEdge)return false;
    if(retained&&old>=required){
     span=old;
     int lo=before+1,hi=old-after-2;
     if(last>=lo&&last<=hi){pos=last;return true;}
     // A distant click or a monitor edge can exceed the usual envelope.
     // Move only transparent padding and rebase the ink by the same
     // number of pixels. Neither the point nor the projection is scaled.
     int pad=min((hi-lo)/2,max(6,old/12));
     pos=clamp(last,lo+pad,hi-pad);return true;
    }
    a=max(a,before+7);b=max(b,after+8);
    span=min(maxEdge,(a+b+31)&~31);
    pos=clamp((span+a-b)/2,before+1,span-after-2);
    return true;
   };
   if(!axis(tipX-l,r-tipX,reach.left,reach.right,side,hx,n,x)||
      !axis(tipY-t,b-tipY,reach.top,reach.bottom,rows,hy,h,y))return false;
   // At high DPI a long tail and maximum spacing can leave more
   // transparent padding than the cursor budget allows. Keep every
   // occupied pixel and the hotspot; trim only the unused margins.
   if(n*h>maxArea){
    auto trim=[](int& span,int& pos,int other,int before,int after){
     int available=(maxArea/other)&~31;
     if(available<before+after+3)return false;
     span=available;
     pos=clamp(pos,before+1,span-after-2);
     return true;
    };
    if(!trim(h,y,n,tipY-t,b-tipY)&&!trim(n,x,h,tipX-l,r-tipX))return false;
   }
  }else{
   if(side<=n+64)smallFrames=0;
   if(side>=n&&(side<=n+64||++smallFrames<90))n=side;
   h=n;
   x=clamp(hx<0?n/2:hx,tipX-l+1,n-2-(r-tipX));
   y=clamp(hy<0?n/2:hy,tipY-t+1,n-2-(b-tipY));
  }
  if(!allocate(n,h))return false;
  if(hx!=x||hy!=y)changed=true;
  hx=x;hy=y;storage[0]=MAKELONG(hx,hy);
  int ox=tipX-hx,oy=tipY-hy;
  // Most of a centred cursor is empty. Touch the previous and current
  // ink rectangles only, leaving the rest of the transparent DIB alone.
  RECT next{l-ox,t-oy,r-ox+1,b-oy+1};
  if(!EqualRect(&next,&ink)){
   changed=true;
   for(int j=ink.top;j<ink.bottom;++j)
    memset(scan(j)+ink.left,0,(ink.right-ink.left)*sizeof(C));
   ink=next;
  }
  for(int j=t;j<=b;++j){
   C* row=scan(j-oy)+ink.left;
   const C* src=data+size_t(j)*frame.w+l;
   for(int i=0;i<=r-l;++i){
    C value=straight(src[i]);changed|=row[i]!=value;row[i]=value;
   }
  }
  return true;
 }
 HCURSOR make(){
  if(!bits||hx<0||hy<0)return nullptr;
  return CreateIconFromResourceEx(reinterpret_cast<PBYTE>(storage.data()),DWORD(storage.size()*sizeof(C)),
                                  FALSE,0x00030000,side,rows,0);
 }
 bool intact(HCURSOR cursor)const{
  ICONINFO info{};
  if(!cursor||!GetIconInfo(cursor,&info))return false;
  BITMAP bm{};
  bool ok=!info.fIcon&&info.xHotspot==DWORD(hx)&&info.yHotspot==DWORD(hy)&&
          GetObjectW(info.hbmColor,sizeof bm,&bm)&&bm.bmWidth==side&&bm.bmHeight==rows;
  if(info.hbmColor)DeleteObject(info.hbmColor);
  if(info.hbmMask)DeleteObject(info.hbmMask);
  return ok;
 }
};
struct PreviewCursor {
 PreviewBitmap image;
 int active=-1;
 // A desktop owner can restore its visible HWND before clearing the
 // carrier. Standalone contact tiles have no such HWND to restore.
 enum Restore { Immediately, AfterPresent };
 Restore restore=Immediately;
 explicit PreviewCursor(Restore timing=Immediately):restore(timing){}
 bool failed=false,settled=false,paired=false;
 double last=-1,verifyAt=-1;
 void reset(){active=-1;last=verifyAt=-1;failed=settled=paired=false;}
 static PreviewReach reach(const Pet& m,float scale){
  const float s=m.drawSize(),space=float(m.cfg.distance);
  auto pixels=[&](float v){return int(ceil(v*scale));};
  // The tail of a turning Mew sweeps both sides. The ordinary standing
  // pose needs its full diagonal spacing on only one side of the point.
  float turn=m.id==Mew?1.56f:m.id==Pika?1.12f:1.02f;
  float stand=m.id==Pika?1.29f:m.id==Karp?1.24f:1.06f;
  int across=pixels(turn*s+.14f*space+6);
  int home=max(across,pixels(stand*s+.76f*space+6));
  int high=pixels(1.20f*s+.78f*space+6),low=pixels(.73f*s+.21f*space+6);
  int radius=max(home,high);
  if(radius<=128)return {radius,radius,radius,radius};
  return {m.aim.x>0?across:home,m.aim.x>0?home:across,
          m.aim.y<0?high:low,m.aim.y<0?low:high};
 }
 bool reject(PointerLease& lease){
  active=-1;paired=false;failed=true;
  if(restore==Immediately&&!lease.finishPreview())lease.release();
  return false;
 }
 bool compose(PointerLease& lease,const Surface& frame,int x,int y,int role,double now,int centered=0,bool pair=false,PreviewReach reach={}){
  if(!lease.inUse()||failed||role<0||role>=cursorRoles)return false;
  // Desktop already paces the render to the active monitor. A second
  // 60 Hz clock makes the pet judder on a 120/144/165/240 Hz display.
  // Coalesce only duplicate reports within the same display frame.
  pair=pair&&!centered;
  bool continuous=lease.onPreview()&&active>=0&&paired==pair&&(active==role||pair);
  bool retained=continuous&&(active==role||(active<2&&role<2));
  auto intact=[&](int slot){
   if(!image.intact(systemShape(slot)))return false;
   if(!pair)return true;
   if(slot<2)return image.intact(systemShape(slot^1));
   return image.intact(systemShape(0))&&image.intact(systemShape(1));
  };
  // Check the frame still in use BEFORE overwriting it. A driver or a
  // scheme reload can change the bitmap between presents. Inspecting the
  // fresh submission alone misses every such resize. Do this only while
  // carrying a pet, never on normal mouse motion or a settled text caret.
  if(continuous&&reach&&!intact(active))return reject(lease);
  if(retained&&active==role&&now-last<.002)return true;
  last=now;
  int prior=image.size(),oldHeight=image.height();
  POINT hot=image.hot();
  bool changed=false;
  if(image.capture(frame,x,y,changed,centered,reach,continuous)){
   bool moved=hot.x!=image.hot().x||hot.y!=image.hot().y;
   bool check=!retained||prior!=image.size()||oldHeight!=image.height()||moved||now>=verifyAt;
   bool same=!changed&&retained;
   bool ready=same||lease.publishPreview(image.make(),role,pair,pair?image.make():nullptr,
                                           pair&&role>=2?image.make():nullptr);
   if(ready&&(!check||intact(role))){
    if(check)verifyAt=now+.32;
    paired=pair;active=role;return true;
   }
  }
  // Do not hide the regular layer if the driver rejected or resized
  // the cursor. Restore the full-size contact and stop retrying until exit.
  return reject(lease);
 }
};
}
