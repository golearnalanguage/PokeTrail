#pragma once
#include "core.hpp"
#ifdef TRAIL_PORTABLE
#include "../portable/canvas.hpp"
#else
namespace trail {
struct Paint {
 ComPtr<ID2D1Factory> factory;
 ComPtr<IDWriteFactory> write;
 ComPtr<ID2D1RenderTarget> rt;
 ComPtr<ID2D1SolidColorBrush> brush;
 ComPtr<ID2D1StrokeStyle> softLine,boltLine;
 array<ComPtr<ID2D1Bitmap>,16+Extra> layers;
 std::map<unsigned,ComPtr<IDWriteTextFormat>> type;
 std::map<std::pair<unsigned,wstring>,ComPtr<IDWriteTextLayout>> textCache;
 float scale=1,opacity=1;
 Paint(){
  check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED,factory.GetAddressOf()));
  D2D1_STROKE_STYLE_PROPERTIES props=D2D1::StrokeStyleProperties(D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_CAP_STYLE_ROUND,D2D1_LINE_JOIN_ROUND);
  check(factory->CreateStrokeStyle(props,nullptr,0,&softLine));
  // Only the yellow filament uses pointed joins. Limit their reach
  // when a turn projects a fold almost edge-on.
  props.lineJoin=D2D1_LINE_JOIN_MITER;
  props.miterLimit=3.65f;
  check(factory->CreateStrokeStyle(props,nullptr,0,&boltLine));
 }
 void set(ID2D1RenderTarget* target){
  brush.Reset();for(auto& b:layers)b.Reset();
  rt=target;
  if(!target)return;
  check(rt->CreateSolidColorBrush(ColorF(1,1,1,1),&brush));
  rt->SetDpi(96,96);
  rt->SetAntialiasMode(D2D1_ANTIALIAS_MODE_PER_PRIMITIVE);
  rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
 }
 auto transform(){D2D1_MATRIX_3X2_F m;rt->GetTransform(&m);return *Matrix3x2F::ReinterpretBaseType(&m);}
 void begin(float s=1,float ox=0,float oy=0){
  scale=s;opacity=1;rt->BeginDraw();
  rt->SetTransform(Matrix3x2F::Scale(s,s)*Matrix3x2F::Translation(ox,oy));
 }
 HRESULT end(){return rt->EndDraw();}
 void clip(R r){rt->PushAxisAlignedClip(r,D2D1_ANTIALIAS_MODE_ALIASED);}
 void unclip(){rt->PopAxisAlignedClip();}
 ID2D1SolidColorBrush* ink(C c,float a=1){brush->SetColor(ColorF(c,sat(a*opacity)));return brush.Get();}
 void clear(C c=0,float a=0){rt->Clear(ColorF(c,a));}
 void fill(R box,C c,float a=1,float corner=0){
  if(corner>0)rt->FillRoundedRectangle({box,corner,corner},ink(c,a));else rt->FillRectangle(box,ink(c,a));
 }
 void frame(R box,C c,float a=1,float w=1,float corner=0){
  if(corner>0)rt->DrawRoundedRectangle({box,corner,corner},ink(c,a),w);else rt->DrawRectangle(box,ink(c,a),w);
 }
 void line(V p,V q,C c,float a=1,float w=1,bool roundCap=false){
  if(a<.002f||w<=.001f)return;
  rt->DrawLine(p,q,ink(c,a),w,roundCap?softLine.Get():nullptr);
 }
 void dot(V p,float r,C c,float a=1){
  if(a<.002f||r<=.001f)return;
  rt->FillEllipse({p,r,r},ink(c,a));
 }
 void ellipse(V p,float x,float y,C c,float a){
  rt->FillEllipse({p,x,y},ink(c,a));
 }
 void bolt(const V* points,size_t n,C c,float a,float w){
  shape(points,n,c,a,w,false,false,boltLine.Get());
 }
 void circle(V p,float r,C c,float a=1,float w=1){
  if(a<.002f||r<=.001f||w<=.001f)return;
  rt->DrawEllipse({p,r,r},ink(c,a),w);
 }
 void shape(const V* points,size_t n,C c,float a=1,float w=1,bool full=false,bool closed=false,ID2D1StrokeStyle* stroke=nullptr){
  if(n<2||a<.002f)return;
  ComPtr<ID2D1PathGeometry> path;
  ComPtr<ID2D1GeometrySink> s;
  if(FAILED(factory->CreatePathGeometry(&path))||FAILED(path->Open(&s)))return;
  s->SetFillMode(D2D1_FILL_MODE_WINDING);
  s->BeginFigure(points[0],full?D2D1_FIGURE_BEGIN_FILLED:D2D1_FIGURE_BEGIN_HOLLOW);
  for(size_t i=1;i<n;i++)s->AddLine(points[i]);
  s->EndFigure(closed||full?D2D1_FIGURE_END_CLOSED:D2D1_FIGURE_END_OPEN);
  s->Close();
  if(full)rt->FillGeometry(path.Get(),ink(c,a));else rt->DrawGeometry(path.Get(),ink(c,a),w,stroke?stroke:softLine.Get());
 }
 void path(std::initializer_list<V> p,C c,float a=1,float w=1,bool closed=false){shape(p.begin(),p.size(),c,a,w,false,closed);}
 void poly(std::initializer_list<V> p,C c,float a=1){shape(p.begin(),p.size(),c,a,1,true);}
 void stamp(int slot,const C* data,int w,int h,R dest,float alpha,bool reuse=false){
  auto& bmp=layers[slot];
  D2D1_SIZE_U allocated=bmp?bmp->GetPixelSize():D2D1_SIZE_U{};
  if(allocated.width<UINT(w)||allocated.height<UINT(h))bmp.Reset();
  if(!bmp){
   reuse=false;
   // Keep some room for a changing silhouette. The copy and the sample
   // rectangle stay tightly bounded to this frame, including its clear edge.
   auto fmt=D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
   check(rt->CreateBitmap(SizeU(max(allocated.width,UINT((w+79)&~63)),max(allocated.height,UINT((h+79)&~63))),nullptr,0,fmt,&bmp));
  }
  D2D1_RECT_U used{0,0,UINT(w),UINT(h)};
  if(!reuse)check(bmp->CopyFromMemory(&used,data,w*4));
  // Bilinear taps at fractional origins can otherwise read a stale texel
  // beyond the rectangle. The renderer reserves >=1 clear pixel all around.
  float dx=width(dest)/w,dy=height(dest)/h;
  R safe{dest.left+dx,dest.top+dy,dest.right-dx,dest.bottom-dy};
  rt->DrawBitmap(bmp.Get(),safe,sat(alpha*opacity),D2D1_BITMAP_INTERPOLATION_MODE_LINEAR,rect(1,1,w-2.f,h-2.f));
 }
 void bez(V a,V b,V c,V d,C color,float alpha=1,float w=1){
  if(alpha<=.002f)return;
  ComPtr<ID2D1PathGeometry> g;ComPtr<ID2D1GeometrySink> s;
  if(FAILED(factory->CreatePathGeometry(&g))||FAILED(g->Open(&s)))return;
  s->BeginFigure(a,D2D1_FIGURE_BEGIN_HOLLOW);s->AddBezier({b,c,d});s->EndFigure(D2D1_FIGURE_END_OPEN);s->Close();
  rt->DrawGeometry(g.Get(),ink(color,alpha),w,softLine.Get());
 }
 void arc(V p,float r,float start,float len,C c,float a=1,float w=1,float ratio=1,float turn=0){
  if(r<=0||a<=.002f||abs(len)<.001f)return;
  V pts[97];int n=clamp(int(abs(len)*sqrt(r)*2+2),3,96);
  auto u=dir(turn),v=u.perp()*ratio;
  for(int i=0;i<=n;i++){
   float t=start+len*(float(i)/n);pts[i]=p+u*(cos(t)*r)+v*(sin(t)*r);
  }
  shape(pts,n+1,c,a,w);
 }
 void star(V p,float r,C c,float a=1,float t=0,float ratio=.8f,float inner=.18f){
  if(r<=.2f||a<.002f)return;
  V x=dir(t)*(r*ratio),y=dir(t).perp()*r;
  poly({p-x,p-(x+y)*inner,p-y,p+(x-y)*inner,p+x,p+(x+y)*inner,p+y,p-(x-y)*inner},c,a);
 }
 void diamond(V p,float r,C c,float a=1,float w=1,float rx=.65f){
  V x={r*rx,0},y={0,r};path({p-x,p-y,p+x,p+y},c,a,w,true);
 }
 enum Face { Sans, Serif, Roman, Italic, Latin, Medium, Bold, Number, Title };
 IDWriteTextFormat* font(unsigned id,Face face,float size){
  auto &fmt=type[id];
  if(!fmt){
   if(!write)check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED,__uuidof(IDWriteFactory),reinterpret_cast<IUnknown**>(write.GetAddressOf())));
   const wchar_t* family=L"Microsoft YaHei UI";
   if(face==Roman||face==Latin||face==Number)family=L"Segoe UI";
   auto weight=(face==Roman)?DWRITE_FONT_WEIGHT_BOLD:face==Title?DWRITE_FONT_WEIGHT_BOLD:
       face==Bold||face==Number||face==Medium?DWRITE_FONT_WEIGHT_SEMI_BOLD:DWRITE_FONT_WEIGHT_NORMAL;
   check(write->CreateTextFormat(family,nullptr,weight,face==Italic?DWRITE_FONT_STYLE_ITALIC:DWRITE_FONT_STYLE_NORMAL,
         DWRITE_FONT_STRETCH_NORMAL,size,L"zh-cn",&fmt));
   fmt->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
  }
  return fmt.Get();
 }
 // All type anchors refer to the vertical centre of the line box.
 float text(const wstring& s,V p,float size,C c,float alpha=1,Face f=Sans,float align=0,float tracking=0,bool draw=true){
  if(s.empty()||alpha<.001f)return 0;
  unsigned id=(unsigned(round(size*10))<<8)+int(f);
  if(textCache.size()>256)textCache.clear();
  auto& lay=textCache[{id|(unsigned(round(tracking*10))<<20),s}];
  if(!lay){
   auto fmt=font(id,f,size);
   check(write->CreateTextLayout(s.c_str(),(UINT)s.size(),fmt,2000,200,&lay));
   if(tracking!=0){
    ComPtr<IDWriteTextLayout1> layout;
    if(SUCCEEDED(lay.As(&layout)))layout->SetCharacterSpacing(0,tracking,0,{0,(UINT32)s.size()});
   }
  }
  DWRITE_TEXT_METRICS tm;lay->GetMetrics(&tm);
  float w=tm.width-tracking;
  if(draw)rt->DrawTextLayout({p.x-w*align,p.y-tm.height*.5f},lay.Get(),ink(c,alpha),D2D1_DRAW_TEXT_OPTIONS_NO_SNAP);
  return w;
 }
};
struct Surface{
 HDC dc=nullptr;HBITMAP dib=nullptr;HGDIOBJ old=nullptr;
 BYTE* bits=nullptr;int w=0,h=0;
 ComPtr<ID2D1DCRenderTarget> target;
 Surface()=default;
 Surface(const Surface&)=delete;
 ~Surface(){reset();}
 void reset(){
  target.Reset();
  if(dc&&old)SelectObject(dc,old);if(dib)DeleteObject(dib);if(dc)DeleteDC(dc);
  dib=nullptr;dc=nullptr;old=nullptr;bits=nullptr;w=h=0;
 }
 void create(Paint& g,int W,int H){
  g.set(nullptr);reset();w=W;h=H;
  BITMAPINFO bi={};bi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);bi.bmiHeader.biWidth=w;bi.bmiHeader.biHeight=-h;
  bi.bmiHeader.biPlanes=1;bi.bmiHeader.biBitCount=32;bi.bmiHeader.biCompression=BI_RGB;
  dc=CreateCompatibleDC(nullptr);dib=CreateDIBSection(dc,&bi,DIB_RGB_COLORS,(void**)&bits,nullptr,0);
  if(!dc||!dib||!bits)throw std::runtime_error("Cannot create surface");
  old=SelectObject(dc,dib);
  auto prop=D2D1::RenderTargetProperties(D2D1_RENDER_TARGET_TYPE_SOFTWARE,D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,D2D1_ALPHA_MODE_PREMULTIPLIED),96,96);
  check(g.factory->CreateDCRenderTarget(&prop,&target));RECT box{0,0,w,h};
  check(target->BindDC(dc,&box));g.set(target.Get());
 }
};
}

#endif
