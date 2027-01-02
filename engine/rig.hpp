#pragma once
#include "core.hpp"
namespace trail {
struct Vec{
 float x=0,y=0,z=0;
 Vec operator+(Vec b)const{return {x+b.x,y+b.y,z+b.z};}
 Vec operator-(Vec b)const{return {x-b.x,y-b.y,z-b.z};}
 Vec operator*(float t)const{return {x*t,y*t,z*t};}
 Vec operator*(Vec t)const{return {x*t.x,y*t.y,z*t.z};}
 Vec& operator+=(Vec b){x+=b.x;y+=b.y;z+=b.z;return *this;}
 float dot(Vec b)const{return x*b.x+y*b.y+z*b.z;}
 float len()const{return sqrt(dot(*this));}
 Vec unit()const{return *this*(1.f/max(.000001f,len()));}
 C color()const{return rgb(x,y,z);}
};
inline Vec mix(Vec a,Vec b,float t){return a+(b-a)*t;}
inline Vec vec(C c){return {float((c>>16)&255),float((c>>8)&255),float(c&255)};}
struct Quat{
 float x,y,z,w;
 Quat operator*(Quat o)const{
  return {w*o.x+x*o.w+y*o.z-z*o.y,w*o.y+y*o.w+z*o.x-x*o.z,w*o.z+z*o.w+x*o.y-y*o.x,w*o.w-x*o.x-y*o.y-z*o.z};
 }
};
inline Quat mix(Quat a,Quat b,float t){
 float u=1.f-t;
 if(a.x*b.x+a.y*b.y+a.z*b.z+a.w*b.w<0)t=-t;
 float x=a.x*u+b.x*t,y=a.y*u+b.y*t,z=a.z*u+b.z*t,w=a.w*u+b.w*t;
 float k=1.f/sqrt(max(1.e-10f,x*x+y*y+z*z+w*w));
 return {x*k,y*k,z*k,w*k};
}
struct Joint{Vec pos;Quat rot;Vec scale;};
inline Joint mix(const Joint& a,const Joint& b,float t){return {mix(a.pos,b.pos,t),mix(a.rot,b.rot,t),mix(a.scale,b.scale,t)};}
// Periodic cubic B-spline with hemisphere alignment. The value and
// velocity agree across the last-to-first frame as well as inside a clip.
inline Joint periodic(const Joint& a,const Joint& b,const Joint& c,const Joint& d,const float* w){
 Joint j{};
 const Joint* q[]={&a,&b,&c,&d};
 for(int i=0;i<4;i++){
  auto& s=*q[i];float f=w[i];
  j.pos+=s.pos*f;j.scale+=s.scale*f;
  auto u=b.rot,v=s.rot;
  if(u.x*v.x+u.y*v.y+u.z*v.z+u.w*v.w<0)f=-f;
  j.rot.x+=v.x*f;j.rot.y+=v.y*f;j.rot.z+=v.z*f;j.rot.w+=v.w*f;
 }
 auto& r=j.rot;
 float k=1/sqrt(max(1.e-12f,r.x*r.x+r.y*r.y+r.z*r.z+r.w*r.w));
 r.x*=k;r.y*=k;r.z*=k;r.w*=k;
 return j;
}
// Small additive offsets on animated joints, all expressed in model space.
// yaw about Z, pitch about X (positive looks down), roll about Y.
struct Articulation {
 float headPitch=0,headRoll=0,neckYaw=0,hips=0,withdraw=0,breathe=0,chest=0,neck=0,jaw=0;
 float step=0,beat=0,slap=0,paddle=0;
 Vec toe[4]{};float flex[4]{};
 float earPitch=0,earBend=0,earTilt=0,earEnd=0;
 float curl[7]{},lift[7]{};
 float flick[2]{},after[2]{},paw=0,fin=0;
 float earSupport[2]{},flipperRoom=0,tagSpread=0,glidePitch=0;
 // Local rotations, in radians about the model axes, around the live
 // shoulder and elbow. A paw can finish a wave after the arm settles.
 Vec arm[2]{},elbow[2]{},bud{};
};
struct Mat{
 float a[3][4];
 Vec normal(Vec v)const{
  return {a[0][0]*v.x+a[0][1]*v.y+a[0][2]*v.z,
          a[1][0]*v.x+a[1][1]*v.y+a[1][2]*v.z,
          a[2][0]*v.x+a[2][1]*v.y+a[2][2]*v.z};
 }
 Vec point(Vec v)const{return normal(v)+Vec{a[0][3],a[1][3],a[2][3]};}
 Mat operator*(const Mat& b)const{
  Mat out;
  for(int i=0;i<3;++i){
   for(int j=0;j<4;++j)out.a[i][j]=a[i][0]*b.a[0][j]+a[i][1]*b.a[1][j]+a[i][2]*b.a[2][j];
   out.a[i][3]+=a[i][3];
  }
  return out;
 }
 void orient(float yaw,float pitch=0,float roll=0){
  if(abs(yaw)+abs(pitch)+abs(roll)<.00001f)return;
  float c=cos(yaw),s=sin(yaw),cp=cos(pitch),sp=sin(pitch),cr=cos(roll),sr=sin(roll);
  // Leave the pivot column untouched. Children inherit both the orientation
  // and the true length of the segment, independent of view and zoom.
  for(int k=0;k<3;k++){
   float x=a[0][k],y=a[1][k],z=a[2][k];
   float u=c*x-s*y,v=s*x+c*y,w=sp*v+cp*z;
   a[0][k]=cr*u+sr*w;
   a[1][k]=cp*v-sp*z;
   a[2][k]=cr*w-sr*u;
  }
 }
 static Mat local(const Joint& j){
  float x=j.rot.x,y=j.rot.y,z=j.rot.z,w=j.rot.w;
  auto s=j.scale;auto p=j.pos;
  return {{{(1-2*(y*y+z*z))*s.x,2*(x*y-z*w)*s.y,2*(x*z+y*w)*s.z,p.x},
           {2*(x*y+z*w)*s.x,(1-2*(x*x+z*z))*s.y,2*(y*z-x*w)*s.z,p.y},
           {2*(x*z-y*w)*s.x,2*(y*z+x*w)*s.y,(1-2*(x*x+y*y))*s.z,p.z}}};
 }
};
struct Bone{int parent,tag;Mat inv;};
struct Vertex{Vec pos,norm;float u,v;BYTE bone[4];float w[4];};
struct Triangle{uint16_t v[3];BYTE mat,flags;};
struct Shader{int type,ref[4];Vec palette[4];};
static_assert(sizeof(Joint)==40&&sizeof(Shader)==68&&sizeof(Bone)==56&&sizeof(Vertex)==52&&sizeof(Triangle)==8);
struct Reader{
 const BYTE* pos=nullptr;size_t left=0;
 Reader(const BYTE* bytes,size_t count):pos(bytes),left(count){}
#ifndef TRAIL_PORTABLE
 explicit Reader(int id){
  HMODULE me=GetModuleHandleW(nullptr);auto r=FindResourceW(me,MAKEINTRESOURCEW(201+id),RT_RCDATA);
  if(r){left=SizeofResource(me,r);pos=(const BYTE*)LockResource(LoadResource(me,r));}
  if(!pos)invalidData("Missing 3D pack");
 }
#endif
 const BYTE* take(size_t n){
  if(n>left)invalidData("Truncated 3D pack");
  auto p=pos;pos+=n;left-=n;return p;
 }
 template<class T>T next(){T a;std::memcpy(&a,take(sizeof(T)),sizeof(T));return a;}
 template<class T>void read(vector<T>& out,int n){
  size_t size=sizeof(T)*size_t(n);auto data=take(size);out.resize(n);std::memcpy(out.data(),data,size);
 }
};
#ifndef TRAIL_PORTABLE
struct RawImage{
 int w=0,h=0;vector<C> values;
 void decode(IWICImagingFactory* f,const BYTE* data,UINT count){
  ComPtr<IWICStream> stream;check(f->CreateStream(&stream));
  check(stream->InitializeFromMemory(const_cast<BYTE*>(data),count));
  ComPtr<IWICBitmapDecoder> dec;check(f->CreateDecoderFromStream(stream.Get(),nullptr,WICDecodeMetadataCacheOnDemand,&dec));
  ComPtr<IWICBitmapFrameDecode> frame;check(dec->GetFrame(0,&frame));
  UINT x,y;check(frame->GetSize(&x,&y));if(!x||!y||x>4096||y>4096)invalidData("Invalid texture");
  w=x;h=y;values.resize(x*y);
  ComPtr<IWICFormatConverter> fmt;check(f->CreateFormatConverter(&fmt));
  check(fmt->Initialize(frame.Get(),GUID_WICPixelFormat32bppBGRA,WICBitmapDitherTypeNone,nullptr,0,WICBitmapPaletteTypeCustom));
  check(fmt->CopyPixels(nullptr,x*4,x*y*4,(BYTE*)values.data()));
 }
 C at(int x,int y,int W,int H)const{return values[(y*h/H)*w+x*w/W];}
};
#endif
struct Mip{
 int w=0,h=0;vector<C> pixels;
 template<class Filter> auto filter(float u,float v,Filter combine)const{
  float s=u*w-.5f,t=v*h-.5f;
  int i=int(s),j=int(t);i-=s<i;j-=t<j;s-=i;t-=j;
  int a=i&(w-1),b=(i+1)&(w-1),c=(j&(h-1))*w,d=((j+1)&(h-1))*w;
  return combine(pixels[a+c],pixels[b+c],pixels[a+d],pixels[b+d],s,t);
 }
 Vec sample(float u,float v)const{
  return filter(u,v,[](C a,C b,C c,C d,float s,float t){
   return mix(mix(vec(a),vec(b),s),mix(vec(c),vec(d),s),t);
  });
 }
};
struct Material{
 int kind=0;vector<Mip> levels;
 void create(Reader& r,bool chestnut){
  kind=r.next<int>();int w=r.next<int>(),h=r.next<int>();
  if(w<1||h<1||w>512||h>512||(w&(w-1))||(h&(h-1)))invalidData("bad baked material");
  levels.reserve(12);levels.emplace_back();
  auto& first=levels.back();first.w=w;first.h=h;r.read(first.pixels,w*h);
  // Lift only the middle browns of the coat, before deriving the mips.
  // Preserve the dark ears, ink, cream ruff and the separate eye atlas.
  if(chestnut&&kind==0)for(auto& texel:first.pixels){
   Vec c=vec(texel);
   float mid=smooth(65,124,c.x)*(1-smooth(187,230,c.x));
   float warm=smooth(13,34,c.x-c.y)*smooth(10,32,c.y-c.z);
   texel=(texel&0xff000000u)|(c+Vec{10,9,7}*(mid*warm)).color();
  }
  finish(w,h);
 }
#ifndef TRAIL_PORTABLE
 void create(const Shader& sh,const vector<RawImage>& raw){
  kind=sh.type;
  const RawImage &base=raw[sh.ref[0]];
  auto get=[&](int k)->const RawImage*{return sh.ref[k]<0?nullptr:&raw[sh.ref[k]];};
  auto ao=get(1),mask=get(2),spec=get(3);
  int w=base.w,h=base.h;
  for(auto p:{mask,spec})if(p){w=max(w,p->w);h=max(h,p->h);}
  if((w&(w-1))||(h&(h-1)))invalidData("Invalid texture shape");
  levels.reserve(12);levels.emplace_back();
  auto& first=levels.back();first.w=w;first.h=h;first.pixels.resize(w*h);
  Vec pal[4];
  for(int i=0;i<4;++i){
   auto srgb=[](float x){return x<0?-1.f:255.f*(x<=.0031308f?12.92f*x:1.055f*pow(x,1/2.4f)-.055f);};
   auto c=sh.palette[i];pal[i]={srgb(c.x),srgb(c.y),srgb(c.z)};
  }
  for(int y=0;y<h;++y)for(int x=0;x<w;++x){
   Vec color=vec(base.at(x,y,w,h));
   if(mask){
    C l=mask->at(x,y,w,h);
    float weight[4]={((l>>16)&255)/255.f,((l>>8)&255)/255.f,(l&255)/255.f,(l>>24)/255.f};
    if(kind==2){color=mix(Vec{255,69,22},Vec{255,239,88},sat(weight[1]*1.2f));}
    else for(int k=0;k<4;++k)if(pal[k].x>=0)color=mix(color,pal[k],sat(1.45f*weight[k]));
    if(spec)color=mix(color,Vec{255,255,255},sat((spec->at(x,y,w,h)&255)/231.f));
   }
   if(ao)color=color*(.43f+.57f*((ao->at(x,y,w,h)&255)/255.f));
   first.pixels[y*w+x]=color.color();
  }
  finish(w,h);
 }
#endif
 void finish(int w,int h){
  while(w>4&&h>4){
   auto& src=levels.back().pixels;Mip dst;
   w/=2;h/=2;dst.w=w;dst.h=h;dst.pixels.resize(w*h);
   for(int y=0;y<h;y++)for(int x=0;x<w;x++){
    int a=4*y*w+2*x,b=a+w*2;
    dst.pixels[y*w+x]=((vec(src[a])+vec(src[a+1])+vec(src[b])+vec(src[b+1]))*.25f).color();
   }
   levels.push_back(move(dst));
  }
 }
};
constexpr int maxBones=96;
using Pose=array<Joint,maxBones>;
struct Clip{
 int frames=0;float duration=0;
 vector<Joint> data;
};
// Move a paw in the ground plane. The bend plane follows the original
// keyframe so that knee and elbow never swap sides near full extension.
struct LegChain{
 int first=-4;
 Mat knee{},paw{};
 static Vec cross(Vec a,Vec b){
  return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};
 }
 static void point(Mat& m,Vec a,Vec b){
  a=a.unit();b=b.unit();
  Vec n=cross(a,b);
  float k=1.f/max(.025f,1+a.dot(b));
  for(int j=0;j<3;j++){
   Vec x{m.a[0][j],m.a[1][j],m.a[2][j]};
   Vec v=cross(n,x);
   x+=v+cross(n,v)*k;
   m.a[0][j]=x.x;m.a[1][j]=x.y;m.a[2][j]=x.z;
  }
 }
 static void moveTo(Mat& m,Vec p){m.a[0][3]=p.x;m.a[1][3]=p.y;m.a[2][3]=p.z;}
 void solve(Mat& upper,const Pose& pose,int i,Vec ds,float flex,float unit,bool front){
  first=i;knee=upper*Mat::local(pose[i+1]);paw=knee*Mat::local(pose[i+2]);
  Vec a=upper.point({}),b=knee.point({}),c=paw.point({});
  Vec old=c-a,step=ds*unit;
  float span=old.len();
  if(span<unit*.0001f)return;
  Vec base=old*(1.f/span);
  // Keep a bent leg from collapsing through the hip. Discarding a
  // whole solve at minimum reach popped the ankle back to its bind
  // position for one frame on short-legged rigs.
  float fold=-step.dot(base);
  if(fold>0){
   float range=span*.605f;
   float safe=fold/sqrt(sqrt(1+sq(sq(fold/range))));
   step+=base*(fold-safe);
  }
  Vec reach=old+step,dir=reach.unit();
  float l=(b-a).len(),r=(c-b).len(),d=reach.len();
  Vec side=b-a-base*base.dot(b-a);
  // A soft pole is only needed for the almost straight pairs on the
  // quadruped. No sign change when the elbow travels through centre.
  Vec pole{0,front?1.f:-1.f,0};
  float strength=sat(step.len()/(.049f*unit));
  Vec bend=side+pole*(unit*.012f*strength);
  // Transport the knee around the shortest arc. Orthogonal projection
  // onto the new plane would reverse its side at a near-right angle.
  bend=bend-base*base.dot(bend);
  bend=(bend-(base+dir)*(dir.dot(bend)/(1+base.dot(dir)))).unit();
  float along=(l*l-r*r+d*d)/(2*d);
  float h2=l*l-along*along;
  float high=sqrt(.5f*(h2+sqrt(h2*h2+sq(.00048f*unit*unit))));
  Vec target=a+dir*along+bend*high;
  // Feather the transition into an extended leg. Small changes to a
  // near-straight limb must not cause an abrupt knee bend.
  float blend=smooth(.0f,.053f,ds.len());
  Vec hinge=mix(b+step*.52f,target,blend*.89f);
  point(upper,b-a,hinge-a);
  point(knee,c-b,a+reach-hinge);
  moveTo(knee,hinge);moveTo(paw,a+reach);
  paw.orient(0,flex);
 }
};
struct Rig{
 int id=0,nb=0;uint32_t revision=0;vector<Bone> bones;vector<Vertex> vertices;vector<Triangle> faces;
 vector<Material> surfaces;vector<BYTE> parts;vector<int> grips,lids[2],support,crown;std::map<int,Clip> clips;
 // Only the small set of soft vertices that may touch the cheek/floor.
 vector<int> contacts[2];
 static Vec earPivot(int ear){return {ear?-.062f:.062f,.253f,.082f};}
 // Area-weighted sockets on the red cheek markings of the original
 // head texture. Locate them once in bind space, before any animation.
 Vec cheek[2]{},facing[2]{};
 // Split the long strips of the two packed vine meshes once at load
 // time, before bending. Keep the original radius, normals and UV seam.
 void refineVines(){
  std::map<uint32_t,uint16_t> halfway;
  auto mid=[&](uint16_t i,uint16_t j){
   uint32_t key=(uint32_t(min(i,j))<<16)|max(i,j);
   auto it=halfway.find(key);if(it!=halfway.end())return it->second;
   if(vertices.size()>=65535)invalidData("Vine mesh overflow");
   Vertex v=vertices[i],b=vertices[j];
   v.pos=mix(v.pos,b.pos,.5f);
   float s=signf(v.pos.x);
   Vec center=id==Snivy?Vec{s*.028f,v.pos.y,.00775f}:Vec{.1196f*s,v.pos.y,-.02205f};
   v.pos=center+(v.pos-center).unit()*(id==Snivy?.0061f:.0105f);
   v.norm=(v.norm+b.norm).unit();
   v.u=(v.u+b.u)*.5f;v.v=(v.v+b.v)*.5f;
   uint16_t n=uint16_t(vertices.size());
   vertices.push_back(v);parts.push_back(v.pos.x<0?3:4);
   halfway.emplace(key,n);
   return n;
  };
  size_t count=faces.size();
  for(size_t i=0;i<count;i++){
   Triangle f=faces[i];if(!f.flags)continue;
   for(int k=0;k<3;k++){
    uint16_t a=f.v[k],b=f.v[(k+1)%3],c=f.v[(k+2)%3];
    float u=vertices[a].pos.y,v=vertices[b].pos.y,w=vertices[c].pos.y;
    if(abs(v-w)>.001f||abs(u-v)<.044f||max(u,v)>(id==Snivy?1.215f:1.357f))continue;
    auto j=mid(a,b),l=mid(a,c);
    faces[i]={{a,j,l},f.mat,f.flags};
    faces.push_back({{j,b,c},f.mat,f.flags});
    faces.push_back({{j,c,l},f.mat,f.flags});
    break;
   }
  }
 }
 void findCheeks(){
  float total[2]{};
  for(const auto& f:faces){
   const auto& a=vertices[f.v[0]],&b=vertices[f.v[1]],&c=vertices[f.v[2]];
   if(a.bone[0]!=5||surfaces[f.mat].kind!=0)continue;
   float area=LegChain::cross(b.pos-a.pos,c.pos-a.pos).len();
   for(int u=0;u<7;u++)for(int v=0;v<7-u;v++){
    float x=(u+.333f)/7,y=(v+.333f)/7,z=1-x-y;
    Vec p=a.pos*x+b.pos*y+c.pos*z;
    if(abs(p.x)<.048f)continue;
    Vec col=surfaces[f.mat].levels[0].sample(a.u*x+b.u*y+c.u*z,a.v*x+b.v*y+c.v*z);
    if(col.x<159||col.y>133||col.x<1.8f*col.y||col.z>118)continue;
    int k=p.x>0;
    cheek[k]+=p*area;facing[k]+=(a.norm*x+b.norm*y+c.norm*z)*area;
    total[k]+=area;
   }
  }
  for(int k=0;k<2;k++){
   cheek[k]=cheek[k]*(1.f/max(.000001f,total[k]));
   facing[k]=facing[k].unit();
  }
 }
 void load(int idx,const BYTE* bytes,size_t count){
  Reader r(bytes,count);loadBody(idx,r
#ifndef TRAIL_PORTABLE
    ,nullptr
#endif
  );
 }
#ifndef TRAIL_PORTABLE
 void load(int idx,IWICImagingFactory* factory){loadBody(idx,Reader(idx),factory);}
 void loadBody(int idx,Reader r,IWICImagingFactory* factory){
  bool baked=!factory;
#else
 void loadBody(int idx,Reader r){
  constexpr bool baked=true;
#endif
  id=idx;
  if(!known(idx)||memcmp(r.take(8),baked?"TRAIL2M1":"PETRIG04",8)||r.next<int>()!=themes[id].dex)invalidData("Wrong pack");
  nb=r.next<int>();int nv=r.next<int>(),nt=r.next<int>(),nm=r.next<int>(),ni=r.next<int>(),nc=r.next<int>();
  if(nb<1||nb>maxBones||nv<1||nv>65535||nt<1||nt>140000||nm<1||nm>32||nc<1||nc>100||ni<0||ni>96)invalidData("Invalid pack");
  r.read(bones,nb);r.read(vertices,nv);r.read(faces,nt);
  for(int i=0;i<nb;i++)if(bones[i].parent>=i||bones[i].parent< -1)invalidData("Invalid joint");
  for(auto& v:vertices)for(auto joint:v.bone)if(joint>=nb)invalidData("Invalid skin weight");
  surfaces.resize(nm);
  if(baked){for(auto& m:surfaces)m.create(r,id==Eevee);}
#ifndef TRAIL_PORTABLE
  else{
   vector<Shader> shader;r.read(shader,nm);
   vector<RawImage> raw(ni);
   for(auto& img:raw){UINT len=r.next<UINT>();img.decode(factory,r.take(len),len);}
   for(int i=0;i<nm;++i){
    for(auto ref:shader[i].ref)if(ref< -1||ref>=ni)invalidData("Invalid texture index");
    if(shader[i].ref[0]<0)invalidData("Missing albedo");
    surfaces[i].create(shader[i],raw);
   }
  }
#endif
  parts.resize(nv,0);
  for(const auto& f:faces)for(int k=0;k<3;++k){
   if(f.mat>=nm||f.v[k]>=nv)invalidData("Invalid face");
   auto kind=surfaces[f.mat].kind;auto& v=vertices[f.v[k]];
   if(f.flags)parts[f.v[k]]=v.pos.x>=0?4:3;
   else if(kind==1||kind==2)parts[f.v[k]]=BYTE(kind);
   else if(id==Emolga&&kind==6)parts[f.v[k]]=5;
  }
  for(int j=0;j<nv;++j){
   int tag=bones[vertices[j].bone[0]].tag;
   if(optional(id)&&(tag==1||tag==4||tag==12)&&parts[j]==0)crown.push_back(j);
   int limb=vertices[j].bone[0];
   if(id==Piplup&&limb>=15&&limb<=20)contacts[limb>=18].push_back(j);
   if(id==Eevee&&limb>=8&&limb<=11)contacts[limb>=10].push_back(j);
   if(tag==2||(id==Emolga&&parts[j]==1))lids[vertices[j].pos.x>0].push_back(j);
   // Ears, tail tips, vines, whiskers and the flame can yield on
   // contact. Never use them as structural support for a resting body.
   bool soft=parts[j]!=0||tag==2||tag==3;
   if(id==Karp&&vertices[j].bone[0]>=6&&vertices[j].bone[0]!=20)soft=true;
   for(int b=vertices[j].bone[0];!soft&&b>=0;b=bones[b].parent){
    int t=bones[b].tag;
    if(t==4||t==5||t==12)soft=true;
   }
   if(!soft)support.push_back(j);
   bool mouth=(id==Karp||id==Mew||id==Bulb||id==Pika||id==Eevee||id==Rowlet||id==Piplup);
   if((mouth&&tag==3)||(!mouth&&tag==7))grips.push_back(j);
  }
  if(id==Pika)findCheeks();
  if(id==Bulb||id==Snivy)refineVines();
  for(int j=0;j<nc;++j){
   int k=r.next<int>();Clip& c=clips[k];
   int n=c.frames=r.next<int>();int changed=r.next<int>();c.duration=r.next<float>();
   if(n<1||n>250||changed>nb||changed<0)invalidData("Invalid track");
   const BYTE* dyn=r.take(nb);
   c.data.resize(n*nb);
   std::memcpy(c.data.data(),r.take(nb*sizeof(Joint)),nb*sizeof(Joint));
   for(int t=1;t<n;++t)for(int b=0;b<nb;++b)c.data[t*nb+b]=dyn[b]?r.next<Joint>():c.data[b];
  }
  if(r.left||!clips.count(0))invalidData("Incomplete 3D data");
  if(optional(id)){
   constexpr int expected[]={41,60,65,49,65,57};
   if(nb!=expected[id-Count]||!has(30)||!has(100)||!has(281)||!has(550)||!has(461))
    invalidData("Wrong companion skeleton");
  }
 }
 bool has(int k)const{return clips.find(k)!=clips.end();}
 const Clip& clip(int k)const{auto a=clips.find(k);return a==clips.end()?clips.at(0):a->second;}
 void sample(Pose& out,int k,float t,float amount=1,int filter=-1)const{
  if(amount<.0001f)return;
  auto& src=clip(k);
  float at=(src.frames-1)*sat(t);int a=int(at);float f=at-a;
  int code=k%10000;
  if(filter<0&&src.frames>=5){
   bool cyclic=code==0||code==30||code==100||code==281||code==151||code==461;
   int n=src.frames-1;
   auto key=[&](int index){
    int q=cyclic?(index+n)%n:clamp(index,0,n);
    return src.data.data()+q*nb;
   };
   auto k0=key(a-1),k1=key(a),k2=key(a+1),k3=key(a+2);
   float t2=f*f,t3=t2*f;
   const float w[]={(1-f)*(1-f)*(1-f)/6,(4-6*t2+3*t3)/6,(1+3*f+3*t2-3*t3)/6,t3/6};
   for(int i=0;i<nb;i++){
    auto j=periodic(k0[i],k1[i],k2[i],k3[i],w);
    out[i]=amount>.9999f?j:mix(out[i],j,amount);
   }
   return;
  }
  auto first=src.data.data()+a*nb,second=a+1<src.frames?first+nb:first;
  for(int i=0;i<nb;++i){
   if(filter>=0&&bones[i].tag!=filter)continue;
   Joint j=mix(first[i],second[i],f);
   out[i]=amount>.9999f?j:mix(out[i],j,amount);
  }
 }
 void skin(const Pose& pose,Mat* skinning,float headYaw=0,float tailYaw=0,float tailLift=0,const Articulation& add={})const{
  Mat world[maxBones];LegChain leg;
  // In both quadrupeds the forelegs are children of the rib cage.
  // For an additive bow, recover the same ankle the current source clip
  // would have reached without the bow. Keep the animated stride or
  // lifted paw as a separate offset, including while the pose fades.
  const bool braced=onFourFeet(id)&&abs(add.breathe)+abs(add.chest)>.00001f;
  auto foot=[&](int i,int limb){
   Vec step=add.toe[limb];
   if(braced&&limb>=2){
    Mat spine=world[2]*Mat::local(pose[3]);
    spine.orient(.15f*headYaw);
    Mat chest=spine*Mat::local(pose[4]);chest.orient(.19f*headYaw);
    Mat neutral=chest*Mat::local(pose[i-1])*Mat::local(pose[i]);
    Vec ankle=Mat::local(pose[i+1]).point(pose[i+2].pos);
    step+=(neutral.point(ankle)-world[i].point(ankle))*(1.f/themes[id].unit);
   }
   return step;
  };
  for(int i=0;i<nb;++i){
   auto m=Mat::local(pose[i]);int p=bones[i].parent;
   if(i==leg.first+1)world[i]=leg.knee;
   else if(i==leg.first+2)world[i]=leg.paw;
   else world[i]=p<0?m:(world[p]*m);
   int tag=bones[i].tag;
   Mat& joint=world[i];
   if(id==Emolga&&i==2)joint.orient(0,add.glidePitch);
   switch(tag){
    case 1:{
     float share=(id==Turtle||id==Karp)?1.f:((id==Mew||id==Ember)?.50f:.66f);
     joint.orient(share*headYaw,add.headPitch,add.headRoll);break;
    }
    case 3:if(id==Ember)joint.orient(0,add.jaw);break;
    case 8:joint.orient(.15f*headYaw,add.breathe);break;
    case 9:joint.orient(.19f*headYaw,add.chest);break;
    case 10:joint.orient(.16f*headYaw+add.neckYaw,add.neck);break;
    case 11:joint.orient(add.hips);break;
    case 4:{
     int j=i==(id==Pika?6:id==Eevee?8:id==Jirachi?11:7)?0:1;
     float f=add.flick[j];
     joint.orient(0,add.earPitch+.72f*f,add.earTilt+(j?-f:f));break;
    }
    case 12:{
     int j=i<(id==Eevee?10:id==Jirachi?13:9)?0:1;
     float f=add.after[j];
     joint.orient(0,add.earBend+f,add.earEnd+(j?-f:f));break;
    }
    case 5:{
     int link=0;
     for(int j=p;j>=0&&bones[j].tag==5&&link<6;j=bones[j].parent)++link;
     joint.orient((link?0:tailYaw)+add.curl[link],add.lift[link],link?0:tailLift);
     break;
    }
   }
   constexpr int shoulders[][2]={{37,41},{15,21},{18,23},{15,26},{20,23},{6,11},
                                    {15,18},{41,45},{39,45},{12,21},{21,24},{26,32}};
   if(i>=shoulders[id][0]&&i<=shoulders[id][1]+1){
    int side=i>=shoulders[id][1],link=i-shoulders[id][side];
    if(link<2){
     auto offset=link?add.elbow[side]:add.arm[side];
     joint.orient(offset.z,offset.x,offset.y);
    }
   }
   if(id==Bulb&&i==27)joint.orient(add.bud.z,add.bud.x,add.bud.y);
   if(id<=Ember){
    constexpr int legs[][2]={{45,49},{27,31},{50,55},{37,41}};
    constexpr int arms[][2]={{37,41},{15,21},{18,23},{15,26}};
    int limb=i==legs[id][0]?0:i==legs[id][1]?1:i==arms[id][0]?2:i==arms[id][1]?3:-1;
    if(limb>=0){
     if(limb>=2&&id!=Bulb){
      constexpr float lean[]={-.248f,-.201f,0,-.735f};
      float s=(limb==2?1.f:-1.f);
      joint.orient(0,lean[id]*add.step+s*.106f*add.beat,-s*.039f*add.step);
     }else{
      Vec delta=foot(i,limb);
      if(delta.len()>.000015f){
       leg.solve(joint,pose,i,delta,add.flex[limb],themes[id].unit,limb>=2);
       if(braced&&limb>=2)leg.paw.orient(0,-add.chest-add.breathe);
      }
     }
    }
    if((id==Ember||id==Pika)&&i==3){
     joint.orient(0,(id==Ember?.241f:.098f)*add.step,0);
     if(id==Ember)joint.a[1][3]-=.042f*themes[id].unit*add.step;
    }
   }
   if(optional(id)){
    // The landing and the short steps during a drag have to reach the
    // same feet as the walk cycle, including Eevee's front paws.
    constexpr int limbs[][4]={
     {32,37,15,18},{52,56,41,45},{-1,-1,39,45},
     {30,36,12,21},{52,55,21,24},{39,48,26,32}
    };
    auto& limb=limbs[id-Count];
    int f=i==limb[0]?0:i==limb[1]?1:i==limb[2]?2:i==limb[3]?3:-1;
    if(f>=0){
     float sign=(f&1)?-1.f:1.f;
     if(f>=2&&id!=Eevee){
      float reach=max(0.f,add.paw*sign);
      float wing=id==Piplup?.105f:id==Rowlet?.25f:.15f;
      joint.orient(-.11f*sign*reach,sign*.14f*add.beat-.19f*reach,
                   -sign*wing*(add.step+.68f*reach));
     }else if(auto delta=foot(i,f);delta.len()>.000015f){
      if(id==Rowlet){
       // A foot is a child of the hip here. Its feather is a sibling,
       // not the second joint of a human-like knee chain.
       Vec bias=add.toe[f]*themes[id].unit;
       auto v=joint.normal(pose[i+2].pos);
       LegChain::point(joint,v,v+bias);
       LegChain::moveTo(joint,joint.point({})+bias*.32f);
      }else{
       leg.solve(joint,pose,i,delta,add.flex[f],themes[id].unit,f>=2);
       if(braced&&f>=2)leg.paw.orient(0,-add.chest-add.breathe);
      }
     }
    }
    if(id==Rowlet&&(i==41||i==50))joint.orient(0,add.flex[i==41?0:1]);
    if(id==Jirachi){
     // Hand, tags and streamers all lag the head by different amounts.
     if(i>=50&&i<=61){
      int link=(i-50)%6;
      joint.orient(add.curl[link]+(link?0:tailYaw),add.lift[link],(i<56?1.f:-1.f)*.36f*add.earBend);
     }
     if(i==8||i==17||i==22){
      float outward=i==8?0:(i==17?1.f:-1.f)*add.tagSpread;
      joint.orient(-.29f*add.curl[2]-.49f*outward,.59f*add.earPitch,.67f*add.earTilt+.044f*outward);
     }
    }
    if(id==Piplup&&i==23)joint.orient(add.curl[0],add.lift[0]);
    if(id==Snivy&&(i==27||i==29))joint.orient(.061f*add.beat,.085f*add.step);
   }
   if(id==Turtle&&abs(add.paddle)>.00001f){
    if(i==27||i==31)joint.orient(0,(i==27?1.f:-1.f)*add.paddle);
    if(i==15||i==21)joint.orient(0,(i==15?-.59f:.59f)*add.paddle);
   }
   if(abs(add.paw)>.0001f){
    int a=add.paw>0?0:1;
    if((id==Turtle&&i==15+6*a)||(id==Ember&&i==15+11*a)||(id==Mew&&i==20+3*a))
     joint.orient(.08f*add.paw,-.34f*abs(add.paw),-.143f*add.paw);
   }
   if(id==Karp){
    float k=add.slap;
    if(i==16||i==18)joint.orient(0,add.fin*.183f,(i==16?1:-1)*.54f*add.fin);
    if(i==6||i==11)joint.orient((i==6?1:-1)*.196f*add.fin,.131f*add.fin);
    if(i==3)joint.orient(0,-.155f*k);
    if(i==5)joint.orient(0,0,-.168f*k);
    if(i==16||i==18)joint.orient(.06f*k,.26f*k,.46f*k);
    if(i==23||i==24||i==25)joint.orient(.03f*k,.29f*k,.066f*k);
   }
   skinning[i]=world[i]*bones[i].inv;
   // Pull the five extremities through their own sockets. The shell and
   // plastron are a separate rigid group controlled by the waist.
   if(id==Turtle&&add.withdraw>.00005f&&i>2){
    float u=add.withdraw;
    float t=i<12?smooth(.13f,.96f,u):i<15?smooth(.06f,.81f,u):
            i<27?smooth(.03f,.80f,u):smooth(.12f,.88f,u);
    Vec target=world[2].point({});
    auto& skin=skinning[i];
    float retain=1-.94f*t;
    for(int j=0;j<3;j++)for(int k=0;k<4;k++)skin.a[j][k]*=retain;
    skin.a[0][3]+=target.x*(1-retain);
    skin.a[1][3]+=target.y*(1-retain);
    skin.a[2][3]+=target.z*(1-retain);
   }
  }
  // Solve the hinged ear as one chain after the distal flick. Applying
  // the constraint before the tip's local bend moved the tip through
  // the floor on rebound, even when the ear base was planted.
  if(id==Eevee)for(int j=0;j<2;++j)if(abs(add.earSupport[j])>.00001f){
   int root=8+j*2;
   Vec base=skinning[root].point(earPivot(j));
   Mat hinge={{{1,0,0,0},{0,1,0,0},{0,0,1,0}}};
   hinge.orient(0,0,add.earSupport[j]);
   LegChain::moveTo(hinge,base-hinge.normal(base));
   skinning[root]=hinge*skinning[root];
   skinning[root+1]=hinge*skinning[root+1];
  }
  if(id==Piplup&&add.flipperRoom>.0001f){
   // The source puts both pivots inside the bib. A head cock and a
   // second gesture can close what was a valid clearance on either
   // clip alone. Slide the shoulder along the outside of the collar,
   // keeping elbow and tip rigidly attached, in the skinned head frame.
   Vec skull=skinning[5].point({0,.269f,.015f});
   constexpr float radius=.120f;
   for(int side=0;side<2;side++){
    Vec away{side?-.6f:.6f,0,-.8f};
    int root=15+3*side;
    float slide=0;
    for(int index:contacts[side]){
     const auto& a=vertices[index];Vec p{};float influence=0;
     for(int k=0;k<4&&a.w[k];++k){
      int j=a.bone[k];p+=skinning[j].point(a.pos)*a.w[k];
      if(j>=root&&j<=root+2)influence+=a.w[k];
     }
     Vec v=p-skull;float gap=sq(radius)-v.dot(v);
     if(gap<=0)continue;
     float dot=v.dot(away);
     slide=max(slide,(sqrt(sq(dot)+gap)-dot)/max(.5f,influence));
    }
    Vec offset=away*(min(.038f,slide)*add.flipperRoom);
    for(int i=root;i<=root+2;++i){
     auto& s=skinning[i];s.a[0][3]+=offset.x;s.a[2][3]+=offset.z;
    }
   }
  }
 }
};
struct Library{
 // The original six are permanent. Optional partners occupy one shared
 // immutable slot. Never grow the resident array with the catalogue.
 array<Rig,Count> rigs;
#ifndef TRAIL_PORTABLE
 inline static thread_local std::shared_ptr<const Rig> active;
#else
 std::shared_ptr<const Rig> active;
#endif
#ifndef TRAIL_PORTABLE
 void load(){
  ComPtr<IWICImagingFactory> f;
  check(CoCreateInstance(CLSID_WICImagingFactory,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&f)));
  for(int i=0;i<Count;i++)rigs[i].load(i,f.Get());
 }
#endif
};
inline Library library;
inline const Rig& model(int id){
 if(optional(id)){
  if(!library.active||library.active->id!=id)invalidData("Mismatched frame and model");
  return *library.active;
 }
 if(!valid(id))invalidData("Invalid companion");
 return library.rigs[id];
}
}
